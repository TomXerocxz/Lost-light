// ============================================================================
//  Lost Light Internal — DLL Entry Point
//  Inject into game_x64r.exe
// ============================================================================

#include <Windows.h>
#include <cstdio>
#include <thread>

#include "logger.h"
#include "memory.h"
#include "sdk.h"
#include "hooks.h"
#include "entity.h"
#include "python.h"
#include "aimbot.h"

#pragma comment(lib, "Psapi.lib")

// Global state visible to menu
bool g_modsApplied = false;

// ============================================================================
//  Allocate console for debug output
// ============================================================================
void InitConsole(HMODULE hDll) {
    AllocConsole();
    FILE* f;
    freopen_s(&f, "CONOUT$", "w", stdout);
    freopen_s(&f, "CONOUT$", "w", stderr);
    
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    SetConsoleTextAttribute(hConsole, FOREGROUND_GREEN | FOREGROUND_INTENSITY);
    
    // Init log path from DLL location and crash handler
    debuglog::InitLogPath(hDll);
    SetUnhandledExceptionFilter(debuglog::CrashHandler);
    
    Log("========================================\n");
    Log("  LOST LIGHT INTERNAL v1.0\n");
    Log("  Base: %s\n", debuglog::g_basePath.c_str());
    Log("  Log: %s\n", debuglog::g_logPath.c_str());
    Log("========================================\n\n");
}

// ============================================================================
//  Main cheat thread
// ============================================================================
void MainThread(HMODULE hModule) {
    InitConsole(hModule);
    
    // Wait for game to fully load
    Log("[INIT] Waiting for game module...\n");
    while (!GetModuleHandleA("dxgi.dll")) {
        Sleep(500);
    }
    Log("[INIT] dxgi.dll found!\n");
    
    // Initialize memory
    if (!mem::Init()) {
        Log("[INIT] ERROR: Failed to initialize memory!\n");
        debuglog::DumpToFile();
        return;
    }
    Log("[INIT] Game base: 0x%llX (size: 0x%llX)\n", mem::gameBase, mem::gameSize);
    
    // Verify SDK globals
    uintptr_t ce = mem::ReadPtr(mem::gameBase + sdk::globals::GClientEngine);
    if (ce) {
        Log("[INIT] ClientEngine: 0x%llX\n", ce);
        uintptr_t gp = mem::ReadPtr(ce + sdk::ClientEngine::IGameplay);
        if (gp) {
            Log("[INIT] IGameplay: 0x%llX\n", gp);
            uintptr_t cp = mem::ReadPtr(gp + sdk::IGameplay::ClientPlayer);
            Log("[INIT] ClientPlayer: 0x%llX\n", cp);
            if (cp) {
                uintptr_t cam = mem::ReadPtr(cp + sdk::ClientPlayer::ICamera);
                Log("[INIT] ICamera: 0x%llX\n", cam);
                uintptr_t vt = mem::ReadPtr(cp);
                Log("[INIT] LP VTable: 0x%llX (RVA: 0x%llX)\n", vt, vt - mem::gameBase);
            }
        } else {
            Log("[INIT] WARNING: IGameplay is NULL\n");
        }
    } else {
        Log("[INIT] WARNING: ClientEngine not found at offset 0x%llX\n", sdk::globals::GClientEngine);
        Log("[INIT] Game may not be fully loaded yet. Waiting...\n");
        
        for (int i = 0; i < 60; i++) {
            Sleep(1000);
            ce = mem::ReadPtr(mem::gameBase + sdk::globals::GClientEngine);
            if (ce) break;
            if (i % 10 == 9) Log("[INIT] Still waiting... (%ds)\n", i+1);
        }
        if (!ce) {
            Log("[INIT] ERROR: ClientEngine never initialized. Wrong offset?\n");
            debuglog::DumpToFile();
            return;
        }
        Log("[INIT] ClientEngine found: 0x%llX\n", ce);
    }
    
    // Dump after init
    debuglog::DumpToFile();
    // Initialize Python function pointers (no blocking wait)
    Log("[INIT] Resolving Python interpreter...\n");
    if (python::Init()) {
        Log("[INIT] Python function pointers resolved. Mods will auto-apply when in match.\n");
    } else {
        Log("[INIT] Python init failed - continuing without Python mods\n");
    }
    
    debuglog::DumpToFile();
    
    // Install D3D11 Present hook
    Log("[INIT] Installing D3D11 hook...\n");
    if (!hooks::InstallPresentHook()) {
        Log("[INIT] ERROR: Failed to hook Present!\n");
    }
    
    // Initialize config directory (relative to DLL)
    config::InitConfigDir(debuglog::g_basePath);
    config::Load("default"); // Try loading default config
    
    Log("\n[READY] Press F1 in raid to activate cheats!\n");
    
    // Set entity data file path for file-based IPC
    entity::g_entityFilePath = debuglog::g_basePath + "Scripts\\entity_data.bin";
    Log("[INIT] Entity file: %s\n", entity::g_entityFilePath.c_str());
    
    debuglog::DumpToFile();
    
    // Global for menu status display
    extern bool g_modsApplied;
    
    // Helper: build escaped base path for Python strings
    std::string pyBase = debuglog::g_basePath;
    // Escape backslashes for Python string embedding
    std::string pyBaseEsc;
    for (char c : pyBase) {
        if (c == '\\') pyBaseEsc += "\\\\";
        else pyBaseEsc += c;
    }
    // Forward-slash version: safe for Python strings (no raw string needed)
    // Python on Windows handles forward slashes perfectly
    std::string pyBaseFwd;
    for (char c : pyBase) {
        if (c == '\\') pyBaseFwd += '/';
        else pyBaseFwd += c;
    }
    // Strip trailing slash
    while (!pyBaseFwd.empty() && (pyBaseFwd.back() == '/' || pyBaseFwd.back() == '\\'))
        pyBaseFwd.pop_back();
    
    // Helper: build Python code string from current settings
    auto buildPyCode = [&pyBaseEsc](char* buf, size_t sz) {
        auto& s = config::g_settings;
        
        // Check aim key state based on mode
        static bool aimToggleState = false;
        static bool aimKeyWasDown = false;
        bool aimKeyActive = false;
        
        bool keyDown = (GetAsyncKeyState(s.aimbotKey) & 0x8000) != 0;
        switch (s.aimbotKeyMode) {
            case config::KEY_HOLD:
                aimKeyActive = keyDown;
                break;
            case config::KEY_TOGGLE:
                if (keyDown && !aimKeyWasDown) aimToggleState = !aimToggleState;
                aimKeyWasDown = keyDown;
                aimKeyActive = aimToggleState;
                break;
            case config::KEY_ALWAYS:
                aimKeyActive = true;
                break;
        }
        
        snprintf(buf, sz,
            "import builtins\n"
            "builtins._ll_buf_addr = 0x%llX\n"
            "_cfg_wallhack = %s\n"
            "_cfg_outline = %s\n"
            "_cfg_chams = %s\n"
            "_cfg_intel = %s\n"
            "_cfg_debug_items = %s\n"
            "_cfg_outline_color_index = %d\n"
            "_cfg_aimbot = %s\n"
            "_cfg_autofire = %s\n"
            "_cfg_visibility = %s\n"
            "_cfg_norecoil = %s\n"
            "_cfg_nospread = %s\n"
            "_cfg_silent_aim = %s\n"
            "_cfg_speed_hack = %s\n"
            "_cfg_speed_multiplier = %.2f\n"
            "_cfg_aim_key_active = %s\n"
            "_cfg_aim_fov = %.1f\n"
            "_cfg_super_jump = %s\n"
            "_cfg_jump_multiplier = %.1f\n"
            "_cfg_noclip = %s\n"
            "_cfg_noclip_distance = %.1f\n"
            "import gclient.genv as _g\n"
            "if _g.player is None:\n"
            "    raise RuntimeError('player not loaded yet')\n"
            "import os as _os\n"
            "_base = r'%s'\n"
            "_errlog = _os.path.join(_base, 'Scripts', 'py_error.txt')\n"
            "import traceback as _tb\n"
            "try:\n"
            "    exec(open(_os.path.join(_base, 'Scripts', 'wallhack.py'),encoding='utf-8').read())\n"
            "except Exception as _e:\n"
            "    open(_errlog,'a').write(f'WH ERROR: {_e}\\n')\n"
            "try:\n"
            "    exec(open(_os.path.join(_base, 'Scripts', 'aimbot.py'),encoding='utf-8').read())\n"
            "except Exception as _e:\n"
            "    f=open(_errlog,'a'); f.write(f'AIMBOT ERROR: {_e}\\n'); _tb.print_exc(file=f); f.close()\n"
            "try:\n"
            "    exec(open(_os.path.join(_base, 'Scripts', 'exploits.py'),encoding='utf-8').read())\n"
            "except Exception as _e:\n"
            "    f=open(_errlog,'a'); f.write(f'EXPLOITS ERROR: {_e}\\n'); _tb.print_exc(file=f); f.close()\n",
            (uintptr_t)&entity::g_pyBuf,
            s.wallhackEnabled ? "True" : "False",
            s.outlineEnabled ? "True" : "False",
            s.chamsEnabled ? "True" : "False",
            s.intelligenceOutline ? "True" : "False",
            s.debugItemOutline ? "True" : "False",
            s.outlineColorIndex,
            s.aimbotEnabled ? "True" : "False",
            s.autoFire ? "True" : "False",
            s.forceVisibility ? "True" : "False",
            s.noRecoil ? "True" : "False",
            s.noSpread ? "True" : "False",
            (s.aimbotEnabled && s.aimbotMethod == 1) ? "True" : "False",
            s.speedHack ? "True" : "False",
            s.speedMultiplier,
            aimKeyActive ? "True" : "False",
            s.aimbotFov,
            s.superJump ? "True" : "False",
            s.jumpMultiplier,
            s.noclip ? "True" : "False",
            s.noclipDistance,
            pyBaseEsc.c_str()
        );
    };
    
    // Main loop
    int dumpTimer = 0;
    bool cheatsActive = false;  // F1 toggle: ON = apply mods + ticks, OFF = unload all
    while (!GetAsyncKeyState(VK_END)) {
        // Menu toggle
        if (GetAsyncKeyState(config::g_settings.menuKey) & 1) {
            hooks::g_menuVisible = !hooks::g_menuVisible;
        }
        
        // ============================================================
        //  F1 = MASTER TOGGLE
        //  ON:  Apply wallhack + aimbot + entity feeder
        //  OFF: Unload ALL Python hooks (safe for loading screens)
        // ============================================================
        if (python::g_initialized && (GetAsyncKeyState(VK_F1) & 1)) {
            cheatsActive = !cheatsActive;
            
            if (cheatsActive) {
                // ---------- ACTIVATE ----------
                Log("[CHEATS] F1 → ENABLING cheats...\n");
                
                // 1) Smoke test
                if (!python::SmokeTest()) {
                    Log("[CHEATS] Python not ready, try again later.\n");
                    cheatsActive = false;
                } else {
                    // Apply wallhack + aimbot (NO class-level patches)
                    char pyCode[8192];
                    buildPyCode(pyCode, sizeof(pyCode));
                    int result = python::Execute(pyCode);
                    
                    if (result == 0) {
                        g_modsApplied = true;
                        Log("[CHEATS] Wallhack + aimbot loaded!\n");
                        
                        // Screenshot hook (track originals for cleanup)
                        char ssHookCode[1024];
                        snprintf(ssHookCode, sizeof(ssHookCode),
                            "import builtins, ctypes\n"
                            "_ss_flag = ctypes.c_bool.from_address(0x%llX)\n"
                            "builtins._ll_ss_flag = _ss_flag\n"
                            "try:\n"
                            "    from Messiah import RenderDevice as _RD\n"
                            "    _orig_ss = getattr(_RD, 'ScreenShotInMemory', None)\n"
                            "    _orig_ss2 = getattr(_RD, 'ScreenShotOnExternalImage', None)\n"
                            "    if _orig_ss and not hasattr(_RD, '_ll_hooked'):\n"
                            "        builtins._ll_ss_orig = _orig_ss\n"
                            "        builtins._ll_ss_orig2 = _orig_ss2\n"
                            "        def _h_ss(*a, **kw):\n"
                            "            _ss_flag.value = True\n"
                            "            try: return builtins._ll_ss_orig(*a, **kw)\n"
                            "            finally: _ss_flag.value = False\n"
                            "        _RD.ScreenShotInMemory = _h_ss\n"
                            "        if _orig_ss2:\n"
                            "            def _h_ss2(*a, **kw):\n"
                            "                _ss_flag.value = True\n"
                            "                try: return builtins._ll_ss_orig2(*a, **kw)\n"
                            "                finally: _ss_flag.value = False\n"
                            "            _RD.ScreenShotOnExternalImage = _h_ss2\n"
                            "        _RD._ll_hooked = True\n"
                            "except: pass\n",
                            (uintptr_t)&hooks::g_screenshotInProgress
                        );
                        python::Execute(ssHookCode);
                        
                        // Entity feeder — use forward slashes (pyBaseFwd) to avoid
                        // Python raw string trailing-backslash SyntaxError
                        char feederExec[2048];
                        snprintf(feederExec, sizeof(feederExec),
                            "import builtins, ctypes, struct\n"
                            "builtins._ll_buf_addr = 0x%llX\n"
                            "builtins._ll_ctypes = ctypes\n"
                            "builtins._ll_struct = struct\n"
                            "builtins._ll_base = '%s'\n"
                            "import os as _os\n"
                            "_errlog = _os.path.join('%s', 'Scripts', 'py_error.txt')\n"
                            "try:\n"
                            "    exec(open(_os.path.join('%s', 'Scripts', 'entity_feeder.py'),encoding='utf-8').read())\n"
                            "except Exception as _e:\n"
                            "    f=open(_errlog,'a'); f.write(f'FEEDER LOAD ERROR: {_e}\\n'); import traceback; traceback.print_exc(file=f); f.close()\n",
                            (uintptr_t)&entity::g_pyBuf,
                            pyBaseFwd.c_str(),
                            pyBaseFwd.c_str(),
                            pyBaseFwd.c_str()
                        );
                        int feederResult = python::Execute(feederExec);
                        Log("[CHEATS] Entity feeder loaded (result=%d)\n", feederResult);
                        Log("[CHEATS] All systems GO! Press F1 before leaving match.\n");
                    } else {
                        Log("[CHEATS] Failed (code=%d). Try again.\n", result);
                        cheatsActive = false;
                    }
                }
                debuglog::DumpToFile();
                
            } else {
                // ---------- DEACTIVATE ----------
                Log("[CHEATS] F1 → DISABLING...\n");
                
                // Remove ALL class-level patches via delattr (restores C++ originals)
                python::Execute(
                    "import builtins\n"
                    "# Remove class patches — delattr exposes C++ native methods\n"
                    "patches = getattr(builtins, '_ll_class_patches', [])\n"
                    "for cls, name in patches:\n"
                    "    try: delattr(cls, name)\n"
                    "    except: pass\n"
                    "builtins._ll_class_patches = []\n"
                    "# Restore screenshot hook originals\n"
                    "try:\n"
                    "    from Messiah import RenderDevice as _RD\n"
                    "    if hasattr(_RD, '_ll_hooked'):\n"
                    "        if hasattr(builtins, '_ll_ss_orig'):\n"
                    "            _RD.ScreenShotInMemory = builtins._ll_ss_orig\n"
                    "        if hasattr(builtins, '_ll_ss_orig2') and builtins._ll_ss_orig2:\n"
                    "            _RD.ScreenShotOnExternalImage = builtins._ll_ss_orig2\n"
                    "        delattr(_RD, '_ll_hooked')\n"
                    "except: pass\n"
                    "# Revert engine outline state\n"
                    "import gclient.genv as genv\n"
                    "try: genv.debug_open_game_item_outline = False\n"
                    "except: pass\n"
                    "p = genv.player\n"
                    "if p:\n"
                    "    try: p.setIntelligenceAvatarOutlineState(False)\n"
                    "    except: pass\n"
                    "    try: p.setIntelligenceItemsOutlineState(False)\n"
                    "    except: pass\n"
                    "# Clean up functions\n"
                    "if hasattr(builtins, '_ll_aim_tick'): del builtins._ll_aim_tick\n"
                    "if hasattr(builtins, '_ll_update_entities'): del builtins._ll_update_entities\n"
                );
                entity::g_pyBuf.count = 0;
                Log("[CHEATS] All patches removed. Safe to load/exit.\n");
                debuglog::DumpToFile();
            }
        }
        
        // F5 = Re-apply settings (while cheats are active)
        if (cheatsActive && g_modsApplied && python::g_initialized && (GetAsyncKeyState(VK_F5) & 1)) {
            Log("[REAPPLY] F5 pressed, re-applying settings...\n");
            char pyCode[8192];
            buildPyCode(pyCode, sizeof(pyCode));
            int result = python::Execute(pyCode);
            Log("[REAPPLY] Result: %d\n", result);
            // Run item dump for diagnostics
            python::Execute(
                "import os\n"
                "try: exec(open(os.path.join(r'c:\\xerocinternal','Scripts','item_dump.py'),encoding='utf-8').read())\n"
                "except: pass\n"
            );
            debuglog::DumpToFile();
        }
        
        // ============================================================
        //  HYBRID: Python entities + native camera + native aimbot
        //  Python feeds entity data (handles AOI correctly)
        //  Camera reads from engine memory (proven working)
        // ============================================================
        
        // Sync screen dimensions from hooks
        entity::g_screenW = hooks::g_screenW;
        entity::g_screenH = hooks::g_screenH;
        
        // Poll Python for entity data every ~50ms (when cheats active)
        if (cheatsActive && g_modsApplied && python::g_initialized) {
            static int entityPollTimer = 0;
            if (++entityPollTimer >= 3) {
                entityPollTimer = 0;
                
                // Continuously sync key state + speed to Python
                auto& s = config::g_settings;
                static bool aimTog = false;
                static bool aimWas = false;
                bool kd = (GetAsyncKeyState(s.aimbotKey) & 0x8000) != 0;
                bool aimActive = false;
                switch (s.aimbotKeyMode) {
                    case config::KEY_HOLD:   aimActive = kd; break;
                    case config::KEY_TOGGLE:
                        if (kd && !aimWas) aimTog = !aimTog;
                        aimWas = kd;
                        aimActive = aimTog;
                        break;
                    case config::KEY_ALWAYS:  aimActive = true; break;
                }
                
                char syncBuf[1024];
                snprintf(syncBuf, sizeof(syncBuf),
                    "import builtins\n"
                    "if hasattr(builtins,'_ll_cfg'):\n"
                    "    c=builtins._ll_cfg\n"
                    "    c['aim_key_active']=%s\n"
                    "    c['silent_aim']=%s\n"
                    "    c['speed_hack']=%s\n"
                    "    c['speed_multiplier']=%.2f\n"
                    "    c['aim_fov']=%.1f\n"
                    "    c['super_jump']=%s\n"
                    "    c['jump_multiplier']=%.1f\n"
                    "    c['noclip']=%s\n"
                    "    c['noclip_distance']=%.1f\n"
                    "    c['item_esp']=%s\n"
                    "    c['item_diamonds']=%s\n"
                    "    c['item_money']=%s\n"
                    "    c['item_diamond_min']=%.0f\n"
                    "    c['item_money_min_k']=%.0f\n"
                    "    c['item_show_values']=%s\n"
                    "try: builtins._ll_update_entities()\n"
                    "except: pass\n"
                    "try: builtins._ll_update_items()\n"
                    "except: pass\n",
                    aimActive ? "True" : "False",
                    (s.aimbotEnabled && s.aimbotMethod == 1) ? "True" : "False",
                    s.speedHack ? "True" : "False",
                    s.speedMultiplier,
                    s.aimbotFov,
                    s.superJump ? "True" : "False",
                    s.jumpMultiplier,
                    s.noclip ? "True" : "False",
                    s.noclipDistance,
                    s.itemEsp ? "True" : "False",
                    s.itemDiamonds ? "True" : "False",
                    s.itemMoney ? "True" : "False",
                    s.itemDiamondMin,
                    s.itemMoneyMinK,
                    s.itemShowValues ? "True" : "False"
                );
                python::Execute(syncBuf);
                
                // Noclip key trigger
                if (s.noclip && (GetAsyncKeyState(s.noclipKey) & 1)) {
                    python::Execute(
                        "import builtins\n"
                        "if hasattr(builtins, '_ll_do_teleport'):\n"
                        "    builtins._ll_do_teleport()\n"
                    );
                }
            }
        }
        
        // Update: native camera + Python entities → g_entities
        entity::SafeUpdate();
        
        // Native aimbot — screen-space targeting (only when method == 0)
        if (config::g_settings.aimbotMethod == 0) {
            aimbot::SafeTick();
        }
        
        // Auto-dump every ~30s
        if (++dumpTimer % 1875 == 0) {
            debuglog::DumpToFile();
        }
        
        Sleep(8);
    }
    
    Log("[EXIT] Shutting down...\n");
    hooks::Shutdown();
    Log("[EXIT] Final dump.\n");
    debuglog::DumpToFile();
    
    FreeConsole();
    FreeLibraryAndExitThread(hModule, 0);
}

// ============================================================================
//  DLL Entry Point
// ============================================================================
BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        
        HANDLE hThread = CreateThread(nullptr, 0, 
            (LPTHREAD_START_ROUTINE)[](LPVOID param) -> DWORD {
                MainThread((HMODULE)param);
                return 0;
            }, hModule, 0, nullptr);
        
        if (hThread) CloseHandle(hThread);
    }
    else if (reason == DLL_PROCESS_DETACH) {
        debuglog::DumpToFile();
    }
    return TRUE;
}
