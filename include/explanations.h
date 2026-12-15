#ifndef TASKDEPOT_EXPLANATIONS_H
#define TASKDEPOT_EXPLANATIONS_H

#include "matcher.h"

#include <wchar.h>

typedef struct {
  ErrorPattern *patterns;
  size_t count;
} ExplanationSet;

/* Reads and validates the versioned UTF-8 explanation JSON. */
int explanations_load(const wchar_t *path, ExplanationSet *out);
void explanations_free(ExplanationSet *set);

#endif
