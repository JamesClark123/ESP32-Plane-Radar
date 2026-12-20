#include "screens/screen_store.h"

#include <Arduino.h>
#include <Preferences.h>

#include <cstdio>
#include <cstring>

#include "config.h"
#include "hardware/display.h"
#include "services/radar_location.h"
#include "ui/radar_range.h"

namespace screens {

namespace {

constexpr char kPrefsNamespace[] = "screens";

Screen s_screens[kMaxScreens];
size_t s_count = 0;
bool s_needs_redraw[kMaxScreens] = {};

void keyFor(char* buf, size_t len, size_t index, const char* field) {
  snprintf(buf, len, "s%u.%s", static_cast<unsigned>(index), field);
}

const ui::radar::RadarGeometry& geometryFor(size_t index) {
  return screenIsLarge(index) ? ui::radar::kLargeGeometry
                              : ui::radar::kRoundGeometry;
}

/** Portal-entered device location; the seed for unassigned screens. */
Location defaultLocation() {
  Location loc = {};
  loc.kind = LocationKind::kDefault;
  loc.lat = services::location::lat();
  loc.lon = services::location::lon();
  loc.ident[0] = '\0';
  loc.title[0] = '\0';
  return loc;
}

void persistScreen(Preferences& prefs, const Screen& s) {
  const size_t i = static_cast<size_t>(s.id);
  char key[16];
  keyFor(key, sizeof(key), i, "kind");
  prefs.putUChar(key, static_cast<uint8_t>(s.location.kind));
  keyFor(key, sizeof(key), i, "lat");
  prefs.putDouble(key, s.location.lat);
  keyFor(key, sizeof(key), i, "lon");
  prefs.putDouble(key, s.location.lon);
  keyFor(key, sizeof(key), i, "ident");
  prefs.putString(key, s.location.ident);
  keyFor(key, sizeof(key), i, "title");
  prefs.putString(key, s.location.title);
  keyFor(key, sizeof(key), i, "range");
  prefs.putUChar(key, s.range_index);
}

bool validLatLon(double lat, double lon) {
  return lat >= -90.0 && lat <= 90.0 && lon >= -180.0 && lon <= 180.0;
}

/** The screen's saved range preset; the default when missing or invalid. */
uint8_t loadRange(Preferences& prefs, size_t index) {
  char key[16];
  keyFor(key, sizeof(key), index, "range");
  const uint8_t range = prefs.getUChar(key, ui::radar::kDefaultRangeIndex);
  return range < ui::radar::kRangePresetCount ? range
                                              : ui::radar::kDefaultRangeIndex;
}

/**
 * Load one screen from NVS; false when it has no saved state, or state this
 * firmware can't use (out-of-range coordinates), so init() reseeds it.
 *
 * A location kind from newer firmware loads as the portal default with the
 * saved range kept. Nothing is written back, so that firmware finds its own
 * state again after a re-upgrade, unless the screen is changed here first.
 */
bool loadScreen(Preferences& prefs, Screen* s) {
  const size_t i = static_cast<size_t>(s->id);
  char key[16];
  keyFor(key, sizeof(key), i, "kind");
  if (!prefs.isKey(key)) {
    return false;
  }
  const uint8_t kind = prefs.getUChar(key, 0);
  if (kind > static_cast<uint8_t>(LocationKind::kCustom)) {
    s->location = defaultLocation();
    s->range_index = loadRange(prefs, i);
    return true;
  }
  s->location.kind = static_cast<LocationKind>(kind);

  keyFor(key, sizeof(key), i, "lat");
  s->location.lat = prefs.getDouble(key, config::kDefaultRadarLat);
  keyFor(key, sizeof(key), i, "lon");
  s->location.lon = prefs.getDouble(key, config::kDefaultRadarLon);
  if (!validLatLon(s->location.lat, s->location.lon)) {
    return false;
  }

  keyFor(key, sizeof(key), i, "ident");
  prefs.getString(key, s->location.ident, sizeof(s->location.ident));
  keyFor(key, sizeof(key), i, "title");
  prefs.getString(key, s->location.title, sizeof(s->location.title));

  s->range_index = loadRange(prefs, i);
  return true;
}

void seedScreen(Screen* s, uint8_t legacy_range) {
  s->location = defaultLocation();
  s->range_index = legacy_range;
}

}  // namespace

void init() {
  s_count = screenCount();

  Preferences prefs;
  const bool opened = prefs.begin(kPrefsNamespace, false);
  const uint8_t legacy_range = ui::radar::loadLegacyRangeIndex();

  for (size_t i = 0; i < s_count; ++i) {
    Screen& s = s_screens[i];
    s.id = static_cast<ScreenId>(i);
    s.geometry = geometryFor(i);
    s.area_index = 0;
    if (!opened || !loadScreen(prefs, &s)) {
      seedScreen(&s, legacy_range);
      if (opened) {
        persistScreen(prefs, s);
      }
    }
    s_needs_redraw[i] = true;
  }
  if (opened) {
    prefs.end();
  }
}

size_t count() { return s_count; }

Screen& get(ScreenId id) { return s_screens[static_cast<size_t>(id)]; }

Screen& at(size_t index) {
  return s_screens[index < s_count ? index : 0];
}

void assignLocation(ScreenId id, const Location& loc) {
  Screen& s = get(id);
  s.location = loc;
  s_needs_redraw[static_cast<size_t>(id)] = true;

  Preferences prefs;
  if (prefs.begin(kPrefsNamespace, false)) {
    persistScreen(prefs, s);
    prefs.end();
  }
  Serial.printf("screen %u location saved: %.6f, %.6f \"%s\"\n",
                static_cast<unsigned>(id), loc.lat, loc.lon, loc.title);
}

void setRangeIndex(ScreenId id, uint8_t range_index) {
  Screen& s = get(id);
  s.range_index =
      range_index < ui::radar::kRangePresetCount ? range_index : s.range_index;
  s_needs_redraw[static_cast<size_t>(id)] = true;

  Preferences prefs;
  if (prefs.begin(kPrefsNamespace, false)) {
    persistScreen(prefs, s);
    prefs.end();
  }
}

void markNeedsRedraw(ScreenId id) {
  s_needs_redraw[static_cast<size_t>(id)] = true;
}

bool consumeNeedsRedraw(ScreenId id) {
  const size_t i = static_cast<size_t>(id);
  const bool pending = s_needs_redraw[i];
  s_needs_redraw[i] = false;
  return pending;
}

void refreshDefaultLocations() {
  Preferences prefs;
  const bool opened = prefs.begin(kPrefsNamespace, false);
  for (size_t i = 0; i < s_count; ++i) {
    Screen& s = s_screens[i];
    if (s.location.kind != LocationKind::kDefault) {
      continue;
    }
    s.location = defaultLocation();
    s_needs_redraw[i] = true;
    if (opened) {
      persistScreen(prefs, s);
    }
  }
  if (opened) {
    prefs.end();
  }
}

void clearAll() {
  Preferences prefs;
  if (prefs.begin(kPrefsNamespace, false)) {
    prefs.clear();
    prefs.end();
  }
  const uint8_t legacy_range = ui::radar::loadLegacyRangeIndex();
  for (size_t i = 0; i < s_count; ++i) {
    seedScreen(&s_screens[i], legacy_range);
    s_needs_redraw[i] = true;
  }
}

}  // namespace screens
