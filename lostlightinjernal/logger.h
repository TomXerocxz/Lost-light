#pragma once
// ============================================================================
//  Shared logging — everything goes to console AND debug buffer
// ============================================================================

#include <Windows.h>
#include <cstdio>
#include <cstdarg>
#include <string>
#include <mutex>
#include <ctime>

namespace debuglog {
    inline std::string     g_buffer;
    inline std::mutex      g_mutex;
    inline std::string     g_logPath;
    inline std::string     g_basePath;  // DLL directory (set once at init)
    inline DWORD           g_startTick = 0;

    // Call once from MainThread
    inline void InitLogPath(HMODULE hDll = nullptr) {
        // Fixed universal path — injector copies scripts here
        g_basePath = "C:\\XerocInternal\\";
        
        g_logPath = g_basePath;
        time_t now = time(nullptr);
        struct tm t;
        localtime_s(&t, &now);
        char fname[128];
        snprintf(fname, sizeof(fname), "ll_debug_%04d%02d%02d_%02d%02d%02d.txt",
            t.tm_year+1900, t.tm_mon+1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);
        g_logPath += fname;
        g_startTick = GetTickCount();
    }

    inline void DumpToFile() {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (g_buffer.empty() || g_logPath.empty()) return;
        FILE* f = nullptr;
        fopen_s(&f, g_logPath.c_str(), "w");
        if (f) {
            time_t now = time(nullptr);
            char timeBuf[64];
            ctime_s(timeBuf, sizeof(timeBuf), &now);
            fprintf(f, "=== LOST LIGHT INTERNAL DEBUG LOG ===\n");
            fprintf(f, "Time: %s", timeBuf);
            fprintf(f, "Uptime: %.1f seconds\n", (GetTickCount() - g_startTick) / 1000.0f);
            fprintf(f, "=====================================\n\n");
            fwrite(g_buffer.c_str(), 1, g_buffer.size(), f);
            fprintf(f, "\n\n=== END OF LOG ===\n");
            fclose(f);
        }
    }

    inline LONG WINAPI CrashHandler(EXCEPTION_POINTERS* ex) {
        char crashInfo[512];
        snprintf(crashInfo, sizeof(crashInfo),
            "\n\n!!! CRASH DETECTED !!!\n"
            "Exception code: 0x%08X\n"
            "Exception address: 0x%llX\n",
            ex->ExceptionRecord->ExceptionCode,
            (uint64_t)ex->ExceptionRecord->ExceptionAddress);
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            g_buffer += crashInfo;
        }
        DumpToFile();
        return EXCEPTION_CONTINUE_SEARCH;
    }
}

// Global Log function — use this EVERYWHERE instead of printf
inline void Log(const char* fmt, ...) {
    char buf[2048];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    
    printf("%s", buf);
    
    float elapsed = debuglog::g_startTick ? (GetTickCount() - debuglog::g_startTick) / 1000.0f : 0;
    char timestamped[2200];
    snprintf(timestamped, sizeof(timestamped), "[%7.1fs] %s", elapsed, buf);
    
    std::lock_guard<std::mutex> lock(debuglog::g_mutex);
    debuglog::g_buffer += timestamped;
}
