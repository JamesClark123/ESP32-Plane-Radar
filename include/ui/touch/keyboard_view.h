#pragma once

#include <cstddef>
#include <cstdint>

namespace ui::touch {

/**
 * Full-page on-screen keyboard on the large screen: a text field under the
 * header, then digits, QWERTY letters, "-" and ".", Del, Space and Done.
 * Taps on keys edit the page's own text buffer and redraw the field;
 * "< Back" cancels. Letters are entered uppercase.
 */
namespace keyboard {

/** Longest text the keyboard holds (characters, without the NUL). */
constexpr size_t kMaxTextLen = 31;

enum class Action : uint8_t { kNone, kDone, kCancel };

/**
 * Draw the keyboard page. `placeholder` shows dimmed while the field is
 * empty; `initial` pre-fills it; input stops at `max_len` characters
 * (capped at kMaxTextLen). The pointers must stay valid while it is open.
 */
void open(const char* title, const char* placeholder, const char* initial,
          size_t max_len);

/** Apply a tap: edits the text, or reports Done / Cancel (Back). */
Action handleTap(int16_t x, int16_t y);

/** The text entered so far. */
const char* text();

}  // namespace keyboard

}  // namespace ui::touch
