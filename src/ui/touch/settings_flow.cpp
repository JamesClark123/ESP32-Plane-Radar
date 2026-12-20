// Touch UI exists only on the three-screen S3 build.
#include <sdkconfig.h>
#if defined(CONFIG_IDF_TARGET_ESP32S3)

/**
 * Settings flow: screen picker → range stepper for the picked screen.
 * - Owns which page shows and which screen is being adjusted.
 * - "-" / "+" step the range preset with wrap-around; each step persists
 *   (screens::setRangeIndex), re-plans fetch areas and redraws the value.
 * - Back on the range page reopens the picker; Back on the picker and Done
 *   on the range page go to the caller (menu / radar).
 */
#include "ui/touch/settings_flow.h"

#include "screens/screen_store.h"
#include "services/fetch_scheduler.h"
#include "ui/radar_range.h"
#include "ui/touch/screen_settings_view.h"
#include "ui/touch/touch_widgets.h"

namespace ui::touch {
namespace settings_flow {

namespace {

bool s_on_range_page = false;
screens::ScreenId s_screen = screens::ScreenId::kRound1;

void stepRange(int direction) {
  const screens::Screen& s = screens::get(s_screen);
  const int count = static_cast<int>(ui::radar::kRangePresetCount);
  const int next = (static_cast<int>(s.range_index) + direction + count) % count;
  screens::setRangeIndex(s_screen, static_cast<uint8_t>(next));
  services::fetch::planAreas();
  range_settings::refresh(s_screen);
}

Action handlePickerTap(int16_t x, int16_t y) {
  if (headerBackRect().contains(x, y)) {
    return Action::kBack;
  }
  if (screen_picker::hitTest(x, y, &s_screen)) {
    range_settings::open(s_screen);
    s_on_range_page = true;
  }
  return Action::kNone;
}

Action handleRangeTap(int16_t x, int16_t y) {
  if (headerBackRect().contains(x, y)) {
    open();
    return Action::kNone;
  }
  switch (range_settings::hitTest(x, y)) {
    case range_settings::Action::kDecrease:
      stepRange(-1);
      break;
    case range_settings::Action::kIncrease:
      stepRange(1);
      break;
    case range_settings::Action::kDone:
      return Action::kDone;
    case range_settings::Action::kNone:
      break;
  }
  return Action::kNone;
}

}  // namespace

void open() {
  screen_picker::open("Settings");
  s_on_range_page = false;
}

Action handleTap(int16_t x, int16_t y) {
  return s_on_range_page ? handleRangeTap(x, y) : handlePickerTap(x, y);
}

}  // namespace settings_flow
}  // namespace ui::touch

#endif  // CONFIG_IDF_TARGET_ESP32S3
