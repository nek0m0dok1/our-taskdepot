#include "diagnostics.h"

#include <limits.h>
#include <string.h>

typedef enum { SEVERITY_NONE, SEVERITY_ERROR, SEVERITY_OTHER } Severity;

static int consume_prefix(const char **cursor, const char *end, const char *prefix) {
  size_t length = strlen(prefix);
  if ((size_t)(end - *cursor) < length || memcmp(*cursor, prefix, length) != 0) {
    return 0;
  }
  *cursor += length;
  return 1;
}

static Severity read_severity(const char **cursor, const char *end) {
  if (consume_prefix(cursor, end, "error:") || consume_prefix(cursor, end, "fatal error:")) {
    return SEVERITY_ERROR;
  }
  if (consume_prefix(cursor, end, "warning:") || consume_prefix(cursor, end, "note:") ||
      consume_prefix(cursor, end, "remark:")) {
    return SEVERITY_OTHER;
  }
  return SEVERITY_NONE;
}

static int is_digit(char value) {
  return value >= '0' && value <= '9';
}

/* Work backward from the severity separator so a Windows drive colon stays in the path. */
static int pop_coordinate(const char *start, const char **end, unsigned int *value) {
  const char *digits = *end;
  while (digits > start && is_digit(digits[-1])) {
    --digits;
  }
  if (digits == *end || digits <= start + 1 || digits[-1] != ':') {
    return 0;
  }

  unsigned int number = 0;
  for (const char *digit = digits; digit < *end; ++digit) {
    unsigned int next = (unsigned int)(*digit - '0');
    if (number > (UINT_MAX - next) / 10u) {
      return 0;
    }
    number = number * 10u + next;
  }
  *end = digits - 1;
  *value = number;
  return 1;
}

static int is_driver(const char *start, const char *end) {
  for (const char *cursor = start; cursor < end; ++cursor) {
    if (*cursor == '/' || *cursor == '\\') {
      start = cursor + 1;
    }
  }
  const char *version = start;
  if (consume_prefix(&version, end, "clang-") && version < end && is_digit(*version)) {
    do {
      ++version;
    } while (version < end && is_digit(*version));
    if (version == end || (consume_prefix(&version, end, ".exe") && version == end)) {
      return 1;
    }
  }
  const char *tools[] = {"clang", "clang.exe", "ld.lld", "ld.lld.exe", "lld", "lld.exe"};
  for (size_t i = 0; i < sizeof(tools) / sizeof(tools[0]); ++i) {
    const char *cursor = start;
    if (consume_prefix(&cursor, end, tools[i]) && cursor == end) {
      return 1;
    }
  }
  return 0;
}

static int read_location(const char *start, const char *end, DiagnosticError *error) {
  unsigned int last;
  if (!pop_coordinate(start, &end, &last)) {
    return is_driver(start, end);
  }
  if (pop_coordinate(start, &end, &error->line)) {
    error->column = last;
  } else {
    error->line = last;
  }
  error->file = (DiagnosticText){start, (size_t)(end - start)};
  return 1;
}

static int read_error(const char *start, const char *end, int *has_qualified_diagnostic,
                      DiagnosticError *error) {
  if (start == end || *start == ' ' || *start == '\t') {
    return 0;
  }

  const char *message = start;
  Severity severity = read_severity(&message, end);
  if (severity == SEVERITY_NONE) {
    for (const char *cursor = start; cursor < end; ++cursor) {
      if (*cursor != ':' || cursor + 1 == end || cursor[1] != ' ') {
        continue;
      }
      message = cursor + 2;
      severity = read_severity(&message, end);
      if (severity != SEVERITY_NONE && read_location(start, cursor, error)) {
        *has_qualified_diagnostic = 1;
        break;
      }
      severity = SEVERITY_NONE;
    }
  } else if (*has_qualified_diagnostic) {
    /* Clang can print a continuation of a qualified message without any prefix. */
    return 0;
  }
  if (severity != SEVERITY_ERROR) {
    return 0;
  }
  while (message < end && (*message == ' ' || *message == '\t')) {
    ++message;
  }
  error->message = (DiagnosticText){message, (size_t)(end - message)};
  return 1;
}

DiagnosticSummary diagnostic_parse(const char *log) {
  DiagnosticSummary summary = {0};
  int has_qualified_diagnostic = 0;
  for (const char *start = log; start != NULL && *start != '\0';) {
    const char *newline = strchr(start, '\n');
    const char *end = newline == NULL ? start + strlen(start) : newline;
    if (end > start && end[-1] == '\r') {
      --end;
    }
    DiagnosticError error = {0};
    if (read_error(start, end, &has_qualified_diagnostic, &error)) {
      if (summary.error_count == 0) {
        summary.first_error = error;
      }
      ++summary.error_count;
    }
    start = newline == NULL ? NULL : newline + 1;
  }
  summary.remaining_error_count = summary.error_count > 0 ? summary.error_count - 1 : 0;
  return summary;
}
