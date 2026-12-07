#pragma once

namespace ui::runway {

/**
 * Draws runways and ICAO labels of large airports within the active render
 * context's fetch radius, centered on the context's location. No-op while the
 * runway overlay is disabled in settings.
 */
void drawLargeAirportRunways();

}  // namespace ui::runway
