#pragma once

#include <cstddef>

namespace services::coordinate_input {

/** Longest coordinate text accepted ("-122.3088123" plus room to spare). */
constexpr size_t kMaxCoordinateLen = 12;

/**
 * Typed-coordinate parsing for custom locations. Pure: no Arduino
 * dependencies.
 *
 * A coordinate is decimal degrees: an optional leading "-", digits, and at
 * most one "." with at least one digit somewhere ("47.45", "-122", ".5",
 * "5."). Anything else (letters, exponents, spaces, a second "-" or ".")
 * is rejected, as is a value outside the given bounds.
 */
bool parseDegrees(const char* text, double min, double max, double* out);

/** Latitude in [-90, 90]. */
bool parseLatitude(const char* text, double* out);

/** Longitude in [-180, 180]. */
bool parseLongitude(const char* text, double* out);

/** "47.4502, -122.3088": the title of a custom location with no name. */
void formatCoordinates(double lat, double lon, char* out, size_t out_len);

}  // namespace services::coordinate_input
