#pragma once

#include <cstdint>

namespace ui::touch {

/**
 * The menu's "Settings" flow on the large screen: pick a screen, then step
 * its radar range preset (each step persists and re-plans fetching at
 * once). "< Back" on the range page returns to the screen picker; the
 * caller sees Back from the picker and Done from the range page.
 */
namespace settings_flow {

enum class Action : uint8_t { kNone, kBack, kDone };

/** Draw the screen picker titled "Settings". */
void open();

/** Apply a tap on the picker or the range page. */
Action handleTap(int16_t x, int16_t y);

}  // namespace settings_flow

}  // namespace ui::touch
