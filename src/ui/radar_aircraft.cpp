#include "ui/radar_aircraft.h"

#include <Arduino.h>
#include <lgfx/v1/lgfx_fonts.hpp>

#include <algorithm>
#include <cmath>

#include "hardware/display_font.h"
#include "services/adsb_client.h"
#include "services/geo_math.h"
#include "ui/radar_projection.h"
#include "ui/radar_render_ctx.h"
#include "ui/radar_theme.h"

namespace ui::radar {

namespace {

using services::geo_math::kDegToRad;
using services::geo_math::kKmPerDeg;

bool s_tag_label_metrics_ready = false;
bool s_tag_use_vlw = false;
float s_tag_vlw_size = 0.56f;
const lgfx::GFXfont* s_tag_gfx = &fonts::FreeSansBold12pt7b;

lgfx::LovyanGFX& draw() { return *ctx().draw; }

void initTagLabelMetrics() {
  if (s_tag_label_metrics_ready) {
    return;
  }

  const int target = kAircraftTagLabelHeightPx;
  if (displayFontIsSmooth()) {
    s_tag_use_vlw = true;
    s_tag_vlw_size = displayFontFindVlwSizeForHeight(draw(), target);
  } else {
    const lgfx::GFXfont* tag_candidates[] = {&fonts::FreeSansBold12pt7b,
                                             &fonts::FreeSansBold9pt7b};
    s_tag_gfx = displayFontPickGfxClosest(draw(), target, tag_candidates, 2);
    s_tag_use_vlw = false;
  }

  s_tag_label_metrics_ready = true;
}

/**
 * Dead-reckon an aircraft's position from its last-fetched fix along its ground
 * track, so it moves smoothly between ADS-B updates. Uses the same flat
 * 1° ≈ 111 km projection as offsetKmFromCenter(), so it round-trips exactly.
 */
void extrapolatedLatLon(const services::adsb::Aircraft& plane,
                        unsigned long base_ms, float* lat, float* lon) {
  *lat = plane.lat;
  *lon = plane.lon;
  if (base_ms == 0 || plane.gs_knots <= 0.0f) {
    return;
  }
  // Elapsed since the fix was measured = time since fetch + the fix's own age.
  const unsigned long elapsed_ms = (millis() - base_ms) + plane.pos_age_ms;
  const float elapsed_h = static_cast<float>(elapsed_ms) / 3600000.0f;
  const float dist_km = plane.gs_knots * 1.852f * elapsed_h;  // knots -> km
  if (dist_km <= 0.0f) {
    return;
  }
  const float rad = plane.track_deg * kDegToRad;  // track: 0 = N, 90 = E
  *lat = plane.lat + (dist_km * cosf(rad)) / kKmPerDeg;
  *lon = plane.lon + (dist_km * sinf(rad)) / kKmPerDeg;
}

void drawBeyondRingDot(int x, int y) {
  draw().fillSmoothCircle(x, y, kBeyondRingDotRadiusPx,
                          ctx().palette->aircraft);
}

int speedLineLengthPx(float gs_knots) {
  if (gs_knots <= 0.0f) {
    return 0;
  }

  // Fixed screen scale: 60 s horizon at gs, not tied to current range zoom.
  constexpr float kKmPerKnotPerHorizon =
      1.852f * kAircraftTrackHorizonSec / 3600.0f;
  const float px = gs_knots * kKmPerKnotPerHorizon *
                   ctx().geo->outer_radius / kAircraftTrackRefOuterKm *
                   kAircraftTrackLengthScale;

  const int len = static_cast<int>(px + 0.5f);
  if (len < kAircraftSpeedLineMinPx) {
    return kAircraftSpeedLineMinPx;
  }
  return len;
}

void noseTip(int cx, int cy, float heading_deg, int* tip_x, int* tip_y) {
  const float rad = heading_deg * kDegToRad;
  *tip_x = cx + static_cast<int>(lroundf(sinf(rad) * kAircraftNoseLenPx));
  *tip_y = cy - static_cast<int>(lroundf(cosf(rad) * kAircraftNoseLenPx));
}

void drawHeadingTriangle(int cx, int cy, float heading_deg, uint16_t color) {
  const float rad = heading_deg * kDegToRad;
  const float sin_h = sinf(rad);
  const float cos_h = cosf(rad);

  int tip_x = 0;
  int tip_y = 0;
  noseTip(cx, cy, heading_deg, &tip_x, &tip_y);

  const int base_x = cx - static_cast<int>(lroundf(
                              sin_h * static_cast<float>(kAircraftTailLenPx)));
  const int base_y = cy + static_cast<int>(lroundf(
                              cos_h * static_cast<float>(kAircraftTailLenPx)));

  const int wing_x = static_cast<int>(lroundf(cos_h * kAircraftTailHalfPx));
  const int wing_y = static_cast<int>(lroundf(sin_h * kAircraftTailHalfPx));

  draw().fillTriangle(tip_x, tip_y, base_x + wing_x, base_y + wing_y,
                      base_x - wing_x, base_y - wing_y, color);
}

void drawSpeedVector(int cx, int cy, float heading_deg, float track_deg,
                     float gs_knots, uint16_t color) {
  const int len = speedLineLengthPx(gs_knots);
  if (len <= 0) {
    return;
  }

  int tip_x = 0;
  int tip_y = 0;
  noseTip(cx, cy, heading_deg, &tip_x, &tip_y);

  const float rad = track_deg * kDegToRad;
  int ex = tip_x + static_cast<int>(lroundf(sinf(rad) * len));
  int ey = tip_y - static_cast<int>(lroundf(cosf(rad) * len));
  clipPointToOuterRing(tip_x, tip_y, &ex, &ey);
  if (ex == tip_x && ey == tip_y) {
    return;
  }
  draw().drawWideLine(tip_x, tip_y, ex, ey, kAircraftTrackLineHalfWidth, color);
}

void applyTagStyle() {
  if (s_tag_use_vlw) {
    displayFontSetSmoothSize(draw(), s_tag_vlw_size);
  } else {
    displayFontSetBitmap(draw(), s_tag_gfx);
  }
}

int measureTagBlockWidth(const services::adsb::Aircraft& plane) {
  applyTagStyle();
  int max_w = 0;
  if (plane.callsign[0] != '\0') {
    max_w = std::max(max_w, static_cast<int>(draw().textWidth(plane.callsign)));
  }
  if (plane.type[0] != '\0') {
    max_w = std::max(max_w, static_cast<int>(draw().textWidth(plane.type)));
  }
  if (plane.alt[0] != '\0') {
    max_w = std::max(max_w, static_cast<int>(draw().textWidth(plane.alt)));
  }
  return max_w;
}

void drawAircraftTag(int x, int y, const services::adsb::Aircraft& plane) {
  initTagLabelMetrics();
  applyTagStyle();
  const RadarGeometry& geo = *ctx().geo;
  const RadarPalette& pal = *ctx().palette;

  const int line_h = draw().fontHeight();
  const int block_w = measureTagBlockWidth(plane);
  const int block_h = line_h * 3;
  int ly = y - block_h / 2;

  // Tags stay inside the radar square (the whole panel on the rounds): the
  // large panel only pushes that square on aircraft ticks.
  const int square_left = geo.center_x - geo.bound;
  const int square_right = geo.center_x + geo.bound;
  const int square_top = geo.center_y - geo.bound;
  const int square_bottom = geo.center_y + geo.bound;

  const int symbol_half = kAircraftNoseLenPx + kAircraftTailHalfPx;
  // West (left): tag toward center on the right; east (right): tag on the left.
  const bool tag_on_right = x < geo.center_x;
  int anchor_x = 0;
  if (tag_on_right) {
    anchor_x = x + symbol_half + kAircraftLabelGapPx;
    anchor_x = std::min(anchor_x, square_right - block_w - 1);
    draw().setTextDatum(textdatum_t::top_left);
  } else {
    anchor_x = x - symbol_half - kAircraftLabelGapPx;
    anchor_x = std::max(anchor_x, square_left + block_w + 1);
    draw().setTextDatum(textdatum_t::top_right);
  }
  ly = std::max(square_top + 1, std::min(ly, square_bottom - block_h - 1));

  if (plane.callsign[0] != '\0') {
    draw().setTextColor(pal.label, pal.background);
    draw().drawString(plane.callsign, anchor_x, ly);
  }
  ly += line_h;

  if (plane.type[0] != '\0') {
    draw().setTextColor(pal.tag_type, pal.background);
    draw().drawString(plane.type, anchor_x, ly);
  }
  ly += line_h;

  if (plane.alt[0] != '\0') {
    draw().setTextColor(pal.tag_altitude, pal.background);
    draw().drawString(plane.alt, anchor_x, ly);
  }
}

struct AircraftDrawItem {
  size_t index = 0;
  int x = 0;
  int y = 0;
  int dist_sq = 0;
};

struct BeyondDotDrawItem {
  int x = 0;
  int y = 0;
  int dist_sq = 0;
};

/** Insertion sort by descending dist_sq (farthest drawn first). */
template <typename Item>
void sortFarFirst(Item* items, size_t count) {
  for (size_t i = 1; i < count; ++i) {
    const Item key = items[i];
    size_t j = i;
    while (j > 0 && items[j - 1].dist_sq < key.dist_sq) {
      items[j] = items[j - 1];
      --j;
    }
    items[j] = key;
  }
}

}  // namespace

void drawAircraftLayer() {
  // Snapshot under the adsb lock (the fetch may run on another thread).
  static services::adsb::Aircraft planes[services::adsb::kMaxAircraft];
  unsigned long base_ms = 0;
  const size_t n = services::adsb::snapshotArea(
      ctx().area, planes, services::adsb::kMaxAircraft, &base_ms);

  AircraftDrawItem items[services::adsb::kMaxAircraft];
  BeyondDotDrawItem dots[services::adsb::kMaxAircraft];
  size_t draw_count = 0;
  size_t dot_count = 0;

  for (size_t i = 0; i < n; ++i) {
    // Dead-reckoned position for smooth motion between fetches.
    float lat = 0.0f;
    float lon = 0.0f;
    extrapolatedLatLon(planes[i], base_ms, &lat, &lon);

    float dx_km = 0.0f;
    float dy_km = 0.0f;
    float dist_km = 0.0f;
    offsetKmFromCenter(lat, lon, &dx_km, &dy_km, &dist_km);

    if (isInsideOuterRingKm(dist_km)) {
      int x = 0;
      int y = 0;
      latLonToScreen(lat, lon, &x, &y);
      items[draw_count].index = i;
      items[draw_count].x = x;
      items[draw_count].y = y;
      items[draw_count].dist_sq = distSqFromCenter(x, y);
      ++draw_count;
      continue;
    }

    int dot_x = 0;
    int dot_y = 0;
    if (!beyondRingEdgeDotFromLatLon(lat, lon, &dot_x, &dot_y)) {
      continue;
    }
    dots[dot_count].x = dot_x;
    dots[dot_count].y = dot_y;
    dots[dot_count].dist_sq = distSqFromCenter(dot_x, dot_y);
    ++dot_count;
  }

  sortFarFirst(dots, dot_count);
  for (size_t d = 0; d < dot_count; ++d) {
    drawBeyondRingDot(dots[d].x, dots[d].y);
  }

  sortFarFirst(items, draw_count);
  for (size_t d = 0; d < draw_count; ++d) {
    const size_t i = items[d].index;
    drawSpeedVector(items[d].x, items[d].y, planes[i].nose_deg,
                    planes[i].track_deg, planes[i].gs_knots,
                    ctx().palette->track_vector);
    drawHeadingTriangle(items[d].x, items[d].y, planes[i].nose_deg,
                        ctx().palette->aircraft);
  }
  for (size_t d = 0; d < draw_count; ++d) {
    drawAircraftTag(items[d].x, items[d].y, planes[items[d].index]);
  }
}

}  // namespace ui::radar
