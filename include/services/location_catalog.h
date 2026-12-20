#pragma once

#include <cstddef>

#include "screens/screen.h"
#include "services/geolocate.h"

namespace services::catalog {

/**
 * The browsable list of assignable locations: entry 0 is always "Your current
 * location" (resolved via IP geolocation when picked), followed by the
 * bundled large-airport catalog. sortByDistanceFrom() orders the airport
 * entries nearest-first; labels render as "IDENT Name".
 */

/** Total entries (1 + airport count). */
size_t count();

/** UI label for entry i (entry 0 = "Your current location"). */
void entryLabel(size_t i, char* out, size_t out_len);

/**
 * The Location for airport entry i (i >= 1). Its title is "IDENT Name".
 * False for entry 0, which is resolved by geolocation instead (see
 * currentLocationFrom), and for out-of-range entries.
 */
bool airportLocation(size_t i, screens::Location* out);

/**
 * The Location for entry 0 once IP geolocation answered: titled with the
 * city, or "Current location" (ident "HERE" for the round panels).
 */
screens::Location currentLocationFrom(const geo::GeoResult& found);

/**
 * A typed-in location: titled `name` with surrounding whitespace trimmed.
 * When that leaves it empty, the title is the coordinates themselves
 * ("47.4502, -122.3088") and the ident is "PIN", which the round panels
 * show instead of a cut-off coordinate pair.
 */
screens::Location customLocation(double lat, double lon, const char* name);

/** Order airport entries by distance from (lat, lon); entry 0 stays first. */
void sortByDistanceFrom(double lat, double lon);

/**
 * Keep only the airport entries matching `query` (see
 * airport_search::matches), in the current order; "" lists every airport.
 * Entry 0 stays first either way, and count() shrinks to the matches.
 * The query is stored as its words (runs of letters and digits) joined by
 * single spaces, cut to airport_search::kMaxQueryLen: " ST.JOHNS - " is
 * stored as "ST JOHNS", and a query of only spaces, "-" or "." clears the
 * search.
 */
void setSearchQuery(const char* query);

/** The active search query ("" when the list is unfiltered). */
const char* searchQuery();

}  // namespace services::catalog
