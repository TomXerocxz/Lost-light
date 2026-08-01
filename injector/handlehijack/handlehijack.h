// made by: ccodix
// discord.gg/realitynew

#include "main.h"
#include <Windows.h>


OBJECT_ATTRIBUTES InitObjectAttributes(PUNICODE_STRING name, ULONG attributes,
                                       HANDLE hRoot,
                                       PSECURITY_DESCRIPTOR security);
DWORD GetPID(LPCWSTR procName);
bool IsHandleValid(HANDLE handle);
void CleanUpAndExit(LPCWSTR ErrorMessage);
HANDLE HijackExistingHandle(DWORD dwTargetProcessId);

extern SYSTEM_HANDLE_INFORMATION *hInfo;
extern HANDLE procHandle;
extern HANDLE hProcess;
extern HANDLE HijackedHandle;
