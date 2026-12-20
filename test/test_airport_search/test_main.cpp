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

void test_punctuation_in_query_separates_words() {
  // Query words are runs of letters and digits: "-" and "." split them.
  TEST_ASSERT_TRUE(matches("KSEA", "Seattle-Tacoma", "SEATTLE-TACOMA"));
  TEST_ASSERT_TRUE(matches("KSEA", "Seattle-Tacoma", "TACOMA.SEA"));
  TEST_ASSERT_TRUE(matches("CYYT", "St. John's", "ST.JOHNS"));
  TEST_ASSERT_FALSE(matches("KSEA", "Seattle-Tacoma", "SEA-PDX"));
}

void test_punctuation_only_query_matches_everything() {
  TEST_ASSERT_TRUE(matches("KSEA", "Seattle-Tacoma", "-"));
  TEST_ASSERT_TRUE(matches("KSEA", "Seattle-Tacoma", "."));
  TEST_ASSERT_TRUE(matches("KSEA", "Seattle-Tacoma", " - . -- "));
}

void test_punctuation_in_name_is_ignored() {
  TEST_ASSERT_TRUE(matches("KORD", "Chicago O'Hare", "OHARE"));
  TEST_ASSERT_TRUE(matches("KORD", "Chicago O'Hare", "O HARE"));
  TEST_ASSERT_TRUE(matches("KORD", "Chicago O'Hare", "O'HARE"));
  TEST_ASSERT_TRUE(matches("CYYT", "St. John's", "ST JOHNS"));
  TEST_ASSERT_TRUE(matches("CYYT", "St. John's", "JOHNS"));
  // Dropped punctuation joins the parts it sat between.
  TEST_ASSERT_TRUE(matches("KBOI", "Boise Air Terminal/Gowen",
                           "TERMINALGOWEN"));
}

void test_word_does_not_match_across_a_space_in_the_name() {
  TEST_ASSERT_FALSE(matches("KBOI", "Boise Air", "SEA"));
  TEST_ASSERT_FALSE(matches("CYYT", "St. John's", "STJOHNS"));
}

void test_long_words_are_compared_in_full() {
  // Longer than kMaxQueryLen (16): every char must match, not a prefix.
  TEST_ASSERT_TRUE(
      matches("EDXX", "Mittelstandsflughafen", "MITTELSTANDSFLUGHAFEN"));
  TEST_ASSERT_FALSE(
      matches("EDXX", "Mittelstandsflughafen", "MITTELSTANDSFLUGPLATZ"));
  TEST_ASSERT_FALSE(
      matches("EDXX", "Mittelstandsflughafen", "MITTELSTANDSFLUGHAFENX"));
  // Longer than any folded ident or name can be: never a match.
  TEST_ASSERT_FALSE(matches("EDXX", "Mittelstandsflughafen",
                            "MITTELSTANDSFLUGHAFENMITTELSTANDS"));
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
  RUN_TEST(test_punctuation_in_query_separates_words);
  RUN_TEST(test_punctuation_only_query_matches_everything);
  RUN_TEST(test_punctuation_in_name_is_ignored);
  RUN_TEST(test_word_does_not_match_across_a_space_in_the_name);
  RUN_TEST(test_long_words_are_compared_in_full);
  return UNITY_END();
}
