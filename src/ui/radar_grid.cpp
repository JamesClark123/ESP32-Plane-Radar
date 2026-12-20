#include "ui/radar_grid.h"

#include <lgfx/v1/lgfx_fonts.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "hardware/display.h"
#include "hardware/display_font.h"
#include "ui/radar_render_ctx.h"
#include "ui/radar_theme.h"
#include "ui/runway_overlay.h"

namespace ui::radar {

namespace {

/** Gap kept between a round panel's title and the bezel on each side (px). */
constexpr int kTitleBezelMarginPx = 4;
/** Padding of the background cleared behind a round panel's title (px). */
constexpr int kTitlePadXPx = 3;
constexpr int kTitlePadYPx = 2;
/** Longest title drawn (Location::title is 32 bytes with its NUL). */
constexpr size_t kTitleMaxChars = 32;

bool s_label_metrics_ready = false;
bool s_cardinal_use_vlw = false;
bool s_scale_use_vlw = false;
float s_cardinal_vlw_size = 0.56f;
float s_scale_vlw_size = 0.50f;
const lgfx::GFXfont* s_cardinal_gfx = &fonts::FreeSansBold12pt7b;
const lgfx::GFXfont* s_scale_gfx = &fonts::FreeSansBold9pt7b;

void initLabelMetrics() {
  if (s_label_metrics_ready) {
    return;
  }

  const int cardinal_target = kCardinalLabelHeightPx;

  if (displayFontIsSmooth()) {
    s_cardinal_use_vlw = true;
    s_cardinal_vlw_size = displayFontFindVlwSizeForHeight(tft, cardinal_target);
    const int cardinal_h = displayFontMeasureVlwHeight(tft, s_cardinal_vlw_size);
    const int scale_target = cardinal_h - kScaleBelowCardinalPx;
    s_scale_use_vlw = true;
    s_scale_vlw_size = displayFontFindVlwSizeForHeight(tft, scale_target);
  } else {
    const lgfx::GFXfont* cardinal_candidates[] = {&fonts::FreeSansBold12pt7b,
                                                  &fonts::FreeSansBold9pt7b};
    s_cardinal_gfx = displayFontPickGfxClosest(tft, cardinal_target,
                                               cardinal_candidates, 2);
    s_cardinal_use_vlw = false;

    const int cardinal_h = displayFontMeasureGfxHeight(tft, *s_cardinal_gfx);
    const int scale_target = cardinal_h - kScaleBelowCardinalPx;
    const lgfx::GFXfont* scale_candidates[] = {&fonts::FreeSansBold9pt7b,
                                               &fonts::FreeSansBold12pt7b};
    s_scale_gfx =
        displayFontPickGfxClosest(tft, scale_target, scale_candidates, 2);
    s_scale_use_vlw = false;
  }

  s_label_metrics_ready = true;
}

lgfx::LovyanGFX& draw() { return *ctx().draw; }

void applyCardinalStyle() {
  if (s_cardinal_use_vlw) {
    displayFontSetSmoothSize(draw(), s_cardinal_vlw_size);
  } else {
    displayFontSetBitmap(draw(), s_cardinal_gfx);
  }
}

void applyScaleStyle() {
  if (s_scale_use_vlw) {
    displayFontSetSmoothSize(draw(), s_scale_vlw_size);
  } else {
    displayFontSetBitmap(draw(), s_scale_gfx);
  }
}

void drawCardinalLabel(const char* text, int x, int y, textdatum_t datum) {
  applyCardinalStyle();
  draw().setTextDatum(datum);
  draw().setTextColor(ctx().palette->label, ctx().palette->background);
  draw().drawString(text, x, y);
}

void drawScaleLabelWithBackground(const char* text, int x, int y) {
  applyScaleStyle();
  draw().setTextDatum(textdatum_t::middle_right);

  const int tw = draw().textWidth(text);
  const int th = draw().fontHeight();
  constexpr int kPadX = 3;
  constexpr int kPadY = 2;

  const int left = x - tw - kPadX;
  const int top = y - th / 2 - kPadY;

  draw().fillRect(left, top, tw + kPadX * 2, th + kPadY * 2,
                  ctx().palette->background);
  draw().setTextColor(ctx().palette->grid, ctx().palette->background);
  draw().drawString(text, x, y);
}

void drawGridRing(int cx, int cy, int r, uint16_t color) {
  if (r <= 0) {
    return;
  }
  const int thickness =
      std::max(1, static_cast<int>(kGridStrokeHalfWidth * 2.0f));
  for (int i = 0; i < thickness && r - i > 0; ++i) {
    draw().drawCircle(cx, cy, r - i, color);
  }
}

void drawRings(int cx, int cy, int outer_radius) {
  for (int i = 1; i <= kRingCount; ++i) {
    const int r = (outer_radius * i) / kRingCount;
    drawGridRing(cx, cy, r, ctx().palette->grid);
  }
}

void drawCrosshairs(int cx, int cy, int radius, uint16_t color) {
  draw().drawWideLine(cx, cy - radius, cx, cy + radius, kGridStrokeHalfWidth,
                      color);
  draw().drawWideLine(cx - radius, cy, cx + radius, cy, kGridStrokeHalfWidth,
                      color);
}

void drawCenterDot(int cx, int cy) {
  draw().fillSmoothCircle(cx, cy, kCenterDotRadius, ctx().palette->center);
}

/** Round panels get the compact title (ident): the bottom chord is narrow. */
const char* titleText() {
  return ctx().geo->title_replaces_south ? ctx().title_short : ctx().title;
}

bool titlePresent() {
  const char* title = titleText();
  return title != nullptr && title[0] != '\0';
}

void drawCardinalLabels() {
  const RadarGeometry& geo = *ctx().geo;
  const int top = geo.center_y - geo.bound;
  const int bottom = geo.center_y + geo.bound - 1;
  const int left = geo.center_x - geo.bound;
  const int right = geo.center_x + geo.bound - 1;

  drawCardinalLabel("N", geo.center_x, top + kCardinalNorthOffsetY,
                    textdatum_t::top_center);
  if (!(geo.title_replaces_south && titlePresent())) {
    drawCardinalLabel("S", geo.center_x, bottom + kCardinalSouthOffsetY,
                      textdatum_t::bottom_center);
  }
  drawCardinalLabel("W", left, geo.center_y, textdatum_t::middle_left);
  drawCardinalLabel("E", right, geo.center_y, textdatum_t::middle_right);
}

void drawScaleLabel() {
  const RadarGeometry& geo = *ctx().geo;
  const int anchor_x =
      geo.center_x + geo.outer_radius - kScaleGapFromOuterRing;
  drawScaleLabelWithBackground(ctx().range_label, anchor_x, geo.center_y);
}

/**
 * Width of the round panel's visible chord at the title's bottom row. Below
 * the center the circle is narrowest there, so a title fitted to it stays
 * inside the bezel top to bottom, descenders included.
 */
int roundTitleChordWidth() {
  const RadarGeometry& geo = *ctx().geo;
  const int bottom_y = geo.title_y - 1;  // bottom_center: last row of the text
  const int dy = bottom_y - geo.center_y;
  const int r = geo.bound;
  if (dy >= r) {
    return 0;
  }
  const float half = sqrtf(static_cast<float>(r * r - dy * dy));
  return static_cast<int>(half * 2.0f) - kTitleBezelMarginPx * 2;
}

/**
 * Shorten `text` in place until it fits `max_w`, marking the cut with a
 * period: "Amsterdam" -> "Amster.". Keeps at least one character.
 */
void abbreviateToWidth(char* text, int max_w) {
  size_t len = strlen(text);
  bool abbreviated = false;
  while (len > 2 && draw().textWidth(text) > max_w) {
    len -= abbreviated ? 2 : 1;  // drop the old '.' too, then one character
    while (len > 1 && text[len - 1] == ' ') {
      --len;
    }
    text[len++] = '.';
    text[len] = '\0';
    abbreviated = true;
  }
}

/**
 * Round panels: the lifted title overlaps the bottom of the outer ring, so
 * clear a background pill behind it (as the range label does). The ring then
 * breaks cleanly around the title instead of running through the letters.
 */
void clearRoundTitleBackground(const char* text) {
  const RadarGeometry& geo = *ctx().geo;
  const int tw = draw().textWidth(text);
  const int th = draw().fontHeight();
  draw().fillRect(geo.center_x - tw / 2 - kTitlePadXPx,
                  geo.title_y - th - kTitlePadYPx, tw + kTitlePadXPx * 2,
                  th + kTitlePadYPx, ctx().palette->background);
}

/** Location title, bottom-centered at the geometry's title spot (FR-003). */
void drawTitle() {
  if (!titlePresent()) {
    return;
  }
  const RadarGeometry& geo = *ctx().geo;
  applyCardinalStyle();
  char text[kTitleMaxChars];
  snprintf(text, sizeof(text), "%s", titleText());
  // Round panels: a city name would otherwise run into the bezel.
  if (geo.title_replaces_south) {
    abbreviateToWidth(text, roundTitleChordWidth());
    clearRoundTitleBackground(text);
  }
  draw().setTextDatum(textdatum_t::bottom_center);
  draw().setTextColor(ctx().palette->label, ctx().palette->background);
  draw().drawString(text, geo.center_x, geo.title_y);
}

}  // namespace

void drawStaticGrid() {
  initLabelMetrics();
  displayFontEnsureLoaded(draw());
  const RadarGeometry& geo = *ctx().geo;

  draw().fillScreen(ctx().palette->background);
  drawRings(geo.center_x, geo.center_y, geo.outer_radius);
  drawCrosshairs(geo.center_x, geo.center_y, geo.outer_radius,
                 ctx().palette->grid);
  runway::drawLargeAirportRunways();
  drawCenterDot(geo.center_x, geo.center_y);
  drawCardinalLabels();
  drawScaleLabel();
  drawTitle();
  draw().setTextDatum(textdatum_t::top_left);
}

}  // namespace ui::radar
