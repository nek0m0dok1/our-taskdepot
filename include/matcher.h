#ifndef TASKDEPOT_MATCHER_H
#define TASKDEPOT_MATCHER_H

#include <stddef.h>

typedef struct {
  const char *id;
  const char *pattern;
  const char *explanation;
  const char *cause;
  int priority;
} ErrorPattern;

typedef enum { MATCH_FOUND, MATCH_UNSUPPORTED, MATCH_INVALID_INPUT } MatchStatus;

typedef struct {
  MatchStatus status;
  const ErrorPattern *matched_pattern;
  const char *original_message;
} MatchResult;

MatchResult match_error(const char *message, const ErrorPattern *patterns, size_t pattern_count);

#endif
