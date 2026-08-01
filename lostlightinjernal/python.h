#pragma once
// ============================================================================
//  Python Interpreter Integration
//  Lost Light embeds CPython — we can execute Python code directly
// ============================================================================

#include "sdk.h"
#include "memory.h"
#include "logger.h"
#include <cstdio>

namespace python {

// Function typedefs
using PyGILState_Ensure_t    = int(*)();
using PyGILState_Release_t   = void(*)(int);
using PyImport_AddModule_t   = uintptr_t(*)(const char*);
using PyModule_GetDict_t     = uintptr_t(*)(uintptr_t);
using PyRun_String_t         = uintptr_t(*)(const char*, int, uintptr_t, uintptr_t, void*);
using Py_DecRef_t            = void(*)(uintptr_t);
using PyErr_Occurred_t       = uintptr_t(*)();
using PyErr_Print_t          = void(*)();
using Py_IsInitialized_t     = int(*)();

// Resolved function pointers
inline PyGILState_Ensure_t   pGILEnsure   = nullptr;
inline PyGILState_Release_t  pGILRelease  = nullptr;
inline PyImport_AddModule_t  pAddModule   = nullptr;
inline PyModule_GetDict_t    pGetDict     = nullptr;
inline PyRun_String_t        pRunString   = nullptr;
inline Py_DecRef_t           pDecRef      = nullptr;
inline PyErr_Occurred_t      pErrOccurred = nullptr;
inline PyErr_Print_t         pErrPrint    = nullptr;
inline Py_IsInitialized_t    pIsInit      = nullptr;

inline bool g_initialized = false;

// ============================================================================
//  Resolve Python functions
// ============================================================================
inline bool Init() {
    uintptr_t base = mem::gameBase;
    if (!base) return false;
    
    pGILEnsure   = (PyGILState_Ensure_t)(base + sdk::python::PyGILState_Ensure);
    pGILRelease  = (PyGILState_Release_t)(base + sdk::python::PyGILState_Release);
    pAddModule   = (PyImport_AddModule_t)(base + sdk::python::PyImport_AddModule);
    pGetDict     = (PyModule_GetDict_t)(base + sdk::python::PyModule_GetDict);
    pRunString   = (PyRun_String_t)(base + sdk::python::PyRun_String);
    pDecRef      = (Py_DecRef_t)(base + sdk::python::Py_DecRef);
    pErrOccurred = (PyErr_Occurred_t)(base + sdk::python::PyErr_Occurred);
    pErrPrint    = (PyErr_Print_t)(base + sdk::python::PyErr_Print);
    
    // Validate critical functions
    if (!mem::IsValidPtr((uintptr_t)pGILEnsure) || !mem::IsValidPtr((uintptr_t)pGILRelease) ||
        !mem::IsValidPtr((uintptr_t)pAddModule) || !mem::IsValidPtr((uintptr_t)pRunString)) {
        Log("[PY] ERROR: Python function pointers invalid!\n");
        return false;
    }
    
    // Dump first bytes for debug
    uint8_t b[4];
    mem::ReadBuf((uintptr_t)pGILEnsure, b, 4);
    Log("[PY] GILEnsure bytes: %02X %02X %02X %02X\n", b[0], b[1], b[2], b[3]);
    mem::ReadBuf((uintptr_t)pRunString, b, 4);
    Log("[PY] RunString bytes: %02X %02X %02X %02X\n", b[0], b[1], b[2], b[3]);
    mem::ReadBuf((uintptr_t)pAddModule, b, 4);
    Log("[PY] AddModule bytes: %02X %02X %02X %02X\n", b[0], b[1], b[2], b[3]);
    
    // Try to find Py_IsInitialized by scanning for it near PyGILState_Ensure
    // Py_IsInitialized is usually a tiny function that reads a global flag
    // For now, try a pattern scan
    uintptr_t isInitAddr = mem::PatternScan("Game_x64r.exe", 
        "8B 05 ?? ?? ?? ?? C3 CC");  // mov eax, [rip+...]; ret; int3
    if (isInitAddr) {
        pIsInit = (Py_IsInitialized_t)isInitAddr;
        Log("[PY] Py_IsInitialized found at: 0x%llX\n", isInitAddr);
    }
    
    g_initialized = true;
    Log("[PY] Python interpreter resolved!\n");
    Log("  GILEnsure:  %p (RVA: 0x%llX)\n", pGILEnsure, (uintptr_t)pGILEnsure - base);
    Log("  GILRelease: %p (RVA: 0x%llX)\n", pGILRelease, (uintptr_t)pGILRelease - base);
    Log("  AddModule:  %p (RVA: 0x%llX)\n", pAddModule, (uintptr_t)pAddModule - base);
    Log("  GetDict:    %p (RVA: 0x%llX)\n", pGetDict, (uintptr_t)pGetDict - base);
    Log("  RunString:  %p (RVA: 0x%llX)\n", pRunString, (uintptr_t)pRunString - base);
    Log("  ErrPrint:   %p (RVA: 0x%llX)\n", pErrPrint, (uintptr_t)pErrPrint - base);
    return true;
}

// ============================================================================
//  Check if Python is actually initialized in the game
// ============================================================================
inline bool IsPythonReady() {
    if (pIsInit) {
        __try {
            return pIsInit() != 0;
        } __except(1) {
            return false;
        }
    }
    // Without Py_IsInitialized, check if the GIL runtime data looks valid
    // PyGILState_Ensure reads from a global _PyRuntime struct
    // Try reading the first pointer it accesses
    __try {
        // The function starts with mov [rsp+...], rbx then accesses a global via RIP-relative
        // We can check if the global it reads is non-null
        uint8_t code[16];
        mem::ReadBuf((uintptr_t)pGILEnsure, code, 16);
        // Look for LEA RCX, [rip+...] pattern: 48 8D 0D xx xx xx xx
        for (int i = 0; i < 10; i++) {
            if (code[i] == 0x48 && code[i+1] == 0x8D && code[i+2] == 0x0D) {
                int32_t rel = *(int32_t*)(code + i + 3);
                uintptr_t globalAddr = (uintptr_t)pGILEnsure + i + 7 + rel;
                uintptr_t val = mem::ReadPtr(globalAddr);
                Log("[PY] GILEnsure references global at 0x%llX = 0x%llX\n", globalAddr, val);
                return val != 0; // Non-null = Python is initialized
            }
        }
    } __except(1) {}
    return true; // Assume ready if we can't check
}

// ============================================================================
//  Execute Python code with specified mode
// ============================================================================
inline int ExecuteWithMode(const char* code, int mode) {
    if (!g_initialized) return -1;
    
    // Pre-flight: check Py_IsInitialized
    if (pIsInit) {
        __try {
            int isInit = pIsInit();
            if (!isInit) {
                Log("[PY] Py_IsInitialized returned 0 — interpreter not ready\n");
                return -50;
            }
        } __except(1) {
            Log("[PY] Py_IsInitialized crashed!\n");
            return -50;
        }
    }
    
    // Pre-compute error log path outside __try (SEH can't have destructors)
    char errCmd[1024] = {};
    {
        char errPath[MAX_PATH];
        snprintf(errPath, sizeof(errPath), "%sScripts\\py_error.txt", debuglog::g_basePath.c_str());
        // Escape backslashes for Python
        char errEsc[MAX_PATH * 2];
        int j = 0;
        for (int i = 0; errPath[i] && j < (int)sizeof(errEsc)-2; i++) {
            if (errPath[i] == '\\') { errEsc[j++] = '\\'; errEsc[j++] = '\\'; }
            else errEsc[j++] = errPath[i];
        }
        errEsc[j] = 0;
        snprintf(errCmd, sizeof(errCmd),
            "import traceback, sys\n"
            "try:\n"
            "    with open(r'%s', 'a') as _ef:\n"
            "        _ef.write('=== EXEC ERROR ===\\n')\n"
            "        _ef.write(f'Last exception: {sys.exc_info()}\\n')\n"
            "        traceback.print_exc(file=_ef)\n"
            "except: pass\n",
            errEsc);
    }
    
    __try {
        Log("[PY] Step 1: GILEnsure...\n");
        int gilState = pGILEnsure();
        Log("[PY] Step 1 OK: gilState=%d\n", gilState);
        
        if (gilState == 0) {
            pGILRelease(gilState);
            return -50;
        }
        
        Log("[PY] Step 2: AddModule...\n");
        uintptr_t mainModule = pAddModule("__main__");
        if (!mainModule) {
            pGILRelease(gilState);
            return -2;
        }
        Log("[PY] Step 2 OK: module=0x%llX\n", mainModule);
        
        Log("[PY] Step 3: GetDict...\n");
        uintptr_t mainDict = pGetDict(mainModule);
        if (!mainDict) {
            pGILRelease(gilState);
            return -3;
        }
        Log("[PY] Step 3 OK: dict=0x%llX\n", mainDict);
        
        Log("[PY] Step 4: RunString...\n");
        uintptr_t result = pRunString(code, mode, mainDict, mainDict, nullptr);
        Log("[PY] Step 4 done: result=0x%llX\n", result);
        
        int status = result ? 0 : -4;
        
        if (!result) {
            if (pErrOccurred && pErrOccurred()) {
                if (pErrPrint) pErrPrint();
            }
            pRunString(errCmd, mode, mainDict, mainDict, nullptr);
            // Do NOT call Py_DecRef on results — causes None dealloc crash
        }
        
        pGILRelease(gilState);
        return status;
    }
    __except(EXCEPTION_EXECUTE_HANDLER) {
        Log("[PY] EXCEPTION 0x%08X during Python execution!\n", GetExceptionCode());
        return -99;
    }
}

inline int Execute(const char* code) {
    return ExecuteWithMode(code, 257);
}

// Quick smoke test — just run "1+1"
inline bool SmokeTest() {
    int result = Execute("_smoke_ok = 1+1\n");
    Log("[PY] Smoke test result: %d\n", result);
    return result == 0;
}

// ============================================================================
//  Diagnostic — dump Python environment info to file
// ============================================================================
inline int DiagnoseEnvironment() {
    std::string diagPath = debuglog::g_basePath + "Scripts\\py_diag.txt";
    std::string dEsc;
    for (char c : diagPath) { if (c=='\\') dEsc+="\\\\"; else dEsc+=c; }
    char cmd[2048];
    snprintf(cmd, sizeof(cmd),
        "import sys, traceback\n"
        "logpath = r'%s'\n"
        "with open(logpath, 'w') as f:\n"
        "    f.write('=== Python Diagnostic ===\\n')\n"
        "    f.write(f'Python version: {sys.version}\\n')\n"
        "    f.write(f'Executable: {sys.executable}\\n')\n"
        "    f.write(f'\\nsys.path:\\n')\n"
        "    for p in sys.path:\n"
        "        f.write(f'  {p}\\n')\n"
        "    f.write(f'\\nLoaded modules ({len(sys.modules)}):\\n')\n"
        "    for name in sorted(sys.modules.keys()):\n"
        "        if not name.startswith('_'):\n"
        "            f.write(f'  {name}\\n')\n"
        "    f.write('\\nDone!\\n')\n",
        dEsc.c_str());
    return Execute(cmd);
}

// ============================================================================
//  Inspect key classes — dump methods/attrs to py_inspect.txt
// ============================================================================
inline int InspectClasses() {
    std::string sPath = debuglog::g_basePath + "Scripts\\inspect_classes.py";
    std::string sEsc;
    for (char c : sPath) { if (c=='\\') sEsc+="\\\\"; else sEsc+=c; }
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "exec(open(r'%s').read())\n", sEsc.c_str());
    return Execute(cmd);
}

inline int InspectGenv() {
    std::string gPath = debuglog::g_basePath + "Scripts\\py_genv.txt";
    std::string gEsc;
    for (char c : gPath) { if (c=='\\') gEsc+="\\\\"; else gEsc+=c; }
    char cmd[2048];
    snprintf(cmd, sizeof(cmd),
        "import gclient.genv as genv\n"
        "f = open(r'%s', 'w')\n"
        "f.write('=== genv attrs ===\\n')\n"
        "for n in sorted(dir(genv)):\n"
        "    if not n.startswith('_'):\n"
        "        try:\n"
        "            v = getattr(genv, n)\n"
        "            f.write(f'  {n} = {repr(v)[:200]}\\n')\n"
        "        except Exception as e:\n"
        "            f.write(f'  {n} -> {e}\\n')\n"
        "f.write('\\n=== common.EntityManager ===\\n')\n"
        "try:\n"
        "    import common.EntityManager as em\n"
        "    for n in sorted(dir(em)):\n"
        "        if not n.startswith('_'):\n"
        "            f.write(f'  {n}\\n')\n"
        "except Exception as e:\n"
        "    f.write(f'  Error: {e}\\n')\n"
        "f.write('Done!\\n')\n"
        "f.close()\n",
        gEsc.c_str());
    return Execute(cmd);
}

// ============================================================================
//  Game mod scripts — direct monkey-patch (no @Hook decorator available)
// ============================================================================
// Helper to get escaped error log path
inline std::string GetErrLogEsc() {
    std::string p = debuglog::g_basePath + "Scripts\\py_error.txt";
    std::string e;
    for (char c : p) { if (c=='\\') e+="\\\\"; else e+=c; }
    return e;
}

inline int ApplyNoRecoil() {
    std::string errEsc = GetErrLogEsc();
    char cmd[1024];
    snprintf(cmd, sizeof(cmd),
        "import sys, traceback\n"
        "try:\n"
        "    from gclient.entities.avatar import PlayerAvatar\n"
        "    def noop_recoil(self, *args, **kwargs):\n"
        "        return None\n"
        "    PlayerAvatar._doRecoil = noop_recoil\n"
        "    PlayerAvatar.doMainFppRecoil = noop_recoil\n"
        "    with open(r'%s', 'a') as f:\n"
        "        f.write('NoRecoil: PATCHED OK\\n')\n"
        "except Exception as e:\n"
        "    with open(r'%s', 'a') as f:\n"
        "        f.write(f'NoRecoil error: {e}\\n')\n"
        "        traceback.print_exc(file=f)\n",
        errEsc.c_str(), errEsc.c_str());
    return Execute(cmd);
}

inline int ApplyNoSpread() {
    std::string errEsc = GetErrLogEsc();
    char cmd[1024];
    snprintf(cmd, sizeof(cmd),
        "import sys, traceback\n"
        "try:\n"
        "    from gclient.entities.avatar import PlayerAvatar\n"
        "    def low_scatter(self, *args, **kwargs):\n"
        "        return 0.001\n"
        "    def low_recoil(self, *args, **kwargs):\n"
        "        return 0.001\n"
        "    PlayerAvatar.getScatterModifier = low_scatter\n"
        "    PlayerAvatar.getRecoilModifier = low_recoil\n"
        "    with open(r'%s', 'a') as f:\n"
        "        f.write('NoSpread: PATCHED OK\\n')\n"
        "except Exception as e:\n"
        "    with open(r'%s', 'a') as f:\n"
        "        f.write(f'NoSpread error: {e}\\n')\n"
        "        traceback.print_exc(file=f)\n",
        errEsc.c_str(), errEsc.c_str());
    return Execute(cmd);
}

// ============================================================================
//  Wallhack — force enemy outlines through walls
// ============================================================================
inline int ApplyWallhack() {
    std::string sPath = debuglog::g_basePath + "Scripts\\wallhack.py";
    std::string sEsc;
    for (char c : sPath) { if (c=='\\') sEsc+="\\\\"; else sEsc+=c; }
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "exec(open(r'%s').read())\n", sEsc.c_str());
    return Execute(cmd);
}

// ============================================================================
//  Aimbot — override auto-aim to be extremely aggressive
// ============================================================================
inline int ApplyAimbot() {
    std::string sPath = debuglog::g_basePath + "Scripts\\aimbot.py";
    std::string sEsc;
    for (char c : sPath) { if (c=='\\') sEsc+="\\\\"; else sEsc+=c; }
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "exec(open(r'%s').read())\n", sEsc.c_str());
    return Execute(cmd);
}

} // namespace python

