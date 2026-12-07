# Research: Three-Screen Flight Tracker

All Technical Context unknowns resolved. Decisions below follow the ERD ("Initial ERD", Notion) unless noted.

## R1. Target MCU and build environment

- **Decision**: New PlatformIO env `[env:s3]`: `board = esp32-s3-devkitc-1`, `board_build.arduino.memory_type = qio_opi`, `board_upload.flash_size = 16MB`, `-DBOARD_HAS_PSRAM`, new `partitions/plane_radar_s3_16mb.csv` (single large app + spiffs + coredump, scaled to 16 MB). Keep `[env:supermini]` untouched and building.
- **Rationale**: Straight from the ERD (Lonely Binary ESP32-S3 N16R8; `qio_opi` required for octal PSRAM detection; existing partition table targets 4 MB C3).
- **Alternatives considered**: Reusing the 4 MB table on 16 MB flash (wastes 12 MB, blocks future OTA); separate repo/branch for S3 (forks the codebase; rejected).

## R2. Three displays on one SPI bus (LovyanGFX)

- **Decision**: Three `lgfx::LGFX_Device` instances — 2× `Panel_GC9A01` (240×240) and 1× `Panel_ST7796` (480×320, rotated to landscape) — each with its own `Bus_SPI` config on `SPI2_HOST`, sharing SCLK 12 / MOSI 11 / DC 9, with per-panel CS (4, 5, 6). RST (GPIO 10) is managed manually once at boot (panel `pin_rst = -1`), then all panels are initialized, honoring the ERD's "shared RST → init all panels after a single reset". Large-display backlight on GPIO 16 (PWM-capable, driven full-on initially). `cfg.bus_shared = true` on each bus.
- **Rationale**: ERD pin map; LovyanGFX arbitrates shared-bus devices through CS and bus acquisition; MISO unused (-1) since the TF slot is out of scope.
- **Alternatives considered**: One device + CS bit-banging (breaks LovyanGFX transaction model); RGB-parallel panels (ERD rules out — too many pins).

## R3. Touch controller

- **Decision**: `lgfx::Touch_FT5x06` (FT6336U-compatible per ERD) attached to the ST7796 device: I²C SDA 7 / SCL 8, INT 15, RST 17; coordinates rotated with the panel. A thin `ui::touch` layer converts raw points into tap / drag(scroll) events.
- **Revised in PR review**: a small task samples the panel every 12 ms and latches gestures, so quick taps register while the loop is rendering. Gestures are accepted only while the touch UI is pumped (Wi-Fi up). A touch on a status or portal screen is dropped rather than replayed over the radar later.
- **Rationale**: ERD selects FT6336U over I²C; LovyanGFX ships the compatible driver and handles rotation mapping.
- **Alternatives considered**: Dedicated FT6336U library (another dependency for no gain).

## R4. Frame buffers

- **Decision**: Per-screen `LGFX_Sprite` at 16-bit RGB565 allocated in PSRAM (`setPsram(true)`): 2× 240×240 (≈113 KB each) + 1× 480×320 (≈300 KB). On allocation failure, fall back to the existing rgb332 internal-RAM sprite path, then direct-to-panel.
- **Rationale**: ERD: "use sprites in PSRAM and partial updates"; 8 MB PSRAM makes full-frame 16-bit buffers trivial, removing the C3-era rgb332 compromise on the S3 while keeping the C3 path intact.
- **Alternatives considered**: rgb332 everywhere (saves PSRAM nobody needs; worse color); partial-region redraws (complexity without need at 4 Hz).
- **Revised in PR review**: pushing all three full frames per 250 ms tick (~537 KB, ~107 ms of SPI at 40 MHz) blocked touch/BOOT/Wi-Fi servicing. The S3 now caches each screen's static layer (grid, runways, labels, title) in a second PSRAM sprite, rebuilt only when location/range/units change; ticks copy it, draw aircraft (confined to the radar square), and push only that square (294×294 on the large panel). The loop renders one screen per pass, round-robin. PSRAM use roughly doubles to ~1.1 MB of 8 MB.

## R5. Touch UI toolkit

- **Decision**: Hand-drawn LovyanGFX UI (list view, buttons, range stepper) — no LVGL. **Owner-confirmed decision (session 2026-12-07), deviating from the ERD's "LVGL for richer UI" note**; recorded in plan Complexity Tracking.
- **Rationale**: No new dependency; visual consistency with the existing hand-drawn radar; avoids LVGL display/input glue and two rendering models on one panel.
- **Alternatives considered**: LVGL (rejected above).

## R6. "Your current location"

- **Decision**: IP-based geolocation, resolved on demand when the user picks "Your current location": `GET http://ip-api.com/json/?fields=status,lat,lon,city` (plain HTTP, free tier, no key; ~45 req/min limit is irrelevant at our rate). The resolved coordinates are stored on the assigned screen with title "Current location" (city name when provided). On failure the UI reports it and the screen keeps its previous location. Spec clarification 2026-12-07.
- **Rationale**: User chose auto-detect over portal-entered location; ip-api.com is keyless and JSON-simple; coordinates are not sensitive secrets, and the free tier is HTTP-only.
- **Revised in PR review**: the lookup runs on a one-shot background task (the UI shows "Locating..." with an 8 s deadline while the radars keep animating). Because plain HTTP is spoofable on-path, the body is capped at 512 bytes, parsed with a field filter, and range/charset checked; the README documents the HTTP-only and non-commercial-use limits.
- **Alternatives considered**: Portal-entered location (user rejected); ipinfo.io / ipapi.co (require tokens or have stricter free limits); GPS hardware (out of scope).

## R7. Aircraft data fetching for three screens

- **Decision**: A fetch scheduler computes one **area** (center + radius = screen's fetch radius) per screen, deduplicates areas whose center/radius are covered by an already-selected area, and fetches each distinct area sequentially in one cycle (existing `kAdsbFetchIntervalMs = 5000` cycle, ≥1 s spacing between requests to respect adsb.fi's 1 req/s etiquette). `services::adsb` keeps per-area buffers (up to 3 on the S3, 1 on the C3) of ≤64 aircraft each, published under the existing mutex; each screen snapshots its area's buffer. On a re-plan, buffers are carried to the new slots by identity (same center, or nested circles) instead of cleared, so unchanged screens never blank; a changed plan wakes the fetch task immediately, and spacing is kept across cycles. Each cycle fetches the least recently requested area first, so a newly assigned place fills in with the first request; a cycle started by a re-plan skips areas already requested within the interval. Areas are matched across a re-plan by identity, not slot index: each area keeps its own generation and last-request time even when it moves to another slot, so a re-plan never refetches an unchanged area early and drops an in-flight result only when its area left the plan. Spec clarification 2026-12-07 (per-area fetches).
- **Rationale**: Works for any location spread (adsb.fi caps query radius ~250 NM); bounded RAM; still a single polite consumer.
- **Alternatives considered**: Single covering fetch (fails when locations are far apart; unbounded aircraft counts); per-screen independent polling (3× request rate, redundant when screens share a location).

## R8. Location catalog

- **Decision**: Extend `scripts/build_large_airports.py` to also emit a truncated airport name (ASCII, ≤26 chars) per airport in the generated dataset (~1166 entries; ≈30 KB extra flash on a 16 MB part). The catalog service exposes: entry 0 = "Your current location", then airports sorted by distance from the device's location (portal-entered / last known), rendered as `NAME (IDENT)`. The screen's title shown at the bottom of each radar view is the airport ident + short name (or "Current location").
- **Rationale**: PRD requires a prefilled list from free online sources (OurAirports is the existing, already-wired free source) and a title per location; distance sort makes a 1.2k-entry list browsable on a 480×320 touch list.
- **Alternatives considered**: Runtime download of the catalog (startup fragility, parsing 7 MB CSV on-device); text search UI (keyboard on 3.5" screen — heavier than needed for v1).

## R9. Per-screen model and persistence

- **Decision**: `Screen` = { id (round1, round2, large), location {kind: portal-default | airport | current-loc, lat, lon, title, ident}, range index }. Persisted in NVS namespace `screens` with per-screen keys; loaded at boot with migration from the existing single-screen keys (`radar` lat/lon + range) as the default for all three screens on first S3 boot.
- **Rationale**: FR-002/003/007; reuses the proven `Preferences` pattern (`radar_location.cpp`, `radar_range.cpp`).
- **Alternatives considered**: JSON blob in SPIFFS (more code, no benefit at this size).

## R10. Preserving existing behavior / C3 build

- **Decision**: Keep WiFiManager portal flow, status screens, runway overlay, dead-reckoning, range presets and theme untouched in behavior. Status/boot screens render on all screens (large screen hosts portal instructions). Board differences isolated in `config_pins_c3.h` / `config_pins_s3.h` (selected via `CONFIG_IDF_TARGET_ESP32S3`), `lgfx_config.hpp` (C3) / `lgfx_s3_displays.hpp` (S3), and a small `hardware/display.cpp` seam exposing `screenCount()` / `screenGfx(i)`. The BOOT button (GPIO 0 on S3, GPIO 9 on C3) keeps the long-hold WiFi-reset behavior; its range-cycling tap stays on C3, while the S3 adjusts range via touch (FR-006).
- **Rationale**: FR-008/009/010 and the spec's "preserve existing behavior" story; a single codebase with per-board seams is how the repo already isolates board config (`config.h`).
- **Alternatives considered**: Dropping the C3 env (breaks existing users for no reason); runtime board detection (impossible pre-boot, pointless).

## R11. Renderer refactor

- **Decision**: Replace the compile-time geometry constants (`radar::kSize`, `kCenterX/Y`, `kGridOuterRadius`) with a `RadarGeometry` struct carried per screen (size, center, outer radius, label metrics scale), and replace the module-static frame sprite and the global center location with the screen's own sprite and location. `radar_display.cpp` (750 lines, already over the 400 cap) is split along its existing seams: grid (`radar_grid.cpp`), aircraft (`radar_aircraft.cpp`), and the per-screen composition/orchestration (`radar_display.cpp`). The large screen renders the same radar view centered in its 480×320 frame with the location title at the bottom (all screens get the bottom title per FR-003).
- **Rationale**: The current code is single-display by construction (globals + constants); geometry-parameterization is the minimal change that makes one renderer serve 240×240 and 480×320. The split is mandated by `coding-conventions.md` when touching an over-cap file.
- **Alternatives considered**: Duplicate renderer per panel size (double maintenance, immediate drift).
