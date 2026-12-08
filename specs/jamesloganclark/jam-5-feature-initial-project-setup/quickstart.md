# Quickstart: Three-Screen Flight Tracker

Validation guide for the feature. Design details: [plan.md](./plan.md), [data-model.md](./data-model.md), [contracts/module-contracts.md](./contracts/module-contracts.md).

## Prerequisites

- PlatformIO Core (`pio`) installed
- Hardware (for on-device validation): Lonely Binary ESP32-S3 N16R8 (IPEX antenna attached), 2× GC9A01 round displays, Waveshare 3.5" ST7796S+FT6336U touchscreen, wired per the ERD pin map (SCLK 12, MOSI 11, DC 9, RST 10, CS 4/5/6, BL 16, TP SDA 7 / SCL 8 / INT 15 / RST 17)

## Build verification (merge gate)

```bash
pio run -e s3          # new three-screen target — must compile clean
pio run -e supermini   # existing C3 target — must stay green
```

## Flash & monitor

```bash
pio run -e s3 -t upload
pio device monitor -b 115200
```

## On-device validation scenarios

1. **First boot / WiFi setup preserved (US4, FR-008)**: boot with no stored credentials → portal screens appear; join `PlaneRadar-Setup`, configure WiFi + location at `http://192.168.4.1` → device connects and all screens come up. Expected: same user-facing steps as the single-screen product.
2. **Three live radars (US1, SC-001)**: with WiFi configured, all three screens show radar views with live aircraft within 60 s of power-on; aircraft move smoothly (4 Hz dead-reckoning); serial log shows one fetch per distinct area per 5 s cycle, requests ≥1 s apart.
3. **Per-screen locations + titles (US2, FR-002/003)**: assign different airports to the two round screens via touch; each shows its own traffic and its title at the bottom (`IDENT` on the round screens, `IDENT Name` on the large one); screen with the portal-default location shows no title.
4. **Touch assignment (US3, FR-004/005)**: tap the large screen → menu → "Set location" → list shows "Your current location" first, then airports nearest-first; pick one, pick a target screen → that screen switches and persists. Dismissing the list changes nothing.
5. **Current location (FR-005)**: pick "Your current location" with internet up → screen centers on IP-geolocated position titled "Current location"/city. With the geolocation host blocked → message shown, previous location kept.
6. **Per-screen range by touch (FR-006)**: menu → "Settings" → pick a screen → step range; the screen's rings/scale update and the choice persists.
7. **Restart persistence (FR-007, SC-005)**: power-cycle; all assignments and ranges return.
8. **Connection loss (US1 scenario 3)**: kill WiFi; screens show the existing disconnected status behavior; restore WiFi; radars resume without reboot.
9. **C3 regression (FR-009/010)**: flash `supermini` on the original hardware; behavior unchanged (BOOT tap cycles range, portal flow intact).

## Expected serial markers

- `Plane Radar` banner, `screens: 3`
- `fetch: areas=N` per cycle (N = distinct areas), one `adsb GET` per area
- `screen <id> location saved: ...` on assignment
- `geo: lat=.. lon=.. city=..` or `geo: failed` for current-location lookups
