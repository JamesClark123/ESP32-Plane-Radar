// Touch UI exists only on the three-screen S3 build.
#include <sdkconfig.h>
#if defined(CONFIG_IDF_TARGET_ESP32S3)

/**
 * Scrollable location list on the large screen.
 * - Rows are composed in a PSRAM sprite the size of the list viewport and
 *   pushed in one go, so scrolling doesn't blank and repaint rows on the
 *   panel (falls back to drawing on the panel if the sprite can't be had).
 * - A fast-scroll strip on the right edge maps the finger's height to the
 *   whole list, so airports on the far side of the world are one drag away;
 *   ordinary drags elsewhere scroll 1:1.
 * - The scroll position survives reopen() (e.g. backing out of the screen
 *   picker); open() starts at the top.
 * - A search bar under the header shows the active query (tap it to edit,
 *   "X" clears it); the list shows only the matching airports, and says so
 *   when none match.
 */
#include "ui/touch/location_list_view.h"

#include <algorithm>
#include <cstdio>

#include "hardware/display_font.h"
#include "services/location_catalog.h"
#include "ui/touch/touch_widgets.h"

namespace ui::touch {
namespace location_list {

namespace {

constexpr int16_t kSearchTop = 40;
constexpr int16_t kSearchBarH = 44;
constexpr int16_t kSearchBoxInset = 6;
constexpr int16_t kClearW = 56;
constexpr int16_t kListTop = kSearchTop + kSearchBarH;
constexpr int16_t kRowH = 38;
constexpr int16_t kRowTextX = 16;
/** Fast-scroll strip on the right edge (wide enough for a fingertip). */
constexpr int16_t kStripW = 40;
constexpr int16_t kThumbMinH = 28;
constexpr int16_t kThumbInset = 8;

int32_t s_scroll_px = 0;
LGFX_Sprite s_view;
bool s_view_failed = false;

int16_t viewHeight() { return uiGfx().height() - kListTop; }

int16_t rowWidth() { return uiGfx().width() - kStripW; }

int32_t maxScroll() {
  const int32_t content_h =
      static_cast<int32_t>(services::catalog::count()) * kRowH;
  return std::max<int32_t>(0, content_h - viewHeight());
}

/** Thumb height: the visible share of the track, at most the whole track. */
int16_t thumbHeight() {
  const int32_t content_h =
      static_cast<int32_t>(services::catalog::count()) * kRowH;
  const int32_t view_h = viewHeight();
  const int32_t proportional = view_h * view_h / std::max<int32_t>(content_h, 1);
  return static_cast<int16_t>(
      std::min<int32_t>(view_h, std::max<int32_t>(kThumbMinH, proportional)));
}

bool ensureViewSprite() {
  if (s_view.getBuffer() != nullptr) {
    return true;
  }
  if (s_view_failed) {
    return false;
  }
  s_view.setPsram(true);
  s_view.setColorDepth(lgfx::color_depth_t::rgb565_2Byte);
  if (s_view.createSprite(uiGfx().width(), viewHeight()) == nullptr) {
    s_view_failed = true;
    return false;
  }
  return true;
}

void drawRow(lgfx::LovyanGFX& target, size_t entry, int16_t y) {
  const UiColors& c = uiColors();
  const bool is_fixed = entry < services::catalog::kFirstAirportEntry;
  const uint16_t bg = is_fixed ? c.panel : c.background;
  target.fillRect(0, y, rowWidth(), kRowH, bg);
  target.drawFastHLine(0, y + kRowH - 1, rowWidth(), c.panel);

  char label[40];
  services::catalog::entryLabel(entry, label, sizeof(label));
  target.setTextColor(is_fixed ? c.accent : c.text, bg);
  target.drawString(label, kRowTextX, y + kRowH / 2);
}

bool searchActive() { return services::catalog::searchQuery()[0] != '\0'; }

Rect clearRect() {
  return {static_cast<int16_t>(uiGfx().width() - kSearchBoxInset - kClearW),
          static_cast<int16_t>(kSearchTop + kSearchBoxInset), kClearW,
          static_cast<int16_t>(kSearchBarH - kSearchBoxInset * 2)};
}

Rect searchBoxRect() {
  const int16_t right = searchActive() ? clearRect().x - kSearchBoxInset
                                       : uiGfx().width() - kSearchBoxInset;
  return {kSearchBoxInset, static_cast<int16_t>(kSearchTop + kSearchBoxInset),
          static_cast<int16_t>(right - kSearchBoxInset),
          static_cast<int16_t>(kSearchBarH - kSearchBoxInset * 2)};
}

void drawSearchBar() {
  lgfx::LGFX_Device& gfx = uiGfx();
  const UiColors& c = uiColors();
  gfx.fillRect(0, kSearchTop, gfx.width(), kSearchBarH, c.background);
  const Rect box = searchBoxRect();
  gfx.fillRoundRect(box.x, box.y, box.w, box.h, 6, c.panel);
  gfx.drawRoundRect(box.x, box.y, box.w, box.h, 6, c.accent);

  applyBodyStyle(gfx);
  gfx.setTextDatum(textdatum_t::middle_left);
  const int16_t text_y = static_cast<int16_t>(box.y + box.h / 2);
  if (!searchActive()) {
    gfx.setTextColor(c.text_dim, c.panel);
    gfx.drawString("Search airports", kRowTextX, text_y);
    return;
  }
  char label[40];
  snprintf(label, sizeof(label), "Search: %s",
           services::catalog::searchQuery());
  gfx.setTextColor(c.text, c.panel);
  gfx.drawString(label, kRowTextX, text_y);
  drawButton(clearRect(), "X", false);
}

/** Dimmed note in place of the airport rows when a search matches none. */
void drawNoMatchesNote(lgfx::LovyanGFX& target, int16_t y) {
  const UiColors& c = uiColors();
  target.fillRect(0, y, rowWidth(), kRowH, c.background);
  target.setTextColor(c.text_dim, c.background);
  target.drawString("No airports match your search", kRowTextX, y + kRowH / 2);
}

/** Rows from `top` (the viewport's first pixel row) to the bottom. */
void drawRows(lgfx::LovyanGFX& target, int16_t top) {
  const size_t first = static_cast<size_t>(s_scroll_px / kRowH);
  const int16_t first_offset = static_cast<int16_t>(s_scroll_px % kRowH);
  const int16_t bottom = static_cast<int16_t>(top + viewHeight());

  displayFontEnsureLoaded(target);
  applyBodyStyle(target);
  target.setTextDatum(textdatum_t::middle_left);

  int16_t y = static_cast<int16_t>(top - first_offset);
  for (size_t entry = first; entry < services::catalog::count() && y < bottom;
       ++entry, y = static_cast<int16_t>(y + kRowH)) {
    drawRow(target, entry, y);
  }
  const bool no_matches =
      services::catalog::count() == services::catalog::kFirstAirportEntry;
  if (searchActive() && no_matches && y < bottom) {
    drawNoMatchesNote(target, y);
    y = static_cast<int16_t>(y + kRowH);
  }
  if (y < bottom) {
    target.fillRect(0, y, rowWidth(), bottom - y, uiColors().background);
  }
}

void drawFastScrollStrip(lgfx::LovyanGFX& target, int16_t top) {
  const UiColors& c = uiColors();
  const int16_t x = rowWidth();
  const int16_t track_h = viewHeight();
  const int16_t thumb_h = thumbHeight();
  const int32_t max = maxScroll();
  const int16_t thumb_y = static_cast<int16_t>(
      top + (max > 0 ? (track_h - thumb_h) * s_scroll_px / max : 0));

  target.fillRect(x, top, kStripW, track_h, c.background);
  target.drawFastVLine(x, top, track_h, c.panel);
  if (max == 0) {
    return;  // Everything fits (e.g. a short search result): no thumb.
  }
  target.fillRoundRect(x + kThumbInset, thumb_y, kStripW - kThumbInset * 2,
                       thumb_h, 4, c.accent);
}

void drawViewport() {
  lgfx::LGFX_Device& gfx = uiGfx();
  if (ensureViewSprite()) {
    drawRows(s_view, 0);
    drawFastScrollStrip(s_view, 0);
    s_view.pushSprite(&gfx, 0, kListTop);
    return;
  }
  // No sprite: draw on the panel, clipped below the fixed header.
  gfx.setClipRect(0, kListTop, gfx.width(), viewHeight());
  drawRows(gfx, kListTop);
  drawFastScrollStrip(gfx, kListTop);
  gfx.clearClipRect();
}

void setScroll(int32_t next) {
  next = std::max<int32_t>(0, std::min<int32_t>(next, maxScroll()));
  if (next == s_scroll_px) {
    return;
  }
  s_scroll_px = next;
  drawViewport();
}

}  // namespace

void open() {
  s_scroll_px = 0;
  reopen();
}

void reopen() {
  s_scroll_px = std::min<int32_t>(s_scroll_px, maxScroll());
  drawHeader("Set location");
  drawSearchBar();
  drawViewport();
}

void scrollBy(int16_t delta_y) { setScroll(s_scroll_px - delta_y); }

bool inSearchBox(int16_t x, int16_t y) {
  return searchBoxRect().contains(x, y);
}

bool inClearSearch(int16_t x, int16_t y) {
  return searchActive() && clearRect().contains(x, y);
}

bool inFastScrollStrip(int16_t x, int16_t y) {
  return x >= rowWidth() && y >= kListTop;
}

void fastScrollTo(int16_t y) {
  const int16_t thumb_h = thumbHeight();
  const int32_t track = std::max<int32_t>(1, viewHeight() - thumb_h);
  const int32_t pos = y - kListTop - thumb_h / 2;
  setScroll(pos * maxScroll() / track);
}

bool hitTest(int16_t x, int16_t y, size_t* out_entry) {
  if (y < kListTop || x >= rowWidth()) {
    return false;
  }
  const int32_t content_y = s_scroll_px + (y - kListTop);
  const size_t entry = static_cast<size_t>(content_y / kRowH);
  if (entry >= services::catalog::count()) {
    return false;
  }
  *out_entry = entry;
  return true;
}

}  // namespace location_list
}  // namespace ui::touch

#endif  // CONFIG_IDF_TARGET_ESP32S3
