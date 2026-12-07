/**
 * Boot / WiFi status screens, drawn identically on every connected panel so
 * the user sees setup instructions and connect progress wherever they look.
 * Behavior matches the single-screen app; geometry adapts per panel.
 */
#include "ui/status_screens.h"

#include <lgfx/v1/lgfx_fonts.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>

#include "config.h"
#include "hardware/display.h"
#include "hardware/display_font.h"
#include "screens/screen.h"

namespace {

constexpr int kLineGap = 6;

constexpr int kSpinnerDotCount = 10;
constexpr int kSpinnerDotRadius = 2;
constexpr int kSpinnerEraseRadius = 4;
constexpr float kSpinnerStepDeg = 6.0f;
/** Spinner ring inset from the panel's half-min-dimension (240 px → r 113). */
constexpr int kSpinnerEdgeInset = 7;

struct SpinnerDot {
  int x = 0;
  int y = 0;
  bool drawn = false;
};

char s_connecting_ssid[33];
char s_ssid_line[33];
float s_spinner_angle_deg = -90.0f;
SpinnerDot s_spinner_dots[screens::kMaxScreens][kSpinnerDotCount];
bool s_connecting_text_drawn[screens::kMaxScreens] = {};

constexpr auto& kGfxTitle = fonts::FreeSans18pt7b;
constexpr auto& kGfxBody = fonts::FreeSans12pt7b;
constexpr auto& kPortalGfxTitle = fonts::FreeSansBold18pt7b;
constexpr auto& kPortalGfxBody = fonts::FreeSansBold12pt7b;
constexpr auto& kPortalGfxEmphasis = fonts::FreeSansBold18pt7b;
constexpr auto& kConnectingGfxDetail = fonts::FreeSans9pt7b;

struct TextLine {
  const char* text;
  float vlw_size;
  const lgfx::GFXfont* gfx_font;
};

int connectingTextMaxWidth(lgfx::LGFX_Device& gfx) { return gfx.width() - 20; }

int spinnerRadius(lgfx::LGFX_Device& gfx) {
  return std::min(gfx.width(), gfx.height()) / 2 - kSpinnerEdgeInset;
}

int lineHeightGfx(lgfx::LGFX_Device& gfx, const lgfx::GFXfont* font) {
  displayFontSetBitmap(gfx, font);
  return gfx.fontHeight();
}

int lineHeightVlw(lgfx::LGFX_Device& gfx, float size) {
  displayFontSetSmoothSize(gfx, size);
  return gfx.fontHeight();
}

void applyLineStyle(lgfx::LGFX_Device& gfx, const TextLine& line) {
  if (displayFontIsSmooth()) {
    displayFontSetSmoothSize(gfx, line.vlw_size);
  } else {
    displayFontSetBitmap(gfx, line.gfx_font);
  }
}

void drawTextBlockOn(lgfx::LGFX_Device& gfx, uint16_t bg, uint16_t fg,
                     const TextLine* lines, size_t count) {
  displayFontEnsureLoaded(gfx);
  gfx.fillScreen(bg);
  gfx.setTextColor(fg, bg);
  gfx.setTextDatum(textdatum_t::middle_center);

  int total_h = 0;
  for (size_t i = 0; i < count; ++i) {
    if (displayFontIsSmooth()) {
      total_h += lineHeightVlw(gfx, lines[i].vlw_size);
    } else {
      total_h += lineHeightGfx(gfx, lines[i].gfx_font);
    }
    if (i + 1 < count) {
      total_h += kLineGap;
    }
  }

  int y = (gfx.height() - total_h) / 2;
  for (size_t i = 0; i < count; ++i) {
    applyLineStyle(gfx, lines[i]);
    const int h = displayFontIsSmooth()
                      ? lineHeightVlw(gfx, lines[i].vlw_size)
                      : lineHeightGfx(gfx, lines[i].gfx_font);
    gfx.drawString(lines[i].text, gfx.width() / 2, y + h / 2);
    y += h + kLineGap;
  }
}

void drawTextBlock(uint16_t bg, uint16_t fg, const TextLine* lines,
                   size_t count) {
  for (size_t s = 0; s < screenCount(); ++s) {
    drawTextBlockOn(screenGfx(s), bg, fg, lines, count);
  }
}

constexpr float kConnectingDetailVlw = 0.92f;

void applyConnectingDetailStyle(lgfx::LGFX_Device& gfx) {
  if (displayFontIsSmooth()) {
    displayFontSetSmoothSize(gfx, kConnectingDetailVlw);
  } else {
    displayFontSetBitmap(gfx, &kConnectingGfxDetail);
  }
}

/** SSID on one line; truncate with … if wider than the narrowest panel allows. */
void fitSsidLine() {
  int max_width = connectingTextMaxWidth(screenGfx(0));
  for (size_t s = 1; s < screenCount(); ++s) {
    max_width = std::min(max_width, connectingTextMaxWidth(screenGfx(s)));
  }

  strncpy(s_ssid_line, s_connecting_ssid, sizeof(s_ssid_line) - 1);
  s_ssid_line[sizeof(s_ssid_line) - 1] = '\0';
  displayFontEnsureLoaded(tft);
  applyConnectingDetailStyle(screenGfx(0));
  if (tft.textWidth(s_ssid_line) <= max_width) {
    return;
  }
  const size_t len = strlen(s_connecting_ssid);
  for (size_t n = len; n > 0; --n) {
    snprintf(s_ssid_line, sizeof(s_ssid_line), "%.*s…", static_cast<int>(n),
             s_connecting_ssid);
    if (tft.textWidth(s_ssid_line) <= max_width) {
      return;
    }
  }
  strncpy(s_ssid_line, "…", sizeof(s_ssid_line) - 1);
  s_ssid_line[sizeof(s_ssid_line) - 1] = '\0';
}

void drawConnectingTextOn(size_t screen) {
  lgfx::LGFX_Device& gfx = screenGfx(screen);
  displayFontEnsureLoaded(gfx);
  gfx.fillScreen(config::kColorBlack);

  gfx.setTextDatum(textdatum_t::middle_center);
  gfx.setTextColor(config::kTextOnBlack, config::kColorBlack);

  applyConnectingDetailStyle(gfx);
  const int detail_h = gfx.fontHeight();
  const int total_h = detail_h * 2 + kLineGap;
  const int block_top = (gfx.height() - total_h) / 2;
  const int cx = gfx.width() / 2;

  int y = block_top;
  gfx.drawString("Connecting to", cx, y + detail_h / 2);
  y += detail_h + kLineGap;
  gfx.drawString(s_ssid_line, cx, y + detail_h / 2);

  s_connecting_text_drawn[screen] = true;
}

void eraseSpinnerDotsOn(size_t screen) {
  lgfx::LGFX_Device& gfx = screenGfx(screen);
  for (int i = 0; i < kSpinnerDotCount; ++i) {
    SpinnerDot& dot = s_spinner_dots[screen][i];
    if (!dot.drawn) {
      continue;
    }
    gfx.fillCircle(dot.x, dot.y, kSpinnerEraseRadius, config::kColorBlack);
    dot.drawn = false;
  }
}

void drawSpinnerDotsOn(size_t screen) {
  lgfx::LGFX_Device& gfx = screenGfx(screen);
  constexpr float kDegToRad = 0.01745329252f;
  const float head_rad = s_spinner_angle_deg * kDegToRad;
  const int cx = gfx.width() / 2;
  const int cy = gfx.height() / 2;
  const int radius = spinnerRadius(gfx);

  for (int i = 0; i < kSpinnerDotCount; ++i) {
    const float a =
        head_rad - static_cast<float>(i) * (6.283185307f / kSpinnerDotCount);
    const int x = cx + static_cast<int>(std::lround(std::cos(a) * radius));
    const int y = cy + static_cast<int>(std::lround(std::sin(a) * radius));

    const int fade = 255 - i * 22;
    const uint16_t color = lgfx::color565(0, fade, 0);
    gfx.fillSmoothCircle(x, y, kSpinnerDotRadius, color);

    s_spinner_dots[screen][i].x = x;
    s_spinner_dots[screen][i].y = y;
    s_spinner_dots[screen][i].drawn = true;
  }
}

}  // namespace

void statusScreenConnectingBegin(const char* ssid) {
  const char* name = (ssid != nullptr && ssid[0] != '\0') ? ssid : "network";
  strncpy(s_connecting_ssid, name, sizeof(s_connecting_ssid) - 1);
  s_connecting_ssid[sizeof(s_connecting_ssid) - 1] = '\0';
  fitSsidLine();
  s_spinner_angle_deg = -90.0f;
  for (size_t s = 0; s < screenCount(); ++s) {
    for (auto& dot : s_spinner_dots[s]) {
      dot.drawn = false;
    }
    s_connecting_text_drawn[s] = false;
    drawConnectingTextOn(s);
    drawSpinnerDotsOn(s);
  }
}

void statusScreenConnectingTick() {
  for (size_t s = 0; s < screenCount(); ++s) {
    if (!s_connecting_text_drawn[s]) {
      drawConnectingTextOn(s);
    }
    eraseSpinnerDotsOn(s);
  }
  s_spinner_angle_deg += kSpinnerStepDeg;
  if (s_spinner_angle_deg >= 270.0f) {
    s_spinner_angle_deg -= 360.0f;
  }
  for (size_t s = 0; s < screenCount(); ++s) {
    drawSpinnerDotsOn(s);
  }
}

void statusScreenPortal() {
  const TextLine lines[] = {
      {"Wi-Fi setup", 1.15f, &kPortalGfxTitle},
      {"1. Join network:", 1.05f, &kPortalGfxBody},
      {config::kPortalApName, 1.12f, &kPortalGfxEmphasis},
      {"2. Open in browser:", 1.05f, &kPortalGfxBody},
      {config::kPortalHostUrl, 1.12f, &kPortalGfxEmphasis},
      {"or 192.168.4.1", 1.0f, &kPortalGfxBody},
  };
  drawTextBlock(config::kColorYellow, config::kTextOnYellow, lines,
                sizeof(lines) / sizeof(lines[0]));
}

void statusScreenConnectFailed() {
  const TextLine lines[] = {
      {"Could not connect", 1.15f, &kGfxTitle},
      {"Check Wi-Fi password", 1.0f, &kGfxBody},
      {"and signal strength.", 1.0f, &kGfxBody},
      {"Hold BOOT 3 sec", 1.0f, &kGfxBody},
      {"to reset Wi-Fi", 1.0f, &kGfxBody},
  };
  drawTextBlock(config::kColorYellow, config::kTextOnYellow, lines,
                sizeof(lines) / sizeof(lines[0]));
}

void statusScreenWifiReset() {
  const TextLine lines[] = {
      {"Wi-Fi reset", 1.15f, &kPortalGfxTitle},
      {"Restarting...", 1.05f, &kPortalGfxBody},
  };
  drawTextBlock(config::kColorYellow, config::kTextOnYellow, lines,
                sizeof(lines) / sizeof(lines[0]));
}
