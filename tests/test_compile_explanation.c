#include "compiler/compile_task.h"
#include "diagnostics.h"
#include "explanations.h"
#include "matcher.h"

#include <Windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static int expect_loader_rejects(const wchar_t *path, const char *json) {
  HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  if (file == INVALID_HANDLE_VALUE) return 0;
  DWORD length = (DWORD)strlen(json);
  DWORD written = 0;
  int saved = WriteFile(file, json, length, &written, NULL) && written == length;
  CloseHandle(file);
  ExplanationSet rejected = {0};
  int accepted = explanations_load(path, &rejected);
  explanations_free(&rejected);
  DeleteFileW(path);
  return saved && !accepted;
}

static int test_loader_rejects_invalid_files(void) {
  wchar_t temp[MAX_PATH + 1];
  wchar_t path[MAX_PATH + 1];
  if (GetTempPathW(_countof(temp), temp) == 0 ||
      GetTempFileNameW(temp, L"exp", 0, path) == 0) return 0;
  int ok = expect_loader_rejects(path, "{ bad json }") &&
           expect_loader_rejects(path,
             "{\"version\":1,\"patterns\":[{\"id\":\"missing\"}]}") &&
           expect_loader_rejects(path,
             "{\"version\":1,\"patterns\":["
             "{\"id\":\"duplicate\",\"pattern\":\"a\",\"title\":\"a\",\"explanation\":\"a\",\"checkpoints\":[\"a\"]},"
             "{\"id\":\"duplicate\",\"pattern\":\"b\",\"title\":\"b\",\"explanation\":\"b\",\"checkpoints\":[\"b\"]}]}");
  ExplanationSet absent = {0};
  if (GetTempFileNameW(temp, L"abs", 0, path) == 0) return 0;
  DeleteFileW(path);
  ok = ok && !explanations_load(path, &absent);
  return ok;
}

int wmain(int argc, wchar_t **argv) {
  if (argc != 3) return EXIT_FAILURE;
  if (!test_loader_rejects_invalid_files()) return EXIT_FAILURE;
  ExplanationSet explanations = {0};
  if (!explanations_load(argv[2], &explanations)) return EXIT_FAILURE;
  CompileOptions options = {argv[1], 10000};
  CompileTask *task = compile_task_start("int main(void) { int value = 0 return value; }\n", &options);
  if (task == NULL || WaitForSingleObject(compile_task_completion_handle(task), 15000) != WAIT_OBJECT_0) {
    compile_task_destroy(task);
    return EXIT_FAILURE;
  }
  CompileResult result = {0};
  int ok = compile_task_take_result(task, &result) && result.status == COMPILE_ERROR &&
           result.diagnostics != NULL;
  if (ok) {
    DiagnosticSummary summary = diagnostic_parse(result.diagnostics);
    if (summary.error_count == 0 || summary.remaining_error_count != summary.error_count - 1) {
      ok = 0;
    } else {
      char *message = malloc(summary.first_error.message.length + 1);
      if (message == NULL) {
        ok = 0;
      } else {
        memcpy(message, summary.first_error.message.data, summary.first_error.message.length);
        message[summary.first_error.message.length] = '\0';
        MatchResult match = match_error(message, explanations.patterns, explanations.count);
        ok = match.status == MATCH_FOUND && match.matched_pattern != NULL &&
             strcmp(match.matched_pattern->id, "missing-semicolon") == 0;
        free(message);
      }
    }
    if (!ok) fwprintf(stderr, L"Unexpected compiler diagnostics:\n%S\n", result.diagnostics);
  }
  if (result.output_path != NULL) compile_output_delete(result.output_path);
  compile_result_free(&result);
  compile_task_destroy(task);
  explanations_free(&explanations);
  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
