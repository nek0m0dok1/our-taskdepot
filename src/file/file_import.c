#include "file_import.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

/* 読み込み可能な最大ファイルサイズ：4MiB */
#define FILE_IMPORT_MAX_SIZE (4u * 1024u * 1024u)
static const unsigned char utf8_bom[] = {0xEF, 0xBB, 0xBF};

/* 読み込んだメモリを解放する */
void file_import_free(FileImportResult *result) {
  if (result == NULL) {
    return;
  }

  free(result->content);
  result->content = NULL;
  result->length = 0;
}

static FileImportStatus read_file_contents(FILE *file, FileImportResult *contents) {
  if (fseek(file, 0, SEEK_END) != 0) {
    return FILE_IMPORT_READ_FAILED;
  }

  long file_size = ftell(file);
  if (file_size < 0) {
    return FILE_IMPORT_READ_FAILED;
  }
  if ((unsigned long)file_size > FILE_IMPORT_MAX_SIZE) {
    return FILE_IMPORT_TOO_LARGE;
  }
  if (fseek(file, 0, SEEK_SET) != 0) {
    return FILE_IMPORT_READ_FAILED;
  }

  const size_t length = (size_t)file_size;
  contents->content = malloc(length + 1);
  if (contents->content == NULL) {
    return FILE_IMPORT_OUT_OF_MEMORY;
  }
  if (fread(contents->content, 1, length, file) != length) {
    return FILE_IMPORT_READ_FAILED;
  }
  contents->length = length;
  return FILE_IMPORT_OK;
}

static FileImportStatus prepare_utf8_contents(FileImportResult *contents) {
  char *buffer = contents->content;
  size_t length = contents->length;
  if (length >= sizeof(utf8_bom) && memcmp(buffer, utf8_bom, sizeof(utf8_bom)) == 0) {
    length -= sizeof(utf8_bom);
    memmove(buffer, buffer + sizeof(utf8_bom), length);
  }

  /* C言語の文字列として扱えないNULバイトを拒否 */
  if (memchr(buffer, '\0', length) != NULL) {
    return FILE_IMPORT_INVALID_ENCODING;
  }
  if (length != 0 &&
      MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, buffer, (int)length, NULL, 0) == 0) {
    return FILE_IMPORT_INVALID_ENCODING;
  }

  buffer[length] = '\0';
  contents->length = length;
  return FILE_IMPORT_OK;
}

FileImportStatus file_import_read(const wchar_t *path, FileImportResult *result) {
  if (result == NULL || result->content != NULL) {
    return FILE_IMPORT_INVALID_ARGUMENT;
  }
  result->length = 0;
  if (path == NULL || path[0] == L'\0') {
    return FILE_IMPORT_INVALID_ARGUMENT;
  }

  FILE *file = NULL;
  if (_wfopen_s(&file, path, L"rb") != 0 || file == NULL) {
    return FILE_IMPORT_OPEN_FAILED;
  }

  FileImportResult contents = {0};
  FileImportStatus status = read_file_contents(file, &contents);
  fclose(file);
  if (status == FILE_IMPORT_OK) {
    status = prepare_utf8_contents(&contents);
  }
  if (status != FILE_IMPORT_OK) {
    file_import_free(&contents);
    return status;
  }

  *result = contents;
  return FILE_IMPORT_OK;
}
