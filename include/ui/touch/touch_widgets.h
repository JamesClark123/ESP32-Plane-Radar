#pragma once

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#include <cstdint>

namespace ui::touch {

struct Rect {
  int16_t x;
  int16_t y;
  int16_t w;
  int16_t h;

  bool contains(int16_t px, int16_t py) const {
    return px >= x && px < x + w && py >= y && py < y + h;
  }
};

/** Shared palette for the large screen's touch UI (radar look). */
struct UiColors {
  uint16_t background;
  uint16_t panel;
  uint16_t accent;
  uint16_t text;
  uint16_t text_dim;
};

const UiColors& uiColors();

/** The large display the touch UI draws on. */
lgfx::LGFX_Device& uiGfx();

/** Standard header: title centered, "< Back" hit area on the left. */
void drawHeader(const char* title);
Rect headerBackRect();

/** Rounded button with centered label. */
void drawButton(const Rect& r, const char* label, bool emphasized);

/** Full-screen message page (e.g. "Locating..."). */
void drawMessage(const char* line1, const char* line2);

/** Apply the standard body text style (bold, ~16 px). */
void applyBodyStyle(lgfx::LovyanGFX& gfx);

}  // namespace ui::touch
