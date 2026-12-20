#pragma once

namespace ui::runway {

/**
 * Draws runways and ICAO labels of catalog airports within the active render
 * context's fetch radius, centered on the context's location. Labels that
 * would overlap are dropped. The screen's own airport (the labelled airport
 * nearest the radar centre, if within 3 km) always keeps its label, whether
 * the location was picked from the catalog or typed into the portal;
 * otherwise the airport with the longest runway wins. The ranking doesn't
 * consider airport size, so a medium military field can outrank a nearby
 * large airport.
 * No-op while the runway overlay is disabled in settings.
 */
void drawLargeAirportRunways();

}  // namespace ui::runway
