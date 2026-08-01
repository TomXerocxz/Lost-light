#pragma once
// ============================================================================
//  Memory utilities — pattern scanning + direct access helpers
// ============================================================================

#include <Windows.h>
#include <Psapi.h>
#include <cstdint>
#include <vector>
#include <string>

namespace mem {

// Game base address (set at init)
inline uintptr_t gameBase = 0;
inline size_t    gameSize = 0;

// Initialize with game module
inline bool Init() {
    HMODULE hMod = GetModuleHandleW(nullptr);
    if (!hMod) return false;
    gameBase = (uintptr_t)hMod;
    
    MODULEINFO mi = {};
    if (GetModuleInformation(GetCurrentProcess(), hMod, &mi, sizeof(mi))) {
        gameSize = mi.SizeOfImage;
    } else {
        // Fallback: read PE header
        auto dos = (PIMAGE_DOS_HEADER)gameBase;
        auto nt  = (PIMAGE_NT_HEADERS)(gameBase + dos->e_lfanew);
        gameSize = nt->OptionalHeader.SizeOfImage;
    }
    return true;
}

// Direct read (internal = just dereference)
template<typename T>
inline T Read(uintptr_t addr) {
    if (!addr) return T{};
    __try { return *(T*)addr; }
    __except(1) { return T{}; }
}

// Direct write
template<typename T>
inline bool Write(uintptr_t addr, T value) {
    if (!addr) return false;
    __try { *(T*)addr = value; return true; }
    __except(1) { return false; }
}

// Read pointer (convenience)
inline uintptr_t ReadPtr(uintptr_t addr) {
    return Read<uintptr_t>(addr);
}

// Read buffer
inline bool ReadBuf(uintptr_t addr, void* buf, size_t size) {
    if (!addr || !buf || !size) return false;
    __try { memcpy(buf, (void*)addr, size); return true; }
    __except(1) { return false; }
}

// Validate pointer range
inline bool IsValidPtr(uintptr_t p) {
    return p > 0x10000 && p < 0x7FFFFFFFFFFF;
}

// ============================================================================
//  Pattern Scanner
// ============================================================================
// Pattern format: "48 89 5C 24 ?? 57 48 83 EC"
// Use ?? for wildcards
inline uintptr_t PatternScan(const char* moduleName, const char* pattern) {
    HMODULE hMod = GetModuleHandleA(moduleName);
    if (!hMod) return 0;
    
    auto dos = (PIMAGE_DOS_HEADER)hMod;
    auto nt  = (PIMAGE_NT_HEADERS)((uintptr_t)hMod + dos->e_lfanew);
    uintptr_t base = (uintptr_t)hMod;
    size_t size = nt->OptionalHeader.SizeOfImage;
    
    // Parse pattern string into bytes + mask
    std::vector<int> bytes; // -1 = wildcard
    const char* p = pattern;
    while (*p) {
        if (*p == ' ') { p++; continue; }
        if (*p == '?' && *(p+1) == '?') {
            bytes.push_back(-1);
            p += 2;
        } else if (*p == '?') {
            bytes.push_back(-1);
            p++;
        } else {
            char hex[3] = { p[0], p[1], 0 };
            bytes.push_back((int)strtol(hex, nullptr, 16));
            p += 2;
        }
    }
    
    size_t patLen = bytes.size();
    if (patLen == 0) return 0;
    
    auto data = (uint8_t*)base;
    for (size_t i = 0; i < size - patLen; i++) {
        bool found = true;
        for (size_t j = 0; j < patLen; j++) {
            if (bytes[j] != -1 && data[i + j] != (uint8_t)bytes[j]) {
                found = false;
                break;
            }
        }
        if (found) return base + i;
    }
    return 0;
}

// Pattern scan with module handle
inline uintptr_t PatternScan(uintptr_t base, size_t size, const char* pattern) {
    std::vector<int> bytes;
    const char* p = pattern;
    while (*p) {
        if (*p == ' ') { p++; continue; }
        if (*p == '?' && *(p+1) == '?') { bytes.push_back(-1); p += 2; }
        else if (*p == '?') { bytes.push_back(-1); p++; }
        else { char hex[3] = {p[0], p[1], 0}; bytes.push_back((int)strtol(hex, nullptr, 16)); p += 2; }
    }
    
    size_t patLen = bytes.size();
    if (patLen == 0) return 0;
    auto data = (uint8_t*)base;
    for (size_t i = 0; i < size - patLen; i++) {
        bool found = true;
        for (size_t j = 0; j < patLen; j++) {
            if (bytes[j] != -1 && data[i+j] != (uint8_t)bytes[j]) { found = false; break; }
        }
        if (found) return base + i;
    }
    return 0;
}

} // namespace mem
