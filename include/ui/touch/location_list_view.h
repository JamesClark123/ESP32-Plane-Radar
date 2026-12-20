#pragma once

#include <cstddef>
#include <cstdint>

namespace ui::touch {

/**
 * Scrollable catalog list on the large screen: "Your current location" first,
 * then airports nearest-first. Drag scrolls; a tap on a row selects it; the
 * strip on the right edge jumps through the whole list. A search bar above
 * the rows shows the catalog's search query.
 */
namespace location_list {

/** Draw the full list page from the top. */
void open();

/** Draw the full list page where the user left it (e.g. after Back). */
void reopen();

/** Apply a drag delta (px); redraws when the scroll position changed. */
void scrollBy(int16_t delta_y);

/** True when (x, y) lands on the search box (tap to edit the query). */
bool inSearchBox(int16_t x, int16_t y);

/** True when (x, y) lands on the "X" that clears an active search. */
bool inClearSearch(int16_t x, int16_t y);

/** True when (x, y) lands on the fast-scroll strip. */
bool inFastScrollStrip(int16_t x, int16_t y);

/** Scroll so the strip's thumb centers on finger height `y`. */
void fastScrollTo(int16_t y);

/** Row hit test; true when (x, y) lands on a row, giving its catalog entry. */
bool hitTest(int16_t x, int16_t y, size_t* out_entry);

}  // namespace location_list

}  // namespace ui::touch
