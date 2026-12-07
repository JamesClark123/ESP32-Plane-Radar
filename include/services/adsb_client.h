#pragma once

#include <cstddef>
#include <cstdint>

#include "config.h"

namespace services::adsb {

struct Aircraft {
  float lat;
  float lon;
  float nose_deg;
  float track_deg;
  float gs_knots;
  /** Age of the position fix at fetch time (ms), from the feed's seen_pos.
   *  Added to the elapsed time when dead-reckoning so the drawn position
   *  reflects the estimated current location, not the already-stale fix. */
  uint32_t pos_age_ms;
  char callsign[9];
  char type[5];
  char alt[12];
};

constexpr size_t kMaxAircraft = 64;

/**
 * Independent fetch areas (one per distinct screen location per cycle). The
 * single-screen C3 only ever uses one, so it reserves one buffer (~3.3 KB of
 * internal SRAM) instead of three.
 */
constexpr size_t kMaxAreas = config::kThreeScreenBuild ? 3 : 1;

/** Create the internal lock. Call once before any fetch/snapshot. */
void init();

/** remapAreas() source meaning "this slot starts empty". */
constexpr int8_t kNoSourceArea = -1;

/**
 * Re-lay the per-area buffers after the fetch plan changed: new slot i keeps
 * the aircraft old slot sources[i] held (kNoSourceArea empties it), and slots
 * at or past `count` are emptied. Positions are absolute lat/lon, so a carried
 * buffer stays correct for the screens that now read the slot; at worst it is
 * incomplete until that slot's next fetch. `slot_generations` (kMaxAreas
 * entries) is each slot's area generation from now on (0 for no area). A
 * generation identifies one area, not a slot: an area that survives a
 * re-plan keeps its value even if it moved to another slot, and an in-flight
 * fetch is published to the slot that now holds its generation.
 */
void remapAreas(const int8_t* sources, size_t count,
                const uint32_t* slot_generations);

/**
 * Copy area's current aircraft into `out` (up to `max_out`) and report the
 * fetch timestamp, all under a lock — safe to call from a different thread
 * than the one running fetchArea(). Returns the number copied.
 */
size_t snapshotArea(uint8_t area, Aircraft* out, size_t max_out,
                    unsigned long* out_last_update_ms);

/** Hook invoked during long HTTP I/O (e.g. wifiLoop). Optional. */
using PollFn = void (*)();
void setPollFn(PollFn fn);

/**
 * Fetch aircraft within fetch_radius_km of center_lat/lon from adsb.fi and
 * publish them into the buffer of the area with `generation`, wherever a
 * re-plan during the request moved it — dropped only if that area left the
 * plan. `area` is its slot when the request started (for logs).
 */
bool fetchArea(uint8_t area, uint32_t generation, double center_lat,
               double center_lon, float fetch_radius_km);

}  // namespace services::adsb
