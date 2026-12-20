// Unit tests for services::airport_search (run: pio test -e native).
#include <unity.h>

#include "services/airport_search.h"

using services::airport_search::matches;

void setUp() {}
void tearDown() {}

void test_empty_query_matches_everything() {
  TEST_ASSERT_TRUE(matches("KSEA", "Seattle-Tacoma", ""));
  TEST_ASSERT_TRUE(matches("KSEA", "Seattle-Tacoma", "   "));
}

void test_matches_ident_substring_ignoring_case() {
  TEST_ASSERT_TRUE(matches("KSEA", "Seattle-Tacoma", "SEA"));
  TEST_ASSERT_TRUE(matches("KSEA", "Seattle-Tacoma", "ksea"));
}

void test_matches_name_substring_ignoring_case() {
  TEST_ASSERT_TRUE(matches("KBFI", "King County", "COUNTY"));
  TEST_ASSERT_TRUE(matches("KSEA", "Seattle-Tacoma", "tacoma"));
}

void test_every_word_must_match_in_any_order() {
  TEST_ASSERT_TRUE(matches("KSFO", "San Francisco", "SAN FRAN"));
  TEST_ASSERT_TRUE(matches("KSFO", "San Francisco", "fran san"));
  TEST_ASSERT_FALSE(matches("KSFO", "San Francisco", "SAN DIEGO"));
}

void test_words_may_split_across_ident_and_name() {
  TEST_ASSERT_TRUE(matches("KJFK", "John F. Kennedy", "JFK KENNEDY"));
}

void test_extra_spaces_between_words_are_ignored() {
  TEST_ASSERT_TRUE(matches("KSFO", "San Francisco", "  SAN   FRAN  "));
}

void test_no_match() {
  TEST_ASSERT_FALSE(matches("KSEA", "Seattle-Tacoma", "PDX"));
}

void test_word_longer_than_text_does_not_match() {
  TEST_ASSERT_FALSE(matches("KSEA", "", "KSEATTLE"));
}

void test_punctuation_in_query_matches_literally() {
  TEST_ASSERT_TRUE(matches("KSEA", "Seattle-Tacoma", "E-T"));
  TEST_ASSERT_TRUE(matches("KJFK", "John F. Kennedy", "F."));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_empty_query_matches_everything);
  RUN_TEST(test_matches_ident_substring_ignoring_case);
  RUN_TEST(test_matches_name_substring_ignoring_case);
  RUN_TEST(test_every_word_must_match_in_any_order);
  RUN_TEST(test_words_may_split_across_ident_and_name);
  RUN_TEST(test_extra_spaces_between_words_are_ignored);
  RUN_TEST(test_no_match);
  RUN_TEST(test_word_longer_than_text_does_not_match);
  RUN_TEST(test_punctuation_in_query_matches_literally);
  return UNITY_END();
}
