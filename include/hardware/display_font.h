#pragma once

#include <LovyanGFX.hpp>

bool displayFontInit();
bool displayFontIsSmooth();

/** Load embedded VLW font on gfx if smooth fonts are enabled and not already active. */
bool displayFontEnsureLoaded(lgfx::LGFXBase& gfx);

/** VLW: setTextSize scale (1.0 = font point size). Bitmap: no-op — use displayFontSetBitmap. */
void displayFontSetSmoothSize(lgfx::LGFXBase& gfx, float size);

/** Bitmap GFXfont fallback; clears any runtime VLW font on this instance. */
void displayFontSetBitmap(lgfx::LGFXBase& gfx, const lgfx::GFXfont* font);

/** Text height (px) of the loaded VLW font at `size` on this gfx. */
int displayFontMeasureVlwHeight(lgfx::LGFXBase& gfx, float size);

/** Text height (px) of a bitmap GFXfont on this gfx (leaves it selected). */
int displayFontMeasureGfxHeight(lgfx::LGFXBase& gfx, const lgfx::GFXfont& font);

/** Binary-search the VLW text size whose cap height is closest to target_px. */
float displayFontFindVlwSizeForHeight(lgfx::LGFXBase& gfx, int target_px);

/** The candidate GFXfont whose height is closest to target_px. */
const lgfx::GFXfont* displayFontPickGfxClosest(
    lgfx::LGFXBase& gfx, int target_px,
    const lgfx::GFXfont* const* candidates, size_t count);
