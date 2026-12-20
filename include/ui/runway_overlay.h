#pragma once

namespace ui::runway {

/**
 * Draws runways and ICAO labels of catalog airports within the active render
 * context's fetch radius, centered on the context's location. Labels that
 * would overlap are dropped. The airport at the radar centre (a location
 * picked from the catalog) always keeps its label; otherwise the airport
 * with the longest runway wins. The ranking doesn't consider airport size,
 * so a medium military field can outrank a nearby large airport.
 * No-op while the runway overlay is disabled in settings.
 */
void drawLargeAirportRunways();

}  // namespace ui::runway
