#ifndef TASKDEPOT_DIAGNOSTICS_H
#define TASKDEPOT_DIAGNOSTICS_H

#include <stddef.h>

/* A UTF-8 byte range in the original log, valid for as long as the log is valid. */
typedef struct {
  const char *data;
  size_t length;
} DiagnosticText;

typedef struct {
  DiagnosticText message;
  DiagnosticText file;
  unsigned int line;
  unsigned int column;
} DiagnosticError;

typedef struct {
  DiagnosticError first_error;
  size_t error_count;
  size_t remaining_error_count;
} DiagnosticSummary;

/* Parse a NUL-terminated UTF-8 log. Absent text is {NULL, 0}; absent coordinates are zero. */
DiagnosticSummary diagnostic_parse(const char *log);

#endif
