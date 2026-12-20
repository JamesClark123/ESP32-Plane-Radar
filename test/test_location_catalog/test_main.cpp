// Unit tests for services::catalog's search query and custom locations
// (run: pio test -e native).
#include <unity.h>

#include <cstring>

#include "data/large_airports.h"
#include "services/airport_search.h"
#include "services/location_catalog.h"

namespace catalog = services::catalog;

namespace {

constexpr size_t kAllEntries =
    catalog::kFirstAirportEntry + data::large_airports::kAirportCount;

}  // namespace

void setUp() { catalog::setSearchQuery(""); }
void tearDown() {}

void test_query_is_trimmed_and_spaces_collapsed() {
  catalog::setSearchQuery("  SEA   TAC  ");
  TEST_ASSERT_EQUAL_STRING("SEA TAC", catalog::searchQuery());
}

void test_query_punctuation_becomes_word_breaks() {
  catalog::setSearchQuery(" ST.JOHNS - ");
  TEST_ASSERT_EQUAL_STRING("ST JOHNS", catalog::searchQuery());
  TEST_ASSERT_EQUAL_UINT32(catalog::kFirstAirportEntry + 1, catalog::count());
  char label[48];
  catalog::entryLabel(catalog::kFirstAirportEntry, label, sizeof(label));
  TEST_ASSERT_EQUAL_STRING("CYYT St. John's", label);
}

void test_punctuation_only_query_clears_the_search() {
  const char* queries[] = {"-", ".", "   ", " - . ", "--..--"};
  for (const char* query : queries) {
    catalog::setSearchQuery("KSEA");
    TEST_ASSERT_EQUAL_UINT32(catalog::kFirstAirportEntry + 1,
                             catalog::count());
    catalog::setSearchQuery(query);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("", catalog::searchQuery(), query);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(kAllEntries, catalog::count(), query);
  }
}

void test_query_is_cut_to_max_length_without_a_trailing_space() {
  catalog::setSearchQuery("ABCDEFGHIJKLMNOPQRSTUVWXYZ");
  TEST_ASSERT_EQUAL_UINT32(services::airport_search::kMaxQueryLen,
                           strlen(catalog::searchQuery()));
  TEST_ASSERT_EQUAL_STRING("ABCDEFGHIJKLMNOP", catalog::searchQuery());
  // The cut lands just after a word break: the dangling space is dropped.
  catalog::setSearchQuery("ABCDEFGHIJKLMNO PQRS");
  TEST_ASSERT_EQUAL_STRING("ABCDEFGHIJKLMNO", catalog::searchQuery());
}

void test_custom_location_name_is_trimmed() {
  const screens::Location loc =
      catalog::customLocation(47.45, -122.31, "  MY HOUSE  ");
  TEST_ASSERT_EQUAL_STRING("MY HOUSE", loc.title);
  TEST_ASSERT_EQUAL_STRING("", loc.ident);
  TEST_ASSERT_EQUAL_DOUBLE(47.45, loc.lat);
  TEST_ASSERT_EQUAL_DOUBLE(-122.31, loc.lon);
}

void test_blank_custom_location_name_uses_coordinates_and_pin() {
  const char* names[] = {"", "   ", nullptr};
  for (const char* name : names) {
    const screens::Location loc = catalog::customLocation(47.45, -0.00001, name);
    TEST_ASSERT_EQUAL_STRING("47.4500, 0.0000", loc.title);
    TEST_ASSERT_EQUAL_STRING("PIN", loc.ident);
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_query_is_trimmed_and_spaces_collapsed);
  RUN_TEST(test_query_punctuation_becomes_word_breaks);
  RUN_TEST(test_punctuation_only_query_clears_the_search);
  RUN_TEST(test_query_is_cut_to_max_length_without_a_trailing_space);
  RUN_TEST(test_custom_location_name_is_trimmed);
  RUN_TEST(test_blank_custom_location_name_uses_coordinates_and_pin);
  return UNITY_END();
}
