# Plane Radar

<img width="800" height="450" alt="plane-radar" src="https://github.com/user-attachments/assets/716d0992-dab8-47ba-8f1a-2aec7f607419" />

**3D printed case (STL + assembly):** [MakerWorld](https://makerworld.com/en/models/2872376-esp32-plane-radar-live-ads-b-on-a-round-display#profileId-3207083) · **Firmware:** [Releases](https://github.com/MatixYo/ESP32-Plane-Radar/releases)

Firmware for an **ESP32-C3 Super Mini** and a **1.28″ round GC9A01** display (240×240). Shows a circular **ADS-B radar** around your configured location, with **WiFiManager** for first-time setup.

A second build target, the **three-screen ESP32-S3 variant**, drives **two round GC9A01 screens plus a 3.5″ ST7796S touchscreen** from one controller — see [Three-screen ESP32-S3 variant](#three-screen-esp32-s3-variant).

## What it does

1. **Wi‑Fi setup** (if needed) — captive portal on AP **`PlaneRadar-Setup`**
2. **Radar** — live aircraft from [adsb.fi](https://opendata.adsb.fi/) on a sonar-style grid

After Wi‑Fi is saved, the device reconnects automatically; the radar runs in the main loop with periodic ADS-B updates (~5 s).

## Three-screen ESP32-S3 variant

PlatformIO env **`s3`** targets a **Lonely Binary ESP32-S3 N16R8** (16 MB flash, 8 MB PSRAM, DevKitC-1 layout; attach the IPEX antenna) driving three displays on one shared SPI bus:

- 2× **1.28″ round GC9A01** (240×240) radar screens
- 1× **Waveshare 3.5″ ST7796S** 480×320 IPS with **FT6336U** capacitive touch (I²C)

Each screen shows live aircraft around **its own airport or location**, with the location's title at the bottom of the screen. The large screen is a third radar view and hosts the **touch UI**:

| Touch | Effect |
|-------|--------|
| **Tap the large screen** | Open the menu |
| **Set location** | Browse airports (nearest first, prefilled from OurAirports), **"Your current location"** (IP geolocation) or **"Enter coordinates"**, then assign to any of the three screens. Drag to scroll; drag or tap the strip on the right edge to jump through the whole list |
| **Search** (top of the airport list) | Tap the search bar and type on the on-screen keyboard; **Done** keeps only airports whose code or name contains every word you typed (`SEA`, `SAN FRAN`). Punctuation is ignored, so `OHARE` finds O'Hare and `ST JOHNS` finds St. John's. **X** clears the search |
| **Enter coordinates** | Type a latitude and longitude in decimal degrees (e.g. `47.4502`, `-122.3088`) and an optional name, then pick a screen. The screen is titled with the name, or with the coordinates if you leave it empty (the round panels then show `PIN`). Spaces around a value or name are ignored |
| **Settings** | Per-screen radar range stepper |
| **< Back** | Up one level (the list keeps its scroll position) |

The on-screen keyboard (search, coordinates and names) types uppercase letters, digits, `-`, `.` and spaces, so multi-word searches like `SAN FRAN` and names like `MY HOUSE` work.

"Your current location" uses [ip-api.com](https://ip-api.com)'s free endpoint. It is **HTTP only**, so anyone on the network path (a hostile Wi‑Fi network, a captive portal) can change the answer; the worst outcome is a radar pointed at the wrong place, and you can re-pick the location. The response is size-capped and validated. ip-api's free tier is for **non-commercial use** and allows 45 requests/minute; the device makes one request per pick.

Assignments (including typed-in coordinates) and per-screen ranges persist across reboots (`screens` NVS namespace). Aircraft are fetched once per distinct location area per ~5 s cycle (requests ≥1 s apart), so the device stays a single polite consumer of adsb.fi. A new assignment is fetched right away, and screens whose location didn't change keep showing their aircraft meanwhile. First-time Wi‑Fi setup is unchanged; the BOOT button keeps the 3 s credential-reset hold (range taps are the C3 build's control — on the S3, range is set by touch).

### Wiring (ESP32-S3, shared SPI bus)

| Signal | GPIO | Notes |
|--------|------|-------|
| SCLK | **12** | shared by all displays |
| MOSI | **11** | shared |
| DC | **9** | shared |
| RST | **10** | one line to all displays |
| CS — round 1 / round 2 / large | **4 / 5 / 6** | one per display |
| Large backlight (LCD_BL) | **16** | driven on |
| Touch SDA / SCL / INT / RST | **7 / 8 / 15 / 17** | FT6336U I²C |
| BOOT (user) | **0** | DevKitC BOOT switch |

Round modules' **SCL/SDA are SPI clock/data**, not I²C. Power the large display's VCC from 5V (onboard regulator). GPIO 33–37 are used by the octal PSRAM (SPIIO4–7 + DQS) — leave them unconnected.

### Build (S3)

```bash
pio run -e s3 -t upload
pio device monitor
```

Partition table: `partitions/plane_radar_s3_16mb.csv`; `qio_opi` memory type is required for the PSRAM.

## Controls (BOOT, GPIO 9, active LOW)

| Action | Effect |
|--------|--------|
| **Short tap** | Cycle range preset (5 → 10 → 15 → 25 km); saved to flash |
| **Hold 3 s** | Clear Wi‑Fi, location, and units; reboot into setup portal |

During setup you can also hold BOOT at power-on to force a credential reset (same as the long press).

## Wi‑Fi setup portal

**First-time setup** (no saved Wi‑Fi):

1. Connect to **`PlaneRadar-Setup`**
2. Open **`http://plane-radar.local`** (preferred) or **`http://192.168.4.1`** — both are shown on the yellow setup screen; captive portal may open automatically
3. Set home Wi‑Fi, then save

**Reconfigure anytime** (after the device is on your network):

1. Open **`http://plane-radar.local`** or **`http://<device-ip>`** (e.g. from your router or serial log at boot)
2. Change Wi‑Fi, location, units, or runway overlay; save

The same portal runs on the setup AP and on the device’s LAN IP while connected to Wi‑Fi. mDNS hostname is `plane-radar` → **plane-radar.local** (`kPortalHostname` in `config.h`). Some clients resolve `.local` slowly; use the IP if needed.

**Custom fields** (stored in NVS):

| Field | Purpose |
|-------|---------|
| **Latitude / Longitude** | Radar center and ADS-B query position (defaults in `config.h` until set) |
| **Display distances in miles** | Ring scale label in **mi** instead of **km** (e.g. `6mi` vs `10km`) |
| **Show airport runways** | Major-airport runway overlay on the radar (off to hide) |

After a reset, the device reboots and shows the setup screen immediately (no “Connecting” loop on stale credentials).

## Radar display

### Grid

- Dark blue background, subdued green rings and crosshairs
- White **N / S / E / W** at the bezel; range label on the **east** spoke (ring 3 = ¾ of outer radius)
- White center dot

Layout and colors: `include/ui/radar_theme.h`.

### Range presets

| Ring 3 label | Outer radius (aircraft scale) |
|------------|-------------------------------|
| 5 km / 3 mi | ~6.7 km |
| 10 km / 6 mi | ~13.3 km (default) |
| 15 km / 9 mi | ~20 km |
| 25 km / 16 mi | ~33.3 km |

Preset and miles/km choice persist across reboot (`planeradar` NVS namespace).

### Runways

- Major airports from OurAirports (`large_airport`); all open runway strips in range (helipads excluded)
- Teal runway lines with one ICAO label per airport (e.g. `KJFK`); toggle in the Wi‑Fi setup portal
- Update the embedded list: `python3 scripts/build_large_airports.py`

### Aircraft

- **Inside the outer ring** — red heading triangle, magenta speed vector (clipped at the ring), callsign / type / altitude tags
- **Outside the ring** (still within ADS-B fetch) — small **red dot on the screen rim** at the correct bearing (direction cue; not distance-accurate past the ring)
- **Tags** — placed toward the **center**: west (left) → tag on the **right** of the symbol; east (right) → tag on the **left**

As range decreases (or aircraft approach), targets move inward; beyond-ring dots become full symbols when they cross the outer ring.

### ADS-B

- Source: `https://opendata.adsb.fi/api/v3/`
- Fetch radius: `ui::radar::fetchRadiusKm()` — scales with the active preset to roughly the screen edge (so rim dots have data)
- Poll interval: `kAdsbFetchIntervalMs` (5 s) in `config.h`
- Ground aircraft hidden by default (`kAdsbShowGroundAircraft`)

## Configuration

Edit **`include/config.h`** for hardware and behavior:

| Area | Keys / notes |
|------|----------------|
| Portal | `kPortalApName`, `kPortalIp`, `kPortalHostname` / `kPortalHostUrl` (mDNS; needs `-DWM_MDNS` in `platformio.ini`) |
| Wi‑Fi timing | connect attempts, reconnect grace, portal timeout (`0` = no timeout) |
| BOOT | `kBootPin`, `kBootResetHoldMs`, `kBootTapMinMs` |
| Display SPI | pins, `kDisplayInvert`, `kDisplayRgbOrder`, `kDisplaySpiWriteHz` |
| Default location | `kDefaultRadarLat`, `kDefaultRadarLon` (until portal overrides) |
| ADS-B | `kAdsbFetchIntervalMs`, `kAdsbShowGroundAircraft` |

Range presets: `include/ui/radar_range.h` (`kRangePresets`).

## Project layout

```
include/
  config.h
  hardware/
    lgfx_config.hpp
    display.h
    display_font.h
  data/
    large_airports.h
  ui/
    radar_theme.h
    radar_range.h
    radar_display.h
    runway_overlay.h
    status_screens.h
  services/
    wifi_setup.h
    radar_location.h
    adsb_client.h
data/
  ui_font.vlw              — embedded smooth UI font (Noto Sans Bold)
scripts/
  build_large_airports.py
src/
  main.cpp
  data/
    large_airports_data.cpp
  hardware/
  ui/
  services/
```

## Wiring (GC9A01 ↔ ESP32-C3 Super Mini)

| Display | ESP32-C3 |
|---------|----------|
| VCC | 3V3 |
| GND | GND |
| RST | GPIO **0** |
| CS | GPIO **1** |
| DC | GPIO **10** |
| SDA (MOSI) | GPIO **3** |
| SCL (SCLK) | GPIO **4** |
| BOOT (user) | GPIO **9** |

## Build

```bash
pio run -t upload
pio device monitor
```

- PlatformIO env: **`supermini`**
- Serial: **115200** baud
- USB CDC on boot enabled in `platformio.ini` for the Super Mini

### Web-flashable release image

Single `.bin` for [esptool-js](https://espressif.github.io/esptool-js/) and similar tools (ESP32-C3, 4 MB, flash at **0x0**):

```bash
chmod +x scripts/merge-firmware.sh   # once
./scripts/merge-firmware.sh
```

Writes `release/plane-radar-merged.bin`. Skip rebuild if firmware is already built:

```bash
./scripts/merge-firmware.sh --no-build
```

Or via PlatformIO only (output: `.pio/build/supermini/firmware-merged.bin`):

```bash
pio run -e supermini
pio run -t merge -e supermini
```

Put the board in download mode (hold **BOOT**, tap **RESET**), then flash with Chrome/Edge over USB.

### CI and releases (GitHub Actions)

| Workflow | When | Output |
|----------|------|--------|
| [Build](.github/workflows/build.yml) | Push to `main`, any PR | Host unit tests (`pio test -e native`, own job) and artifact `plane-radar-supermini` (merged + split `.bin` files, ~90 days) |
| [Release](.github/workflows/release.yml) | Git tag `v*` (e.g. `v1.0.0`) | Host unit tests, then GitHub Release asset `plane-radar-v1.0.0.bin` + `.sha256` |

On a fork, GitHub keeps workflows off until you enable them on the repository's **Actions** tab.

To ship a version users can download:

```bash
git tag v1.0.0
git push origin v1.0.0
```

The release workflow builds firmware in CI and attaches the merged image to the release. Download from **Releases** on GitHub, then flash at **0x0** (ESP32-C3, 4 MB).

## Unit tests

The pure parsing, matching and search-query code (`services/airport_search`, `services/coordinate_input`, `services/location_catalog`) has host-side Unity tests that need no board:

```bash
pio test -e native
```

The `-e native` is required. `pio run` (and Upload in VS Code) builds only the `supermini` and `s3` boards (`default_envs` in `platformio.ini`), and those boards set `test_ignore = *`, so a bare `pio test` (or the **Default → Advanced → Test** task in VS Code) runs no tests. Use the **native → Advanced → Test** task instead.

`native` builds with the host's own C++17 compiler (`gcc`/`g++` or `clang` on `PATH`). Unlike the ESP32 toolchains, PlatformIO doesn't download one. Install it first if needed: `build-essential` on Debian/Ubuntu, the Xcode command-line tools on macOS (`xcode-select --install`), or MinGW-w64/MSYS2 on Windows.

CI runs `pio test -e native` in its own job, next to the firmware build, so a failing test doesn't hide whether the firmware still compiles. The Release workflow runs the tests too and won't publish if they fail.

## Dependencies

- [LovyanGFX](https://github.com/lovyan03/LovyanGFX)
- [WiFiManager](https://github.com/tzapu/WiFiManager)
- [ArduinoJson](https://github.com/bblanchon/ArduinoJson)
