#include "ui/radar_projection.h"

#include <cmath>

#include "services/geo_math.h"
#include "ui/radar_render_ctx.h"
#include "ui/radar_theme.h"

namespace ui::radar {

using services::geo_math::kDegToRad;
using services::geo_math::kKmPerDeg;

void offsetKmFromCenter(float lat, float lon, float* dx_km, float* dy_km,
                        float* dist_km) {
  // Longitude degrees shrink toward the poles; scale by cos(latitude) so
  // east-west distance isn't overstated away from the equator.
  const RenderCtx& c = ctx();
  const float center_lat_rad = static_cast<float>(c.center_lat) * kDegToRad;
  *dx_km = static_cast<float>(lon - c.center_lon) * kKmPerDeg *
           cosf(center_lat_rad);
  *dy_km = static_cast<float>(lat - c.center_lat) * kKmPerDeg;
  *dist_km = sqrtf((*dx_km) * (*dx_km) + (*dy_km) * (*dy_km));
}

void latLonToScreen(float lat, float lon, int* out_x, int* out_y) {
  const RenderCtx& c = ctx();
  const float px_per_km =
      static_cast<float>(c.geo->outer_radius) / c.outer_km;

  float dx_km = 0.0f;
  float dy_km = 0.0f;
  float dist_km = 0.0f;
  offsetKmFromCenter(lat, lon, &dx_km, &dy_km, &dist_km);

  *out_x = c.geo->center_x + static_cast<int>(lroundf(dx_km * px_per_km));
  *out_y = c.geo->center_y - static_cast<int>(lroundf(dy_km * px_per_km));
}

int distSqFromCenter(int x, int y) {
  const RadarGeometry& geo = *ctx().geo;
  const int dx = x - geo.center_x;
  const int dy = y - geo.center_y;
  return dx * dx + dy * dy;
}

float innerRingMaxKm() {
  const RenderCtx& c = ctx();
  return c.outer_km *
         (static_cast<float>(c.geo->outer_radius - kAircraftInsideRingInsetPx) /
          static_cast<float>(c.geo->outer_radius));
}

bool isInsideOuterRingKm(float dist_km) { return dist_km <= innerRingMaxKm(); }

void clipPointToOuterRing(int x0, int y0, int* x1, int* y1) {
  const int max_r = ctx().geo->outer_radius;
  const int max_r_sq = max_r * max_r;
  if (distSqFromCenter(*x1, *y1) <= max_r_sq) {
    return;
  }

  const int dx = *x1 - x0;
  const int dy = *y1 - y0;
  float t = 1.0f;
  for (int step = 0; step < 20; ++step) {
    const int px = x0 + static_cast<int>(lroundf(dx * t));
    const int py = y0 + static_cast<int>(lroundf(dy * t));
    if (distSqFromCenter(px, py) <= max_r_sq) {
      *x1 = px;
      *y1 = py;
      return;
    }
    t -= 0.05f;
    if (t <= 0.0f) {
      *x1 = x0;
      *y1 = y0;
      return;
    }
  }
}

void clipPointOntoOuterRing(int* x, int* y) {
  const RadarGeometry& geo = *ctx().geo;
  const int r = geo.outer_radius;
  const int dx = *x - geo.center_x;
  const int dy = *y - geo.center_y;
  const int d_sq = dx * dx + dy * dy;
  const int r_sq = r * r;
  if (d_sq <= r_sq || d_sq == 0) {
    return;
  }
  const float scale = static_cast<float>(r) / sqrtf(static_cast<float>(d_sq));
  *x = geo.center_x + static_cast<int>(lroundf(static_cast<float>(dx) * scale));
  *y = geo.center_y + static_cast<int>(lroundf(static_cast<float>(dy) * scale));
}

bool segmentIntersectsDisc(int x0, int y0, int x1, int y1) {
  const RadarGeometry& geo = *ctx().geo;
  const int r = geo.outer_radius;
  const int r_sq = r * r;

  if (distSqFromCenter(x0, y0) <= r_sq || distSqFromCenter(x1, y1) <= r_sq) {
    return true;
  }

  const int dx = x1 - x0;
  const int dy = y1 - y0;
  const int fx = x0 - geo.center_x;
  const int fy = y0 - geo.center_y;
  const int a = dx * dx + dy * dy;
  if (a == 0) {
    return false;
  }
  const int b = 2 * (fx * dx + fy * dy);
  const int c = fx * fx + fy * fy - r_sq;
  int disc = b * b - 4 * a * c;
  if (disc < 0) {
    return false;
  }
  disc = static_cast<int>(sqrtf(static_cast<float>(disc)));
  const float inv2a = 1.0f / (2.0f * static_cast<float>(a));
  const float t0 = (-static_cast<float>(b) - disc) * inv2a;
  const float t1 = (-static_cast<float>(b) + disc) * inv2a;
  return (t0 >= 0.0f && t0 <= 1.0f) || (t1 >= 0.0f && t1 <= 1.0f);
}

bool beyondRingEdgeDotFromLatLon(float lat, float lon, int* out_x, int* out_y) {
  float dx_km = 0.0f;
  float dy_km = 0.0f;
  float dist_km = 0.0f;
  offsetKmFromCenter(lat, lon, &dx_km, &dy_km, &dist_km);
  if (dist_km < 0.01f) {
    return false;
  }
  if (isInsideOuterRingKm(dist_km)) {
    return false;
  }

  const RadarGeometry& geo = *ctx().geo;
  const int rim_r = geo.bound - kBeyondRingScreenMarginPx;
  const float angle_rad = atan2f(dx_km, dy_km);

  *out_x =
      geo.center_x + static_cast<int>(lroundf(sinf(angle_rad) * rim_r));
  *out_y =
      geo.center_y - static_cast<int>(lroundf(cosf(angle_rad) * rim_r));
  return true;
}

}  // namespace ui::radar
