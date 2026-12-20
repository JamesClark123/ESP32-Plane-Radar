#pragma once

#include <cstdint>

namespace ui::radar {

/**
 * Per-screen radar geometry. The radar lives in a square of half-size `bound`
 * around (center_x, center_y): cardinal labels sit on that square's edges, the
 * outer grid ring at `outer_radius`, beyond-ring rim dots just inside `bound`.
 * The location title draws bottom-centered at `title_y`; on round panels it
 * occupies the "S" cardinal's spot (title_replaces_south), on the large panel
 * it has its own strip below the radar square.
 */
struct RadarGeometry {
  int16_t width;
  int16_t height;
  int16_t center_x;
  int16_t center_y;
  int16_t bound;
  int16_t outer_radius;
  int16_t title_y;
  bool title_replaces_south;
};

/** Margin between the radar square edge and the outer grid ring (240-px look). */
constexpr int16_t kOuterRingEdgeMarginPx = 13;

/** How far the round panels' title sits above the "S" cardinal's baseline
 *  (px). The title's bezel-fit width is measured at its bottom row, so the
 *  lift is what buys it width: unlifted, that row is off the panel. Lifted,
 *  the title overlaps the outer ring and clears a background pill behind it. */
constexpr int16_t kRoundTitleLiftPx = 6;

/** GC9A01 1.28" round 240×240 — identical numbers to the single-screen app,
 *  except the title, which is lifted off the bottom edge. */
constexpr RadarGeometry kRoundGeometry = {
    240, 240, 120, 120, 120, 107, 240 + 3 - 1 - kRoundTitleLiftPx, true,
};

/** Height of the large panel's bottom title strip (px). */
constexpr int16_t kLargeTitleStripPx = 26;

/** ST7796S 3.5" landscape 480×320 with a title strip at the bottom. */
constexpr RadarGeometry kLargeGeometry = {
    480,
    320,
    240,
    (320 - kLargeTitleStripPx) / 2,
    (320 - kLargeTitleStripPx) / 2,
    (320 - kLargeTitleStripPx) / 2 - kOuterRingEdgeMarginPx,
    320 - 4,
    false,
};

}  // namespace ui::radar
