# Module Contracts: Three-Screen Flight Tracker

Internal firmware module boundaries (the project exposes no external API; its "contracts" are the headers below plus the two external HTTP dependencies).

## hardware/display (per-board seam)

```cpp
void displayInit();                 // resets once, inits all panels (S3) / one (C3)
size_t screenCount();               // 3 on S3, 1 on C3
lgfx::LGFX_Device& screenGfx(size_t screen);   // panel device for a screen
bool screenTouch(int16_t* x, int16_t* y);      // large-screen touch point (S3 only; false on C3/no touch)
```

## screens/screen_store

```cpp
namespace screens {
void init();                                    // load NVS (with legacy migration)
Screen& get(ScreenId id);
void assignLocation(ScreenId id, const Location& loc);   // persists
void setRangeIndex(ScreenId id, uint8_t index);          // persists
}
```

## services/fetch_scheduler

```cpp
namespace services::fetch {
void startTask();          // background fetch task: runCycle(), then sleep the cycle (woken early by a re-plan)
void planAreas();          // map screens → deduped areas (≤3); call when assignments/ranges change.
                           // Unchanged places keep their aircraft (buffers carried to the new slots).
void runCycle(bool after_replan);  // fetch each distinct area once, least recently requested first
                           // (a new place goes first), ≥1 s between requests (also across cycles).
                           // after_replan: skip areas already requested this interval.
}
```

## services/fetch_area_plan

```cpp
namespace services::fetch {
size_t buildAreas(Area* areas);  // screens → deduped areas in screen order; sets each screen's area_index
}
```

## services/adsb (refactored)

```cpp
namespace services::adsb {
void init();
bool fetchArea(uint8_t area, uint32_t generation, double lat, double lon,
               float radius_km);  // HTTP GET + publish to the slot now holding `generation`
                                  // (dropped only if that area left the plan)
void remapAreas(const int8_t* sources, size_t count,
                const uint32_t* slot_generations);  // carry buffers to a new plan; an area that
                                                    // stays keeps its generation, even if it moves slot
size_t snapshotArea(uint8_t area, Aircraft* out, size_t max_out,
                    unsigned long* out_last_update_ms);
}
```

## services/geolocate

```cpp
namespace services::geo {
// Non-blocking: the lookup runs on a one-shot background task.
bool startLookup();                        // joins a lookup still running
LookupStatus pollLookup(GeoResult* out);   // kPending / kDone / kFailed (reported once) / kIdle
void abandonLookup();                      // UI deadline or Back: drop the answer
}
```

External contract: `GET http://ip-api.com/json/?fields=status,lat,lon,city` →
`{"status":"success","lat":52.37,"lon":4.90,"city":"Amsterdam"}`; any non-success status/parse error ⇒ failure. Plain HTTP (spoofable on-path; impact limited to where a radar points), so the body is capped at 512 bytes, parsed with a field filter, and range/charset checked.

## services/location_catalog

```cpp
namespace services::catalog {
size_t count();                                  // 1 + airport count
void entryLabel(size_t i, char* out, size_t out_len);  // i==0 ⇒ "Your current location"
void sortByDistanceFrom(double lat, double lon); // orders airport entries (entry 0 fixed)
bool airportLocation(size_t i, Location* out);   // airport entries ("IDENT Name" title)
Location currentLocationFrom(const geo::GeoResult& r);  // entry 0, once geolocation answered
}
```

## ui/radar_display (geometry-parameterized)

```cpp
namespace ui {
void radarDisplayDraw(Screen& s);              // full frame: grid + runways + aircraft + title, pushed whole
void radarDisplayRefreshAircraft(Screen& s);   // 4 Hz dead-reckoned refresh: cached static layer (S3),
                                               // only the radar square pushed
}
```

Rendering contract (FR-003, FR-009): identical visual language to the existing single-screen app (theme, rings, cardinal labels, scale label, runway overlay, aircraft symbols/tags); plus a bottom title strip showing `Screen.location.title` when non-empty. Round panels show the compact form (airport ident, else the title), abbreviated to fit the bezel chord ("Amster."). The main loop renders one queued screen per pass (round-robin) so touch, BOOT and Wi-Fi are serviced between panel pushes.

## ui/touch (large screen only)

```cpp
namespace ui::touch {
void init();        // after displayInit; starts the touch sampling task (taps register while the loop renders)
// Pump touch + UI state machine; returns true while the touch UI owns the
// large screen (the radar loop must not draw to it then) — FR-013.
bool loop();
}
```

## External contract: adsb.fi (existing, unchanged shape)

`GET https://opendata.adsb.fi/api/v3/lat/{lat}/lon/{lon}/dist/{nm}` → `{"aircraft":[...]}`, parsed exactly as today (`adsb_client.cpp`); called once per distinct area per cycle, ≥1 s apart.
