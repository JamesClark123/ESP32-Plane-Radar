#include "services/location_catalog.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "data/large_airports.h"
#include "services/airport_search.h"
#include "services/coordinate_input.h"
#include "services/geo_math.h"
#include "services/geolocate.h"

namespace services::catalog {

namespace {

constexpr char kCurrentLocationLabel[] = "Your current location";
constexpr char kCustomLocationLabel[] = "Enter coordinates";

/** Airport indices in display order (sorted by distance on demand). */
uint16_t s_order[data::large_airports::kAirportCount];
bool s_order_ready = false;

/** The airports of s_order that match the search query, in that order. */
uint16_t s_visible[data::large_airports::kAirportCount];
size_t s_visible_count = 0;
char s_query[services::airport_search::kMaxQueryLen + 1] = "";

void rebuildVisible() {
  s_visible_count = 0;
  for (size_t i = 0; i < data::large_airports::kAirportCount; ++i) {
    const data::large_airports::Airport& ap =
        data::large_airports::kAirports[s_order[i]];
    if (services::airport_search::matches(ap.ident, ap.name, s_query)) {
      s_visible[s_visible_count++] = s_order[i];
    }
  }
}

void ensureOrder() {
  if (s_order_ready) {
    return;
  }
  for (size_t i = 0; i < data::large_airports::kAirportCount; ++i) {
    s_order[i] = static_cast<uint16_t>(i);
  }
  s_order_ready = true;
  rebuildVisible();
}

float e7ToDeg(int32_t e7) { return static_cast<float>(e7) * 1e-7f; }

float distanceKmSq(double lat, double lon,
                   const data::large_airports::Airport& ap) {
  return geo_math::flatDistanceSqKm(lat, lon, e7ToDeg(ap.lat_e7),
                                    e7ToDeg(ap.lon_e7));
}

const data::large_airports::Airport& airportAt(size_t entry) {
  ensureOrder();
  const size_t idx = entry - kFirstAirportEntry;
  const size_t pick = idx < s_visible_count ? idx : 0;
  return data::large_airports::kAirports[s_visible[pick]];
}

void airportTitle(const data::large_airports::Airport& ap, char* out,
                  size_t out_len) {
  if (ap.name[0] != '\0') {
    snprintf(out, out_len, "%s %s", ap.ident, ap.name);
  } else {
    snprintf(out, out_len, "%s", ap.ident);
  }
}

}  // namespace

size_t count() {
  ensureOrder();
  return kFirstAirportEntry + s_visible_count;
}

void entryLabel(size_t i, char* out, size_t out_len) {
  if (i == kCurrentLocationEntry) {
    snprintf(out, out_len, "%s", kCurrentLocationLabel);
    return;
  }
  if (i == kCustomLocationEntry) {
    snprintf(out, out_len, "%s", kCustomLocationLabel);
    return;
  }
  airportTitle(airportAt(i), out, out_len);
}

screens::Location currentLocationFrom(const geo::GeoResult& found) {
  screens::Location loc = {};
  loc.kind = screens::LocationKind::kCurrent;
  loc.lat = found.lat;
  loc.lon = found.lon;
  if (found.city[0] != '\0') {
    snprintf(loc.title, sizeof(loc.title), "%s", found.city);
  } else {
    // The round panels show the compact ident; "Current location" won't
    // fit their bezel.
    snprintf(loc.ident, sizeof(loc.ident), "HERE");
    snprintf(loc.title, sizeof(loc.title), "Current location");
  }
  return loc;
}

screens::Location customLocation(double lat, double lon, const char* name) {
  screens::Location loc = {};
  loc.kind = screens::LocationKind::kCustom;
  loc.lat = lat;
  loc.lon = lon;
  if (name != nullptr && name[0] != '\0') {
    snprintf(loc.title, sizeof(loc.title), "%s", name);
  } else {
    coordinate_input::formatCoordinates(lat, lon, loc.title, sizeof(loc.title));
  }
  return loc;
}

bool airportLocation(size_t i, screens::Location* out) {
  if (i < kFirstAirportEntry || i >= count()) {
    return false;
  }
  const data::large_airports::Airport& ap = airportAt(i);
  screens::Location loc = {};
  loc.kind = screens::LocationKind::kAirport;
  loc.lat = static_cast<double>(e7ToDeg(ap.lat_e7));
  loc.lon = static_cast<double>(e7ToDeg(ap.lon_e7));
  snprintf(loc.ident, sizeof(loc.ident), "%s", ap.ident);
  airportTitle(ap, loc.title, sizeof(loc.title));
  *out = loc;
  return true;
}

void sortByDistanceFrom(double lat, double lon) {
  ensureOrder();
  std::sort(s_order, s_order + data::large_airports::kAirportCount,
            [lat, lon](uint16_t a, uint16_t b) {
              return distanceKmSq(lat, lon,
                                  data::large_airports::kAirports[a]) <
                     distanceKmSq(lat, lon,
                                  data::large_airports::kAirports[b]);
            });
  rebuildVisible();
}

void setSearchQuery(const char* query) {
  snprintf(s_query, sizeof(s_query), "%s", query);
  ensureOrder();
  rebuildVisible();
}

const char* searchQuery() { return s_query; }

}  // namespace services::catalog
