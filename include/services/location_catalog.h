#pragma once

#include <cstddef>

#include "screens/screen.h"
#include "services/geolocate.h"

namespace services::catalog {

/**
 * The browsable list of assignable locations: the fixed entries (see below,
 * "Enter coordinates" among them) open the list, starting with "Your current
 * location" (resolved via IP geolocation when picked), followed by the
 * bundled large-airport catalog. sortByDistanceFrom() orders the airport
 * entries nearest-first; labels render as "IDENT Name".
 */

/** Entry 0: "Your current location". */
constexpr size_t kCurrentLocationEntry = 0;
/** Entry 1: "Enter coordinates" (a custom lat/lon typed on the keyboard). */
constexpr size_t kCustomLocationEntry = 1;
/** Airports start here. */
constexpr size_t kFirstAirportEntry = 2;

/** Total entries (the two fixed entries + the matching airports). */
size_t count();

/** UI label for entry i (see the fixed entries above). */
void entryLabel(size_t i, char* out, size_t out_len);

/**
 * The Location for airport entry i (i >= kFirstAirportEntry). Its title is
 * "IDENT Name". False for the fixed entries, which are resolved by
 * geolocation (currentLocationFrom) or typed in (customLocation), and for
 * out-of-range entries.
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

/** Order airport entries by distance from (lat, lon); fixed entries stay. */
void sortByDistanceFrom(double lat, double lon);

/**
 * Keep only the airport entries matching `query` (see
 * airport_search::matches), in the current order; "" lists every airport.
 * The fixed entries stay first either way; count() shrinks to the matches.
 * The query is stored as its words (runs of letters and digits) joined by
 * single spaces, cut to airport_search::kMaxQueryLen: " ST.JOHNS - " is
 * stored as "ST JOHNS", and a query of only spaces, "-" or "." clears the
 * search.
 */
void setSearchQuery(const char* query);

/** The active search query ("" when the list is unfiltered). */
const char* searchQuery();

}  // namespace services::catalog
