// Touch UI exists only on the three-screen S3 build.
#include <sdkconfig.h>
#if defined(CONFIG_IDF_TARGET_ESP32S3)

#include "ui/touch/screen_settings_view.h"

#include <cstdio>

#include "screens/screen_store.h"
#include "ui/radar_range.h"
#include "ui/touch/touch_widgets.h"

namespace ui::touch {

namespace {

constexpr int16_t kButtonX = 60;
constexpr int16_t kButtonW = 360;
constexpr int16_t kButtonH = 64;
constexpr int16_t kButtonGap = 16;
constexpr int16_t kFirstButtonY = 64;

const char* const kScreenNames[screens::kMaxScreens] = {"Round screen 1",
                                                        "Round screen 2",
                                                        "Large screen"};

Rect screenButtonRect(size_t index) {
  return {kButtonX,
          static_cast<int16_t>(kFirstButtonY +
                               static_cast<int16_t>(index) *
                                   (kButtonH + kButtonGap)),
          kButtonW, kButtonH};
}

/** Range page layout: − / value / + row, then Done. */
Rect minusRect() { return {60, 110, 90, 70}; }
Rect plusRect() { return {330, 110, 90, 70}; }
Rect doneRect() { return {150, 220, 180, 56}; }

void formatScreenRange(screens::ScreenId id, char* buf, size_t len) {
  const screens::Screen& s = screens::get(id);
  ui::radar::formatRing3Label(buf, len,
                              ui::radar::rangeAt(s.range_index).ring3_km,
                              ui::radar::useMiles());
}

void drawRangeValue(screens::ScreenId id) {
  lgfx::LGFX_Device& gfx = uiGfx();
  const UiColors& c = uiColors();

  char value[12];
  formatScreenRange(id, value, sizeof(value));

  const Rect minus = minusRect();
  const Rect plus = plusRect();
  const int16_t value_x = static_cast<int16_t>(minus.x + minus.w);
  const int16_t value_w = static_cast<int16_t>(plus.x - value_x);
  gfx.fillRect(value_x, minus.y, value_w, minus.h, c.background);

  applyBodyStyle(gfx);
  gfx.setTextSize(1.6f);
  gfx.setTextDatum(textdatum_t::middle_center);
  gfx.setTextColor(c.text, c.background);
  gfx.drawString(value, value_x + value_w / 2, minus.y + minus.h / 2);
  gfx.setTextSize(1.0f);
}

}  // namespace

namespace screen_picker {

void open(const char* title) {
  lgfx::LGFX_Device& gfx = uiGfx();
  gfx.fillScreen(uiColors().background);
  drawHeader(title);
  for (size_t i = 0; i < screens::count(); ++i) {
    drawButton(screenButtonRect(i), kScreenNames[i], false);
  }
}

bool hitTest(int16_t x, int16_t y, screens::ScreenId* out_id) {
  for (size_t i = 0; i < screens::count(); ++i) {
    if (screenButtonRect(i).contains(x, y)) {
      *out_id = static_cast<screens::ScreenId>(i);
      return true;
    }
  }
  return false;
}

}  // namespace screen_picker

namespace range_settings {

void open(screens::ScreenId id) {
  lgfx::LGFX_Device& gfx = uiGfx();
  gfx.fillScreen(uiColors().background);

  char title[32];
  snprintf(title, sizeof(title), "%s range",
           kScreenNames[static_cast<size_t>(id)]);
  drawHeader(title);

  drawButton(minusRect(), "-", false);
  drawButton(plusRect(), "+", false);
  drawButton(doneRect(), "Done", true);
  drawRangeValue(id);
}

void refresh(screens::ScreenId id) { drawRangeValue(id); }

Action hitTest(int16_t x, int16_t y) {
  if (minusRect().contains(x, y)) {
    return Action::kDecrease;
  }
  if (plusRect().contains(x, y)) {
    return Action::kIncrease;
  }
  if (doneRect().contains(x, y)) {
    return Action::kDone;
  }
  return Action::kNone;
}

}  // namespace range_settings

}  // namespace ui::touch

#endif  // CONFIG_IDF_TARGET_ESP32S3
