#pragma once

namespace ui::touch {

/**
 * Call once after displayInit() on builds with a touchscreen, and again
 * whenever status screens take over the panels: it returns the UI to the
 * radar and stops accepting touches until loop() runs again.
 */
void init();

/**
 * Pump touch input and the large screen's UI state machine. Returns true
 * while the touch UI owns the large screen — the radar loop must skip drawing
 * to it then (FR-013). Dismissing or finishing any flow returns to the radar
 * view and marks the large screen for a full redraw.
 */
bool loop();

}  // namespace ui::touch
