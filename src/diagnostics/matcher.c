#include "matcher.h"

#include <string.h>

MatchResult match_error(const char *message, const ErrorPattern *patterns, size_t pattern_count) {
  MatchResult result = {MATCH_UNSUPPORTED, NULL, message};
  if (message == NULL || message[0] == '\0' || (pattern_count > 0 && patterns == NULL)) {
    result.status = MATCH_INVALID_INPUT;
    return result;
  }
  const ErrorPattern *best = NULL;
  for (size_t i = 0; i < pattern_count; ++i) {
    const ErrorPattern *candidate = &patterns[i];
    if (candidate->id == NULL || candidate->pattern == NULL || candidate->pattern[0] == '\0' ||
        candidate->explanation == NULL || candidate->cause == NULL ||
        strstr(message, candidate->pattern) == NULL) {
      continue;
    }
    if (best == NULL || candidate->priority > best->priority ||
        (candidate->priority == best->priority &&
         strlen(candidate->pattern) > strlen(best->pattern))) {
      best = candidate;
    }
  }
  if (best != NULL) {
    result.status = MATCH_FOUND;
    result.matched_pattern = best;
  }
  return result;
}
