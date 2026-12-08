#pragma once

#include "screens/screen.h"

namespace ui {

/**
 * Full radar frame for one screen (grid, runways, aircraft, location title),
 * pushed whole. Use after anything else drew on the panel (status screens,
 * the touch UI) or the screen's settings changed.
 */
void radarDisplayDraw(screens::Screen& screen);

/**
 * 4 Hz refresh of one screen with dead-reckoned aircraft positions. Reuses the
 * cached static layer (S3) and pushes only the radar square unless the static
 * content changed since the last frame.
 */
void radarDisplayRefreshAircraft(screens::Screen& screen);

}  // namespace ui
