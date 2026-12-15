#include "explanations.h"

#include <Windows.h>
#include <cJSON.h>
#include <stdlib.h>
#include <string.h>
#include <strsafe.h>

#define EXPLANATIONS_FILE_LIMIT (256u * 1024u)
#define EXPLANATION_TEXT_LIMIT 4096u

static char *copy_string(const cJSON *object, const char *name, int required) {
  const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, name);
  if (!cJSON_IsString(item) || item->valuestring == NULL ||
      strlen(item->valuestring) > EXPLANATION_TEXT_LIMIT ||
      (required && item->valuestring[0] == '\0')) return NULL;
  return _strdup(item->valuestring);
}

void explanations_free(ExplanationSet *set) {
  if (set == NULL) return;
  for (size_t i = 0; i < set->count; ++i) {
    free((void *)set->patterns[i].id);
    free((void *)set->patterns[i].pattern);
    free((void *)set->patterns[i].explanation);
    free((void *)set->patterns[i].cause);
  }
  free(set->patterns);
  *set = (ExplanationSet){0};
}

int explanations_load(const wchar_t *path, ExplanationSet *out) {
  if (path == NULL || out == NULL) return 0;
  HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                            FILE_ATTRIBUTE_NORMAL, NULL);
  if (file == INVALID_HANDLE_VALUE) return 0;
  LARGE_INTEGER size;
  if (!GetFileSizeEx(file, &size) || size.QuadPart <= 0 ||
      size.QuadPart > EXPLANATIONS_FILE_LIMIT) {
    CloseHandle(file);
    return 0;
  }
  size_t length = (size_t)size.QuadPart;
  char *bytes = malloc(length + 1);
  DWORD read = 0;
  int read_ok = bytes != NULL && ReadFile(file, bytes, (DWORD)length, &read, NULL) && read == length;
  CloseHandle(file);
  if (!read_ok) {
    free(bytes);
    return 0;
  }
  bytes[length] = '\0';
  const cJSON *root = cJSON_ParseWithLengthOpts(bytes, length + 1, NULL, 1);
  free(bytes);
  const cJSON *version = cJSON_GetObjectItemCaseSensitive(root, "version");
  const cJSON *items = cJSON_GetObjectItemCaseSensitive(root, "patterns");
  if (!cJSON_IsObject(root) || !cJSON_IsNumber(version) || version->valuedouble != 1.0 ||
      !cJSON_IsArray(items) || cJSON_GetArraySize(items) == 0 || cJSON_GetArraySize(items) > 100) {
    cJSON_Delete((cJSON *)root);
    return 0;
  }
  size_t count = (size_t)cJSON_GetArraySize(items);
  ExplanationSet loaded = {calloc(count, sizeof(ErrorPattern)), 0};
  if (loaded.patterns == NULL) {
    cJSON_Delete((cJSON *)root);
    return 0;
  }
  int valid = 1;
  cJSON *item;
  cJSON_ArrayForEach(item, items) {
    ErrorPattern *pattern = &loaded.patterns[loaded.count];
    char *title = copy_string(item, "title", 1);
    char *explanation = copy_string(item, "explanation", 1);
    cJSON *checkpoints = cJSON_GetObjectItemCaseSensitive(item, "checkpoints");
    pattern->id = copy_string(item, "id", 1);
    pattern->pattern = copy_string(item, "pattern", 1);
    pattern->priority = cJSON_IsNumber(cJSON_GetObjectItemCaseSensitive(item, "priority"))
                            ? cJSON_GetObjectItemCaseSensitive(item, "priority")->valueint
                            : 0;
    if (!cJSON_IsArray(checkpoints) || cJSON_GetArraySize(checkpoints) == 0 ||
        cJSON_GetArraySize(checkpoints) > 16) valid = 0;
    size_t cap = 1;
    if (cJSON_IsArray(checkpoints)) {
      cJSON *point;
      cJSON_ArrayForEach(point, checkpoints) {
        size_t point_length = cJSON_IsString(point) && point->valuestring != NULL
                                  ? strlen(point->valuestring)
                                  : EXPLANATION_TEXT_LIMIT + 1u;
        size_t separator = cap > 1 ? 1u : 0u;
        if (point_length > EXPLANATION_TEXT_LIMIT || cap > EXPLANATION_TEXT_LIMIT ||
            separator > EXPLANATION_TEXT_LIMIT - cap ||
            point_length > EXPLANATION_TEXT_LIMIT - cap - separator) {
          valid = 0;
          break;
        }
        cap += point_length + separator;
      }
    }
    char *cause = valid ? calloc(cap, 1) : NULL;
    if (cause != NULL) {
      cJSON *point;
      cJSON_ArrayForEach(point, checkpoints) {
        if (cause[0] != '\0') strcat_s(cause, cap, "\n");
        strcat_s(cause, cap, point->valuestring);
      }
    }
    size_t explanation_length = title != NULL && explanation != NULL
                                    ? strlen(title) + strlen(explanation) + 4
                                    : 0;
    char *description = explanation_length != 0 ? malloc(explanation_length) : NULL;
    if (description != NULL) StringCchPrintfA(description, explanation_length, "%s: %s", title, explanation);
    free(title);
    free(explanation);
    pattern->explanation = description;
    pattern->cause = cause;
    if (pattern->id == NULL || pattern->pattern == NULL || pattern->explanation == NULL ||
        pattern->cause == NULL) valid = 0;
    for (size_t i = 0; valid && i < loaded.count; ++i) {
      if (strcmp(pattern->id, loaded.patterns[i].id) == 0) valid = 0;
    }
    if (!valid) break;
    ++loaded.count;
  }
  cJSON_Delete((cJSON *)root);
  if (!valid || loaded.count != count) {
    /* Include the partially initialized entry in cleanup. */
    if (loaded.count < count) ++loaded.count;
    explanations_free(&loaded);
    return 0;
  }
  *out = loaded;
  return 1;
}
