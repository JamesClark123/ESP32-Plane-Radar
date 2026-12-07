#pragma once

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#include <cstddef>
#include <cstdint>

/**
 * Per-board display seam.
 * - C3 build: one round GC9A01 (screenCount() == 1, no touch).
 * - S3 build: two round GC9A01 + one ST7796S touchscreen (screenCount() == 3;
 *   screen index 2 is the large touch display).
 * displayInit() performs the one shared reset pulse, initializes every panel,
 * and loads the UI font on the primary display.
 */

void displayInit();

size_t screenCount();

/** Panel device for a screen index (0-based; index < screenCount()). */
lgfx::LGFX_Device& screenGfx(size_t screen);

/** Index of the large touch display (S3), or 0 when there is none (C3). */
size_t largeScreenIndex();

/** True when `screen` is the large ST7796 touch display (always false on C3). */
bool screenIsLarge(size_t screen);

/** Current touch point on the large display; false when untouched / no touch HW. */
bool screenTouch(int16_t* x, int16_t* y);

/** Primary display (screen 0) — used for font setup and single-screen paths. */
extern lgfx::LGFX_Device& tft;
