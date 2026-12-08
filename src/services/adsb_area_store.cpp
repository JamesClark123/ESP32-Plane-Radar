/**
 * Per-area aircraft buffers shared by the fetch task (writer) and the render
 * loop (reader), all behind one lock.
 * - publishArea() swaps in a fetch's results into the slot that now holds
 *   the fetched area. Each area has its own generation, which follows it to
 *   whatever slot a re-plan gives it, so a fetch is dropped only when its
 *   area left the plan while the request was in flight.
 * - remapAreas() re-lays the buffers when the fetch plan changes, carrying
 *   each old area's aircraft to the slot that now covers it, so screens whose
 *   place didn't change keep their aircraft instead of going blank.
 * - snapshotArea() copies one area out for a render.
 */
#include "services/adsb_area_store.h"

#include <Arduino.h>
#include <esp_heap_caps.h>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <cstdlib>
#include <cstring>

namespace services::adsb {

namespace {

struct AreaBuffer {
  Aircraft aircraft[kMaxAircraft];
  size_t count = 0;
  unsigned long last_update_ms = 0;
};

AreaBuffer s_areas[kMaxAreas];
/** Per slot: its current area's generation (0 = no area). */
uint32_t s_slot_generations[kMaxAreas] = {};
SemaphoreHandle_t s_mutex = nullptr;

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

AreaBuffer& bufferAt(uint8_t area) {
  return s_areas[area < kMaxAreas ? area : 0];
}

void emptyBuffer(AreaBuffer& buf) {
  buf.count = 0;
  buf.last_update_ms = 0;
}

bool isValidSource(int8_t source) {
  return source >= 0 && static_cast<size_t>(source) < kMaxAreas;
}

/** True when some slot takes another slot's buffer (needs a scratch copy). */
bool movesBuffers(const int8_t* sources, size_t count) {
  for (size_t i = 0; i < count; ++i) {
    if (isValidSource(sources[i]) && static_cast<size_t>(sources[i]) != i) {
      return true;
    }
  }
  return false;
}

/** A copy of every buffer to read from while rewriting them (~10 KB). */
AreaBuffer* allocScratch() {
  void* mem = heap_caps_malloc(sizeof(s_areas),
                               MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (mem == nullptr) {
    mem = malloc(sizeof(s_areas));
  }
  return static_cast<AreaBuffer*>(mem);
}

/**
 * Fill `slot` from old slot `source`. Without a scratch copy (allocation
 * failed) a moved slot is emptied instead: blank until the next fetch, but
 * never another place's aircraft.
 */
void fillSlot(size_t slot, int8_t source, const AreaBuffer* scratch) {
  if (isValidSource(source) && static_cast<size_t>(source) == slot) {
    return;  // keeps its own buffer
  }
  if (!isValidSource(source) || scratch == nullptr) {
    emptyBuffer(s_areas[slot]);
    return;
  }
  s_areas[slot] = scratch[source];
}

}  // namespace

void init() {
  if (s_mutex == nullptr) {
    s_mutex = xSemaphoreCreateMutex();
  }
}

bool publishArea(uint32_t generation, const Aircraft* src, size_t count) {
  if (generation == 0) {
    return false;
  }
  lock();
  size_t area = 0;
  while (area < kMaxAreas && s_slot_generations[area] != generation) {
    ++area;
  }
  if (area == kMaxAreas) {
    unlock();
    return false;
  }
  AreaBuffer& buf = s_areas[area];
  memcpy(buf.aircraft, src, count * sizeof(Aircraft));
  buf.count = count;
  buf.last_update_ms = millis();  // base time for dead-reckoning
  unlock();
  return true;
}

void remapAreas(const int8_t* sources, size_t count,
                const uint32_t* slot_generations) {
  AreaBuffer* scratch = movesBuffers(sources, count) ? allocScratch() : nullptr;
  lock();
  if (scratch != nullptr) {
    memcpy(scratch, s_areas, sizeof(s_areas));
  }
  for (size_t slot = 0; slot < kMaxAreas; ++slot) {
    fillSlot(slot, slot < count ? sources[slot] : kNoSourceArea, scratch);
    s_slot_generations[slot] = slot_generations[slot];
  }
  unlock();
  free(scratch);
}

size_t snapshotArea(uint8_t area, Aircraft* out, size_t max_out,
                    unsigned long* out_last_update_ms) {
  lock();
  const AreaBuffer& buf = bufferAt(area);
  const size_t count = buf.count < max_out ? buf.count : max_out;
  memcpy(out, buf.aircraft, count * sizeof(Aircraft));
  if (out_last_update_ms != nullptr) {
    *out_last_update_ms = buf.last_update_ms;
  }
  unlock();
  return count;
}

}  // namespace services::adsb
