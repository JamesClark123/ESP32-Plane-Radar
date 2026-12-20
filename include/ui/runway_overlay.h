#pragma once

namespace ui::runway {

/**
 * Draws runways and ICAO labels of catalog airports within the active render
 * context's fetch radius, centered on the context's location. Labels that
 * would overlap are dropped, keeping the airport with the longest runway.
 * No-op while the runway overlay is disabled in settings.
 */
void drawLargeAirportRunways();

}  // namespace ui::runway
