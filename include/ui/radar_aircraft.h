#pragma once

namespace ui::radar {

/**
 * Draws the live traffic layer for the active render context: dead-reckoned
 * aircraft symbols with speed vectors and tags inside the outer ring, and
 * bearing rim dots for traffic beyond it. Reads the context's adsb area.
 */
void drawAircraftLayer();

}  // namespace ui::radar
