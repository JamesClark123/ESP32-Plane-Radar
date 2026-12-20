#include "services/coordinate_input.h"

#include <cstdio>
#include <cstdlib>

namespace services::coordinate_input {

namespace {

bool isDigit(char c) { return c >= '0' && c <= '9'; }

/** Digits with at most one "." and at least one digit; nothing else. */
bool isUnsignedDecimal(const char* p) {
  bool seen_digit = false;
  bool seen_point = false;
  for (; *p != '\0'; ++p) {
    if (isDigit(*p)) {
      seen_digit = true;
    } else if (*p == '.' && !seen_point) {
      seen_point = true;
    } else {
      return false;
    }
  }
  return seen_digit;
}

bool isDecimal(const char* text) {
  return isUnsignedDecimal(text[0] == '-' ? text + 1 : text);
}

}  // namespace

bool parseDegrees(const char* text, double min, double max, double* out) {
  if (text == nullptr || !isDecimal(text)) {
    return false;
  }
  const double value = strtod(text, nullptr);
  if (value < min || value > max) {
    return false;
  }
  *out = value;
  return true;
}

bool parseLatitude(const char* text, double* out) {
  return parseDegrees(text, -90.0, 90.0, out);
}

bool parseLongitude(const char* text, double* out) {
  return parseDegrees(text, -180.0, 180.0, out);
}

void formatCoordinates(double lat, double lon, char* out, size_t out_len) {
  snprintf(out, out_len, "%.4f, %.4f", lat, lon);
}

}  // namespace services::coordinate_input
