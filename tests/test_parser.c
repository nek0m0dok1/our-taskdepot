#include "diagnostics.h"
#include "unity.h"

#include <string.h>

void setUp(void) {
}

void tearDown(void) {
}

static void assert_text(const char *expected, DiagnosticText actual) {
  TEST_ASSERT_EQUAL_size_t(strlen(expected), actual.length);
  TEST_ASSERT_NOT_NULL(actual.data);
  TEST_ASSERT_EQUAL_MEMORY(expected, actual.data, actual.length);
}

static void test_windows_paths_and_diagnostic_kinds(void) {
  const char *log = "C:\\My Project\\main.c:2:3: warning: unused variable 'unused'\r\n"
                    "C:\\My Project\\main.c:3:10: error: use of undeclared identifier 'missing'\r\n"
                    "    3 |   return missing; /* error: ignored */\r\n"
                    "      |          ^\r\n"
                    "main.c:1:1: note: related declaration: error: ignored\r\n"
                    "next.c:4:2: fatal error: 'missing.h' file not found\r\n"
                    "1 warning and 2 errors generated.\r\n";
  DiagnosticSummary summary = diagnostic_parse(log);
  assert_text("use of undeclared identifier 'missing'", summary.first_error.message);
  assert_text("C:\\My Project\\main.c", summary.first_error.file);
  TEST_ASSERT_EQUAL_UINT(3, summary.first_error.line);
  TEST_ASSERT_EQUAL_UINT(10, summary.first_error.column);
  TEST_ASSERT_EQUAL_size_t(2, summary.error_count);
}

static void test_first_error_and_counts(void) {
  /* LLVM-MinGW UCRT clang 23.1.4, with -fsyntax-only -fno-color-diagnostics. */
  const char *log = "fixture.c:1:2: warning: parser fixture [-W#warnings]\r\n"
                    "    1 | #warning parser fixture\r\n"
                    "      |  ^\r\n"
                    "fixture.c:3:3: error: use of undeclared identifier 'first'\r\n"
                    "    3 |   first = 1;\r\n"
                    "      |   ^~~~~\r\n"
                    "fixture.c:4:3: error: use of undeclared identifier 'second'\r\n"
                    "    4 |   second = 2;\r\n"
                    "      |   ^~~~~~\r\n"
                    "1 warning and 2 errors generated.\r\n";
  DiagnosticSummary summary = diagnostic_parse(log);
  assert_text("use of undeclared identifier 'first'", summary.first_error.message);
  assert_text("fixture.c", summary.first_error.file);
  TEST_ASSERT_EQUAL_UINT(3, summary.first_error.line);
  TEST_ASSERT_EQUAL_UINT(3, summary.first_error.column);
  TEST_ASSERT_EQUAL_size_t(2, summary.error_count);
  TEST_ASSERT_EQUAL_size_t(1, summary.remaining_error_count);
}

static void test_missing_column_and_final_newline(void) {
  DiagnosticSummary summary = diagnostic_parse("main.c:8: error: expected expression");
  assert_text("expected expression", summary.first_error.message);
  assert_text("main.c", summary.first_error.file);
  TEST_ASSERT_EQUAL_UINT(8, summary.first_error.line);
  TEST_ASSERT_EQUAL_UINT(0, summary.first_error.column);
  TEST_ASSERT_EQUAL_size_t(1, summary.error_count);
  TEST_ASSERT_EQUAL_size_t(0, summary.remaining_error_count);
}

static void test_locationless_errors(void) {
  const char *logs[] = {"clang: error: no input files", "clang-23: error: no input files",
                        "error: no input files"};
  for (size_t i = 0; i < sizeof(logs) / sizeof(logs[0]); ++i) {
    DiagnosticSummary summary = diagnostic_parse(logs[i]);
    assert_text("no input files", summary.first_error.message);
    TEST_ASSERT_NULL(summary.first_error.file.data);
    TEST_ASSERT_EQUAL_UINT(0, summary.first_error.line);
    TEST_ASSERT_EQUAL_UINT(0, summary.first_error.column);
    TEST_ASSERT_EQUAL_size_t(1, summary.error_count);
    TEST_ASSERT_EQUAL_size_t(0, summary.remaining_error_count);
  }
}

static void test_no_errors(void) {
  const char *logs[] = {NULL, "", "\r\n", "random text: error: ignored\n",
                        "test.c:1:1: warning: error: this is still a warning\n"
                        "test.c:999999999999999999999999: error: invalid line number\n"
                        "1 warning generated.\n"};
  for (size_t i = 0; i < sizeof(logs) / sizeof(logs[0]); ++i) {
    DiagnosticSummary summary = diagnostic_parse(logs[i]);
    TEST_ASSERT_EQUAL_size_t(0, summary.error_count);
    TEST_ASSERT_EQUAL_size_t(0, summary.remaining_error_count);
    TEST_ASSERT_NULL(summary.first_error.message.data);
    TEST_ASSERT_NULL(summary.first_error.file.data);
  }
}

static void test_warning_continuation(void) {
  /* LLVM-MinGW UCRT clang 23.1.4 output for a pragma message with an embedded newline. */
  const char *log = "fixture.c:1:9: warning: first\r\n"
                    "error: false positive [-W#pragma-messages]\r\n"
                    "    1 | #pragma message(\"first\\nerror: false positive\")\r\n"
                    "      |         ^\r\n"
                    "1 warning generated.\r\n";
  DiagnosticSummary summary = diagnostic_parse(log);
  TEST_ASSERT_EQUAL_size_t(0, summary.error_count);
  TEST_ASSERT_NULL(summary.first_error.message.data);
}

static void test_virtual_filename_with_severity_text(void) {
  DiagnosticSummary summary =
      diagnostic_parse("virtual: warning: name.c:41:3: error: expected expression\n");
  TEST_ASSERT_EQUAL_size_t(1, summary.error_count);
  assert_text("virtual: warning: name.c", summary.first_error.file);
  assert_text("expected expression", summary.first_error.message);
  TEST_ASSERT_EQUAL_UINT(41, summary.first_error.line);
  TEST_ASSERT_EQUAL_UINT(3, summary.first_error.column);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_windows_paths_and_diagnostic_kinds);
  RUN_TEST(test_first_error_and_counts);
  RUN_TEST(test_missing_column_and_final_newline);
  RUN_TEST(test_locationless_errors);
  RUN_TEST(test_no_errors);
  RUN_TEST(test_warning_continuation);
  RUN_TEST(test_virtual_filename_with_severity_text);
  return UNITY_END();
}
