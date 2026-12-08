#pragma once

#include <cstddef>
#include <cstdint>

#include "ui/radar_geometry.h"

namespace ui::radar {

/**
 * Range presets (label on ring 3 = ¾ of outer radius).
 *
 * Recommended for ADS-B on a 1.28″ display:
 *   5 km  — pattern / very local (airfield vicinity)
 *  10 km  — default; neighborhood spotting
 *  15 km  — wider local area
 *  25 km  — metro / regional picture
 *
 * Outer radius (for aircraft math) is ring-3 distance ÷ 0.75.
 *
 * The active preset is per screen (screens::Screen::range_index); this module
 * owns the preset table, the distance-units / runways settings, and label
 * formatting.
 */
struct RangePreset {
  /** Distance shown on ring 3 (¾ of outer radius), always stored in km. */
  float ring3_km;
  float outer_km;
};

constexpr float kRing3ToOuterKm = 4.0f / 3.0f;

constexpr RangePreset kRangePresets[] = {
    {5.0f, 5.0f * kRing3ToOuterKm},
    {10.0f, 10.0f * kRing3ToOuterKm},
    {15.0f, 15.0f * kRing3ToOuterKm},
    {25.0f, 25.0f * kRing3ToOuterKm},
};

constexpr size_t kRangePresetCount =
    sizeof(kRangePresets) / sizeof(kRangePresets[0]);

constexpr uint8_t kDefaultRangeIndex = 1;  // 10 km ring

/** Preset by index (out-of-range indices fall back to the default preset). */
const RangePreset& rangeAt(uint8_t index);

/** Legacy single-screen saved range index (seed for per-screen migration). */
uint8_t loadLegacyRangeIndex();

/** ADSB fetch radius (km): outer_km scaled to the radar square edge so
 *  beyond-ring rim dots have data. */
float fetchRadiusKm(const RadarGeometry& geo, float outer_km);

/** Load saved distance units / runways settings from flash. Call once at boot. */
void rangeInit();

bool useMiles();
bool showRunways();
/** WiFi portal checkbox: "T" = miles, otherwise km. */
void saveMilesFromPortal(const char* checkbox_value);
void saveRunwaysFromPortal(const char* checkbox_value);
void formatRing3Label(char* buf, size_t len, float ring3_km, bool use_miles);
/** Reset distance units to km (e.g. with WiFi credential wipe). */
void unitsReset();

}  // namespace ui::radar
