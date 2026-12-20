#include "ui/runway_overlay.h"

#include <lgfx/v1/lgfx_fonts.hpp>

#include <cmath>
#include <cstdint>

#include "data/large_airports.h"
#include "hardware/display_font.h"
#include "ui/radar_projection.h"
#include "ui/radar_range.h"
#include "ui/radar_render_ctx.h"
#include "ui/radar_theme.h"

namespace ui::runway {
namespace {

constexpr size_t kMaxAirportLabels = 32;

// The nearest labelled airport within this distance of the radar centre is
// the screen's own airport. A location picked from the catalog sits on the
// airport's reference point, but coordinates typed into the portal (the only
// way to set a location on the C3) are usually somewhere else on the field:
// the farthest runway end is a median 1.3 km from the reference point, and
// 2.5 km at KELP. Only the nearest airport qualifies, so the closest catalog
// pair (KNDZ/KNSE, 2.2 km apart) still gives one winner.
constexpr float kCenterAirportKm = 3.0f;

// Label priority of the screen's own airport: above any runway length.
constexpr uint16_t kCenterAirportPriority = UINT16_MAX;

bool s_in_range[data::large_airports::kAirportCount];
bool s_label_pending[data::large_airports::kAirportCount];

bool s_runway_label_ready = false;
bool s_runway_label_use_vlw = false;
float s_runway_label_vlw_size = 0.38f;
const lgfx::GFXfont* s_runway_label_gfx = &fonts::FreeSansBold12pt7b;

lgfx::LovyanGFX& draw() { return *radar::ctx().draw; }

void initRunwayLabelStyle(lgfx::LGFXBase& gfx) {
  if (s_runway_label_ready) {
    return;
  }

  const int target = radar::kRunwayLabelHeightPx;
  if (displayFontIsSmooth()) {
    s_runway_label_use_vlw = true;
    s_runway_label_vlw_size = displayFontFindVlwSizeForHeight(gfx, target);
  } else {
    s_runway_label_gfx = &fonts::FreeSansBold12pt7b;
    s_runway_label_use_vlw = false;
  }
  s_runway_label_ready = true;
}

void applyRunwayLabelStyle(lgfx::LGFXBase& gfx) {
  if (s_runway_label_use_vlw) {
    displayFontSetSmoothSize(gfx, s_runway_label_vlw_size);
  } else {
    displayFontSetBitmap(gfx, s_runway_label_gfx);
  }
}

float e7ToDeg(int32_t e7) { return static_cast<float>(e7) * 1e-7f; }

float distanceFromCenterKm(const data::large_airports::Airport& ap) {
  float dx_km = 0.0f;
  float dy_km = 0.0f;
  float dist_km = 0.0f;
  radar::offsetKmFromCenter(e7ToDeg(ap.lat_e7), e7ToDeg(ap.lon_e7), &dx_km,
                            &dy_km, &dist_km);
  return dist_km;
}

/**
 * Raises the label priority of the screen's own airport (the labelled airport
 * nearest the radar centre, if within kCenterAirportKm) above every runway
 * length.
 */
void prioritizeCenterAirport(const uint16_t* label_airports,
                             uint16_t* label_priority, size_t label_count) {
  size_t center = label_count;
  float center_km = kCenterAirportKm;
  for (size_t i = 0; i < label_count; ++i) {
    const float dist_km = distanceFromCenterKm(
        data::large_airports::kAirports[label_airports[i]]);
    if (dist_km < center_km) {
      center_km = dist_km;
      center = i;
    }
  }
  if (center < label_count) {
    label_priority[center] = kCenterAirportPriority;
  }
}

struct LabelRect {
  int left;
  int top;
  int width;
  int height;
};

constexpr int kLabelPadX = 2;
constexpr int kLabelPadY = 1;

/** Background box of a bold label anchored bottom-center at (mx, my). */
LabelRect labelRect(const char* ident, int mx, int my) {
  const int tw = draw().textWidth(ident);
  const int th = draw().fontHeight();
  return {mx - tw / 2 - kLabelPadX, my - th - kLabelPadY, tw + kLabelPadX * 2,
          th + kLabelPadY};
}

bool rectsOverlap(const LabelRect& a, const LabelRect& b) {
  return a.left < b.left + b.width && b.left < a.left + a.width &&
         a.top < b.top + b.height && b.top < a.top + a.height;
}

void drawBoldRunwayLabel(const char* ident, int mx, int my,
                         const LabelRect& box) {
  draw().setTextDatum(textdatum_t::bottom_center);
  draw().fillRect(box.left, box.top, box.width, box.height,
                  radar::ctx().palette->background);
  draw().setTextColor(radar::ctx().palette->runway_label,
                      radar::ctx().palette->background);
  draw().drawString(ident, mx - 1, my);
  draw().drawString(ident, mx + 1, my);
  draw().drawString(ident, mx, my);
}

bool drawRunwayLine(const data::large_airports::Runway& rw) {
  const float le_lat = e7ToDeg(rw.le_lat_e7);
  const float le_lon = e7ToDeg(rw.le_lon_e7);
  const float he_lat = e7ToDeg(rw.he_lat_e7);
  const float he_lon = e7ToDeg(rw.he_lon_e7);

  int x0 = 0;
  int y0 = 0;
  int x1 = 0;
  int y1 = 0;
  radar::latLonToScreen(le_lat, le_lon, &x0, &y0);
  radar::latLonToScreen(he_lat, he_lon, &x1, &y1);

  if (!radar::segmentIntersectsDisc(x0, y0, x1, y1)) {
    return false;
  }

  radar::clipPointToOuterRing(x0, y0, &x1, &y1);
  radar::clipPointToOuterRing(x1, y1, &x0, &y0);

  draw().drawWideLine(x0, y0, x1, y1, radar::kRunwayLineHalfWidth,
                      radar::ctx().palette->runway);
  return true;
}

void offsetLabelFromCenter(int ax, int ay, int* lx, int* ly) {
  const auto& geo = *radar::ctx().geo;
  const int dx = ax - geo.center_x;
  const int dy = ay - geo.center_y;
  const float len = sqrtf(static_cast<float>(dx * dx + dy * dy));
  const int gap = radar::kRunwayLabelGapPx;
  if (len < 1.0f) {
    *lx = ax;
    *ly = ay - gap;
    return;
  }
  *lx = ax + static_cast<int>(lroundf(dx / len * static_cast<float>(gap)));
  *ly = ay + static_cast<int>(lroundf(dy / len * static_cast<float>(gap)));
}

/**
 * Draws the airport's label unless its box overlaps a label already drawn this
 * frame; a drawn label's box is appended to drawn[] (kMaxAirportLabels slots).
 */
void drawAirportLabel(const data::large_airports::Airport& ap,
                      LabelRect* drawn, size_t* drawn_count) {
  int ax = 0;
  int ay = 0;
  radar::latLonToScreen(e7ToDeg(ap.lat_e7), e7ToDeg(ap.lon_e7), &ax, &ay);
  radar::clipPointOntoOuterRing(&ax, &ay);

  int lx = 0;
  int ly = 0;
  offsetLabelFromCenter(ax, ay, &lx, &ly);
  const LabelRect box = labelRect(ap.ident, lx, ly);
  for (size_t i = 0; i < *drawn_count; ++i) {
    if (rectsOverlap(box, drawn[i])) {
      return;
    }
  }
  drawBoldRunwayLabel(ap.ident, lx, ly, box);
  drawn[(*drawn_count)++] = box;
}

}  // namespace

void drawLargeAirportRunways() {
  if (!radar::showRunways()) {
    return;
  }
  displayFontEnsureLoaded(draw());
  const float radius_km = radar::ctx().fetch_radius_km;

  uint16_t label_airports[kMaxAirportLabels];
  // Label priority: the airport's longest drawn runway (kRunways lists each
  // airport's runways longest-first, so that is the first one drawn), raised
  // above every length for the screen's own airport by
  // prioritizeCenterAirport().
  uint16_t label_priority[kMaxAirportLabels];
  size_t label_count = 0;

  for (size_t i = 0; i < data::large_airports::kAirportCount; ++i) {
    s_in_range[i] = false;
    s_label_pending[i] = false;
  }

  for (size_t i = 0; i < data::large_airports::kRunwayCount; ++i) {
    const auto& rw = data::large_airports::kRunways[i];
    const uint16_t ap_idx = rw.airport_idx;
    const auto& ap = data::large_airports::kAirports[ap_idx];
    if (!s_in_range[ap_idx]) {
      s_in_range[ap_idx] = (distanceFromCenterKm(ap) <= radius_km);
    }
    if (!s_in_range[ap_idx]) {
      continue;
    }
    if (!drawRunwayLine(rw)) {
      continue;
    }
    if (!s_label_pending[ap_idx] && label_count < kMaxAirportLabels) {
      s_label_pending[ap_idx] = true;
      label_priority[label_count] = rw.length_m;
      label_airports[label_count++] = ap_idx;
    }
  }

  if (label_count == 0) {
    return;
  }
  prioritizeCenterAirport(label_airports, label_priority, label_count);

  // Closely spaced airports (e.g. KLAX/KHHR, KSAN/KNZY) would draw
  // overlapping labels whose background boxes hide each other and the runway
  // lines. Label the screen's own airport first, then the others longest
  // runway first, and skip any label that would overlap one already drawn;
  // its runways stay visible.
  for (size_t i = 1; i < label_count; ++i) {
    const uint16_t ap = label_airports[i];
    const uint16_t priority = label_priority[i];
    size_t j = i;
    for (; j > 0 && label_priority[j - 1] < priority; --j) {
      label_airports[j] = label_airports[j - 1];
      label_priority[j] = label_priority[j - 1];
    }
    label_airports[j] = ap;
    label_priority[j] = priority;
  }

  initRunwayLabelStyle(draw());
  applyRunwayLabelStyle(draw());
  LabelRect drawn[kMaxAirportLabels];
  size_t drawn_count = 0;
  for (size_t i = 0; i < label_count; ++i) {
    drawAirportLabel(data::large_airports::kAirports[label_airports[i]], drawn,
                     &drawn_count);
  }
}

}  // namespace ui::runway
