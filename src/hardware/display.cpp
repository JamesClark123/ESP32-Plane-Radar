#include "hardware/display.h"

#include <Arduino.h>

#include "config.h"
#include "hardware/display_font.h"

#if defined(CONFIG_IDF_TARGET_ESP32S3)

#include "hardware/lgfx_s3_displays.hpp"

namespace {

LGFXRound s_round1(config::kDisplayPinCsRound1);
LGFXRound s_round2(config::kDisplayPinCsRound2);
LGFXLarge s_large;

lgfx::LGFX_Device* const s_screens[] = {&s_round1, &s_round2, &s_large};
constexpr size_t kScreenCount = sizeof(s_screens) / sizeof(s_screens[0]);
constexpr size_t kLargeIndex = 2;

/** One reset pulse on the shared RST line releases every panel together. */
void pulseSharedDisplayReset() {
  pinMode(config::kDisplayPinRst, OUTPUT);
  digitalWrite(config::kDisplayPinRst, HIGH);
  delay(5);
  digitalWrite(config::kDisplayPinRst, LOW);
  delay(20);
  digitalWrite(config::kDisplayPinRst, HIGH);
  delay(120);
}

void releaseTouchReset() {
  pinMode(config::kTouchPinRst, OUTPUT);
  digitalWrite(config::kTouchPinRst, LOW);
  delay(10);
  digitalWrite(config::kTouchPinRst, HIGH);
  delay(300);  // FT6336U boot time before I²C responds
}

}  // namespace

lgfx::LGFX_Device& tft = s_round1;

void displayInit() {
  pinMode(config::kDisplayPinLargeBacklight, OUTPUT);
  digitalWrite(config::kDisplayPinLargeBacklight, HIGH);
  pulseSharedDisplayReset();
  releaseTouchReset();

  for (size_t i = 0; i < kScreenCount; ++i) {
    s_screens[i]->init();
    s_screens[i]->setTextWrap(false);
  }
  s_round1.setRotation(0);
  s_round2.setRotation(0);
  s_large.setRotation(1);  // landscape 480×320
  displayFontInit();
}

size_t screenCount() { return kScreenCount; }

lgfx::LGFX_Device& screenGfx(size_t screen) {
  return *s_screens[screen < kScreenCount ? screen : 0];
}

size_t largeScreenIndex() { return kLargeIndex; }

bool screenIsLarge(size_t screen) { return screen == kLargeIndex; }

bool screenTouch(int16_t* x, int16_t* y) {
  lgfx::touch_point_t tp;
  if (s_large.getTouch(&tp, 1) == 0) {
    return false;
  }
  *x = static_cast<int16_t>(tp.x);
  *y = static_cast<int16_t>(tp.y);
  return true;
}

#else  // ESP32-C3 single-display build

#include "hardware/lgfx_config.hpp"

namespace {

LGFX s_tft;

}  // namespace

lgfx::LGFX_Device& tft = s_tft;

void displayInit() {
  s_tft.init();
  s_tft.setRotation(0);
  s_tft.setBrightness(255);
  s_tft.setTextWrap(false);
  displayFontInit();
}

size_t screenCount() { return 1; }

lgfx::LGFX_Device& screenGfx(size_t) { return s_tft; }

size_t largeScreenIndex() { return 0; }

bool screenIsLarge(size_t) { return false; }

bool screenTouch(int16_t*, int16_t*) { return false; }

#endif
