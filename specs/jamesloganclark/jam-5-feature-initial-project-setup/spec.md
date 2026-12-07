# Feature Specification: Three-Screen Flight Tracker

**Feature Branch**: `jamesloganclark/jam-5-feature-initial-project-setup`

**Created**: 2026-12-07

**Status**: Draft

**Input**: User description: "Expand the desktop flight-tracker gadget from a single small round display to a three-screen setup powered by one controller: two small round screens plus one larger rectangular touchscreen. Each screen shows live aircraft around its own airport or location. The larger screen's touch interface lets the user browse available airports/locations and assign one to any screen. Existing behavior (first-time WiFi setup, the radar UI) is preserved wherever it doesn't conflict, and the app runs on the new hardware selected in the ERD." (Linear JAM-5; PRD "Initial PRD"; ERD "Initial ERD")

## Clarifications

### Session 2026-12-07

- Q: When a user picks "Your current location" in the airport/location list, how should the device determine where that is? → A: Auto-detect via IP geolocation (detected over the internet when needed; no user entry required).
- Q: When the three screens are set to locations far apart, how should the device fetch aircraft data each refresh cycle? → A: One fetch per distinct location area per cycle, deduplicating overlapping areas.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Three live radar screens from one device (Priority: P1)

As a user, I plug in the single device and see three flight-tracker screens come alive — two smaller round screens and one larger rectangular screen — each showing live aircraft around its configured airport or location, in the same radar style the single-screen gadget has today.

**Why this priority**: This is the core of the feature: one controller driving three independent radar views. Without it nothing else (per-screen locations, touch assignment) has a surface to run on. It is also the gate for the new hardware working at all.

**Independent Test**: Power the device with all three screens connected and WiFi configured. All three screens render a radar view with live aircraft for their configured locations, updating continuously.

**Acceptance Scenarios**:

1. **Given** the device is powered and connected to WiFi, **When** aircraft data is available for each screen's location, **Then** all three screens each show a radar view of aircraft around their own location, updating as new data arrives.
2. **Given** the three screens are configured with three different locations, **When** the device fetches aircraft data, **Then** each screen shows only the aircraft relevant to its own location and range.
3. **Given** the device loses its data connection, **When** screens can no longer be refreshed, **Then** each screen indicates the stale/disconnected state the same way the existing single-screen app does.

---

### User Story 2 - A different airport or location on each screen (Priority: P2)

As a user, I can set a different airport or location on each of the three screens, and each screen shows the title of its airport/location (when it has one) at the bottom of that screen.

**Why this priority**: Independent per-screen locations are what make three screens more useful than one. The title at the bottom is what tells the user which airport each screen is watching.

**Independent Test**: Configure three different locations (e.g., two airports and one free location). Each screen renders its own location's traffic, and each screen with a titled location shows that title at the bottom.

**Acceptance Scenarios**:

1. **Given** screen A is set to one airport and screen B to another, **When** both render, **Then** each shows its own airport's surroundings and its own title at the bottom of the screen.
2. **Given** a screen's location has a title, **When** that screen renders its radar view, **Then** the title is visible at the bottom of that screen.
3. **Given** a screen's location has no title, **When** that screen renders, **Then** no title text is shown on that screen.
4. **Given** the device restarts, **When** it boots back up, **Then** every screen comes back with the location it was last assigned.

---

### User Story 3 - Browse and assign locations by touch (Priority: P3)

As a user, I can touch the larger screen to browse a list of available airports/locations — prefilled from free online sources and always including a "Your current location" option — select one, and assign it to the screen of my choice (any of the three).

**Why this priority**: Touch assignment is the day-to-day way locations change after setup. It depends on US1 (screens running) and US2 (per-screen locations existing), so it comes third.

**Independent Test**: From the larger screen, open the location browser by touch, pick an airport, assign it to one of the round screens, and watch that screen switch to the new location.

**Acceptance Scenarios**:

1. **Given** the device is running, **When** the user touches the larger screen to open the location browser, **Then** a browsable list of available airports/locations is shown, including a "Your current location" entry.
2. **Given** the list is open, **When** the user selects an entry and chooses a target screen, **Then** that screen switches to the selected location and shows its title at the bottom.
3. **Given** the list is open, **When** the user dismisses it without assigning, **Then** all screens keep their current locations and the larger screen returns to its radar view.
4. **Given** per-screen settings (e.g., range), **When** the user adjusts them by touch on the larger screen, **Then** the chosen screen's radar view reflects the new setting.

---

### User Story 4 - Existing behavior preserved on new hardware (Priority: P2)

As a user, everything the single-screen gadget already did still works where it doesn't conflict with the three-screen design — especially first-time WiFi setup/connection — and the whole app runs on the new controller and displays selected in the ERD.

**Why this priority**: The gadget is an existing, working product. Breaking first-run setup or the familiar radar look would make the upgrade a regression even if the new screens work.

**Independent Test**: Factory-reset the device, run first-time WiFi setup exactly as documented for the current product, and confirm the device connects and the radar views appear with the familiar look.

**Acceptance Scenarios**:

1. **Given** a device with no stored WiFi credentials, **When** it boots, **Then** the first-time WiFi setup flow works as it does in the existing app (same user-facing steps), and completing it brings up the radar screens.
2. **Given** the existing radar view's look and behaviors (aircraft display, range rings, runway overlay, status screens), **When** the three screens render, **Then** those behaviors are preserved wherever they don't conflict with the three-screen design.

---

### Edge Cases

- A screen is assigned a location with no aircraft in range: the screen shows its (empty) radar view rather than an error.
- Aircraft data source is temporarily unreachable: screens keep their last view and surface the same connection status the existing app does; the device recovers automatically when the source returns.
- The user assigns the same location to two screens: both screens show that location independently; this is allowed.
- "Your current location" cannot be determined: the user is informed on the assigning screen and the target screen keeps its previous location.
- Device restarts mid-assignment: the device boots with the last fully saved assignments.
- Touch input on the larger screen while the list is loading: input does not crash or wedge the UI; the list appears when ready.
- One of the three displays is disconnected or fails: the remaining screens continue to operate.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The system MUST drive three display surfaces from a single controller: two small round screens and one larger rectangular touchscreen, each showing a live radar view of aircraft around its own location.
- **FR-002**: The system MUST let each screen be assigned its own airport or location, independently of the other screens.
- **FR-003**: Each screen MUST show the title of its assigned airport/location (when the location has one) at the bottom of that screen.
- **FR-004**: The larger screen MUST accept touch input to browse a list of available airports/locations, select an entry, and assign it to any of the three screens.
- **FR-005**: The list of available airports/locations MUST be prefilled from free online sources and MUST always include a "Your current location" option. "Your current location" is determined automatically by the device via IP-based geolocation over the internet; the user does not enter it manually. If detection fails, the user is informed and the target screen keeps its previous location.
- **FR-006**: Per-screen settings (at minimum, radar range) MUST be adjustable by touch on the larger screen, per screen.
- **FR-007**: Screen-to-location assignments and per-screen settings MUST survive a device restart.
- **FR-008**: The existing first-time WiFi setup/connection flow MUST be preserved from the user's point of view.
- **FR-009**: The existing radar presentation and behaviors (aircraft rendering, range presentation, runway/airport detail, connection status screens) MUST be preserved wherever they don't conflict with the three-screen design.
- **FR-010**: The system MUST run on the hardware selected in the ERD (the new controller, the two round displays, and the larger touchscreen).
- **FR-011**: Aircraft data MUST continue to come from the existing online data source; the system MUST NOT receive aircraft signals directly.
- **FR-012**: The system MUST fetch aircraft data as one fetch per distinct location area per refresh cycle, deduplicating areas that overlap (screens whose locations and ranges fall within an already-fetched area reuse that fetch). The device as a whole remains a single polite consumer of the online source; screens never poll it independently or redundantly.
- **FR-013**: The larger screen MUST show its own radar view (with its own location) whenever its touch UI (browsing/settings) is not in use.

### Key Entities

- **Screen**: One of the three physical display surfaces. Has an identity (round 1, round 2, large), an assigned Location, and per-screen settings (e.g., range).
- **Location**: A place a screen can watch — an airport (with a title, e.g. its name/code) or a free location (coordinates, possibly untitled). The special "Your current location" entry resolves to the device's own location.
- **Location catalog**: The browsable list of available airports/locations, prefilled from free online sources, always including "Your current location".
- **Aircraft picture**: The set of live aircraft positions fetched from the online source, from which each screen derives what it shows.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: After power-on with WiFi configured, all three screens show live radar views of their own locations within 60 seconds.
- **SC-002**: A user can browse the location list and reassign any screen to a new location by touch in under 1 minute, without consulting documentation.
- **SC-003**: Each screen's aircraft picture refreshes at least as often as the existing single-screen product's does, with all three screens updating continuously during normal operation.
- **SC-004**: A user who has used the existing single-screen product completes first-time WiFi setup on the new device without any new steps.
- **SC-005**: Screen assignments and settings persist across 100% of normal restarts.
- **SC-006**: The device operates all three screens continuously (24h soak) without a crash or frozen screen.

## Assumptions

- The two round screens are display-only; all touch interaction happens on the larger screen.
- The larger screen behaves as a third radar screen whenever its touch UI is not actively in use (per the PRD decision).
- All three screens live in one combined housing, powered as one device; per-screen power management is out of scope.
- The existing online aircraft data source (and its usage etiquette — one device polling, not three) continues to be used.
- The prefilled airport list can be sourced once (bundled or fetched) from free online sources; live querying of a third-party airport directory on every browse is not required.
- First-time WiFi setup continues to collect any initial location input it collects today; three-screen assignment afterward happens via the touch UI.
- Physical wiring, enclosure, and assembly of the ERD hardware are out of scope for the software feature; the software targets the ERD's selected controller and displays.
