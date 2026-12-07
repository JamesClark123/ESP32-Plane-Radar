#pragma once

#include <cstddef>
#include <cstdint>

#include "screens/screen.h"

namespace services::fetch {

/**
 * Maps screens to deduplicated adsb.fi fetch areas and runs the fetch cycle.
 * A screen whose (center, fetch radius) circle is contained in another
 * screen's area reuses that area instead of adding a request (FR-012). The
 * device stays a single polite consumer: one request per distinct area per
 * cycle, spaced ≥ config::kAdsbRequestSpacingMs apart.
 */

void init();

/** Start the background fetch task (once Wi-Fi setup has run). */
void startTask();

/**
 * Recompute the screen→area mapping. Call after assignments/ranges change.
 * Screens whose place didn't change keep their aircraft (buffers carry over
 * to the new slots), and a changed plan wakes the fetch task right away.
 */
void planAreas();

/**
 * One fetch cycle over all distinct areas (run by the fetch task), least
 * recently requested first, so a newly assigned place goes ahead of areas
 * that didn't change. `after_replan`: the cycle was started early by a plan
 * change, so areas already requested within the cycle interval are skipped.
 */
void runCycle(bool after_replan);

size_t areaCount();

}  // namespace services::fetch
