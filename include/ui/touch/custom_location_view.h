#pragma once

#include <cstdint>

#include "screens/screen.h"

namespace ui::touch {

/**
 * "Enter coordinates" page on the large screen: Latitude, Longitude and an
 * optional Name, each edited on the on-screen keyboard (tap a field), then
 * "Next". Invalid coordinates show an error on the form instead of
 * submitting. The page handles its own field keyboard; the caller sees only
 * Back and a finished Location.
 */
namespace custom_location {

enum class Action : uint8_t { kNone, kBack, kSubmit };

/** Clear the fields and draw the form. */
void open();

/**
 * Apply a tap on the form or its field keyboard. On kSubmit, `*out` holds
 * the custom location (titled with the name, or the coordinates).
 */
Action handleTap(int16_t x, int16_t y, screens::Location* out);

}  // namespace custom_location

}  // namespace ui::touch
