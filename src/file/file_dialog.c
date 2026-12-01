#include "file_dialog.h"

#include <commdlg.h>

/* Windows標準のファイル選択ダイアログを開く */
FileDialogStatus file_dialog_open(HWND owner, wchar_t *path, size_t path_capacity) {
  if (path == NULL || path_capacity == 0) {
    return FILE_DIALOG_INVALID_ARGUMENT;
  }

  wchar_t selected_path[32768] = {0};
  OPENFILENAMEW dialog = {0};
  dialog.lStructSize = sizeof(dialog);
  dialog.hwndOwner = owner;
  dialog.lpstrFilter = L"C Source Files (*.c)\0*.c\0All Files (*.*)\0*.*\0";
  dialog.lpstrFile = selected_path;
  dialog.nMaxFile = (DWORD)(sizeof(selected_path) / sizeof(selected_path[0]));
  dialog.lpstrTitle = L"Cソースファイルを開く";
  dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

  if (GetOpenFileNameW(&dialog) == FALSE) {
    return CommDlgExtendedError() == 0 ? FILE_DIALOG_CANCELLED : FILE_DIALOG_ERROR;
  }

  size_t selected_length = wcslen(selected_path);

  if (selected_length >= path_capacity) {
    return FILE_DIALOG_INVALID_ARGUMENT;
  }

  if (wcscpy_s(path, path_capacity, selected_path) != 0) {
    return FILE_DIALOG_ERROR;
  }

  return FILE_DIALOG_OK;
}
