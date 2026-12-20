#include "services/coordinate_input.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace services::coordinate_input {

namespace {

bool isDigit(char c) { return c >= '0' && c <= '9'; }

bool isSpace(char c) { return c == ' ' || c == '\t'; }

/** [p, end): digits, at most one ".", at least one digit; nothing else. */
bool isUnsignedDecimal(const char* p, const char* end) {
  bool seen_digit = false;
  bool seen_point = false;
  for (; p != end; ++p) {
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

/** [begin, end): an optional "-" followed by an unsigned decimal. */
bool isDecimal(const char* begin, const char* end) {
  if (begin != end && *begin == '-') {
    ++begin;
  }
  return isUnsignedDecimal(begin, end);
}

/** Values that %.4f would print as "-0.0000" become plain 0. */
double withoutNegativeZero(double v) {
  return std::fabs(v) < 0.00005 ? 0.0 : v;
}

}  // namespace

bool parseDegrees(const char* text, double min, double max, double* out) {
  if (text == nullptr) {
    return false;
  }
  const char* begin = text;
  while (isSpace(*begin)) {
    ++begin;
  }
  const char* end = begin;
  while (*end != '\0') {
    ++end;
  }
  while (end != begin && isSpace(end[-1])) {
    --end;
  }
  if (!isDecimal(begin, end)) {
    return false;
  }
  // strtod stops at the trailing spaces; the grammar check above already
  // limited [begin, end) to "-", digits and one ".".
  const double value = strtod(begin, nullptr);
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
  snprintf(out, out_len, "%.4f, %.4f", withoutNegativeZero(lat),
           withoutNegativeZero(lon));
}

}  // namespace services::coordinate_input
