// Touch UI exists only on the three-screen S3 build.
#include <sdkconfig.h>
#if defined(CONFIG_IDF_TARGET_ESP32S3)

/**
 * "Enter coordinates" form (large screen).
 * - Three rows, label on the left and a tappable value box on the right:
 *   Latitude, Longitude, Name (optional). Empty boxes show a dimmed hint
 *   that says south / west are negative; a valid coordinate shows its
 *   hemisphere (N/S, E/W) dimmed at the right of its box, so a western
 *   longitude typed without "-" visibly reads "E". Long values end in "...".
 * - Tapping a box opens the on-screen keyboard pre-filled with that field;
 *   Done stores the text and redraws the form, Back keeps the old text.
 * - "Next" validates both coordinates (latitude -90..90, longitude
 *   -180..180, decimal degrees). Each bad box is outlined in the error
 *   colour and one message above the button covers both; Done on a marked
 *   field checks it again, so the mark clears only once the value is good.
 *   Otherwise it reports the finished Location.
 * - The text survives leaving the form (Back, the screen picker, the idle
 *   timeout, a Wi-Fi drop) until clear() is called after the location is
 *   assigned. The error marks don't: open() starts without them.
 */
#include "ui/touch/custom_location_view.h"

#include <cstdio>
#include <cstring>

#include "hardware/display_font.h"
#include "services/coordinate_input.h"
#include "services/location_catalog.h"
#include "ui/touch/keyboard_view.h"
#include "ui/touch/touch_widgets.h"

namespace ui::touch {
namespace custom_location {

namespace {

enum class Field : uint8_t { kLatitude = 0, kLongitude = 1, kName = 2 };
constexpr int kFieldCount = 3;

/** What Next found wrong with a coordinate field. */
enum class Problem : uint8_t { kNone, kEmpty, kInvalid };

struct FieldSpec {
  const char* label;
  /** Keyboard page title: the label plus the sign convention. */
  const char* keyboard_title;
  const char* hint;
  const char* keyboard_placeholder;
  size_t max_len;
};

constexpr FieldSpec kFields[kFieldCount] = {
    {"Latitude", "Latitude (S is negative)", "Tap to enter (S is negative)",
     "e.g. 47.4502", services::coordinate_input::kMaxCoordinateLen},
    {"Longitude", "Longitude (W is negative)", "Tap to enter (W is negative)",
     "e.g. -122.3088", services::coordinate_input::kMaxCoordinateLen},
    {"Name", "Name", "Optional", "e.g. HOME",
     sizeof(screens::Location::title) - 1},
};

constexpr int16_t kFirstRowY = 56;
constexpr int16_t kRowPitch = 56;
constexpr int16_t kBoxX = 150;
constexpr int16_t kBoxW = 310;
constexpr int16_t kBoxH = 44;
constexpr int16_t kBoxTextInset = 12;
/** Room kept at the right of a coordinate box for its hemisphere letter. */
constexpr int16_t kHemisphereW = 28;
constexpr int16_t kLabelX = 20;
constexpr int16_t kErrorY = 234;
constexpr int16_t kErrorH = 28;

char s_texts[kFieldCount][keyboard::kMaxTextLen + 1] = {};
Problem s_problems[kFieldCount] = {};
bool s_keyboard_open = false;
Field s_editing = Field::kLatitude;

char* textOf(Field field) { return s_texts[static_cast<int>(field)]; }

Problem& problemOf(Field field) { return s_problems[static_cast<int>(field)]; }

bool isBlank(const char* text) {
  for (; *text != '\0'; ++text) {
    if (*text != ' ') {
      return false;
    }
  }
  return true;
}

/** Amber: stands apart from the white text and grey-blue hints. */
uint16_t errorColor() { return lgfx::color565(255, 176, 48); }

Rect boxRect(int field) {
  return {kBoxX, static_cast<int16_t>(kFirstRowY + field * kRowPitch), kBoxW,
          kBoxH};
}

Rect nextRect() { return {300, 254, 160, 52}; }

/**
 * Draw `text` (middle-left datum) at (x, y) in at most `max_w` pixels,
 * cutting the end to "..." when it is wider.
 */
void drawFitted(const char* text, int16_t x, int16_t y, int16_t max_w) {
  lgfx::LGFX_Device& gfx = uiGfx();
  if (gfx.textWidth(text) <= max_w) {
    gfx.drawString(text, x, y);
    return;
  }
  char shown[48];
  for (size_t n = strnlen(text, sizeof(shown) - 4); n > 0; --n) {
    snprintf(shown, sizeof(shown), "%.*s...", static_cast<int>(n), text);
    if (gfx.textWidth(shown) <= max_w) {
      gfx.drawString(shown, x, y);
      return;
    }
  }
  gfx.drawString("...", x, y);
}

/** "N"/"S" or "E"/"W" for a valid, non-zero coordinate field, else null. */
const char* hemisphereOf(int field) {
  double value = 0.0;
  if (field == static_cast<int>(Field::kLatitude) &&
      services::coordinate_input::parseLatitude(s_texts[field], &value)) {
    return value > 0.0 ? "N" : value < 0.0 ? "S" : nullptr;
  }
  if (field == static_cast<int>(Field::kLongitude) &&
      services::coordinate_input::parseLongitude(s_texts[field], &value)) {
    return value > 0.0 ? "E" : value < 0.0 ? "W" : nullptr;
  }
  return nullptr;
}

void drawFieldRow(int field) {
  lgfx::LGFX_Device& gfx = uiGfx();
  const UiColors& c = uiColors();
  const Rect r = boxRect(field);
  const int16_t mid_y = static_cast<int16_t>(r.y + r.h / 2);
  const bool empty = s_texts[field][0] == '\0';
  const bool bad = s_problems[field] != Problem::kNone;

  gfx.setTextDatum(textdatum_t::middle_left);
  gfx.setTextColor(bad ? errorColor() : c.text, c.background);
  gfx.drawString(kFields[field].label, kLabelX, mid_y);

  gfx.fillRoundRect(r.x, r.y, r.w, r.h, 6, c.panel);
  if (bad) {
    gfx.drawRoundRect(r.x, r.y, r.w, r.h, 6, errorColor());
    gfx.drawRoundRect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, 5, errorColor());
  } else {
    gfx.drawRoundRect(r.x, r.y, r.w, r.h, 6, c.accent);
  }

  int16_t text_w = static_cast<int16_t>(r.w - kBoxTextInset * 2);
  const char* hemisphere = empty ? nullptr : hemisphereOf(field);
  if (hemisphere != nullptr) {
    text_w = static_cast<int16_t>(text_w - kHemisphereW);
    gfx.setTextDatum(textdatum_t::middle_right);
    gfx.setTextColor(c.text_dim, c.panel);
    gfx.drawString(hemisphere, r.x + r.w - kBoxTextInset, mid_y);
    gfx.setTextDatum(textdatum_t::middle_left);
  }
  gfx.setTextColor(empty ? c.text_dim : c.text, c.panel);
  drawFitted(empty ? kFields[field].hint : s_texts[field],
             static_cast<int16_t>(r.x + kBoxTextInset), mid_y, text_w);
}

/** The message for the current problems, or null when there are none. */
const char* errorMessage() {
  const Problem lat = problemOf(Field::kLatitude);
  const Problem lon = problemOf(Field::kLongitude);
  // Every message about an invalid value keeps the sign convention: the
  // likeliest invalid input is a "47.45N" / "122.31W" suffix.
  if (lat == Problem::kEmpty && lon == Problem::kEmpty) {
    return "Enter a latitude and longitude";
  }
  if (lat == Problem::kInvalid && lon == Problem::kInvalid) {
    return "Lat -90 to 90, lon -180 to 180; S and W negative";
  }
  if (lat == Problem::kEmpty && lon == Problem::kInvalid) {
    return "Enter a latitude; longitude -180 to 180, W negative";
  }
  if (lat == Problem::kInvalid && lon == Problem::kEmpty) {
    return "Enter a longitude; latitude -90 to 90, S negative";
  }
  if (lat == Problem::kEmpty) {
    return "Enter a latitude";
  }
  if (lat == Problem::kInvalid) {
    return "Latitude: -90 to 90, south is negative";
  }
  if (lon == Problem::kEmpty) {
    return "Enter a longitude";
  }
  if (lon == Problem::kInvalid) {
    return "Longitude: -180 to 180, west is negative";
  }
  return nullptr;
}

void drawError() {
  const char* message = errorMessage();
  if (message == nullptr) {
    return;
  }
  lgfx::LGFX_Device& gfx = uiGfx();
  const UiColors& c = uiColors();
  gfx.fillRect(0, kErrorY - kErrorH / 2, gfx.width(), kErrorH, c.background);
  applyBodyStyle(gfx);
  gfx.setTextDatum(textdatum_t::middle_left);
  gfx.setTextColor(errorColor(), c.background);
  drawFitted(message, kLabelX, kErrorY,
             static_cast<int16_t>(gfx.width() - kLabelX * 2));
}

void drawForm() {
  lgfx::LGFX_Device& gfx = uiGfx();
  gfx.fillScreen(uiColors().background);
  drawHeader("Enter coordinates");
  applyBodyStyle(gfx);
  for (int field = 0; field < kFieldCount; ++field) {
    drawFieldRow(field);
  }
  drawError();
  drawButton(nextRect(), "Next", true);
}

bool fieldAt(int16_t x, int16_t y, Field* out) {
  for (int field = 0; field < kFieldCount; ++field) {
    if (boxRect(field).contains(x, y)) {
      *out = static_cast<Field>(field);
      return true;
    }
  }
  return false;
}

void editField(Field field) {
  const int i = static_cast<int>(field);
  s_editing = field;
  s_keyboard_open = true;
  keyboard::open(kFields[i].keyboard_title, kFields[i].keyboard_placeholder,
                 s_texts[i], kFields[i].max_len);
}

/** Check one coordinate field; records and returns whether it parsed. */
bool checkCoordinate(Field field, bool (*parse)(const char*, double*),
                     double* out) {
  const char* text = textOf(field);
  Problem& problem = problemOf(field);
  if (isBlank(text)) {
    problem = Problem::kEmpty;
  } else if (!parse(text, out)) {
    problem = Problem::kInvalid;
  } else {
    problem = Problem::kNone;
  }
  return problem == Problem::kNone;
}

/**
 * Store the field keyboard's text in the field being edited. A coordinate
 * field that Next marked is checked again, so its mark stays while the value
 * is still bad; an unmarked field stays unmarked until the next Next.
 */
void storeKeyboardText() {
  snprintf(textOf(s_editing), keyboard::kMaxTextLen + 1, "%s",
           keyboard::text());
  Problem& problem = problemOf(s_editing);
  if (problem == Problem::kNone || s_editing == Field::kName) {
    problem = Problem::kNone;
    return;
  }
  double ignored = 0.0;
  checkCoordinate(s_editing,
                  s_editing == Field::kLatitude
                      ? services::coordinate_input::parseLatitude
                      : services::coordinate_input::parseLongitude,
                  &ignored);
}

void handleKeyboardTap(int16_t x, int16_t y) {
  const keyboard::Action action = keyboard::handleTap(x, y);
  if (action == keyboard::Action::kNone) {
    return;
  }
  if (action == keyboard::Action::kDone) {
    storeKeyboardText();
  }
  s_keyboard_open = false;
  drawForm();
}

/** Validate the fields into `*out`; on failure, marks every bad field. */
bool submit(screens::Location* out) {
  double lat = 0.0;
  double lon = 0.0;
  const bool lat_ok = checkCoordinate(
      Field::kLatitude, services::coordinate_input::parseLatitude, &lat);
  const bool lon_ok = checkCoordinate(
      Field::kLongitude, services::coordinate_input::parseLongitude, &lon);
  if (!lat_ok || !lon_ok) {
    drawForm();
    return false;
  }
  *out = services::catalog::customLocation(lat, lon, textOf(Field::kName));
  return true;
}

}  // namespace

void open() {
  // The marks describe the last Next tap, not this visit: keep the text only.
  for (auto& problem : s_problems) {
    problem = Problem::kNone;
  }
  s_keyboard_open = false;
  drawForm();
}

void clear() {
  for (auto& text : s_texts) {
    text[0] = '\0';
  }
  for (auto& problem : s_problems) {
    problem = Problem::kNone;
  }
  s_keyboard_open = false;
}

void keepDraft() {
  if (s_keyboard_open) {
    storeKeyboardText();
    s_keyboard_open = false;
  }
}

bool isTyping() { return s_keyboard_open; }

Action handleTap(int16_t x, int16_t y, screens::Location* out) {
  if (s_keyboard_open) {
    handleKeyboardTap(x, y);
    return Action::kNone;
  }
  if (headerBackRect().contains(x, y)) {
    return Action::kBack;
  }
  Field field = Field::kLatitude;
  if (fieldAt(x, y, &field)) {
    editField(field);
    return Action::kNone;
  }
  if (nextRect().contains(x, y) && submit(out)) {
    return Action::kSubmit;
  }
  return Action::kNone;
}

}  // namespace custom_location
}  // namespace ui::touch

#endif  // CONFIG_IDF_TARGET_ESP32S3
