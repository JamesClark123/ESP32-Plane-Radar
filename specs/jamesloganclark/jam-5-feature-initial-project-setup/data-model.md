# Data Model: Three-Screen Flight Tracker

## Entities

### ScreenId

Enumeration of the three physical screens: `kRound1`, `kRound2`, `kLarge`. `kScreenCount = 3`.

### Location

A place a screen watches.

| Field | Type | Notes |
|---|---|---|
| kind | enum `LocationKind` | `kDefault` (portal-entered device location), `kAirport`, `kCurrent` (IP-geolocated) |
| lat, lon | double | Valid: lat ∈ [−90, 90], lon ∈ [−180, 180] |
| ident | char[5] | ICAO ident for `kAirport`; empty otherwise |
| title | char[32] | Shown at the bottom of the screen; empty = no title drawn (FR-003). Airport: `IDENT Name` (name ≤26 chars, cut on a word boundary). Current: city, or `Current location` (ident `HERE` for the round panels) |

Transitions: `kDefault → kAirport/kCurrent` via touch assignment; any → any. `kCurrent` resolves lat/lon at assignment time (not per fetch); failure keeps prior Location (spec edge case).

### Screen

| Field | Type | Notes |
|---|---|---|
| id | ScreenId | identity |
| location | Location | per-screen (FR-002) |
| range_index | uint8 | index into `ui::radar::kRangePresets` (FR-006) |
| geometry | RadarGeometry | size, center, outer radius — fixed per panel |
| area_index | uint8 | fetch area this screen reads (computed each cycle) |

### RadarGeometry

| Field | Type | Notes |
|---|---|---|
| width, height | int16 | 240×240 (round), 480×320 (large) |
| center_x, center_y | int16 | panel center |
| outer_radius | int16 | grid outer ring radius (round: 119-ish as today; large: fits height with title strip) |
| title_y | int16 | baseline for the bottom title strip |

### FetchArea

Deduplicated query to adsb.fi for one cycle.

| Field | Type | Notes |
|---|---|---|
| lat, lon | double | area center |
| radius_km | float | max fetch radius of the screens mapped to it |
| aircraft | Aircraft[64] | published under mutex |
| count | size_t | |
| last_update_ms | unsigned long | dead-reckoning base |

Invariant: `area_count ≤ 3`; every screen maps to exactly one area; a screen maps to area A when its (center, fetch radius) circle is contained in A's circle (dedupe rule, FR-012).

### CatalogEntry

| Field | Type | Notes |
|---|---|---|
| kind | LocationKind | `kCurrent` for entry 0, else `kAirport` |
| ident | char[5] | ICAO |
| name | char[27] | truncated ASCII airport name (generated dataset) |
| lat_e7, lon_e7 | int32 | fixed-point coordinates (existing format) |

Catalog = `[current-location]` + airports sorted by distance from the device location at browse time.

### Aircraft (existing, unchanged)

`services::adsb::Aircraft`: lat, lon, nose_deg, track_deg, gs_knots, pos_age_ms, callsign, type, alt.

## Persistence (NVS)

Namespace `screens`, written on every assignment/settings change; loaded at boot (FR-007).

| Key | Type | Content |
|---|---|---|
| `s<N>.kind` | uchar | LocationKind |
| `s<N>.lat` / `s<N>.lon` | double | coordinates |
| `s<N>.ident` | string | ICAO ident ("" unless airport) |
| `s<N>.title` | string | display title |
| `s<N>.range` | uchar | range preset index |

First boot migration: when namespace `screens` is empty, seed all three screens from the legacy single-screen state (`radar` lat/lon namespace + existing range key), kind `kDefault`, empty title.

Existing namespaces (`radar` location, range/units, WiFi credentials) are preserved untouched (FR-008).

## UI state machine (large screen)

```
RADAR ──tap──▶ MENU ──"Set location"──▶ LOCATION_LIST ──pick airport──▶ TARGET_PICKER ──pick screen──▶ RADAR
   ▲             │                        └─"current"─▶ LOCATING ──found──┘
   │             │──"Settings"────────▶ SCREEN_SETTINGS (pick screen → range stepper) ──done──▶ RADAR
   └──menu Back/Close, or idle timeout from any state (keeps current assignments; FR-013, US3 scenario 3)
```

- "< Back" goes up one level everywhere (list → menu, picker → list with its scroll position kept, range → screen pick → menu).
- `LOCATION_LIST`: scroll by drag; a strip on the right edge jumps through the whole list; tap row to select.
- `LOCATING`: entry 0 = "Your current location" resolves via a background geolocation lookup (radars keep animating); tap cancels; failure or an 8 s deadline shows a message and returns to the list.
- `TARGET_PICKER`: three buttons (Round 1, Round 2, Large).
- `SCREEN_SETTINGS`: per-screen range stepper cycling `kRangePresets` (persisted immediately).
- Idle timeout returns to RADAR.
