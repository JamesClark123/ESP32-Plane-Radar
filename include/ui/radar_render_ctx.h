#pragma once

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#include <cstdint>

#include "ui/radar_geometry.h"

namespace ui::radar {

/** Per-panel RGB565 palette (the aircraft color may be R/B pre-swapped per panel;
 *  see k*AircraftSwapRB in config.h). */
struct RadarPalette {
  uint16_t background;
  uint16_t grid;
  uint16_t label;
  uint16_t center;
  uint16_t aircraft;
  uint16_t track_vector;
  uint16_t tag_type;
  uint16_t tag_altitude;
  uint16_t runway;
  uint16_t runway_label;
};

/**
 * Everything one radar frame render needs, bound per screen before drawing.
 * Grid, aircraft, projection, and runway code read this instead of globals, so
 * one renderer serves all panels. Valid only on the render thread while a
 * RenderCtxScope is alive.
 */
struct RenderCtx {
  lgfx::LovyanGFX* draw;
  const RadarGeometry* geo;
  const RadarPalette* palette;
  double center_lat;
  double center_lon;
  float outer_km;
  float fetch_radius_km;
  char range_label[12];
  const char* title;
  /** Compact form (airport ident) for panels with little title room. */
  const char* title_short;
  uint8_t area;
};

const RenderCtx& ctx();

/** Binds (and restores) the active render context. */
class RenderCtxScope {
 public:
  explicit RenderCtxScope(const RenderCtx& next);
  ~RenderCtxScope();

 private:
  const RenderCtx* prev_;
};

}  // namespace ui::radar
