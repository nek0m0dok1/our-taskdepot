#include "../resources/resource.h"

#include "compiler/compile_task.h"
#include "diagnostics.h"
#include "explanations.h"

#include <windows.h>
#include <limits.h>
#include <stdint.h>
#include <strsafe.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#define COMPILE_TIMER_ID 1
#define COMPILE_TIMER_INTERVAL 100

static ExplanationSet explanations;

typedef struct {
  wchar_t *data;
  size_t length;
  size_t capacity;
  int failed;
} WideBuilder;

static wchar_t *utf8_to_wide(const char *text, size_t length) {
  if (text == NULL || length > INT_MAX) return NULL;
  int count = MultiByteToWideChar(CP_UTF8, 0, text, (int)length, NULL, 0);
  if (count == 0 && length != 0) return NULL;
  wchar_t *wide = calloc((size_t)count + 1, sizeof(*wide));
  if (wide == NULL) return NULL;
  if (count != 0 && !MultiByteToWideChar(CP_UTF8, 0, text, (int)length, wide, count)) {
    free(wide);
    return NULL;
  }
  return wide;
}

static int builder_reserve(WideBuilder *builder, size_t additional) {
  if (builder->failed || additional > SIZE_MAX - builder->length - 1) return 0;
  size_t needed = builder->length + additional + 1;
  if (needed <= builder->capacity) return 1;
  size_t capacity = builder->capacity != 0 ? builder->capacity : 256;
  while (capacity < needed) {
    if (capacity > SIZE_MAX / 2) {
      capacity = needed;
      break;
    }
    capacity *= 2;
  }
  if (capacity > SIZE_MAX / sizeof(*builder->data)) return 0;
  wchar_t *data = realloc(builder->data, capacity * sizeof(*data));
  if (data == NULL) return 0;
  builder->data = data;
  builder->capacity = capacity;
  return 1;
}

static int builder_append(WideBuilder *builder, const wchar_t *text) {
  if (builder->failed || text == NULL) return !builder->failed;
  size_t normalized_length = 0;
  for (size_t i = 0; text[i] != L'\0'; ++i) {
    if (text[i] == L'\r' || text[i] == L'\n') {
      if (normalized_length > SIZE_MAX - 2) goto failed;
      normalized_length += 2;
      if (text[i] == L'\r' && text[i + 1] == L'\n') ++i;
    } else {
      if (normalized_length == SIZE_MAX) goto failed;
      ++normalized_length;
    }
  }
  if (!builder_reserve(builder, normalized_length)) goto failed;
  for (size_t i = 0; text[i] != L'\0'; ++i) {
    if (text[i] == L'\r' || text[i] == L'\n') {
      builder->data[builder->length++] = L'\r';
      builder->data[builder->length++] = L'\n';
      if (text[i] == L'\r' && text[i + 1] == L'\n') ++i;
    } else {
      builder->data[builder->length++] = text[i];
    }
  }
  builder->data[builder->length] = L'\0';
  return 1;

failed:
  builder->failed = 1;
  return 0;
}

static int builder_append_format(WideBuilder *builder, const wchar_t *format, ...) {
  wchar_t formatted[256];
  va_list args;
  va_start(args, format);
  HRESULT status = StringCchVPrintfW(formatted, _countof(formatted), format, args);
  va_end(args);
  if (FAILED(status)) {
    builder->failed = 1;
    return 0;
  }
  return builder_append(builder, formatted);
}

static void set_result(HWND dialog, const wchar_t *text) {
  SetDlgItemTextW(dialog, IDC_RESULT, text != NULL ? text : L"結果を表示できませんでした。");
}

static void finish_result(HWND dialog, CompileResult *result) {
  wchar_t *raw = utf8_to_wide(result->diagnostics, result->diagnostics != NULL
                                                       ? strlen(result->diagnostics)
                                                       : 0);
  WideBuilder view = {0};
  switch (result->status) {
    case COMPILE_SUCCESS:
      builder_append(&view, L"コンパイルに成功しました。\n");
      SetDlgItemTextW(dialog, IDC_STATUS, L"コンパイルに成功しました。");
      break;
    case COMPILE_ERROR: {
      DiagnosticSummary summary = diagnostic_parse(result->diagnostics);
      if (summary.error_count == 0) {
        builder_append(&view, L"コンパイルに失敗しました。診断を解析できませんでした。\n");
        SetDlgItemTextW(dialog, IDC_STATUS, L"コンパイルエラーが見つかりました。");
      } else {
        char *message = malloc(summary.first_error.message.length + 1);
        if (message != NULL) {
          memcpy(message, summary.first_error.message.data, summary.first_error.message.length);
          message[summary.first_error.message.length] = '\0';
          MatchResult match = match_error(message, explanations.patterns, explanations.count);
          wchar_t *original = utf8_to_wide(summary.first_error.message.data,
                                           summary.first_error.message.length);
          if (match.status == MATCH_FOUND) {
            const ErrorPattern *pattern = match.matched_pattern;
            wchar_t *explanation = utf8_to_wide(pattern->explanation, strlen(pattern->explanation));
            wchar_t *cause = utf8_to_wide(pattern->cause, strlen(pattern->cause));
            builder_append(&view, L"最初のエラー\n");
            builder_append(&view, explanation != NULL ? explanation : L"");
            builder_append(&view, L"\n\n考えられる原因・確認点\n");
            builder_append(&view, cause != NULL ? cause : L"");
            builder_append(&view, L"\n");
            free(explanation);
            free(cause);
            SetDlgItemTextW(dialog, IDC_STATUS, L"エラーの解説を表示しました。");
          } else {
            builder_append(&view, L"このエラーの解説は未対応です。\n");
            SetDlgItemTextW(dialog, IDC_STATUS, L"未対応のエラーです。元ログを確認してください。");
          }
          if (original != NULL) {
            builder_append(&view, L"診断メッセージ: ");
            builder_append(&view, original);
            builder_append(&view, L"\n");
          }
          if (summary.first_error.file.data != NULL) {
            wchar_t *file = utf8_to_wide(summary.first_error.file.data, summary.first_error.file.length);
            builder_append_format(&view, L"場所: %s:%u:%u\n", file != NULL ? file : L"",
                                  summary.first_error.line, summary.first_error.column);
            free(file);
          }
          builder_append_format(&view, L"残りのエラー: %zu 件\n", summary.remaining_error_count);
          free(original);
          free(message);
        }
      }
      break;
    }
    case COMPILE_LAUNCH_ERROR:
      builder_append(&view, L"コンパイラを起動できませんでした。配置を確認してください。\n");
      SetDlgItemTextW(dialog, IDC_STATUS, L"コンパイラの起動に失敗しました。");
      break;
    case COMPILE_TIMEOUT:
      builder_append(&view, L"コンパイルがタイムアウトしました。\n");
      SetDlgItemTextW(dialog, IDC_STATUS, L"コンパイルが時間切れになりました。");
      break;
    case COMPILE_CANCELLED:
      builder_append(&view, L"コンパイルを中断しました。\n");
      SetDlgItemTextW(dialog, IDC_STATUS, L"コンパイルを中断しました。");
      break;
    default:
      builder_append(&view, L"コンパイルを完了できませんでした。\n");
      SetDlgItemTextW(dialog, IDC_STATUS, L"コンパイル処理に失敗しました。");
      break;
  }
  if (raw != NULL && raw[0] != L'\0') {
    builder_append(&view, L"\n元のコンパイラログ\n");
    builder_append(&view, raw);
  }
  if (result->logs_truncated) builder_append(&view, L"\n(ログは上限により一部省略されました)\n");
  if (result->cleanup_failed) {
    builder_append(&view, L"\n一時ファイルの一部を削除できませんでした。後で残存ファイルを回収します。\n");
    SetDlgItemTextW(dialog, IDC_STATUS, L"一時ファイルを削除できませんでした。次回起動時に再回収します。");
  }
  if (view.failed) {
    set_result(dialog, raw != NULL ? raw : L"結果の表示用メモリを確保できませんでした。");
  } else {
    set_result(dialog, view.data);
  }
  free(raw);
  free(view.data);
}

static void poll_task(HWND dialog) {
  CompileTask *task = (CompileTask *)GetWindowLongPtrW(dialog, DWLP_USER);
  if (task == NULL) return;
  CompileResult result = {0};
  if (!compile_task_take_result(task, &result)) return;
  KillTimer(dialog, COMPILE_TIMER_ID);
  compile_task_destroy(task);
  SetWindowLongPtrW(dialog, DWLP_USER, 0);
  EnableWindow(GetDlgItem(dialog, IDC_RUN), TRUE);
  int output_deleted = result.output_path == NULL || compile_output_delete(result.output_path);
  result.cleanup_failed = result.cleanup_failed || !output_deleted;
  finish_result(dialog, &result);
  compile_result_free(&result);
}

static BOOL start_compile(HWND dialog) {
  if (GetWindowLongPtrW(dialog, DWLP_USER) != 0) return FALSE;
  int source_chars = GetWindowTextLengthW(GetDlgItem(dialog, IDC_SOURCE));
  wchar_t *wide = calloc((size_t)source_chars + 1, sizeof(*wide));
  if (wide == NULL) return FALSE;
  GetDlgItemTextW(dialog, IDC_SOURCE, wide, source_chars + 1);
  int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, -1, NULL, 0, NULL, NULL);
  char *source = bytes > 0 ? malloc((size_t)bytes) : NULL;
  if (source == NULL || !WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, -1,
                                              source, bytes, NULL, NULL)) {
    free(wide);
    free(source);
    return FALSE;
  }
  free(wide);
  CompileTask *task = compile_task_start(source, NULL);
  free(source);
  if (task == NULL) return FALSE;
  SetWindowLongPtrW(dialog, DWLP_USER, (LONG_PTR)task);
  EnableWindow(GetDlgItem(dialog, IDC_RUN), FALSE);
  SetDlgItemTextW(dialog, IDC_STATUS, L"コンパイル中です…");
  set_result(dialog, L"");
  if (SetTimer(dialog, COMPILE_TIMER_ID, COMPILE_TIMER_INTERVAL, NULL) == 0) {
    compile_task_destroy(task);
    SetWindowLongPtrW(dialog, DWLP_USER, 0);
    EnableWindow(GetDlgItem(dialog, IDC_RUN), TRUE);
    return FALSE;
  }
  return TRUE;
}

static INT_PTR CALLBACK main_dialog_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam) {
  (void)lparam;
  if (message == WM_INITDIALOG) {
    int recovery = compile_recover_workspaces();
    if (recovery != 0) {
      if (!compile_probe_workspace()) {
        MessageBoxW(dialog,
                    L"前回の一時ファイルを回収できず、新しい安全な作業領域も作成できません。アプリを終了します。",
                    L"一時ファイルの回収", MB_OK | MB_ICONERROR);
        EndDialog(dialog, -1);
        return FALSE;
      }
      const wchar_t *prompt = recovery < 0
                                  ? L"前回の一時ファイルの確認に失敗しました。新しい安全な作業領域は利用できます。続行しますか？"
                                  : L"前回の作業で作成された一時ファイルの一部を削除できませんでした。アプリの使用を続行しますか？";
      if (MessageBoxW(dialog, prompt, L"一時ファイルの回収", MB_YESNO | MB_ICONWARNING |
                                                                  MB_DEFBUTTON2) != IDYES) {
        EndDialog(dialog, 0);
        return FALSE;
      }
    }
    SendDlgItemMessageW(dialog, IDC_RESULT, EM_SETLIMITTEXT, 8u * 1024u * 1024u, 0);
    wchar_t path[MAX_PATH + 1];
    DWORD length = GetModuleFileNameW(NULL, path, _countof(path));
    if (length > 0 && length < _countof(path)) {
      wchar_t *slash = wcsrchr(path, L'\\');
      if (slash != NULL) {
        StringCchCopyW(slash + 1, _countof(path) - (size_t)(slash + 1 - path),
                       L"explanations.json");
        explanations_load(path, &explanations);
      }
    }
    return TRUE;
  }
  if (message == WM_TIMER && wparam == COMPILE_TIMER_ID) {
    poll_task(dialog);
    return TRUE;
  }
  if (message == WM_COMMAND && LOWORD(wparam) == IDC_RUN) {
    if (!start_compile(dialog)) {
      SetDlgItemTextW(dialog, IDC_STATUS, L"コンパイルを開始できませんでした。");
      set_result(dialog, L"ソースの変換またはコンパイルタスクの起動に失敗しました。");
    }
    return TRUE;
  }
  if (message == WM_CLOSE || (message == WM_COMMAND && LOWORD(wparam) == IDCANCEL)) {
    KillTimer(dialog, COMPILE_TIMER_ID);
    CompileTask *task = (CompileTask *)GetWindowLongPtrW(dialog, DWLP_USER);
    if (task != NULL) {
      compile_task_destroy(task);
      SetWindowLongPtrW(dialog, DWLP_USER, 0);
    }
    explanations_free(&explanations);
    EndDialog(dialog, 0);
    return TRUE;
  }
  return FALSE;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous_instance, PWSTR command_line,
                    int show_command) {
  (void)previous_instance;
  (void)command_line;
  (void)show_command;
  return DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_MAIN), NULL, main_dialog_proc, 0) == -1;
}
