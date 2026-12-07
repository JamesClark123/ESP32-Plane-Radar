# Tasks: Three-Screen Flight Tracker

**Input**: Design documents from `specs/jamesloganclark/jam-5-feature-initial-project-setup/`

**Prerequisites**: plan.md, spec.md, research.md, data-model.md, contracts/module-contracts.md, quickstart.md

**Tests**: Not requested; this repo has no C++ test infra. The merge gate is both PlatformIO envs compiling clean (`pio run -e s3`, `pio run -e supermini`) plus the quickstart.md on-device scenarios.

**Organization**: Setup → Foundational (the multi-screen refactor everything depends on) → user stories in priority order (US1 P1, US2 P2, US4 P2, US3 P3) → Polish.

## Phase 1: Setup

- [x] T001 Add `[env:s3]` to `platformio.ini` (board `esp32-s3-devkitc-1`, `qio_opi`, 16MB flash, `-DBOARD_HAS_PSRAM`, same lib_deps/font embed) and create `partitions/plane_radar_s3_16mb.csv` per research.md R1
- [x] T002 Split board pin maps out of `include/config.h` into `include/config_pins_c3.h` (existing values) and `include/config_pins_s3.h` (ERD pin map: SCLK 12, MOSI 11, DC 9, RST 10, CS 4/5/6, BL 16, TP 7/8/15/17, BOOT 0), selected via `CONFIG_IDF_TARGET_ESP32S3` in `include/config.h`

## Phase 2: Foundational (blocking prerequisites)

- [x] T003 Create `include/hardware/lgfx_s3_displays.hpp`: three LGFX_Device classes (2× Panel_GC9A01, 1× Panel_ST7796 480×320 landscape) on shared SPI2_HOST (`bus_shared`, per-panel CS, `pin_rst = -1`) plus Touch_FT5x06 on I²C, per research.md R2/R3
- [x] T004 Rework `include/hardware/display.h` + `src/hardware/display.cpp` into the per-board seam from contracts: `displayInit()` (manual single RST pulse then init all panels; BL on), `screenCount()`, `screenGfx(i)`, `screenTouch(x,y)`; C3 build returns the single existing panel
- [x] T005 [P] Create `include/screens/screen.h` and `include/ui/radar_geometry.h`: `ScreenId`, `LocationKind`, `Location` (data-model.md Location.lat/lon validity, Location.ident char[5], Location.title char[28]), `Screen` (data-model.md Screen.range_index into `kRangePresets`), `RadarGeometry` (width/height, center, outer_radius, title_y)
- [x] T006 Create `include/screens/screen_store.h` + `src/screens/screen_store.cpp`: three Screen instances with geometry per panel, NVS persistence (data-model.md Persistence keys `s<N>.*`), first-boot migration from legacy `radar` lat/lon + range, `assignLocation()` / `setRangeIndex()` per contracts
- [x] T007 Refactor `src/ui/radar_display.cpp` into geometry-parameterized rendering split across `src/ui/radar_grid.cpp` (rings/crosshair/cardinals/scale), `src/ui/radar_aircraft.cpp` (dead-reckoning, symbols, tags), and `src/ui/radar_display.cpp` (per-screen sprite in PSRAM w/ rgb332→direct fallback, frame composition, bottom title strip from Screen.location.title); API `radarDisplayDraw(Screen&)` / `radarDisplayRefreshAircraft(Screen&)` in `include/ui/radar_display.h`; all center-location/range reads come from the Screen, not globals
- [x] T008 Parameterize `src/ui/runway_overlay.cpp` + `include/ui/runway_overlay.h` to take the RadarGeometry and center lat/lon (Screen.location) instead of `services::location` globals
- [x] T009 Extend `src/ui/radar_range.cpp` + `include/ui/radar_range.h`: range lookup by index for any screen (presets/units/runways stay global); keep existing single-screen cycle+persist path for C3
- [x] T010 Parameterize `src/ui/status_screens.cpp` + `include/ui/status_screens.h` over a gfx target and render boot/portal/connect status on every screen (portal instructions on the large screen)
- [x] T011 Refactor `src/services/adsb_client.cpp` + `include/services/adsb_client.h` to per-area buffers: `fetchArea(area, lat, lon, radius_km)` and `snapshotArea(area, ...)` (≤3 areas × data-model.md FetchArea.aircraft[64]), keeping the existing HTTPS/JSON parsing and mutex pattern
- [x] T012 Create `include/services/fetch_scheduler.h` + `src/services/fetch_scheduler.cpp`: `planAreas()` (containment dedupe per data-model.md FetchArea invariant), `runCycle()` (sequential fetches ≥1 s apart), `areaOf(screen)` per contracts
- [x] T013 Rewrite `src/main.cpp`: init screens/store/displays, fetch task running `services::fetch::runCycle()` on core 0, main loop reconnect handling unchanged, and `screens: N` serial marker

**Checkpoint**: `pio run -e s3` and `pio run -e supermini` compile; foundation ready for story phases.

## Phase 3: User Story 1 — Three live radar screens from one device (P1) 🎯 MVP

**Goal**: All three screens render independent live radar views from one S3.

**Independent Test**: quickstart.md scenario 2 (three radars live within 60 s, one fetch per distinct area per cycle).

- [x] T014 [US1] In `src/main.cpp`, render all screens round-robin at `kRadarRedrawIntervalMs` (4 Hz dead-reckoned refresh per screen, full draw on (re)connect), each from its own area snapshot
- [x] T015 [US1] Per-screen connection-loss behavior in `src/main.cpp` + `src/ui/status_screens.cpp`: on WiFi loss all screens show the existing disconnected status; on reconnect all resume (spec US1 scenario 3)
- [x] T016 [US1] Verify fetch etiquette in `src/services/fetch_scheduler.cpp`: `fetch: areas=N` serial marker, ≥1 s spacing, cycle period `kAdsbFetchIntervalMs` (SC-003, FR-012)

**Checkpoint**: US1 independently deliverable (three screens, default location everywhere).

## Phase 4: User Story 2 — A different airport or location on each screen (P2)

**Goal**: Per-screen locations with titles at the bottom; assignments survive restart.

**Independent Test**: quickstart.md scenarios 3 and 7 (distinct locations + titles; persistence across power-cycle) — assignments seeded via `screens::assignLocation` until US3 adds the touch UI.

- [x] T017 [P] [US2] Extend `scripts/build_large_airports.py` to emit a truncated ASCII name (data-model.md CatalogEntry.name, ≤26 chars) per airport and regenerate `include/data/large_airports.h` + `src/data/large_airports_data.cpp`
- [x] T018 [US2] Render the bottom title strip in `src/ui/radar_display.cpp`: draws Screen.location.title when non-empty, inside each panel's title_y region (FR-003; empty title → nothing drawn)
- [x] T019 [US2] Wire assignment flow end-to-end in `src/screens/screen_store.cpp` + `src/main.cpp`: `assignLocation`/`setRangeIndex` persist (`screen <id> location saved` marker), trigger `services::fetch::planAreas()` and a full redraw of the affected screen (FR-002/007)

**Checkpoint**: Screens can hold different persisted locations with titles.

## Phase 5: User Story 4 — Existing behavior preserved on new hardware (P2)

**Goal**: First-run WiFi setup and the familiar radar behaviors work unchanged; C3 build stays green.

**Independent Test**: quickstart.md scenarios 1 and 9.

- [x] T020 [US4] Keep `src/services/wifi_setup.cpp` portal flow working on the S3: BOOT button on `config_pins_s3.h` GPIO 0 (long-hold WiFi reset; range-cycle tap remains C3-only), portal fields still saving via `services::location` / `ui::radar` (FR-008)
- [x] T021 [US4] C3 regression pass: `supermini` env builds and behaves as today through the new seams (single Screen, legacy range tap, unchanged visuals) — touch/touch-UI and multi-screen code excluded from the C3 build (FR-009/010)

**Checkpoint**: Both boards work; S3 adds screens without changing the product's existing manners.

## Phase 6: User Story 3 — Browse and assign locations by touch (P3)

**Goal**: Touch UI on the large screen: browse catalog (current location + airports), assign to any screen, adjust per-screen range.

**Independent Test**: quickstart.md scenarios 4, 5, 6.

- [x] T022 [P] [US3] Create `include/ui/touch/touch_input.h` + `src/ui/touch/touch_input.cpp`: poll `screenTouch()`, debounce into tap / vertical-drag(scroll) events
- [x] T023 [P] [US3] Create `include/services/location_catalog.h` + `src/services/location_catalog.cpp`: entry 0 "Your current location", airports sorted nearest-first (`sortByDistanceFrom`), `toLocation()` building data-model.md Location (title `IDENT · Name`) per contracts
- [x] T024 [P] [US3] Create `include/services/geolocate.h` + `src/services/geolocate.cpp`: `currentLocation()` via `GET http://ip-api.com/json/?fields=status,lat,lon,city` with timeout + `geo:` serial markers (research.md R6; failure → false, FR-005)
- [x] T025 [US3] Create `include/ui/touch/location_list_view.h` + `src/ui/touch/location_list_view.cpp`: scrollable catalog list on the large screen's sprite (drag to scroll, tap to select, radar theme)
- [x] T026 [US3] Create `include/ui/touch/screen_settings_view.h` + `src/ui/touch/screen_settings_view.cpp`: target-screen picker (Round 1 / Round 2 / Large) and per-screen range stepper calling `screens::setRangeIndex` (FR-006)
- [x] T027 [US3] Create `include/ui/touch/touch_ui.h` + `src/ui/touch/touch_ui.cpp`: the data-model.md state machine (RADAR ⇄ MENU/LOCATION_LIST/TARGET_PICKER/SCREEN_SETTINGS, idle timeout, current-location failure message keeps previous location) and integrate in `src/main.cpp` so the radar loop skips the large screen while `ui::touch::loop()` owns it (FR-004/013)

**Checkpoint**: Full feature usable end-to-end by touch.

## Phase 7: Polish & Cross-Cutting Concerns

- [x] T028 Conventions pass: every touched/new file ≤400 lines, no nested function definitions, flat helpers (`.claude/rules/shared/coding-conventions.md`); behavior comments at heads of new modules
- [x] T029 [P] Update `README.md` with the S3 three-screen hardware (ERD wiring summary), `s3` env usage, and touch controls; keep `AGENTS.md`/`CLAUDE.md` identical if touched
- [x] T030 Final gate: `pio run -e s3` and `pio run -e supermini` clean; run comprehensive self code review and fix significant findings before opening the draft PR

## Dependencies

- Phase 1 → Phase 2 → all story phases.
- US1 (Phase 3) depends only on Foundational. US2 needs T017 (dataset) + US1's render loop. US4 can run parallel to US2 after Foundational. US3 depends on US2 (titles/assignment) and Foundational touch seam (T004).
- Polish last.

## Parallel examples

- T005 alongside T003/T004 (different files).
- Within US3: T022, T023, T024 in parallel; then T025/T026; then T027.
- T017 (dataset regen) parallel to T014–T016; T029 parallel to T028.

## Implementation strategy

MVP = Phases 1–3 (US1): three live screens on default location. Then US2 (per-screen locations + titles), US4 (compat pass), US3 (touch UI), Polish. Single draft PR at the end per the JAM-5 task instruction (deviation from stacked-PR rule recorded in plan.md Complexity Tracking).
