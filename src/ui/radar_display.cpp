/**
 * Per-screen radar frame composition.
 * - Owns the active RenderCtx (geometry, palette, location, range) that the
 *   grid/aircraft/projection/runway modules read while drawing.
 * - Owns one off-screen frame sprite per screen (PSRAM RGB565 on the S3,
 *   internal-RAM RGB332 on the C3), blitted in a single pushSprite so labels
 *   never show an erase/redraw gap — no flicker. Falls back to drawing straight
 *   to the panel when a sprite can't be allocated.
 * - S3: caches each screen's static layer (grid, runways, labels, title) in a
 *   second PSRAM sprite, rebuilt only when what it shows changes (location,
 *   range, units) or on a full redraw. A 4 Hz tick copies only the cache's
 *   radar square into the frame (aircraft never draw outside it, so the rest
 *   of the frame already matches), draws the aircraft, and pushes only that
 *   square — on the large panel that skips the always-static side margins and
 *   title strip.
 */
#include "ui/radar_display.h"

#include <Arduino.h>

#include <algorithm>
#include <cstring>

#include "config.h"
#include "hardware/display.h"
#include "hardware/display_font.h"
#include "ui/radar_aircraft.h"
#include "ui/radar_grid.h"
#include "ui/radar_range.h"
#include "ui/radar_render_ctx.h"
#include "ui/radar_theme.h"

namespace ui {

namespace radar {

namespace {

const RenderCtx* s_current_ctx = nullptr;

}  // namespace

const RenderCtx& ctx() { return *s_current_ctx; }

RenderCtxScope::RenderCtxScope(const RenderCtx& next) : prev_(s_current_ctx) {
  s_current_ctx = &next;
}

RenderCtxScope::~RenderCtxScope() { s_current_ctx = prev_; }

}  // namespace radar

namespace {

using radar::RadarPalette;
using radar::RenderCtx;
using radar::RenderCtxScope;

bool s_palettes_ready = false;
RadarPalette s_round_palette;
RadarPalette s_large_palette;

LGFX_Sprite s_frames[screens::kMaxScreens];
bool s_frame_ready[screens::kMaxScreens] = {};
bool s_frame_failed[screens::kMaxScreens] = {};

/** Everything the static layer depends on; a change forces a rebuild. */
struct StaticKey {
  double lat;
  double lon;
  uint8_t range_index;
  bool use_miles;
  char ident[sizeof(screens::Location::ident)];
  char title[sizeof(screens::Location::title)];
};

/** Static-layer cache slots: one per screen on the S3, none used on the C3
 *  (one slot keeps the arrays legal; ensureStaticSprite never reaches it). */
constexpr size_t kStaticSlots =
    config::kThreeScreenBuild ? screens::kMaxScreens : 1;
LGFX_Sprite s_statics[kStaticSlots];
bool s_static_failed[kStaticSlots] = {};
bool s_static_valid[kStaticSlots] = {};
StaticKey s_static_keys[kStaticSlots] = {};
/** The frame holds the current static layer everywhere outside the radar
 *  square, so a tick only needs to restore the square. */
bool s_frame_has_static[kStaticSlots] = {};

RadarPalette makePalette(bool swap_aircraft_rb) {
  RadarPalette p;
  p.background = lgfx::color565(radar::kBgR, radar::kBgG, radar::kBgB);
  p.grid = lgfx::color565(radar::kGridR, radar::kGridG, radar::kGridB);
  p.label = lgfx::color565(255, 255, 255);
  p.center = lgfx::color565(255, 255, 255);
  // Pre-swap R/B for the aircraft only, to keep it red on a panel whose
  // rgb_order doesn't match its glass; see k*AircraftSwapRB in config.h.
  if (swap_aircraft_rb) {
    p.aircraft =
        lgfx::color565(radar::kAircraftB, radar::kAircraftG, radar::kAircraftR);
  } else {
    p.aircraft =
        lgfx::color565(radar::kAircraftR, radar::kAircraftG, radar::kAircraftB);
  }
  p.track_vector = lgfx::color565(radar::kTrackR, radar::kTrackG, radar::kTrackB);
  p.tag_type =
      lgfx::color565(radar::kTagTypeR, radar::kTagTypeG, radar::kTagTypeB);
  p.tag_altitude =
      lgfx::color565(radar::kTagAltR, radar::kTagAltG, radar::kTagAltB);
  p.runway = lgfx::color565(radar::kRunwayR, radar::kRunwayG, radar::kRunwayB);
  p.runway_label = lgfx::color565(radar::kRunwayLabelR, radar::kRunwayLabelG,
                                  radar::kRunwayLabelB);
  return p;
}

void initPalettes() {
  if (s_palettes_ready) {
    return;
  }
  s_round_palette = makePalette(config::kRoundAircraftSwapRB);
  s_large_palette = makePalette(config::kLargeAircraftSwapRB);
  s_palettes_ready = true;
}

const RadarPalette& paletteFor(const screens::Screen& screen) {
  // Keyed to the panel's aircraft R/B swap setting (k*AircraftSwapRB), not to
  // any layout property of the geometry.
  return screenIsLarge(static_cast<size_t>(screen.id)) ? s_large_palette
                                                       : s_round_palette;
}

bool createSprite(LGFX_Sprite& sprite, const ui::radar::RadarGeometry& geo) {
  if (config::kThreeScreenBuild) {
    // 8 MB PSRAM: full-color frames for every panel.
    sprite.setPsram(true);
    sprite.setColorDepth(lgfx::color_depth_t::rgb565_2Byte);
  } else {
    sprite.setColorDepth(lgfx::color_depth_t::rgb332_1Byte);
  }
  return sprite.createSprite(geo.width, geo.height) != nullptr;
}

bool ensureFrameSprite(size_t index, const ui::radar::RadarGeometry& geo) {
  if (s_frame_ready[index]) {
    return true;
  }
  if (s_frame_failed[index]) {
    return false;
  }
  if (!createSprite(s_frames[index], geo)) {
    Serial.printf("radar: frame sprite %u alloc failed\n",
                  static_cast<unsigned>(index));
    s_frame_failed[index] = true;
    return false;
  }
  s_frame_ready[index] = true;
  return true;
}

/** S3 only: the C3 has no RAM for a second sprite and redraws every layer. */
bool ensureStaticSprite(size_t index, const ui::radar::RadarGeometry& geo) {
  if (!config::kThreeScreenBuild || index >= kStaticSlots ||
      s_static_failed[index]) {
    return false;
  }
  if (s_statics[index].getBuffer() != nullptr) {
    return true;
  }
  if (!createSprite(s_statics[index], geo)) {
    Serial.printf("radar: static sprite %u alloc failed\n",
                  static_cast<unsigned>(index));
    s_static_failed[index] = true;
    return false;
  }
  return true;
}

RenderCtx makeCtx(screens::Screen& screen, lgfx::LovyanGFX& draw) {
  RenderCtx c;
  c.draw = &draw;
  c.geo = &screen.geometry;
  c.palette = &paletteFor(screen);
  c.center_lat = screen.location.lat;
  c.center_lon = screen.location.lon;
  c.outer_km = radar::rangeAt(screen.range_index).outer_km;
  c.fetch_radius_km = radar::fetchRadiusKm(screen.geometry, c.outer_km);
  radar::formatRing3Label(c.range_label, sizeof(c.range_label),
                          radar::rangeAt(screen.range_index).ring3_km,
                          radar::useMiles());
  c.title = screen.location.title;
  // Round panels show the compact form; the grid fits it to the bezel.
  c.title_short = screen.location.ident[0] != '\0' ? screen.location.ident
                                                   : screen.location.title;
  c.area = screen.area_index;
  return c;
}

StaticKey staticKeyFor(const screens::Screen& screen) {
  StaticKey key = {};
  key.lat = screen.location.lat;
  key.lon = screen.location.lon;
  key.range_index = screen.range_index;
  key.use_miles = radar::useMiles();
  memcpy(key.ident, screen.location.ident, sizeof(key.ident));
  memcpy(key.title, screen.location.title, sizeof(key.title));
  return key;
}

bool sameStaticKey(const StaticKey& a, const StaticKey& b) {
  return a.lat == b.lat && a.lon == b.lon && a.range_index == b.range_index &&
         a.use_miles == b.use_miles &&
         strncmp(a.ident, b.ident, sizeof(a.ident)) == 0 &&
         strncmp(a.title, b.title, sizeof(a.title)) == 0;
}

void drawStaticLayer(screens::Screen& screen, lgfx::LovyanGFX& target) {
  const RenderCtx c = makeCtx(screen, target);
  const RenderCtxScope scope(c);
  radar::drawStaticGrid();
}

/** Clipped to the radar square, the only area a partial push updates. */
void drawAircraft(screens::Screen& screen, lgfx::LovyanGFX& target) {
  const ui::radar::RadarGeometry& geo = screen.geometry;
  const RenderCtx c = makeCtx(screen, target);
  const RenderCtxScope scope(c);
  target.setClipRect(geo.center_x - geo.bound, geo.center_y - geo.bound,
                     geo.bound * 2, geo.bound * 2);
  radar::drawAircraftLayer();
  target.clearClipRect();
}

/** Clip the radar square (`bound` either side of center) to the frame. */
struct PixelRect {
  int32_t x0;
  int32_t y0;
  int32_t x1;
  int32_t y1;
};

PixelRect radarSquareIn(const LGFX_Sprite& frame,
                        const ui::radar::RadarGeometry& geo) {
  PixelRect r;
  r.x0 = std::max<int32_t>(0, geo.center_x - geo.bound);
  r.y0 = std::max<int32_t>(0, geo.center_y - geo.bound);
  r.x1 = std::min<int32_t>(frame.width(), geo.center_x + geo.bound);
  r.y1 = std::min<int32_t>(frame.height(), geo.center_y + geo.bound);
  return r;
}

/**
 * Copy only the radar square's rows from the cached static layer into the
 * frame. Both sprites share size and color depth, and an 8/16-bit sprite's
 * rows are `width` pixels apart.
 */
void copyRadarSquare(LGFX_Sprite& from, LGFX_Sprite& frame,
                     const ui::radar::RadarGeometry& geo) {
  const PixelRect r = radarSquareIn(frame, geo);
  if (r.x1 <= r.x0 || r.y1 <= r.y0) {
    return;
  }
  const size_t stride = frame.bufferLength() / frame.height();
  const size_t bytes_pp = stride / frame.width();
  const size_t offset = r.y0 * stride + r.x0 * bytes_pp;
  const size_t row_bytes = (r.x1 - r.x0) * bytes_pp;
  const uint8_t* src = static_cast<const uint8_t*>(from.getBuffer()) + offset;
  uint8_t* dst = static_cast<uint8_t*>(frame.getBuffer()) + offset;
  for (int32_t y = r.y0; y < r.y1; ++y, src += stride, dst += stride) {
    memcpy(dst, src, row_bytes);
  }
}

/**
 * Put the static layer into `frame`: from the cache when it's still current,
 * else redrawn (and re-cached when possible). True when the static content may
 * differ from what the panel shows, i.e. the whole frame must be pushed.
 */
bool composeStaticLayer(screens::Screen& screen, LGFX_Sprite& frame,
                        bool force_rebuild) {
  const size_t index = static_cast<size_t>(screen.id);
  if (!ensureStaticSprite(index, screen.geometry)) {
    drawStaticLayer(screen, frame);
    return true;
  }
  LGFX_Sprite& cache = s_statics[index];
  const StaticKey key = staticKeyFor(screen);
  const bool rebuild = force_rebuild || !s_static_valid[index] ||
                       !sameStaticKey(key, s_static_keys[index]);
  if (rebuild) {
    drawStaticLayer(screen, cache);
    s_static_keys[index] = key;
    s_static_valid[index] = true;
  }
  if (rebuild || !s_frame_has_static[index]) {
    memcpy(frame.getBuffer(), cache.getBuffer(), frame.bufferLength());
    s_frame_has_static[index] = true;
  } else {
    copyRadarSquare(cache, frame, screen.geometry);
  }
  return rebuild;
}

/** Whole frame, or only the radar square (aircraft never draw outside it). */
void pushFrame(LGFX_Sprite& frame, lgfx::LGFX_Device& panel,
               const ui::radar::RadarGeometry& geo, bool whole) {
  if (whole) {
    frame.pushSprite(&panel, 0, 0);
    return;
  }
  panel.setClipRect(geo.center_x - geo.bound, geo.center_y - geo.bound,
                    geo.bound * 2, geo.bound * 2);
  frame.pushSprite(&panel, 0, 0);
  panel.clearClipRect();
}

void renderFrame(screens::Screen& screen, bool full_redraw) {
  initPalettes();
  const size_t index = static_cast<size_t>(screen.id);
  lgfx::LGFX_Device& panel = screenGfx(index);

  if (!ensureFrameSprite(index, screen.geometry)) {
    // Fallback when the sprite can't be allocated: draw straight to the panel.
    drawStaticLayer(screen, panel);
    drawAircraft(screen, panel);
    panel.setTextDatum(textdatum_t::top_left);
    return;
  }

  LGFX_Sprite& frame = s_frames[index];
  const bool static_changed = composeStaticLayer(screen, frame, full_redraw);
  drawAircraft(screen, frame);
  pushFrame(frame, panel, screen.geometry, full_redraw || static_changed);
  panel.setTextDatum(textdatum_t::top_left);
}

}  // namespace

void radarDisplayDraw(screens::Screen& screen) { renderFrame(screen, true); }

void radarDisplayRefreshAircraft(screens::Screen& screen) {
  renderFrame(screen, false);
}

}  // namespace ui
