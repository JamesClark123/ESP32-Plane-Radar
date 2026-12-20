// Touch UI exists only on the three-screen S3 build.
#include <sdkconfig.h>
#if defined(CONFIG_IDF_TARGET_ESP32S3)

/**
 * On-screen keyboard page (large screen, 480×320 landscape).
 * - Layout: header, text field, then a 10-column grid of five key rows:
 *   digits; QWERTYUIOP; ASDFGHJKL-; ZXCVBNM. + Del (two columns);
 *   Space (seven columns) + Done (three columns).
 * - Owns the text buffer: key taps append or delete and redraw only the
 *   field; Done and "< Back" are reported to the caller, which decides
 *   where to go next. Input past the caller's max length is ignored.
 * - Text wider than the field shows its tail behind "...", clipped to the
 *   field; Done trims leading and trailing spaces.
 */
#include "ui/touch/keyboard_view.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "hardware/display_font.h"
#include "ui/touch/touch_widgets.h"

namespace ui::touch {
namespace keyboard {

namespace {

constexpr int16_t kFieldY = 46;
constexpr int16_t kFieldH = 36;
constexpr int16_t kFieldInset = 8;
constexpr int16_t kFieldTextX = 20;
constexpr int16_t kKeysTop = 88;
constexpr int16_t kRowPitch = 46;
constexpr int16_t kKeyH = 42;
constexpr int16_t kKeyW = 48;
constexpr int16_t kKeyGap = 2;
constexpr int kCols = 10;
constexpr int kRows = 5;

/** Character keys of the first four rows ('\b' = Del). */
constexpr char kCharRows[4][kCols + 1] = {
    "1234567890",
    "QWERTYUIOP",
    "ASDFGHJKL-",
    "ZXCVBNM.\b\b",
};

constexpr char kKeyNone = '\0';
constexpr char kKeyDel = '\b';
constexpr char kKeyDone = '\n';
constexpr char kKeySpace = ' ';

constexpr int kDelFirstCol = 8;
constexpr int kDoneFirstCol = 7;

char s_text[kMaxTextLen + 1] = "";
size_t s_len = 0;
size_t s_max_len = kMaxTextLen;
const char* s_placeholder = "";

Rect fieldRect() {
  return {kFieldInset, kFieldY,
          static_cast<int16_t>(uiGfx().width() - kFieldInset * 2), kFieldH};
}

/** The rect spanning columns [first, first + span) of a key row. */
Rect keyRect(int row, int first, int span) {
  return {static_cast<int16_t>(first * kKeyW + kKeyGap),
          static_cast<int16_t>(kKeysTop + row * kRowPitch),
          static_cast<int16_t>(span * kKeyW - kKeyGap * 2), kKeyH};
}

char keyCode(int row, int col) {
  if (row < 4) {
    return kCharRows[row][col];
  }
  return col < kDoneFirstCol ? kKeySpace : kKeyDone;
}

char keyAt(int16_t x, int16_t y) {
  if (y < kKeysTop || x < 0) {
    return kKeyNone;
  }
  const int row = (y - kKeysTop) / kRowPitch;
  const int col = x / kKeyW;
  if (row >= kRows || col >= kCols) {
    return kKeyNone;
  }
  return keyCode(row, col);
}

/**
 * Write `s_text` plus the "_" cursor into `out`, keeping it within `max_w`
 * px: when it is too wide, drop leading characters behind "..." so the
 * cursor end stays visible.
 */
void fitTail(lgfx::LGFX_Device& gfx, int32_t max_w, char* out,
             size_t out_size) {
  snprintf(out, out_size, "%s_", s_text);
  for (size_t start = 1; start < s_len && gfx.textWidth(out) > max_w;
       ++start) {
    snprintf(out, out_size, "...%s_", s_text + start);
  }
}

void drawField() {
  lgfx::LGFX_Device& gfx = uiGfx();
  const UiColors& c = uiColors();
  const Rect r = fieldRect();
  gfx.fillRoundRect(r.x, r.y, r.w, r.h, 6, c.panel);
  gfx.drawRoundRect(r.x, r.y, r.w, r.h, 6, c.accent);

  displayFontEnsureLoaded(gfx);
  applyBodyStyle(gfx);
  gfx.setTextDatum(textdatum_t::middle_left);
  const int16_t text_y = static_cast<int16_t>(r.y + r.h / 2);
  // Keep text off the border: anything drawn outside the field would
  // survive the next fillRoundRect and linger after a Del.
  gfx.setClipRect(r.x + 2, r.y + 2, r.w - 4, r.h - 4);
  if (s_len == 0) {
    gfx.setTextColor(c.text_dim, c.panel);
    gfx.drawString(s_placeholder, kFieldTextX, text_y);
  } else {
    // Text area: from kFieldTextX to the same padding short of the right
    // edge.
    const int32_t max_w = r.x + r.w - kFieldTextX - (kFieldTextX - r.x);
    char shown[kMaxTextLen + 5];  // "..." + text + "_" + NUL
    fitTail(gfx, max_w, shown, sizeof(shown));
    gfx.setTextColor(c.text, c.panel);
    gfx.drawString(shown, kFieldTextX, text_y);
  }
  gfx.clearClipRect();
}

void drawCharRow(int row) {
  char label[2] = {'\0', '\0'};
  for (int col = 0; col < kCols; ++col) {
    if (kCharRows[row][col] == kKeyDel) {
      continue;
    }
    label[0] = kCharRows[row][col];
    drawButton(keyRect(row, col, 1), label, false);
  }
}

void drawKeys() {
  for (int row = 0; row < 4; ++row) {
    drawCharRow(row);
  }
  drawButton(keyRect(3, kDelFirstCol, kCols - kDelFirstCol), "Del", false);
  drawButton(keyRect(4, 0, kDoneFirstCol), "Space", false);
  drawButton(keyRect(4, kDoneFirstCol, kCols - kDoneFirstCol), "Done", true);
}

void appendChar(char ch) {
  if (s_len >= s_max_len) {
    return;
  }
  s_text[s_len++] = ch;
  s_text[s_len] = '\0';
  drawField();
}

void deleteChar() {
  if (s_len == 0) {
    return;
  }
  s_text[--s_len] = '\0';
  drawField();
}

/** Drop leading and trailing spaces, so callers get e.g. "47.45". */
void trimText() {
  size_t start = 0;
  while (start < s_len && s_text[start] == ' ') {
    ++start;
  }
  size_t end = s_len;
  while (end > start && s_text[end - 1] == ' ') {
    --end;
  }
  s_len = end - start;
  memmove(s_text, s_text + start, s_len);
  s_text[s_len] = '\0';
}

}  // namespace

void open(const char* title, const char* placeholder, const char* initial,
          size_t max_len) {
  s_max_len = std::min(max_len, kMaxTextLen);
  snprintf(s_text, s_max_len + 1, "%s", initial != nullptr ? initial : "");
  s_len = strlen(s_text);
  s_placeholder = placeholder != nullptr ? placeholder : "";

  uiGfx().fillScreen(uiColors().background);
  drawHeader(title);
  drawField();
  drawKeys();
}

Action handleTap(int16_t x, int16_t y) {
  if (headerBackRect().contains(x, y)) {
    return Action::kCancel;
  }
  const char key = keyAt(x, y);
  if (key == kKeyDone) {
    trimText();
    return Action::kDone;
  }
  if (key == kKeyDel) {
    deleteChar();
  } else if (key != kKeyNone) {
    appendChar(key);
  }
  return Action::kNone;
}

const char* text() { return s_text; }

}  // namespace keyboard
}  // namespace ui::touch

#endif  // CONFIG_IDF_TARGET_ESP32S3
