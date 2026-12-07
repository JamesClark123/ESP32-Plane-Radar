#pragma once

#include <cstddef>

#include "screens/screen.h"

namespace screens {

/**
 * Owns the Screen instances and their NVS persistence.
 * - init() sizes the set to the board's screen count, loads saved state, and
 *   on first boot seeds every screen from the legacy single-screen settings
 *   (portal-entered location + saved range).
 * - assignLocation / setRangeIndex persist immediately and mark the fetch
 *   plan stale (services::fetch::planAreas re-runs before the next cycle).
 */

void init();

size_t count();

Screen& get(ScreenId id);
Screen& at(size_t index);

/** Persist a new location on a screen and request a full redraw of it. */
void assignLocation(ScreenId id, const Location& loc);

/** Persist a new range preset index on a screen. */
void setRangeIndex(ScreenId id, uint8_t range_index);

/** Screens whose content changed and need a full redraw; cleared on read. */
bool consumeNeedsRedraw(ScreenId id);

/** Request a full redraw without changing state (e.g. after the touch UI). */
void markNeedsRedraw(ScreenId id);

/**
 * Re-seed screens still on the portal-entered default location after it
 * changes (portal save), so they follow it without a reboot.
 */
void refreshDefaultLocations();

/** Reset all per-screen assignments (used with WiFi credential wipe). */
void clearAll();

}  // namespace screens
