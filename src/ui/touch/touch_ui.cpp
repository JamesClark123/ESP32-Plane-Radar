// Touch UI exists only on the three-screen S3 build.
#include <sdkconfig.h>
#if defined(CONFIG_IDF_TARGET_ESP32S3)

/**
 * Large-screen touch UI state machine:
 *   RADAR ─tap→ MENU ─"Set location"→ LOCATION_LIST ─row→ TARGET_PICKER → RADAR
 *                                     LOCATION_LIST ─"current"→ LOCATING ─┘
 *                                     LOCATION_LIST ─search box→ SEARCH_ENTRY
 *                                       (Done filters the list, Back keeps it)
 *                                     LOCATION_LIST ─"Enter coordinates"→
 *                                       CUSTOM_LOCATION ─Next→ TARGET_PICKER
 *                                       (the form keeps its text until it is
 *                                       assigned; the picker's Back returns
 *                                       to it)
 *               MENU ─"Settings"────→ SETTINGS (screen picker → range) → RADAR
 * "< Back" always goes up one level (the list keeps its scroll position when
 * you back out of the screen picker); the menu's Back/Close and an idle
 * timeout (longer while an on-screen keyboard is open: the search or a
 * coordinates field) return to RADAR without changes. Every exit marks the
 * large screen for a full radar redraw. The geolocation lookup runs in the
 * background, so the round radars keep animating while "Locating..." shows.
 */
#include "ui/touch/touch_ui.h"

#include <Arduino.h>

#include <cstddef>

#include "hardware/display.h"
#include "screens/screen_store.h"
#include "services/fetch_scheduler.h"
#include "services/airport_search.h"
#include "services/geolocate.h"
#include "services/location_catalog.h"
#include "services/radar_location.h"
#include "ui/touch/custom_location_view.h"
#include "ui/touch/keyboard_view.h"
#include "ui/touch/location_list_view.h"
#include "ui/touch/screen_settings_view.h"
#include "ui/touch/settings_flow.h"
#include "ui/touch/touch_input.h"
#include "ui/touch/touch_widgets.h"

namespace ui::touch {

namespace {

enum class State : uint8_t {
  kRadar,
  kMenu,
  kLocationList,
  /** Waiting for the background IP geolocation lookup. */
  kLocating,
  /** Typing an airport search on the on-screen keyboard. */
  kSearchEntry,
  /** Typing a custom lat/lon (and optional name). */
  kCustomLocation,
  kTargetPicker,
  /** The settings flow (settings_flow): screen picker, then range. */
  kSettings,
  /** Transient notice (e.g. geolocation failed); returns to the list. */
  kMessage,
};

constexpr unsigned long kIdleTimeoutMs = 20000;
/**
 * Longer idle timeout while an on-screen keyboard is open (search or a
 * coordinates field), so a pause while typing doesn't leave the screen.
 */
constexpr unsigned long kTypingIdleTimeoutMs = 90000;
constexpr unsigned long kMessageMs = 1800;
/** Give up on geolocation after this long (caps slow DNS, too). */
constexpr unsigned long kLocateDeadlineMs = 8000;

State s_state = State::kRadar;
unsigned long s_last_interaction_ms = 0;
unsigned long s_message_until_ms = 0;
unsigned long s_locate_deadline_ms = 0;
screens::Location s_pending_location = {};

Rect menuLocationRect() { return {60, 70, 360, 64}; }
Rect menuSettingsRect() { return {60, 150, 360, 64}; }
Rect menuCloseRect() { return {150, 236, 180, 56}; }

void openMenu() {
  uiGfx().fillScreen(uiColors().background);
  drawHeader("Plane Radar");
  drawButton(menuLocationRect(), "Set location", false);
  drawButton(menuSettingsRect(), "Settings", false);
  drawButton(menuCloseRect(), "Close", true);
  s_state = State::kMenu;
}

/**
 * Bookkeeping for every way the UI is torn down mid-flow (exitToRadar() and
 * init() on Wi-Fi loss): keep the form's field-keyboard text and drop any
 * geolocation lookup.
 */
void leaveUi() {
  if (s_state == State::kCustomLocation) {
    custom_location::keepDraft();
  }
  services::geo::abandonLookup();
  s_state = State::kRadar;
}

void exitToRadar() {
  leaveUi();
  screens::markNeedsRedraw(
      static_cast<screens::ScreenId>(largeScreenIndex()));
}

/** From the menu: unfiltered, nearest-first again, scrolled to the top. */
void openLocationList() {
  services::catalog::setSearchQuery("");
  services::catalog::sortByDistanceFrom(services::location::lat(),
                                        services::location::lon());
  uiGfx().fillScreen(uiColors().background);
  location_list::open();
  s_state = State::kLocationList;
}

/** Back from a page below the list: same order, same scroll position. */
void returnToLocationList() {
  uiGfx().fillScreen(uiColors().background);
  location_list::reopen();
  s_state = State::kLocationList;
}

void openSearchEntry() {
  keyboard::open("Search airports", "ICAO code or name",
                 services::catalog::searchQuery(),
                 services::airport_search::kMaxQueryLen);
  s_state = State::kSearchEntry;
}

/** Filter the list by `query` and show its first match at the top. */
void applySearch(const char* query) {
  services::catalog::setSearchQuery(query);
  uiGfx().fillScreen(uiColors().background);
  location_list::open();
  s_state = State::kLocationList;
}

void openCustomLocation() {
  custom_location::open();
  s_state = State::kCustomLocation;
}

void openSettings() {
  settings_flow::open();
  s_state = State::kSettings;
}

void openTargetPicker(const screens::Location& loc) {
  s_pending_location = loc;
  screen_picker::open("Show on which screen?");
  s_state = State::kTargetPicker;
}

void showLocationFailure() {
  drawMessage("Location unavailable", "Could not detect your location");
  s_message_until_ms = millis() + kMessageMs;
  s_state = State::kMessage;
}

void startLocating() {
  if (!services::geo::startLookup()) {
    showLocationFailure();
    return;
  }
  drawMessage("Locating...", "Tap to cancel");
  s_locate_deadline_ms = millis() + kLocateDeadlineMs;
  s_state = State::kLocating;
}

void handleMenuTap(int16_t x, int16_t y) {
  if (menuLocationRect().contains(x, y)) {
    openLocationList();
  } else if (menuSettingsRect().contains(x, y)) {
    openSettings();
  } else if (menuCloseRect().contains(x, y) ||
             headerBackRect().contains(x, y)) {
    exitToRadar();
  }
}

void handleLocationListTap(int16_t x, int16_t y) {
  if (headerBackRect().contains(x, y)) {
    openMenu();
    return;
  }
  if (location_list::inClearSearch(x, y)) {
    applySearch("");
    return;
  }
  if (location_list::inSearchBox(x, y)) {
    openSearchEntry();
    return;
  }
  if (location_list::inFastScrollStrip(x, y)) {
    location_list::fastScrollTo(y);
    return;
  }
  size_t entry = 0;
  if (!location_list::hitTest(x, y, &entry)) {
    return;
  }
  screens::Location loc = {};
  if (entry == services::catalog::kCurrentLocationEntry) {
    startLocating();
  } else if (entry == services::catalog::kCustomLocationEntry) {
    openCustomLocation();
  } else if (services::catalog::airportLocation(entry, &loc)) {
    openTargetPicker(loc);
  }
}

void handleSearchEntryTap(int16_t x, int16_t y) {
  switch (keyboard::handleTap(x, y)) {
    case keyboard::Action::kDone:
      applySearch(keyboard::text());
      break;
    case keyboard::Action::kCancel:
      returnToLocationList();
      break;
    case keyboard::Action::kNone:
      break;
  }
}

void handleCustomLocationTap(int16_t x, int16_t y) {
  screens::Location loc = {};
  switch (custom_location::handleTap(x, y, &loc)) {
    case custom_location::Action::kSubmit:
      openTargetPicker(loc);
      break;
    case custom_location::Action::kBack:
      returnToLocationList();
      break;
    case custom_location::Action::kNone:
      break;
  }
}

void handleTargetPickerTap(int16_t x, int16_t y) {
  const bool from_form =
      s_pending_location.kind == screens::LocationKind::kCustom;
  if (headerBackRect().contains(x, y)) {
    if (from_form) {
      openCustomLocation();
    } else {
      returnToLocationList();
    }
    return;
  }
  screens::ScreenId id;
  if (!screen_picker::hitTest(x, y, &id)) {
    return;
  }
  screens::assignLocation(id, s_pending_location);
  if (from_form) {
    custom_location::clear();
  }
  services::fetch::planAreas();
  exitToRadar();
}

void handleSettingsTap(int16_t x, int16_t y) {
  switch (settings_flow::handleTap(x, y)) {
    case settings_flow::Action::kBack:
      openMenu();
      break;
    case settings_flow::Action::kDone:
      exitToRadar();
      break;
    case settings_flow::Action::kNone:
      break;
  }
}

void cancelLocating() {
  services::geo::abandonLookup();
  returnToLocationList();
}

void handleTap(int16_t x, int16_t y) {
  switch (s_state) {
    case State::kRadar:
      openMenu();
      break;
    case State::kMenu:
      handleMenuTap(x, y);
      break;
    case State::kLocationList:
      handleLocationListTap(x, y);
      break;
    case State::kLocating:
      cancelLocating();
      break;
    case State::kSearchEntry:
      handleSearchEntryTap(x, y);
      break;
    case State::kCustomLocation:
      handleCustomLocationTap(x, y);
      break;
    case State::kTargetPicker:
      handleTargetPickerTap(x, y);
      break;
    case State::kSettings:
      handleSettingsTap(x, y);
      break;
    case State::kMessage:
      break;  // the message dismisses itself
  }
}

/** A drag that started on the fast-scroll strip jumps; others scroll 1:1. */
void handleListDrag(int16_t drag_dy) {
  int16_t start_x = 0;
  int16_t start_y = 0;
  int16_t current_y = 0;
  if (touch_input::pressPoint(&start_x, &start_y, &current_y) &&
      location_list::inFastScrollStrip(start_x, start_y)) {
    location_list::fastScrollTo(current_y);
    return;
  }
  if (drag_dy != 0) {
    location_list::scrollBy(drag_dy);
  }
}

void serviceLocating() {
  services::geo::GeoResult result = {};
  switch (services::geo::pollLookup(&result)) {
    case services::geo::LookupStatus::kDone:
      openTargetPicker(services::catalog::currentLocationFrom(result));
      return;
    case services::geo::LookupStatus::kFailed:
      showLocationFailure();
      return;
    case services::geo::LookupStatus::kPending:
    case services::geo::LookupStatus::kIdle:
      break;
  }
  if (static_cast<long>(millis() - s_locate_deadline_ms) >= 0) {
    services::geo::abandonLookup();
    showLocationFailure();
  }
}

/** How long the UI may sit untouched in `state` before returning to RADAR. */
unsigned long idleTimeoutMs(State state) {
  const bool typing =
      state == State::kSearchEntry ||
      (state == State::kCustomLocation && custom_location::isTyping());
  return typing ? kTypingIdleTimeoutMs : kIdleTimeoutMs;
}

/** Time-driven transitions: lookups, notices, and the idle timeout. */
void serviceTimers(bool active) {
  if (s_state == State::kLocating) {
    serviceLocating();
  }
  if (s_state == State::kMessage && millis() >= s_message_until_ms) {
    returnToLocationList();
  }
  if (s_state != State::kRadar && !active &&
      millis() - s_last_interaction_ms >= idleTimeoutMs(s_state)) {
    exitToRadar();
  }
}

}  // namespace

void init() {
  leaveUi();
  s_last_interaction_ms = millis();
  touch_input::start();
  // Until loop() pumps the UI again (status/portal screens show meanwhile),
  // touches are dropped rather than latched and replayed over the radar.
  touch_input::setAccepting(false);
}

bool loop() {
  touch_input::setAccepting(true);
  int16_t x = 0;
  int16_t y = 0;
  const bool tapped = touch_input::consumeTap(&x, &y);
  const int16_t drag_dy = touch_input::consumeDragDeltaY();
  const bool active = tapped || drag_dy != 0 || touch_input::touched();

  if (active) {
    s_last_interaction_ms = millis();
  }

  if (tapped) {
    handleTap(x, y);
  } else if (s_state == State::kLocationList) {
    handleListDrag(drag_dy);
  }

  serviceTimers(active);
  return s_state != State::kRadar;
}

}  // namespace ui::touch

#endif  // CONFIG_IDF_TARGET_ESP32S3
