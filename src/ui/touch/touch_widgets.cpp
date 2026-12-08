// Touch UI exists only on the three-screen S3 build.
#include <sdkconfig.h>
#if defined(CONFIG_IDF_TARGET_ESP32S3)

#include "ui/touch/touch_widgets.h"

#include <lgfx/v1/lgfx_fonts.hpp>

#include "hardware/display.h"
#include "hardware/display_font.h"
#include "ui/radar_theme.h"

namespace ui::touch {

namespace {

constexpr int16_t kHeaderH = 40;
constexpr float kBodyVlwSize = 1.0f;
constexpr float kTitleVlwSize = 1.1f;

UiColors s_colors;
bool s_colors_ready = false;

void ensureColors() {
  if (s_colors_ready) {
    return;
  }
  s_colors.background = lgfx::color565(radar::kBgR, radar::kBgG, radar::kBgB);
  s_colors.panel = lgfx::color565(14, 32, 56);
  s_colors.accent = lgfx::color565(radar::kGridR, radar::kGridG, radar::kGridB);
  s_colors.text = lgfx::color565(255, 255, 255);
  s_colors.text_dim = lgfx::color565(140, 160, 180);
  s_colors_ready = true;
}

void applyTitleStyle(lgfx::LovyanGFX& gfx) {
  if (displayFontIsSmooth()) {
    displayFontSetSmoothSize(gfx, kTitleVlwSize);
  } else {
    displayFontSetBitmap(gfx, &fonts::FreeSansBold12pt7b);
  }
}

}  // namespace

const UiColors& uiColors() {
  ensureColors();
  return s_colors;
}

lgfx::LGFX_Device& uiGfx() { return screenGfx(largeScreenIndex()); }

void applyBodyStyle(lgfx::LovyanGFX& gfx) {
  if (displayFontIsSmooth()) {
    displayFontSetSmoothSize(gfx, kBodyVlwSize);
  } else {
    displayFontSetBitmap(gfx, &fonts::FreeSansBold9pt7b);
  }
}

Rect headerBackRect() { return {0, 0, 96, kHeaderH}; }

void drawHeader(const char* title) {
  lgfx::LGFX_Device& gfx = uiGfx();
  const UiColors& c = uiColors();
  displayFontEnsureLoaded(gfx);

  gfx.fillRect(0, 0, gfx.width(), kHeaderH, c.panel);
  gfx.drawFastHLine(0, kHeaderH - 1, gfx.width(), c.accent);

  applyBodyStyle(gfx);
  gfx.setTextDatum(textdatum_t::middle_left);
  gfx.setTextColor(c.accent, c.panel);
  gfx.drawString("< Back", 12, kHeaderH / 2);

  applyTitleStyle(gfx);
  gfx.setTextDatum(textdatum_t::middle_center);
  gfx.setTextColor(c.text, c.panel);
  gfx.drawString(title, gfx.width() / 2, kHeaderH / 2);
}

void drawButton(const Rect& r, const char* label, bool emphasized) {
  lgfx::LGFX_Device& gfx = uiGfx();
  const UiColors& c = uiColors();
  displayFontEnsureLoaded(gfx);

  const uint16_t fill = emphasized ? c.accent : c.panel;
  const uint16_t text = emphasized ? c.background : c.text;
  gfx.fillRoundRect(r.x, r.y, r.w, r.h, 8, fill);
  gfx.drawRoundRect(r.x, r.y, r.w, r.h, 8, c.accent);

  applyBodyStyle(gfx);
  gfx.setTextDatum(textdatum_t::middle_center);
  gfx.setTextColor(text, fill);
  gfx.drawString(label, r.x + r.w / 2, r.y + r.h / 2);
}

void drawMessage(const char* line1, const char* line2) {
  lgfx::LGFX_Device& gfx = uiGfx();
  const UiColors& c = uiColors();
  displayFontEnsureLoaded(gfx);

  gfx.fillScreen(c.background);
  applyTitleStyle(gfx);
  gfx.setTextDatum(textdatum_t::middle_center);
  gfx.setTextColor(c.text, c.background);
  const int cx = gfx.width() / 2;
  const int cy = gfx.height() / 2;
  gfx.drawString(line1, cx, cy - 16);
  if (line2 != nullptr && line2[0] != '\0') {
    applyBodyStyle(gfx);
    gfx.setTextColor(c.text_dim, c.background);
    gfx.drawString(line2, cx, cy + 20);
  }
}

}  // namespace ui::touch

#endif  // CONFIG_IDF_TARGET_ESP32S3
