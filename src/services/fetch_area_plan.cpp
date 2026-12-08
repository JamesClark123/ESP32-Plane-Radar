#include "services/fetch_area_plan.h"

#include <cstdint>

#include "screens/screen_store.h"
#include "services/geo_math.h"
#include "ui/radar_range.h"

namespace services::fetch {

namespace {

/** Circle (lat, lon, r) fits inside area a. */
bool containedIn(const Area& a, double lat, double lon, float radius_km) {
  return geo_math::flatDistanceKm(a.lat, a.lon, lat, lon) + radius_km <=
         a.radius_km;
}

float screenFetchRadiusKm(const screens::Screen& s) {
  const float outer_km = ui::radar::rangeAt(s.range_index).outer_km;
  return ui::radar::fetchRadiusKm(s.geometry, outer_km);
}

/** Screens pointing at `drop` move to `keep`; indices above `drop` shift down. */
void remapScreensAfterMerge(uint8_t drop, uint8_t keep) {
  const uint8_t target = keep > drop ? static_cast<uint8_t>(keep - 1) : keep;
  for (size_t i = 0; i < screens::count() && i < screens::kMaxScreens; ++i) {
    screens::Screen& s = screens::at(i);
    if (s.area_index == drop) {
      s.area_index = target;
    } else if (s.area_index > drop) {
      --s.area_index;
    }
  }
}

/**
 * Merge one contained pair of areas, if any (widening an area mid-loop can
 * swallow one created earlier). True when a merge happened.
 */
bool mergeOneContainedPair(Area* areas, size_t* count) {
  for (size_t a = 0; a < *count; ++a) {
    for (size_t b = a + 1; b < *count; ++b) {
      size_t keep = 0;
      size_t drop = 0;
      if (containedIn(areas[a], areas[b].lat, areas[b].lon,
                      areas[b].radius_km)) {
        keep = a;
        drop = b;
      } else if (containedIn(areas[b], areas[a].lat, areas[a].lon,
                             areas[a].radius_km)) {
        keep = b;
        drop = a;
      } else {
        continue;
      }
      remapScreensAfterMerge(static_cast<uint8_t>(drop),
                             static_cast<uint8_t>(keep));
      for (size_t i = drop; i + 1 < *count; ++i) {
        areas[i] = areas[i + 1];
      }
      --*count;
      return true;
    }
  }
  return false;
}

Area makeArea(double lat, double lon, float radius_km) {
  Area area;
  area.lat = lat;
  area.lon = lon;
  area.radius_km = radius_km;
  return area;
}

/** Index of the first area that contains (lat, lon, radius), or widens to. */
size_t assignToArea(Area* areas, size_t* count, double lat, double lon,
                    float radius) {
  for (size_t a = 0; a < *count; ++a) {
    if (containedIn(areas[a], lat, lon, radius)) {
      return a;
    }
    // The existing area fits inside the new circle: widen it in place so
    // both screens share one request.
    if (geo_math::flatDistanceKm(areas[a].lat, areas[a].lon, lat, lon) +
            areas[a].radius_km <=
        radius) {
      areas[a] = makeArea(lat, lon, radius);
      return a;
    }
  }
  areas[*count] = makeArea(lat, lon, radius);
  return (*count)++;
}

}  // namespace

bool sameArea(const Area& a, const Area& b) {
  return a.lat == b.lat && a.lon == b.lon && a.radius_km == b.radius_km;
}

size_t buildAreas(Area* areas) {
  size_t count = 0;
  for (size_t i = 0; i < screens::count() && i < screens::kMaxScreens; ++i) {
    screens::Screen& s = screens::at(i);
    const size_t assigned = assignToArea(areas, &count, s.location.lat,
                                         s.location.lon, screenFetchRadiusKm(s));
    s.area_index = static_cast<uint8_t>(assigned);
  }

  // Widening an area for a later screen can make it contain an earlier one;
  // fold those together so each cycle issues the minimum requests (FR-012).
  while (mergeOneContainedPair(areas, &count)) {
  }
  return count;
}

bool sameCenter(const Area& a, const Area& b) {
  return a.lat == b.lat && a.lon == b.lon;
}

bool nested(const Area& a, const Area& b) {
  return containedIn(a, b.lat, b.lon, b.radius_km) ||
         containedIn(b, a.lat, a.lon, a.radius_km);
}

}  // namespace services::fetch
