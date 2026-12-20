#pragma once

#include <cstddef>
#include <cstdint>

#include "ui/radar_geometry.h"

namespace screens {

enum class ScreenId : uint8_t { kRound1 = 0, kRound2 = 1, kLarge = 2 };

constexpr size_t kMaxScreens = 3;

enum class LocationKind : uint8_t {
  /** The device location entered in the WiFi setup portal. */
  kDefault = 0,
  /** An airport from the bundled catalog. */
  kAirport = 1,
  /** "Your current location" resolved via IP geolocation at assignment time. */
  kCurrent = 2,
  /** Coordinates typed on the touchscreen, with an optional name. */
  kCustom = 3,
};

/** A place a screen watches. `title` empty ⇒ no title drawn on that screen. */
struct Location {
  LocationKind kind;
  double lat;
  double lon;
  char ident[5];
  /** "IDENT Name" for airports: 4 + 1 + the catalog's 26-char name + NUL. */
  char title[32];
};

/** One physical screen: identity, assigned location, range, fixed geometry. */
struct Screen {
  ScreenId id;
  Location location;
  uint8_t range_index;
  ui::radar::RadarGeometry geometry;
  /** Fetch area this screen reads (assigned by services::fetch::planAreas). */
  uint8_t area_index;
};

}  // namespace screens
