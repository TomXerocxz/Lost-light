// made by: ccodix
// discord.gg/realitynew

#include <Windows.h>
#include <TlHelp32.h>
#include <iostream>
#include "handlehijack.h"

SYSTEM_HANDLE_INFORMATION* hInfo = nullptr;
HANDLE procHandle = NULL;
HANDLE hProcess = NULL;
HANDLE HijackedHandle = NULL;

OBJECT_ATTRIBUTES InitObjectAttributes(PUNICODE_STRING name, ULONG attributes, HANDLE hRoot, PSECURITY_DESCRIPTOR security) {
    OBJECT_ATTRIBUTES object;
    object.Length = sizeof(OBJECT_ATTRIBUTES);
    object.ObjectName = name;
    object.Attributes = attributes;
    object.RootDirectory = hRoot;
    object.SecurityDescriptor = security;
    object.SecurityQualityOfService = NULL;
    return object;
}

DWORD GetPID(LPCWSTR procName) {
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap == INVALID_HANDLE_VALUE) return 0;

    PROCESSENTRY32 procEntry = { sizeof(PROCESSENTRY32) };
    if (Process32First(hSnap, &procEntry)) {
        do {
            if (_wcsicmp(procEntry.szExeFile, procName) == 0) {
                DWORD pid = procEntry.th32ProcessID;
                CloseHandle(hSnap);
                return pid;
            }
        } while (Process32Next(hSnap, &procEntry));
    }
    CloseHandle(hSnap);
    return 0;
}

bool IsHandleValid(HANDLE handle) {
    return handle && handle != INVALID_HANDLE_VALUE;
}

void CleanUpHandles() {
    if (hInfo) { delete[] hInfo; hInfo = nullptr; }
    if (procHandle) { CloseHandle(procHandle); procHandle = NULL; }
    if (HijackedHandle) { CloseHandle(HijackedHandle); HijackedHandle = NULL; }
}

HANDLE TryHijackExistingHandle(DWORD dwTargetProcessId) {
    HMODULE Ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!Ntdll) return NULL;

    _RtlAdjustPrivilege RtlAdjustPrivilege = (_RtlAdjustPrivilege)GetProcAddress(Ntdll, "RtlAdjustPrivilege");
    _NtQuerySystemInformation NtQuerySystemInformation = (_NtQuerySystemInformation)GetProcAddress(Ntdll, "NtQuerySystemInformation");
    _NtDuplicateObject NtDuplicateObject = (_NtDuplicateObject)GetProcAddress(Ntdll, "NtDuplicateObject");
    _NtOpenProcess NtOpenProcess = (_NtOpenProcess)GetProcAddress(Ntdll, "NtOpenProcess");

    if (!RtlAdjustPrivilege || !NtQuerySystemInformation || !NtDuplicateObject || !NtOpenProcess) {
        return NULL;
    }

    BOOLEAN OldPriv;
    RtlAdjustPrivilege(SeDebugPriv, TRUE, FALSE, &OldPriv);

    OBJECT_ATTRIBUTES Obj_Attribute = InitObjectAttributes(NULL, 0, NULL, NULL);
    CLIENT_ID clientID = { 0 };
    DWORD size = sizeof(SYSTEM_HANDLE_INFORMATION);
    hInfo = (SYSTEM_HANDLE_INFORMATION*)new byte[size];
    ZeroMemory(hInfo, size);
    NTSTATUS NtRet;

    do {
        delete[] hInfo;
        size *= 1.5;
        try {
            hInfo = (SYSTEM_HANDLE_INFORMATION*)new byte[size];
            ZeroMemory(hInfo, size);
        }
        catch (std::bad_alloc) {
            CleanUpHandles();
            return NULL;
        }
        Sleep(1);
    } while ((NtRet = NtQuerySystemInformation(SystemHandleInformation, hInfo, size, NULL)) == STATUS_INFO_LENGTH_MISMATCH);

    if (!NT_SUCCESS(NtRet)) {
        CleanUpHandles();
        return NULL;
    }

    HANDLE result = NULL;

    for (unsigned int i = 0; i < hInfo->HandleCount; ++i) {
        static DWORD NumOfOpenHandles;
        GetProcessHandleCount(GetCurrentProcess(), &NumOfOpenHandles);
        if (NumOfOpenHandles > 1000) {
            break;
        }

        if (!IsHandleValid((HANDLE)hInfo->Handles[i].Handle)) {
            continue;
        }

        if (hInfo->Handles[i].ObjectTypeNumber != ProcessHandleType) {
            continue;
        }

        clientID.UniqueProcess = (PVOID)(ULONG_PTR)hInfo->Handles[i].ProcessId;

        if (procHandle) CloseHandle(procHandle);

        NtRet = NtOpenProcess(&procHandle, PROCESS_DUP_HANDLE | PROCESS_QUERY_INFORMATION, &Obj_Attribute, &clientID);
        if (!IsHandleValid(procHandle) || !NT_SUCCESS(NtRet)) {
            continue;
        }

        NtRet = NtDuplicateObject(procHandle, (HANDLE)(ULONG_PTR)hInfo->Handles[i].Handle, NtCurrentProcess, &HijackedHandle, PROCESS_ALL_ACCESS, 0, 0);
        if (!IsHandleValid(HijackedHandle) || !NT_SUCCESS(NtRet)) {
            continue;
        }

        if (GetProcessId(HijackedHandle) != dwTargetProcessId) {
            CloseHandle(HijackedHandle);
            continue;
        }

        result = HijackedHandle;
        break;
    }

    delete[] hInfo;
    hInfo = nullptr;

    return result;
}

HANDLE HijackExistingHandle(DWORD dwTargetProcessId) {
    
    HANDLE h = TryHijackExistingHandle(dwTargetProcessId);
    if (h && IsHandleValid(h)) {
        return h;
    }

    HMODULE Ntdll = GetModuleHandleW(L"ntdll.dll");
    if (Ntdll) {
        _RtlAdjustPrivilege RtlAdjustPrivilege = (_RtlAdjustPrivilege)GetProcAddress(Ntdll, "RtlAdjustPrivilege");
        if (RtlAdjustPrivilege) {
            BOOLEAN OldPriv;
            RtlAdjustPrivilege(SeDebugPriv, TRUE, FALSE, &OldPriv);
        }
    }

    h = OpenProcess(PROCESS_ALL_ACCESS, FALSE, dwTargetProcessId);
    if (h && IsHandleValid(h)) {
        return h;
    }

    std::wprintf(L"No valid handle found for target process\n");
    system("pause");
    exit(1);
    return NULL;
}
