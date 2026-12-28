#pragma once
#include <windows.h>
#include "json.h"
#include <shlobj.h>
static char bytes[CAP * 3];
static const wchar_t *saveName = L"survivors.json";
static bool save(void) {
  if (!transfer(false))
    return false;
  int len = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, json, pos, bytes,
                                sizeof bytes, NULL, NULL);
  if (!len)
    return false;
  FILE *f = _wfopen(L"survivors.tmp", L"wb");
  if (!f)
    return false;
  bool ok = fwrite(bytes, 1, len, f) == len;
  if (fclose(f) || !ok)
    return false;
  if (GetFileAttributes(saveName) != INVALID_FILE_ATTRIBUTES &&
      !CopyFile(saveName, L"survivors.bak", FALSE))
    return false;
  return MoveFileEx(L"survivors.tmp", saveName,
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}
static bool loadData(void) {
  wchar_t path[MAX_PATH];
  if (FAILED(SHGetFolderPath(NULL, CSIDL_LOCAL_APPDATA | CSIDL_FLAG_CREATE,
                             NULL, 0, path)) ||
      !SetCurrentDirectory(path))
    return false;
  CreateDirectory(L"ZomboidManager", NULL);
  if (!SetCurrentDirectory(L"ZomboidManager"))
    return false;
  FILE *f = _wfopen(saveName, L"rb");
  if (!f) {
    if (GetFileAttributes(saveName) != INVALID_FILE_ATTRIBUTES ||
        GetLastError() != ERROR_FILE_NOT_FOUND)
      return false;
    defaults();
    return save();
  }
  size_t n = fread(bytes, 1, sizeof bytes, f);
  bool ok = feof(f) && !ferror(f);
  fclose(f);
  if (!ok || memchr(bytes, 0, n))
    return false;
  int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes, n,
                                   json, CAP - 1);
  json[length] = 0;
  return length && transfer(true);
}
