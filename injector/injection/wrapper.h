// made by: ccodix
// discord.gg/realitynew

#include "../handlehijack/handlehijack.h"
#include "injector.h"
#include <urlmon.h>
#include <windows.h>

#pragma comment(lib, "urlmon.lib")

bool DownloadFile(const char *url, const char *path) {
  return SUCCEEDED(URLDownloadToFileA(nullptr, url, path, 0, nullptr));
}

using namespace std;

bool IsCorrectTargetArchitecture(HANDLE hProc) { return true; }

DWORD GetProcessIdByName(const wchar_t *name) {
  PROCESSENTRY32 entry;
  entry.dwSize = sizeof(PROCESSENTRY32);
  HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, NULL);
  if (Process32First(snapshot, &entry) == TRUE) {
    while (Process32Next(snapshot, &entry) == TRUE) {
      if (_wcsicmp(entry.szExeFile, name) == 0) {
        CloseHandle(snapshot);
        return entry.th32ProcessID;
      }
    }
  }
  CloseHandle(snapshot);
  return 0;
}

bool InjectFromFile(const wchar_t *dllPath, const wchar_t *processName) {
  DWORD PID = GetProcessIdByName(processName);
  if (PID == 0) {
    return false;
  }

  TOKEN_PRIVILEGES priv = {0};
  HANDLE hToken = NULL;
  if (OpenProcessToken(GetCurrentProcess(),
                       TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken)) {
    priv.PrivilegeCount = 1;
    priv.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    if (LookupPrivilegeValue(NULL, SE_DEBUG_NAME, &priv.Privileges[0].Luid))
      AdjustTokenPrivileges(hToken, FALSE, &priv, 0, NULL, NULL);
    CloseHandle(hToken);
  }

  HANDLE hProc = HijackExistingHandle(PID);
  if (!hProc || !IsHandleValid(hProc)) {
    return false;
  }

  if (!IsCorrectTargetArchitecture(hProc)) {
    CloseHandle(hProc);
    return false;
  }

  if (GetFileAttributesW(dllPath) == INVALID_FILE_ATTRIBUTES) {
    CloseHandle(hProc);
    return false;
  }

  std::ifstream File(dllPath, std::ios::binary | std::ios::ate);
  if (File.fail()) {
    File.close();
    CloseHandle(hProc);
    return false;
  }

  auto FileSize = File.tellg();
  if (FileSize < 0x1000) {
    File.close();
    CloseHandle(hProc);
    return false;
  }

  BYTE *pSrcData = new BYTE[(UINT_PTR)FileSize];
  if (!pSrcData) {
    File.close();
    CloseHandle(hProc);
    return false;
  }

  File.seekg(0, std::ios::beg);
  File.read((char *)(pSrcData), FileSize);
  File.close();

  if (!ManualMapDll(hProc, pSrcData, FileSize)) {
    delete[] pSrcData;
    CloseHandle(hProc);
    return false;
  }

  delete[] pSrcData;
  CloseHandle(hProc);
  return true;
}

bool InjectFromBytes(const unsigned char *bytes, size_t size,
                     const wchar_t *processName) {
  DWORD PID = GetProcessIdByName(processName);
  if (PID == 0) {
    return false;
  }

  TOKEN_PRIVILEGES priv = {0};
  HANDLE hToken = NULL;
  if (OpenProcessToken(GetCurrentProcess(),
                       TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken)) {
    priv.PrivilegeCount = 1;
    priv.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    if (LookupPrivilegeValue(NULL, SE_DEBUG_NAME, &priv.Privileges[0].Luid))
      AdjustTokenPrivileges(hToken, FALSE, &priv, 0, NULL, NULL);
    CloseHandle(hToken);
  }

  HANDLE hProc = HijackExistingHandle(PID);
  if (!hProc || !IsHandleValid(hProc)) {
    return false;
  }

  if (!IsCorrectTargetArchitecture(hProc)) {
    CloseHandle(hProc);
    return false;
  }

  if (size < 0x1000) {
    CloseHandle(hProc);
    return false;
  }

  BYTE *pSrcData = new BYTE[size];
  if (!pSrcData) {
    CloseHandle(hProc);
    return false;
  }

  memcpy(pSrcData, bytes, size);

  if (!ManualMapDll(hProc, pSrcData, size)) {
    delete[] pSrcData;
    CloseHandle(hProc);
    return false;
  }

  delete[] pSrcData;
  CloseHandle(hProc);
  return true;
}
