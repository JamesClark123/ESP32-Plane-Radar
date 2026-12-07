#include "services/fetch_scheduler.h"

#include <Arduino.h>
#include <WiFi.h>

#include <climits>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "config.h"
#include "services/adsb_client.h"
#include "services/fetch_area_plan.h"

namespace services::fetch {

namespace {

Area s_areas[adsb::kMaxAreas];
size_t s_area_count = 0;
/** Bumped by every plan change; lets a mid-flight cycle detect a remap. */
uint32_t s_plan_generation = 0;
/** Last generation handed to a new area (0 is never used: empty slots). */
uint32_t s_last_area_generation = 0;
/** Per slot: its area's generation, unique to that area. It follows the area
 *  across re-plans, even to another slot index, so an in-flight fetch for an
 *  area that is still planned is published to wherever the area lives now. */
uint32_t s_slot_generations[adsb::kMaxAreas] = {};
/** Per slot: when its current area was last requested (0 = not yet). Follows
 *  the area like its generation does. */
unsigned long s_slot_requested_ms[adsb::kMaxAreas] = {};
SemaphoreHandle_t s_mutex = nullptr;
/** The fetch task, woken early by planAreas() when the plan changes. */
TaskHandle_t s_task = nullptr;
/** When the last adsb.fi request finished (fetch task only). */
unsigned long s_last_request_end_ms = 0;
bool s_requested_before = false;

void lock() {
  if (s_mutex != nullptr) {
    xSemaphoreTake(s_mutex, portMAX_DELAY);
  }
}

void unlock() {
  if (s_mutex != nullptr) {
    xSemaphoreGive(s_mutex);
  }
}

uint32_t currentGeneration() {
  lock();
  const uint32_t generation = s_plan_generation;
  unlock();
  return generation;
}

/**
 * The current area whose aircraft can seed new area `next` until its first
 * fetch: the same center (only the radius changed) first, then any area
 * nested with it. None (empty slot) when `next` is a different place.
 */
int8_t carrySourceFor(const Area& next) {
  for (size_t a = 0; a < s_area_count; ++a) {
    if (sameCenter(next, s_areas[a])) {
      return static_cast<int8_t>(a);
    }
  }
  for (size_t a = 0; a < s_area_count; ++a) {
    if (nested(next, s_areas[a])) {
      return static_cast<int8_t>(a);
    }
  }
  return adsb::kNoSourceArea;
}

/** The current slot holding exactly `next`, or -1. Call under the lock. */
int identicalSlotFor(const Area& next) {
  for (size_t a = 0; a < s_area_count; ++a) {
    if (sameArea(next, s_areas[a])) {
      return static_cast<int>(a);
    }
  }
  return -1;
}

/** The slot holding the area with `generation`, or -1. Call under the lock. */
int slotWithGeneration(uint32_t generation) {
  for (size_t a = 0; a < s_area_count; ++a) {
    if (s_slot_generations[a] == generation) {
      return static_cast<int>(a);
    }
  }
  return -1;
}

/**
 * Decide what each slot holds in the new plan. Areas are matched by identity,
 * not slot index: an area already in the plan keeps its buffer, generation
 * and request time wherever it now sits, so a re-plan that only moves it
 * neither refetches it early nor drops its in-flight result. A new area gets
 * a carried (or empty) buffer, a fresh generation, and no request time. Reads
 * the current plan only, so call under the lock before s_areas is replaced.
 */
void planSlots(const Area* areas, size_t count, int8_t* sources,
               uint32_t* generations, unsigned long* requested_ms) {
  for (size_t a = 0; a < adsb::kMaxAreas; ++a) {
    sources[a] = adsb::kNoSourceArea;
    generations[a] = 0;
    requested_ms[a] = 0;
    if (a >= count) {
      continue;
    }
    const int same = identicalSlotFor(areas[a]);
    if (same >= 0) {
      sources[a] = static_cast<int8_t>(same);
      generations[a] = s_slot_generations[same];
      requested_ms[a] = s_slot_requested_ms[same];
      continue;
    }
    sources[a] = carrySourceFor(areas[a]);
    generations[a] = ++s_last_area_generation;
  }
}

/** Call under the lock. */
bool matchesCurrentPlan(const Area* areas, size_t count) {
  if (count != s_area_count) {
    return false;
  }
  for (size_t a = 0; a < count; ++a) {
    if (!sameArea(areas[a], s_areas[a])) {
      return false;
    }
  }
  return true;
}

/**
 * Install a new plan and carry the aircraft buffers over to it. False when
 * the plan is unchanged (nothing to do: in-flight fetches stay valid).
 */
bool commitPlan(const Area* areas, size_t count) {
  lock();
  if (matchesCurrentPlan(areas, count)) {
    unlock();
    return false;
  }
  ++s_plan_generation;
  int8_t sources[adsb::kMaxAreas];
  uint32_t generations[adsb::kMaxAreas];
  unsigned long requested_ms[adsb::kMaxAreas];
  planSlots(areas, count, sources, generations, requested_ms);
  for (size_t a = 0; a < adsb::kMaxAreas; ++a) {
    if (a < count) {
      s_areas[a] = areas[a];
    }
    s_slot_generations[a] = generations[a];
    s_slot_requested_ms[a] = requested_ms[a];
  }
  s_area_count = count;
  // Under our lock, so runCycle() never sees the new plan with the old
  // buffer layout.
  adsb::remapAreas(sources, count, s_slot_generations);
  unlock();
  return true;
}

void wakeFetchTask() {
  if (s_task != nullptr) {
    xTaskNotifyGive(s_task);
  }
}

/** adsb.fi etiquette: >= kAdsbRequestSpacingMs between requests, even across
 *  cycles (a re-plan can start a cycle right after the previous one ended). */
void waitForRequestSlot() {
  if (!s_requested_before) {
    return;
  }
  const unsigned long since = millis() - s_last_request_end_ms;
  if (since < config::kAdsbRequestSpacingMs) {
    vTaskDelay(pdMS_TO_TICKS(config::kAdsbRequestSpacingMs - since));
  }
}

/** One slot of the plan as a cycle sees it. */
struct PlannedSlot {
  Area area;
  uint32_t generation = 0;
  unsigned long requested_ms = 0;
};

size_t snapshotPlan(PlannedSlot* slots, uint32_t* plan_generation) {
  lock();
  const size_t count = s_area_count;
  *plan_generation = s_plan_generation;
  for (size_t a = 0; a < count; ++a) {
    slots[a].area = s_areas[a];
    slots[a].generation = s_slot_generations[a];
    slots[a].requested_ms = s_slot_requested_ms[a];
  }
  unlock();
  return count;
}

/** How long ago the slot was requested; never-requested counts as oldest.
 *  Wrap-safe across the ~49.7-day millis() rollover. */
unsigned long requestAgeMs(const PlannedSlot& slot, unsigned long now_ms) {
  return slot.requested_ms == 0 ? ULONG_MAX : now_ms - slot.requested_ms;
}

/**
 * Slot indices, least recently requested first: after a re-plan, a newly
 * assigned place (never requested) is fetched before the unchanged areas.
 * Ties keep slot order.
 */
void orderStalestFirst(const PlannedSlot* slots, size_t count,
                       uint8_t* order) {
  const unsigned long now_ms = millis();
  for (size_t i = 0; i < count; ++i) {
    const unsigned long age = requestAgeMs(slots[i], now_ms);
    size_t j = i;
    while (j > 0 && requestAgeMs(slots[order[j - 1]], now_ms) < age) {
      order[j] = order[j - 1];
      --j;
    }
    order[j] = static_cast<uint8_t>(i);
  }
}

/** Requested within the last cycle interval (FR-012: once per 5 s). */
bool requestedRecently(const PlannedSlot& slot) {
  return slot.requested_ms != 0 &&
         millis() - slot.requested_ms < config::kAdsbFetchIntervalMs;
}

/** Note the request against its area, wherever a re-plan meanwhile put it
 *  (nothing when the area left the plan). */
void recordRequest(uint32_t generation, unsigned long when_ms) {
  lock();
  const int a = slotWithGeneration(generation);
  if (a >= 0) {
    s_slot_requested_ms[a] = when_ms;
  }
  unlock();
}

void fetchSlot(uint8_t a, const PlannedSlot& slot) {
  adsb::fetchArea(a, slot.generation, slot.area.lat, slot.area.lon,
                  slot.area.radius_km);
  s_last_request_end_ms = millis();
  s_requested_before = true;
  recordRequest(slot.generation, s_last_request_end_ms);
}

// ADS-B fetch runs on its own task: the HTTPS requests block for ~1-2 s each,
// and keeping them off the main loop lets the radars keep redrawing
// (dead-reckoned) at 4 Hz throughout. It sleeps out the cycle interval, but a
// re-plan wakes it so a newly assigned location fills in within a request.
void fetchTaskLoop(void*) {
  bool after_replan = false;
  for (;;) {
    runCycle(after_replan);
    after_replan = ulTaskNotifyTake(
                       pdTRUE, pdMS_TO_TICKS(config::kAdsbFetchIntervalMs)) > 0;
  }
}

}  // namespace

void init() {
  if (s_mutex == nullptr) {
    s_mutex = xSemaphoreCreateMutex();
  }
}

void startTask() {
  if (s_task != nullptr) {
    return;
  }
  // Pinned to core 0, away from the render loop.
  xTaskCreatePinnedToCore(fetchTaskLoop, "adsb", 16384, nullptr, 1, &s_task,
                          0);
}

void planAreas() {
  Area areas[adsb::kMaxAreas];
  const size_t count = buildAreas(areas);
  if (!commitPlan(areas, count)) {
    return;
  }
  wakeFetchTask();
  Serial.printf("fetch: areas=%u\n", static_cast<unsigned>(count));
}

void runCycle(bool after_replan) {
  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

  PlannedSlot slots[adsb::kMaxAreas];
  uint32_t plan_generation = 0;
  const size_t count = snapshotPlan(slots, &plan_generation);
  uint8_t order[adsb::kMaxAreas];
  orderStalestFirst(slots, count, order);

  for (size_t i = 0; i < count; ++i) {
    const uint8_t a = order[i];
    // A re-plan cycle runs early: areas requested this interval wait for the
    // next regular cycle, so repeated re-plans never refetch them faster.
    if (after_replan && requestedRecently(slots[a])) {
      continue;
    }
    waitForRequestSlot();
    if (WiFi.status() != WL_CONNECTED ||
        currentGeneration() != plan_generation) {
      return;  // remapped mid-cycle; the woken task fetches the new plan
    }
    fetchSlot(a, slots[a]);
  }
}

size_t areaCount() {
  lock();
  const size_t count = s_area_count;
  unlock();
  return count;
}

}  // namespace services::fetch
