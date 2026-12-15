#include "matcher.h"
#include "unity.h"

#include <string.h>

void setUp(void) {}
void tearDown(void) {}

static void test_matcher_finds_registered_pattern(void) {
  const ErrorPattern patterns[] = {{"missing-semicolon", "expected ';'", "semicolon", "check end", 10}};
  MatchResult result = match_error("expected ';' before 'return'", patterns, 1);
  TEST_ASSERT_EQUAL(MATCH_FOUND, result.status);
  TEST_ASSERT_EQUAL_STRING("missing-semicolon", result.matched_pattern->id);
  TEST_ASSERT_EQUAL_STRING("expected ';' before 'return'", result.original_message);
}

static void test_matcher_prefers_priority_then_pattern_length(void) {
  const ErrorPattern patterns[] = {{"short", "expected", "short", "cause", 5},
                                   {"specific", "expected ';'", "specific", "cause", 5},
                                   {"priority", "expected", "priority", "cause", 6}};
  MatchResult result = match_error("expected ';' before 'return'", patterns, 3);
  TEST_ASSERT_EQUAL(MATCH_FOUND, result.status);
  TEST_ASSERT_EQUAL_STRING("priority", result.matched_pattern->id);
}

static void test_matcher_returns_unsupported_without_guessing(void) {
  const ErrorPattern patterns[] = {{"semicolon", "expected ';'", "explanation", "cause", 10}};
  const char *message = "unknown compiler diagnostic";
  MatchResult result = match_error(message, patterns, 1);
  TEST_ASSERT_EQUAL(MATCH_UNSUPPORTED, result.status);
  TEST_ASSERT_NULL(result.matched_pattern);
  TEST_ASSERT_EQUAL_STRING(message, result.original_message);
}

static void test_matcher_rejects_invalid_input(void) {
  TEST_ASSERT_EQUAL(MATCH_INVALID_INPUT, match_error(NULL, NULL, 0).status);
  TEST_ASSERT_EQUAL(MATCH_INVALID_INPUT, match_error("", NULL, 0).status);
  TEST_ASSERT_EQUAL(MATCH_INVALID_INPUT, match_error("message", NULL, 1).status);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_matcher_finds_registered_pattern);
  RUN_TEST(test_matcher_prefers_priority_then_pattern_length);
  RUN_TEST(test_matcher_returns_unsupported_without_guessing);
  RUN_TEST(test_matcher_rejects_invalid_input);
  return UNITY_END();
}
