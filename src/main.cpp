/**
 * Plane Radar — WiFi setup, then independent radar views on every screen.
 * - C3 build: the original single round GC9A01.
 * - S3 build: two round GC9A01 + one ST7796S touchscreen; the large screen
 *   also hosts the touch UI for assigning locations and per-screen settings.
 */

#include <Arduino.h>
#include <WiFi.h>

#include "config.h"
#include "hardware/display.h"
#include "screens/screen_store.h"
#include "services/adsb_client.h"
#include "services/boot_button.h"
#include "services/fetch_scheduler.h"
#include "services/radar_location.h"
#include "services/wifi_setup.h"
#include "ui/radar_display.h"
#include "ui/radar_range.h"
#include "ui/status_screens.h"

#if defined(CONFIG_IDF_TARGET_ESP32S3)
#include "ui/touch/touch_ui.h"
#endif

namespace {

bool g_radar_visible = false;
unsigned long g_wifi_down_since = 0;
unsigned long g_last_reconnect_ms = 0;
unsigned long g_last_redraw_ms = 0;

/** Screens waiting for a render, and whether that render must be full. */
bool g_render_queued[screens::kMaxScreens] = {};
bool g_full_queued[screens::kMaxScreens] = {};
/** Round-robin cursor: the screen to try first on the next pass. */
size_t g_next_render = 0;

/** True while the touch UI owns the large screen (radar must not draw it). */
bool touchUiLoop() {
#if defined(CONFIG_IDF_TARGET_ESP32S3)
  return ui::touch::loop();
#else
  return false;
#endif
}

void drawAllRadars(bool skip_large) {
  for (size_t i = 0; i < screens::count(); ++i) {
    if (skip_large && screenIsLarge(i)) {
      continue;
    }
    screens::Screen& s = screens::at(i);
    screens::consumeNeedsRedraw(s.id);
    ui::radarDisplayDraw(s);
    g_render_queued[i] = false;
    g_full_queued[i] = false;
  }
}

void showRadarIfConnected(bool skip_large) {
  if (WiFi.status() != WL_CONNECTED) {
    g_radar_visible = false;
    return;
  }
  drawAllRadars(skip_large);
  g_radar_visible = true;
}

/** Queue due screens: flagged ones for a full redraw, all on the 4 Hz tick. */
void queueDueScreens(bool skip_large) {
  const bool tick_due =
      millis() - g_last_redraw_ms >= config::kRadarRedrawIntervalMs;
  if (tick_due) {
    g_last_redraw_ms = millis();
  }

  for (size_t i = 0; i < screens::count(); ++i) {
    // Skip before consuming: a redraw flagged while the touch UI owns the
    // large screen must survive until the UI exits.
    if (skip_large && screenIsLarge(i)) {
      continue;
    }
    if (screens::consumeNeedsRedraw(screens::at(i).id)) {
      g_render_queued[i] = true;
      g_full_queued[i] = true;
    }
    if (tick_due) {
      g_render_queued[i] = true;
    }
  }
}

void renderQueuedScreen(size_t i) {
  screens::Screen& s = screens::at(i);
  if (g_full_queued[i]) {
    ui::radarDisplayDraw(s);
  } else {
    ui::radarDisplayRefreshAircraft(s);
  }
  g_render_queued[i] = false;
  g_full_queued[i] = false;
}

/**
 * Render at most one queued screen per loop() pass, round-robin. Pushing all
 * three frames back to back would block touch, BOOT and Wi-Fi servicing for
 * the whole ~100 ms; one panel at a time keeps each block short.
 */
void renderNextQueuedScreen(bool skip_large) {
  const size_t n = screens::count();
  for (size_t k = 0; k < n; ++k) {
    const size_t i = (g_next_render + k) % n;
    if (!g_render_queued[i] || (skip_large && screenIsLarge(i))) {
      continue;
    }
    renderQueuedScreen(i);
    g_next_render = (i + 1) % n;
    return;
  }
}

void refreshRadars(bool skip_large) {
  queueDueScreens(skip_large);
  renderNextQueuedScreen(skip_large);
}

#if !defined(CONFIG_IDF_TARGET_ESP32S3)
/** C3: the BOOT tap cycles the (single) screen's range, as it always has. */
void onRangeTap() {
  screens::Screen& s = screens::at(0);
  const uint8_t next = static_cast<uint8_t>((s.range_index + 1) %
                                            ui::radar::kRangePresetCount);
  screens::setRangeIndex(s.id, next);
  services::fetch::planAreas();

  char range_label[12];
  ui::radar::formatRing3Label(range_label, sizeof(range_label),
                              ui::radar::rangeAt(next).ring3_km,
                              ui::radar::useMiles());
  Serial.printf("Range: %s (outer ~%.0f km)\n", range_label,
                ui::radar::rangeAt(next).outer_km);
}
#endif

void handleBootButton() {
  bootButtonPollLongPress();
  if (bootButtonConsumeTap()) {
#if !defined(CONFIG_IDF_TARGET_ESP32S3)
    onRangeTap();
#endif
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println();
  Serial.println("Plane Radar");

  bootButtonInit();
  displayInit();
  if (wifiShowsSetupScreenOnBoot()) {
    statusScreenPortal();
  }
  services::location::init();
  ui::radar::rangeInit();
  screens::init();
  services::adsb::init();
  services::fetch::init();
  services::fetch::planAreas();
#if defined(CONFIG_IDF_TARGET_ESP32S3)
  ui::touch::init();
#endif
  Serial.printf("screens: %u\n", static_cast<unsigned>(screenCount()));

  if (wifiSetupConnect()) {
    showRadarIfConnected(false);
  }

  // Start the background ADS-B fetch. It checks Wi-Fi state each cycle.
  services::fetch::startTask();
}

void loop() {
  handleBootButton();
  wifiLoop();

  if (WiFi.status() != WL_CONNECTED) {
    if (g_radar_visible) {
      Serial.println("WiFi lost — will reconnect");
      g_radar_visible = false;
#if defined(CONFIG_IDF_TARGET_ESP32S3)
      // Status screens repaint every panel; drop any open touch UI state.
      ui::touch::init();
#endif
    }

    if (g_wifi_down_since == 0) {
      g_wifi_down_since = millis();
    }

    const unsigned long down_ms = millis() - g_wifi_down_since;
    if (down_ms >= config::kWifiDownGraceMs &&
        millis() - g_last_reconnect_ms >= config::kWifiReconnectIntervalMs) {
      g_last_reconnect_ms = millis();
      if (wifiReconnect()) {
        g_wifi_down_since = 0;
        showRadarIfConnected(false);
      }
    }
  } else {
    g_wifi_down_since = 0;
    const bool touch_active = touchUiLoop();
    if (!g_radar_visible) {
      showRadarIfConnected(touch_active);
    } else {
      refreshRadars(touch_active);
    }
  }

  delay(10);
}
