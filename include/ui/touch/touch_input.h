#pragma once

#include <cstdint>

namespace ui::touch_input {

/**
 * Turns the large display's capacitive touch into UI gestures:
 * - tap: press + release with little movement (position = press point)
 * - vertical drag: movement beyond a small threshold while pressed; the
 *   accumulated delta is consumed incrementally for scrolling
 * A background task samples the panel (start() once), so taps register even
 * while the main loop is busy rendering; the loop consumes the gestures.
 * Gestures only register while accepting (see setAccepting).
 */

/** Start the sampling task (idempotent). */
void start();

/**
 * Accept gestures only while the touch UI is pumped. Switching either way
 * drops the latched tap and drag, and a finger already down stays ignored
 * until it lifts, so a touch on a status or portal screen is never replayed
 * once the radar returns. Starts off.
 */
void setAccepting(bool accepting);

/** True once per completed tap; reports the press position. */
bool consumeTap(int16_t* x, int16_t* y);

/** True while a drag gesture is in progress. */
bool dragActive();

/** Vertical movement (px) since the last call; 0 when not dragging. */
int16_t consumeDragDeltaY();

/** True while a finger is on the panel (any gesture). */
bool touched();

/**
 * While a finger is down: true, with where the press started and the
 * finger's current height. Used by the list's fast-scroll strip.
 */
bool pressPoint(int16_t* start_x, int16_t* start_y, int16_t* current_y);

}  // namespace ui::touch_input
