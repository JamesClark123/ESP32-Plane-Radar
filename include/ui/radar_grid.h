#pragma once

namespace ui::radar {

/**
 * Draws the static radar background for the active render context: background
 * fill, range rings, crosshairs, runway overlay, center dot, cardinal labels,
 * scale label, and the location title. The title draws bottom-centered at the
 * geometry's title_y; on round panels a non-empty title takes the "S"
 * cardinal's place.
 */
void drawStaticGrid();

}  // namespace ui::radar
