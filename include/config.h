#pragma once

#include <cstdint>

#include <sdkconfig.h>

#if defined(CONFIG_IDF_TARGET_ESP32S3)
#include "config_pins_s3.h"
#else
#include "config_pins_c3.h"
#endif

namespace config {

/** True on the three-screen ESP32-S3 build; false on the single-screen C3. */
#if defined(CONFIG_IDF_TARGET_ESP32S3)
constexpr bool kThreeScreenBuild = true;
#else
constexpr bool kThreeScreenBuild = false;
#endif

// --- Wi-Fi portal ---
constexpr char kPortalApName[] = "PlaneRadar-Setup";
constexpr char kPortalIp[] = "192.168.4.1";
/** mDNS host (no ".local" suffix); browser: http://plane-radar.local */
constexpr char kPortalHostname[] = "plane-radar";
constexpr char kPortalHostUrl[] = "plane-radar.local";

/** Per-attempt STA connect wait (ms); retried kWifiConnectAttempts times. */
constexpr unsigned long kWifiConnectAttemptMs = 15000;
constexpr uint8_t kWifiConnectAttempts = 3;
constexpr unsigned long kWifiPortalTimeoutSec = 0;  // 0 = no timeout while configuring
constexpr unsigned long kWifiConnectingFrameMs = 50;
/** Wait after disconnect before reconnecting (avoids portal on brief drops). */
constexpr unsigned long kWifiDownGraceMs = 4000;
/** Minimum interval between background reconnect tries. */
constexpr unsigned long kWifiReconnectIntervalMs = 15000;

// --- BOOT button behavior ---
constexpr unsigned long kBootResetHoldMs = 3000UL;
/** Ignore BOOT taps shorter than this (debounce). */
constexpr unsigned long kBootTapMinMs = 40UL;

// --- Displays ---
constexpr int kRoundDisplaySize = 240;   // GC9A01 1.28" round
constexpr int kLargeDisplayWidth = 480;  // ST7796S 3.5" (landscape)
constexpr int kLargeDisplayHeight = 320;

/** Legacy aliases for the single-display C3 build. */
constexpr int kDisplayWidth = kRoundDisplaySize;
constexpr int kDisplayHeight = kRoundDisplaySize;

constexpr uint32_t kDisplaySpiWriteHz = 40000000;
/** GC9A01 round panels: inversion on. */
constexpr bool kDisplayInvert = true;
/** GC9A01 round panels: LovyanGFX rgb_order (MADCTL RGB/BGR bit). true sends
 *  MAD_RGB; LovyanGFX's own GC9A01 default is false (MAD_BGR). Flip this if red
 *  and blue are swapped across the whole round screen, and then set
 *  kRoundAircraftSwapRB to false as well (see below). */
constexpr bool kDisplayRgbOrder = true;
/** ST7796S large panel (IPS): needs inversion on, or every color shows as its
 *  negative (the dark radar background turns near-white). */
constexpr bool kLargeDisplayInvert = true;
/** ST7796S large panel: LovyanGFX rgb_order (MADCTL RGB/BGR bit). Flip this if
 *  red and blue are swapped across the whole large screen. */
constexpr bool kLargeDisplayRgbOrder = false;
/** Software R/B pre-swap of the radar aircraft color, per panel. Every color
 *  takes the same path to the panel and no other color is pre-swapped, so this
 *  is only right on a panel whose rgb_order doesn't match its glass: it keeps
 *  the aircraft red while everything else on that panel shows R/B swapped.
 *  It is tied to the panel's rgb_order, not independent of it. Once a panel's
 *  rgb_order is right, its swap must be false:
 *  - Round: kDisplayRgbOrder and kRoundAircraftSwapRB go together. If flipping
 *    kDisplayRgbOrder fixes the round colors, set kRoundAircraftSwapRB = false,
 *    or the aircraft turns blue. (true is the value the code shipped with; the
 *    rounds' color order is not yet checked on hardware. A cyan type tag or
 *    cyan status-screen yellow on a round means it is R/B swapped.)
 *  - Large: false is already the value for a correct rgb_order. Keep it false
 *    if you flip kLargeDisplayRgbOrder. */
constexpr bool kRoundAircraftSwapRB = true;
constexpr bool kLargeAircraftSwapRB = false;

// --- Radar center defaults (overridden via WiFi setup portal) ---
constexpr double kDefaultRadarLat = 52.3676;
constexpr double kDefaultRadarLon = 4.9041;

/** Poll adsb.fi (API public limit: 1 req/s). */
constexpr unsigned long kAdsbFetchIntervalMs = 5000;
/** Minimum spacing between consecutive adsb.fi requests in one fetch cycle. */
constexpr unsigned long kAdsbRequestSpacingMs = 1100;
/** Redraw cadence; aircraft are dead-reckoned along their track/speed so motion
 *  is smooth. ~4 Hz = 250 ms (panel scanout caps at ~24 Hz; the full-frame
 *  recompose+present is the practical limit ~10-15 Hz). */
constexpr unsigned long kRadarRedrawIntervalMs = 250;
/** Legacy scale unused — fetch uses radar::fetchRadiusKm() to screen edge. */
constexpr float kAdsbFetchRadiusScale = 1.0f;
/** false = hide aircraft with alt_baro "ground"; true = show them too. */
constexpr bool kAdsbShowGroundAircraft = false;

// --- UI colors (RGB565) — status screens ---
constexpr uint16_t kColorBlack = 0x0000;
constexpr uint16_t kColorYellow = 0xFFE0;
constexpr uint16_t kTextOnYellow = kColorBlack;
constexpr uint16_t kTextOnBlack = 0xFFFF;

}  // namespace config
