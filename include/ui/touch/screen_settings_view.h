#pragma once

#include <cstdint>

#include "screens/screen.h"

namespace ui::touch {

/**
 * Pages for picking a target screen and stepping a screen's radar range.
 * screen_picker is shared by "assign location to…" and "settings for…".
 */
namespace screen_picker {

/** Draw the three-screen picker with the given header title. */
void open(const char* title);

/** True when (x, y) hits a screen button, giving its ScreenId. */
bool hitTest(int16_t x, int16_t y, screens::ScreenId* out_id);

}  // namespace screen_picker

namespace range_settings {

enum class Action : uint8_t { kNone, kDecrease, kIncrease, kDone };

/** Draw the range stepper page for one screen. */
void open(screens::ScreenId id);

/** Redraw the range value after a change. */
void refresh(screens::ScreenId id);

Action hitTest(int16_t x, int16_t y);

}  // namespace range_settings

}  // namespace ui::touch
