#pragma once

#include <cmath>

namespace services::geo_math {

/**
 * Flat-earth distance between two coordinates: 1° ≈ 111 km, east-west scaled
 * by cos(mid-latitude). Good to well under 1% at the ranges this device deals
 * in; the renderer keeps its own context-scaled projection.
 */

constexpr float kKmPerDeg = 111.0f;
constexpr float kDegToRad = 3.14159265f / 180.0f;

inline float flatDistanceSqKm(double lat_a, double lon_a, double lat_b,
                              double lon_b) {
  const float mid_lat_rad =
      static_cast<float>((lat_a + lat_b) * 0.5) * kDegToRad;
  const float dx =
      static_cast<float>(lon_a - lon_b) * kKmPerDeg * cosf(mid_lat_rad);
  const float dy = static_cast<float>(lat_a - lat_b) * kKmPerDeg;
  return dx * dx + dy * dy;
}

inline float flatDistanceKm(double lat_a, double lon_a, double lat_b,
                            double lon_b) {
  return sqrtf(flatDistanceSqKm(lat_a, lon_a, lat_b, lon_b));
}

}  // namespace services::geo_math
