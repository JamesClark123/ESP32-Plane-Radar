// Touch UI exists only on the three-screen S3 build.
#include <sdkconfig.h>
#if defined(CONFIG_IDF_TARGET_ESP32S3)

/**
 * "Enter coordinates" form (large screen).
 * - Three rows, label on the left and a tappable value box on the right:
 *   Latitude, Longitude, Name (optional). Empty boxes show a dimmed hint.
 * - Tapping a box opens the on-screen keyboard pre-filled with that field;
 *   Done stores the text and redraws the form, Back keeps the old text.
 * - "Next" validates (latitude -90..90, longitude -180..180, decimal
 *   degrees) and either reports the finished Location or shows which field
 *   is wrong in the error line above the button.
 */
#include "ui/touch/custom_location_view.h"

#include <cstdio>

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

struct FieldSpec {
  const char* label;
  const char* hint;
  const char* keyboard_placeholder;
  size_t max_len;
};

constexpr FieldSpec kFields[kFieldCount] = {
    {"Latitude", "Tap to enter", "e.g. 47.4502",
     services::coordinate_input::kMaxCoordinateLen},
    {"Longitude", "Tap to enter", "e.g. -122.3088",
     services::coordinate_input::kMaxCoordinateLen},
    {"Name", "Optional", "e.g. HOME", sizeof(screens::Location::title) - 1},
};

constexpr int16_t kFirstRowY = 56;
constexpr int16_t kRowPitch = 56;
constexpr int16_t kBoxX = 150;
constexpr int16_t kBoxW = 310;
constexpr int16_t kBoxH = 44;
constexpr int16_t kLabelX = 20;
constexpr int16_t kErrorY = 234;
constexpr int16_t kErrorH = 28;

char s_texts[kFieldCount][keyboard::kMaxTextLen + 1] = {};
bool s_keyboard_open = false;
Field s_editing = Field::kLatitude;

char* textOf(Field field) { return s_texts[static_cast<int>(field)]; }

Rect boxRect(int field) {
  return {kBoxX, static_cast<int16_t>(kFirstRowY + field * kRowPitch), kBoxW,
          kBoxH};
}

Rect nextRect() { return {300, 254, 160, 52}; }

void drawFieldRow(int field) {
  lgfx::LGFX_Device& gfx = uiGfx();
  const UiColors& c = uiColors();
  const Rect r = boxRect(field);
  const int16_t mid_y = static_cast<int16_t>(r.y + r.h / 2);
  const bool empty = s_texts[field][0] == '\0';

  gfx.setTextDatum(textdatum_t::middle_left);
  gfx.setTextColor(c.text, c.background);
  gfx.drawString(kFields[field].label, kLabelX, mid_y);

  gfx.fillRoundRect(r.x, r.y, r.w, r.h, 6, c.panel);
  gfx.drawRoundRect(r.x, r.y, r.w, r.h, 6, c.accent);
  gfx.setTextColor(empty ? c.text_dim : c.text, c.panel);
  gfx.drawString(empty ? kFields[field].hint : s_texts[field], r.x + 12,
                 mid_y);
}

void drawForm() {
  lgfx::LGFX_Device& gfx = uiGfx();
  gfx.fillScreen(uiColors().background);
  drawHeader("Enter coordinates");
  applyBodyStyle(gfx);
  for (int field = 0; field < kFieldCount; ++field) {
    drawFieldRow(field);
  }
  drawButton(nextRect(), "Next", true);
}

void drawError(const char* message) {
  lgfx::LGFX_Device& gfx = uiGfx();
  const UiColors& c = uiColors();
  gfx.fillRect(0, kErrorY - kErrorH / 2, gfx.width(), kErrorH, c.background);
  applyBodyStyle(gfx);
  gfx.setTextDatum(textdatum_t::middle_left);
  gfx.setTextColor(c.text_dim, c.background);
  gfx.drawString(message, kLabelX, kErrorY);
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
  keyboard::open(kFields[i].label, kFields[i].keyboard_placeholder,
                 s_texts[i], kFields[i].max_len);
}

void handleKeyboardTap(int16_t x, int16_t y) {
  const keyboard::Action action = keyboard::handleTap(x, y);
  if (action == keyboard::Action::kNone) {
    return;
  }
  if (action == keyboard::Action::kDone) {
    snprintf(textOf(s_editing), keyboard::kMaxTextLen + 1, "%s",
             keyboard::text());
  }
  s_keyboard_open = false;
  drawForm();
}

/** Validate the fields into `*out`; shows the first problem on failure. */
bool submit(screens::Location* out) {
  double lat = 0.0;
  double lon = 0.0;
  if (!services::coordinate_input::parseLatitude(textOf(Field::kLatitude),
                                                 &lat)) {
    drawError("Latitude must be a number from -90 to 90");
    return false;
  }
  if (!services::coordinate_input::parseLongitude(textOf(Field::kLongitude),
                                                  &lon)) {
    drawError("Longitude must be a number from -180 to 180");
    return false;
  }
  *out = services::catalog::customLocation(lat, lon, textOf(Field::kName));
  return true;
}

}  // namespace

void open() {
  for (auto& text : s_texts) {
    text[0] = '\0';
  }
  s_keyboard_open = false;
  drawForm();
}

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
