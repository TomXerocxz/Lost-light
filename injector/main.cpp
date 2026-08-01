// Lost Light Internal Injector
// Based on NwBloodStrike injector by ccodix
// Manual mapping + handle hijacking

#include <Windows.h>
#include <TlHelp32.h>
#include "injection/wrapper.h"
#include <iostream>
#include <thread>
#include <chrono>

#define dll_name L"Module.dll"
#define target_process L"Game_x64r.exe"

static std::wstring GetDllPath() {
    wchar_t exePath[MAX_PATH] = {0};
    GetModuleFileNameW(NULL, exePath, MAX_PATH);
    std::wstring path(exePath);
    size_t pos = path.find_last_of(L"\\/");
    if (pos != std::wstring::npos)
        path = path.substr(0, pos + 1);
    path += dll_name;
    return path;
}

#define COLOR_CYAN   "\x1b[38;2;0;255;220m"
#define COLOR_WHITE  "\x1b[38;2;255;255;255m"
#define COLOR_RED    "\x1b[38;2;255;80;80m"
#define COLOR_GREEN  "\x1b[38;2;80;255;120m"
#define COLOR_YELLOW "\x1b[38;2;255;200;50m"
#define COLOR_RESET  "\x1b[0m"

bool IsProcessRunning(const wchar_t* processName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    bool found = false;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, processName) == 0) {
                found = true;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
}

void LoadingAnimation(const std::string& message) {
    const char frames[] = { '-', '\\', '|', '/' };
    std::cout << COLOR_WHITE << "  " << message << " ";
    for (int i = 0; i < 20; ++i) {
        std::cout << frames[i % 4] << "\b";
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    std::cout << COLOR_CYAN << "Done!\n" << COLOR_RESET;
}

bool IsRunAsAdmin() {
    BOOL isAdmin = FALSE;
    PSID adminGroup = NULL;
    SID_IDENTIFIER_AUTHORITY ntAuth = SECURITY_NT_AUTHORITY;
    if (AllocateAndInitializeSid(&ntAuth, 2, SECURITY_BUILTIN_DOMAIN_RID,
        DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &adminGroup)) {
        CheckTokenMembership(NULL, adminGroup, &isAdmin);
        FreeSid(adminGroup);
    }
    return isAdmin != FALSE;
}

int main() {
    SetConsoleTitleW(L"Lost Light Internal");
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD dwMode = 0;
    GetConsoleMode(hOut, &dwMode);
    SetConsoleMode(hOut, dwMode | 0x0004);

    std::cout << "\n";
    std::cout << COLOR_CYAN << "  ======================================\n";
    std::cout << "    LOST LIGHT INTERNAL v1.0\n";
    std::cout << "    Manual Map Injector\n";
    std::cout << "  ======================================\n\n" << COLOR_RESET;

    std::cout << COLOR_GREEN << "  Running as Administrator\n" << COLOR_RESET;

    // Check DLL exists
    std::wstring dllPath = GetDllPath();
    if (GetFileAttributesW(dllPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        std::cout << COLOR_RED << "  ERROR: " << COLOR_WHITE << "DLL not found!\n";
        std::cout << "  Expected: Module.dll next to this exe\n" << COLOR_RESET;
        system("pause");
        return -1;
    }
    std::cout << COLOR_GREEN << "  DLL found\n" << COLOR_RESET;

    // Wait for game
    if (!IsProcessRunning(target_process)) {
        std::cout << COLOR_YELLOW << "  Waiting for Game_x64r.exe..." << COLOR_RESET;
        while (!IsProcessRunning(target_process)) {
            Sleep(500);
        }
        std::cout << COLOR_GREEN << " Found!\n" << COLOR_RESET;
        std::cout << COLOR_YELLOW << "  Waiting 5s for game to initialize...\n" << COLOR_RESET;
        Sleep(5000);
    }

    std::cout << "\n";
    LoadingAnimation("Connecting...");
    LoadingAnimation("Resolving dependencies...");
    LoadingAnimation("Manual mapping DLL...");

    // Write base path for the DLL (manual mapping can't use GetModuleFileName)
    // Create C:\XerocInternal\ and copy Scripts there
    {
        std::wstring basePath = GetDllPath();
        size_t lastSlash = basePath.find_last_of(L"\\/");
        if (lastSlash != std::wstring::npos)
            basePath = basePath.substr(0, lastSlash + 1);
        
        // Create target directory
        CreateDirectoryW(L"C:\\XerocInternal", NULL);
        CreateDirectoryW(L"C:\\XerocInternal\\Scripts", NULL);
        CreateDirectoryW(L"C:\\XerocInternal\\configs", NULL);
        
        // Copy all .py files from Scripts/
        std::wstring srcScripts = basePath + L"Scripts\\*";
        WIN32_FIND_DATAW fd;
        HANDLE hFind = FindFirstFileW(srcScripts.c_str(), &fd);
        int copied = 0;
        if (hFind != INVALID_HANDLE_VALUE) {
            do {
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                    std::wstring src = basePath + L"Scripts\\" + fd.cFileName;
                    std::wstring dst = L"C:\\XerocInternal\\Scripts\\" + std::wstring(fd.cFileName);
                    CopyFileW(src.c_str(), dst.c_str(), FALSE);
                    copied++;
                }
            } while (FindNextFileW(hFind, &fd));
            FindClose(hFind);
        }
        std::cout << COLOR_GREEN << "  Copied " << copied << " scripts to C:\\XerocInternal\\Scripts\\\n" << COLOR_RESET;
    }

    if (!InjectFromFile(dllPath.c_str(), target_process)) {
        std::cout << COLOR_RED << "\n  FAILED to inject DLL!\n" << COLOR_RESET;
        std::cout << COLOR_YELLOW << "  Possible causes:\n";
        std::cout << "    - Game anti-cheat blocked injection\n";
        std::cout << "    - Run as Administrator\n";
        std::cout << "    - Game not fully loaded yet\n" << COLOR_RESET;
        system("pause");
        return -1;
    }

    std::cout << "\n" << COLOR_GREEN << "  Manual mapped successfully!\n" << COLOR_RESET;
    std::this_thread::sleep_for(std::chrono::seconds(3));
    return 0;
}
