#pragma once

#include <cstddef>

namespace services::coordinate_input {

/**
 * Max characters the touchscreen's coordinate fields accept: fits
 * "-180.0000000". A UI limit only; parseDegrees() takes any length.
 */
constexpr size_t kMaxCoordinateLen = 12;

/**
 * Typed-coordinate parsing for custom locations. Pure: no Arduino
 * dependencies.
 *
 * A coordinate is decimal degrees: an optional leading "-", digits, and at
 * most one "." with at least one digit somewhere ("47.45", "-122", ".5",
 * "5."). Leading and trailing spaces are ignored (the keyboard's Space key
 * makes them easy to type and they're invisible in the field). Anything
 * else (letters, exponents, inner spaces, a second "-" or ".") is
 * rejected, as is a value outside the given bounds.
 */
bool parseDegrees(const char* text, double min, double max, double* out);

/** Latitude in [-90, 90]. */
bool parseLatitude(const char* text, double* out);

/** Longitude in [-180, 180]. */
bool parseLongitude(const char* text, double* out);

/**
 * "47.4502, -122.3088": the title of a custom location with no name. A
 * value that rounds to zero prints as "0.0000", never "-0.0000".
 */
void formatCoordinates(double lat, double lon, char* out, size_t out_len);

}  // namespace services::coordinate_input
