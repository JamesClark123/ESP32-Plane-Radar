#pragma once

#include <cstddef>

namespace services::fetch {

/**
 * Builds the fetch plan: one deduplicated adsb.fi area per distinct screen
 * location (FR-012). Pure geometry over the screen store; the scheduler owns
 * the plan's state and the fetch task.
 */

/** A fetch circle: center and radius. */
struct Area {
  double lat = 0.0;
  double lon = 0.0;
  float radius_km = 0.0f;
};

/**
 * Map every screen to a deduplicated area (setting each screen's area_index)
 * and write the areas, in screen order, to `areas`, which needs room for one
 * per screen (screens::count()). Returns the area count.
 */
size_t buildAreas(Area* areas);

bool sameArea(const Area& a, const Area& b);

bool sameCenter(const Area& a, const Area& b);

/** One circle lies inside the other, so either's aircraft suit both. */
bool nested(const Area& a, const Area& b);

}  // namespace services::fetch
