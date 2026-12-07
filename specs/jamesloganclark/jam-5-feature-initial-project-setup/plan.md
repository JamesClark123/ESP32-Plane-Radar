# Implementation Plan: Three-Screen Flight Tracker

**Branch**: `jamesloganclark/jam-5-feature-initial-project-setup` | **Date**: 2026-12-07 | **Spec**: [spec.md](./spec.md)

**Input**: Feature specification from `specs/jamesloganclark/jam-5-feature-initial-project-setup/spec.md`, plus the Linear JAM-5 ERD ("Initial ERD", Notion).

## Summary

Port the single-screen ESP32-C3 plane radar to the ERD's ESP32-S3 (N16R8) and drive three displays from it: two round GC9A01 radar screens plus one 3.5" ST7796S 480×320 touchscreen (FT6336U, I²C). Each screen renders an independent radar view of its own location; the large screen adds a LovyanGFX-drawn touch UI to browse a location catalog (bundled large-airports list + "Your current location" via IP geolocation) and assign locations and per-screen settings (range) to any screen. ADS-B data is fetched once per distinct location area per cycle from adsb.fi. Existing WiFi setup and radar look are preserved; the existing C3 env keeps building.

Technical approach: parameterize the existing globals (one `tft`, one location, one range, one frame sprite) into a per-screen context (`Screen`: gfx target, sprite, location, range). The renderer becomes geometry-driven (center/radius from the screen) instead of compile-time constants. A fetch scheduler owns per-area aircraft buffers that screens subscribe to by area.

## Technical Context

**Language/Version**: C++17 (gnu++17), Arduino framework on ESP-IDF (espressif32@6.5.0)

**Primary Dependencies**: LovyanGFX ^1.2.7 (panels GC9A01 ×2, ST7796 + Touch_FT5x06), WiFiManager ^2.0.17, ArduinoJson ^7.4.2

**Storage**: NVS via `Preferences` (per-screen location + range, units, runways); embedded VLW font; generated airports dataset compiled in

**Testing**: PlatformIO builds as the merge gate: `pio run -e s3` and `pio run -e supermini` must both compile clean. No on-target test infra exists in this repo; hardware validation steps are in quickstart.md. (The shared testing rules target the TS stack and have no C++ counterpart here.)

**Target Platform**: ESP32-S3-DevKitC-1 class board (Lonely Binary N16R8: 16 MB flash, 8 MB octal PSRAM, `qio_opi`); existing ESP32-C3 Super Mini env preserved

**Project Type**: Embedded firmware (PlatformIO, single application)

**Performance Goals**: All three screens redraw dead-reckoned aircraft at ~4 Hz; fetch cycle covers all distinct areas every 5 s at ≤1 req/s to adsb.fi; touch response <150 ms

**Constraints**: adsb.fi public API etiquette (1 req/s, one device); sprites in PSRAM (2×240×240 + 480×320 @16-bit ≈ 530 KB); ~10–13 GPIOs per ERD pin map; GPIO 33–37 (octal PSRAM), strapping pins avoided for peripherals

**Scale/Scope**: 3 screens, ≤64 aircraft per area, ≤3 fetch areas, ~1.2k airport catalog entries with names

## Constitution Check

`.specify/memory/constitution.md` is an unfilled template; the governing rules are `.claude/rules/shared/` (per `CLAUDE.md`, applying every rule that fits the C++/PlatformIO stack).

| Rule | Status |
|---|---|
| `coding-conventions.md`: files ≤400 lines (200–300 ideal); no nested function definitions; flat functions with named helpers | PASS (plan splits `radar_display.cpp` as part of the refactor; all new files sized under the cap) |
| `naming-and-layout.md`: kebab/snake file naming — repo convention is `snake_case.cpp/.h`, kept for consistency with existing tree | PASS |
| `git-conventions.md`: one commit per PR, amend + `--force-with-lease` | PASS (single squashed commit) |
| `pr-conventions.md`: stacked PRs, 400-line functional cap | VIOLATION — see Complexity Tracking |
| `testing-discipline.md`, `verification-before-merge.md`, tooling/env/React rules | N/A for this stack (no pnpm/TS workspace; no C++ test infra in repo). Verification = both PlatformIO envs build clean. |

**Post-design re-check**: unchanged; the single deviation remains the PR packaging one below.

## Project Structure

### Documentation (this feature)

```text
specs/jamesloganclark/jam-5-feature-initial-project-setup/
├── plan.md              # This file
├── research.md          # Phase 0 output
├── data-model.md        # Phase 1 output
├── quickstart.md        # Phase 1 output
├── contracts/           # Phase 1 output (module interface contracts)
└── tasks.md             # Phase 2 output (/speckit-tasks)
```

### Source Code (repository root)

```text
platformio.ini                        # + [env:s3] (qio_opi, 16MB, PSRAM flag)
partitions/plane_radar_s3_16mb.csv    # NEW: 16 MB partition table
include/
├── config.h                          # common config; includes per-board pin header
├── config_pins_c3.h                  # NEW: existing C3 pin map (moved out of config.h)
├── config_pins_s3.h                  # NEW: ERD S3 pin map (SPI, CS×3, BL, touch I²C)
├── hardware/
│   ├── lgfx_config.hpp               # C3 single-panel device (existing, trimmed)
│   ├── lgfx_s3_displays.hpp          # NEW: 2×GC9A01 + ST7796 + FT6336U on shared SPI
│   ├── display.h                     # displayInit(); screenGfx(i), screenCount()
│   └── display_font.h
├── screens/
│   ├── screen.h                      # NEW: Screen struct (id, kind, location, range, sprite)
│   └── screen_store.h                # NEW: NVS persistence + assignment API
├── services/
│   ├── adsb_client.h                 # refactored: per-area fetch + per-area snapshot
│   ├── fetch_area_plan.h             # NEW: screens → deduped fetch areas
│   ├── fetch_scheduler.h             # NEW: plan state, run fetch cycle
│   ├── geolocate.h                   # NEW: IP geolocation (current location)
│   ├── location_catalog.h            # NEW: browsable catalog (airports + current loc)
│   ├── radar_location.h              # kept: portal-entered device location
│   └── wifi_setup.h
├── ui/
│   ├── radar_geometry.h              # NEW: per-screen geometry (center, radius, size)
│   ├── radar_display.h               # render(Screen&) API
│   ├── radar_range.h                 # per-screen range (index per screen)
│   ├── radar_theme.h
│   ├── runway_overlay.h              # takes geometry + center location
│   ├── status_screens.h              # parameterized over gfx target
│   └── touch/
│       ├── touch_input.h             # NEW: FT6336U polling → tap/drag events
│       ├── touch_ui.h                # NEW: UI mode state machine (radar ⇄ browser/settings)
│       ├── location_list_view.h      # NEW: scrollable catalog list
│       └── screen_settings_view.h    # NEW: target-screen picker + range stepper
└── data/large_airports.h             # regenerated: + name field
src/
├── main.cpp                          # orchestrates screens, fetch task, touch loop
├── data/large_airports_data.cpp      # regenerated (names)
├── hardware/display.cpp              # multi-device init (S3) / single (C3)
├── screens/screen_store.cpp          # NEW
├── services/{adsb_client,fetch_area_plan,fetch_scheduler,geolocate,location_catalog,radar_location,wifi_setup}.cpp
└── ui/
    ├── radar_display.cpp             # split: radar_display.cpp + radar_aircraft.cpp + radar_grid.cpp
    ├── radar_range.cpp
    ├── runway_overlay.cpp
    ├── status_screens.cpp
    └── touch/{touch_input,touch_ui,location_list_view,screen_settings_view}.cpp
scripts/build_large_airports.py       # emit airport names
```

**Structure Decision**: Keep the existing `src/` + `include/` firmware layout and module namespaces (`services::`, `ui::`, `data::`), adding `screens/` for the per-screen model and `ui/touch/` for the touch UI. The C3 env remains buildable by keeping board-specific pins and display configs behind per-board headers selected by target macro.

## Complexity Tracking

| Violation | Why Needed | Simpler Alternative Rejected Because |
|-----------|------------|-------------------------------------|
| `pr-conventions.md` stacked-PR split (400-line functional cap) not followed: one draft PR carries the whole feature | The orchestrated task for JAM-5 explicitly mandates a single PR for the implement results when the repo has no committed `specs/` folder | Splitting into a compliant stack contradicts the direct task instruction; the deviation is declared in the PR description for reviewer approval per `linting.md`/`pr-conventions.md` escape hatch |
| ERD's "LVGL for richer UI" not adopted; touch UI is hand-drawn LovyanGFX | Owner confirmed (clarify session 2026-12-07): no new dependency, consistent look with existing hand-drawn UI, avoids mixing two rendering models on one panel | LVGL adds display/input driver glue, lv_conf, tick plumbing and RAM pressure for one list+settings UI |
