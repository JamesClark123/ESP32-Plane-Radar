#pragma once

#include <cstdint>

#include "screens/screen.h"

namespace ui::touch {

/**
 * "Enter coordinates" page on the large screen: Latitude, Longitude and an
 * optional Name, each edited on the on-screen keyboard (tap a field), then
 * "Next". Invalid coordinates are marked on the form instead of
 * submitting. The page handles its own field keyboard; the caller sees only
 * Back and a finished Location.
 */
namespace custom_location {

enum class Action : uint8_t { kNone, kBack, kSubmit };

/**
 * Draw the form with the text it last held, so leaving it (Back, the screen
 * picker, the idle timeout, a Wi-Fi drop) doesn't lose what was typed. Error
 * marks from an earlier Next are not kept.
 */
void open();

/** Empty the fields; call once the entered location has been assigned. */
void clear();

/**
 * The UI is leaving the form without Back or Next (the idle timeout or a
 * Wi-Fi drop): keep the text on an open field keyboard as that field's
 * value, so open() shows it. No effect when the keyboard is closed.
 */
void keepDraft();

/**
 * True while a field's on-screen keyboard is open, so the caller can give
 * typing the same longer idle timeout as the search keyboard.
 */
bool isTyping();

/**
 * Apply a tap on the form or its field keyboard. On kSubmit, `*out` holds
 * the custom location (titled with the name, or the coordinates).
 */
Action handleTap(int16_t x, int16_t y, screens::Location* out);

}  // namespace custom_location

}  // namespace ui::touch
