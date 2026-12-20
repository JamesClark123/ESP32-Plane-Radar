// Unit tests for services::coordinate_input (run: pio test -e native).
#include <unity.h>

#include "services/coordinate_input.h"

using services::coordinate_input::formatCoordinates;
using services::coordinate_input::parseDegrees;
using services::coordinate_input::parseLatitude;
using services::coordinate_input::parseLongitude;

void setUp() {}
void tearDown() {}

void test_parses_decimal_degrees() {
  double v = 0.0;
  TEST_ASSERT_TRUE(parseLatitude("47.4502", &v));
  TEST_ASSERT_EQUAL_DOUBLE(47.4502, v);
  TEST_ASSERT_TRUE(parseLongitude("-122.3088", &v));
  TEST_ASSERT_EQUAL_DOUBLE(-122.3088, v);
}

void test_parses_integers_and_bare_points() {
  double v = 0.0;
  TEST_ASSERT_TRUE(parseLatitude("45", &v));
  TEST_ASSERT_EQUAL_DOUBLE(45.0, v);
  TEST_ASSERT_TRUE(parseLatitude(".5", &v));
  TEST_ASSERT_EQUAL_DOUBLE(0.5, v);
  TEST_ASSERT_TRUE(parseLatitude("5.", &v));
  TEST_ASSERT_EQUAL_DOUBLE(5.0, v);
  TEST_ASSERT_TRUE(parseLatitude("-0.25", &v));
  TEST_ASSERT_EQUAL_DOUBLE(-0.25, v);
}

void test_accepts_the_bounds() {
  double v = 0.0;
  TEST_ASSERT_TRUE(parseLatitude("90", &v));
  TEST_ASSERT_TRUE(parseLatitude("-90", &v));
  TEST_ASSERT_TRUE(parseLongitude("180", &v));
  TEST_ASSERT_TRUE(parseLongitude("-180", &v));
}

void test_rejects_out_of_range() {
  double v = 0.0;
  TEST_ASSERT_FALSE(parseLatitude("90.0001", &v));
  TEST_ASSERT_FALSE(parseLatitude("-91", &v));
  TEST_ASSERT_FALSE(parseLongitude("180.5", &v));
  TEST_ASSERT_FALSE(parseLongitude("-200", &v));
}

void test_ignores_surrounding_spaces() {
  double v = 0.0;
  TEST_ASSERT_TRUE(parseLatitude(" 12", &v));
  TEST_ASSERT_EQUAL_DOUBLE(12.0, v);
  TEST_ASSERT_TRUE(parseLatitude("12 ", &v));
  TEST_ASSERT_EQUAL_DOUBLE(12.0, v);
  TEST_ASSERT_TRUE(parseLongitude("  -122.3088  ", &v));
  TEST_ASSERT_EQUAL_DOUBLE(-122.3088, v);
  TEST_ASSERT_TRUE(parseLatitude("\t.5\t", &v));
  TEST_ASSERT_EQUAL_DOUBLE(0.5, v);
  // The bounds still apply after trimming.
  TEST_ASSERT_FALSE(parseLatitude(" 91 ", &v));
}

void test_rejects_malformed_text() {
  double v = 0.0;
  // Spaces are only trimmed from the ends: inside a number, or as the whole
  // text, they are still an error.
  const char* bad[] = {"",     "-",   ".",    "-.",  "1.2.3", "--5",
                       "5-",   "1E5", "12A",  "+12", "NAN",   "INF",
                       " ",    "   ", " - ",  "1 2", "- 12",  "12 .5",
                       " . "};
  for (const char* text : bad) {
    TEST_ASSERT_FALSE_MESSAGE(parseDegrees(text, -1000.0, 1000.0, &v), text);
  }
  TEST_ASSERT_FALSE(parseDegrees(nullptr, -1000.0, 1000.0, &v));
}

void test_failed_parse_leaves_output_untouched() {
  double v = 7.0;
  TEST_ASSERT_FALSE(parseLatitude("abc", &v));
  TEST_ASSERT_EQUAL_DOUBLE(7.0, v);
  TEST_ASSERT_FALSE(parseLatitude("100", &v));
  TEST_ASSERT_EQUAL_DOUBLE(7.0, v);
}

void test_formats_coordinates_to_four_places() {
  char out[32];
  formatCoordinates(47.45021, -122.30879, out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("47.4502, -122.3088", out);
}

void test_format_never_prints_negative_zero() {
  char out[32];
  formatCoordinates(-0.0, -0.0, out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("0.0000, 0.0000", out);
  // Tiny negatives round to zero at four places: no "-0.0000" either.
  formatCoordinates(-0.00001, -0.000049, out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("0.0000, 0.0000", out);
  // A typed "-0" parses, and still formats as plain zero.
  double lat = 1.0;
  TEST_ASSERT_TRUE(parseLatitude("-0", &lat));
  formatCoordinates(lat, 10.0, out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("0.0000, 10.0000", out);
  // Negatives that survive rounding keep their sign.
  formatCoordinates(-0.0001, -0.00006, out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("-0.0001, -0.0001", out);
}

void test_format_truncates_to_buffer() {
  char out[8];
  formatCoordinates(47.4502, -122.3088, out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("47.4502", out);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_parses_decimal_degrees);
  RUN_TEST(test_parses_integers_and_bare_points);
  RUN_TEST(test_accepts_the_bounds);
  RUN_TEST(test_rejects_out_of_range);
  RUN_TEST(test_ignores_surrounding_spaces);
  RUN_TEST(test_rejects_malformed_text);
  RUN_TEST(test_failed_parse_leaves_output_untouched);
  RUN_TEST(test_formats_coordinates_to_four_places);
  RUN_TEST(test_format_never_prints_negative_zero);
  RUN_TEST(test_format_truncates_to_buffer);
  return UNITY_END();
}
