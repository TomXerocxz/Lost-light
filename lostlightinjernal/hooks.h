#pragma once
// ============================================================================
//  D3D11 Present Hook + ImGui + Wallhack
//  Chains with existing Steam/Discord hook via E9 displacement patch
// ============================================================================

#include <Windows.h>
#include <d3d11.h>
#include <cstdint>
#include <cstdio>
#include "logger.h"
#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"
#include "menu.h"
#include "config.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

// Forward declare ImGui Win32 handler
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace hooks {

inline bool                         g_initialized = false;
inline bool                         g_imguiReady = false;
inline bool                         g_menuVisible = false;
inline volatile bool                g_screenshotInProgress = false; // anti-cheat bypass

inline ID3D11Device*                g_device = nullptr;
inline ID3D11DeviceContext*         g_context = nullptr;
inline ID3D11RenderTargetView*      g_renderTarget = nullptr;
inline ID3D11DepthStencilState*     g_depthDisabled = nullptr;
inline ID3D11DepthStencilState*     g_depthOriginal = nullptr;
inline UINT                         g_stencilRefOrig = 0;

using PresentFn = HRESULT(__stdcall*)(IDXGISwapChain*, UINT, UINT);
inline PresentFn                    g_nextHook = nullptr;

inline float g_screenW = 1920.0f;
inline float g_screenH = 1080.0f;

inline uintptr_t g_presentAddr = 0;
inline int32_t   g_originalE9Disp = 0;
inline void*     g_relayMem = nullptr;

inline HWND     g_gameWindow = nullptr;
inline WNDPROC  g_originalWndProc = nullptr;
inline bool     g_cursorUnlocked = false;  // Track if WE showed the cursor

// ============================================================================
//  WndProc hook — feed input to ImGui (NO toggle here, main loop handles it)
// ============================================================================
LRESULT CALLBACK HookedWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (g_menuVisible && g_imguiReady) {
        // Unlock cursor ONCE when menu opens
        if (!g_cursorUnlocked) {
            g_cursorUnlocked = true;
            ClipCursor(NULL);
            SetCursor(LoadCursor(NULL, IDC_ARROW));
        }
        
        if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
            return 0;
        
        // Block ALL game input when menu is open
        switch (msg) {
            case WM_LBUTTONDOWN: case WM_LBUTTONUP:
            case WM_RBUTTONDOWN: case WM_RBUTTONUP:
            case WM_MBUTTONDOWN: case WM_MBUTTONUP:
            case WM_MOUSEWHEEL:  case WM_MOUSEMOVE:
            case WM_KEYDOWN:     case WM_KEYUP:
            case WM_SYSKEYDOWN:  case WM_SYSKEYUP:
            case WM_CHAR:
            case WM_INPUT:
                return 0;
            case WM_SETCURSOR:
                // Force arrow cursor while menu is open
                SetCursor(LoadCursor(NULL, IDC_ARROW));
                return TRUE;
        }
    } else {
        // Menu closed — re-lock cursor
        if (g_cursorUnlocked) {
            g_cursorUnlocked = false;
            // Let game recapture cursor naturally
        }
    }
    
    return CallWindowProcW(g_originalWndProc, hWnd, msg, wParam, lParam);
}

// ============================================================================
//  Wallhack depth stencil
// ============================================================================
inline bool CreateWallhackState(ID3D11Device* device) {
    D3D11_DEPTH_STENCIL_DESC desc = {};
    desc.DepthEnable = FALSE;
    desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    desc.DepthFunc = D3D11_COMPARISON_ALWAYS;
    desc.StencilEnable = FALSE;
    return SUCCEEDED(device->CreateDepthStencilState(&desc, &g_depthDisabled));
}

// ============================================================================
//  Initialize ImGui
// ============================================================================
inline void InitImGui(IDXGISwapChain* pSwapChain) {
    // Get game window from swapchain
    DXGI_SWAP_CHAIN_DESC sd;
    pSwapChain->GetDesc(&sd);
    g_gameWindow = sd.OutputWindow;
    
    // Hook WndProc
    g_originalWndProc = (WNDPROC)SetWindowLongPtrW(g_gameWindow, GWLP_WNDPROC, (LONG_PTR)HookedWndProc);
    
    // Create ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr; // Don't save layout
    
    // Apply our custom style
    menu::ApplyStyle();
    
    // Init backends
    ImGui_ImplWin32_Init(g_gameWindow);
    ImGui_ImplDX11_Init(g_device, g_context);
    
    g_imguiReady = true;
    Log("[LL-INT] ImGui initialized!\n");
}

// ============================================================================
//  Hooked Present — wallhack + ImGui rendering
// ============================================================================
HRESULT __stdcall HookedPresent(IDXGISwapChain* pSwapChain, UINT SyncInterval, UINT Flags) {
    __try {
        if (!g_initialized) {
            if (SUCCEEDED(pSwapChain->GetDevice(__uuidof(ID3D11Device), (void**)&g_device))) {
                g_device->GetImmediateContext(&g_context);
                CreateWallhackState(g_device);
                g_initialized = true;
                Log("[LL-INT] D3D11 init!\n");
            }
        }
        
        if (g_initialized) {
            // Init ImGui once
            if (!g_imguiReady) {
                InitImGui(pSwapChain);
            }
            
            // Wallhack - apply/remove depth disable
            if (g_context && g_depthDisabled) {
                if (config::g_settings.wallhackEnabled) {
                    // Save original state first time
                    if (!g_depthOriginal) {
                        g_context->OMGetDepthStencilState(&g_depthOriginal, &g_stencilRefOrig);
                    }
                    g_context->OMSetDepthStencilState(g_depthDisabled, 0);
                } else if (g_depthOriginal) {
                    // Restore original depth state
                    g_context->OMSetDepthStencilState(g_depthOriginal, g_stencilRefOrig);
                }
            }
            
            // ImGui rendering — skip when anti-cheat is taking a screenshot
            if (g_imguiReady && !g_screenshotInProgress) {
                // Get render target fresh each frame to avoid stale references
                ID3D11RenderTargetView* rtv = nullptr;
                ID3D11Texture2D* backBuffer = nullptr;
                if (SUCCEEDED(pSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&backBuffer))) {
                    D3D11_TEXTURE2D_DESC texDesc;
                    backBuffer->GetDesc(&texDesc);
                    g_screenW = (float)texDesc.Width;
                    g_screenH = (float)texDesc.Height;
                    if (SUCCEEDED(g_device->CreateRenderTargetView(backBuffer, nullptr, &rtv))) {
                        
                        ImGui_ImplDX11_NewFrame();
                        ImGui_ImplWin32_NewFrame();
                        ImGui::NewFrame();
                        
                        // Show cursor when menu is open
                        ImGui::GetIO().MouseDrawCursor = g_menuVisible;
                        
                        if (g_menuVisible) {
                            menu::Render();
                        }
                        
                        // ESP overlay — wrapped in SEH so crash doesn't kill menu
                        __try {
                            menu::DrawESP(g_screenW, g_screenH);
                        } __except(EXCEPTION_EXECUTE_HANDLER) {
                            // ESP crash — skip this frame's ESP but keep menu alive
                        }
                        
                        // FOV circle
                        __try {
                            menu::DrawFovCircle(g_screenW, g_screenH);
                        } __except(EXCEPTION_EXECUTE_HANDLER) {}
                        
                        ImGui::Render();
                        g_context->OMSetRenderTargets(1, &rtv, nullptr);
                        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
                        
                        rtv->Release();
                    }
                    backBuffer->Release();
                }
            }
        }
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        // Scene transition or resource invalidation — skip this frame
    }
    
    return g_nextHook(pSwapChain, SyncInterval, Flags);
}

// ============================================================================
//  Allocate executable memory within ±2GB of target (for rel32 E9)
// ============================================================================
inline void* AllocNear(uintptr_t target, size_t size) {
    for (uintptr_t delta = 0x10000; delta < 0x7FFF0000; delta += 0x10000) {
        void* p = VirtualAlloc((void*)(target - delta), size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (p) return p;
        p = VirtualAlloc((void*)(target + delta), size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (p) return p;
    }
    return nullptr;
}

// ============================================================================
//  Install Present hook by patching the existing E9 displacement
// ============================================================================
inline bool InstallPresentHook() {
    Log("[LL-INT] Creating temp D3D11 device...\n");
    
    WNDCLASSEXW wc = { sizeof(WNDCLASSEXW), CS_CLASSDC, DefWindowProcW, 0, 0,
                       GetModuleHandleW(nullptr), nullptr, nullptr, nullptr, nullptr,
                       L"DX_TEMP_LL", nullptr };
    RegisterClassExW(&wc);
    HWND hWnd = CreateWindowExW(0, L"DX_TEMP_LL", nullptr, WS_OVERLAPPEDWINDOW,
                                0, 0, 4, 4, nullptr, nullptr, wc.hInstance, nullptr);

    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 1;
    sd.BufferDesc.Width = 2;
    sd.BufferDesc.Height = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL fl[] = { D3D_FEATURE_LEVEL_11_0 };
    D3D_FEATURE_LEVEL flOut;
    IDXGISwapChain* tmpSwap = nullptr;
    ID3D11Device* tmpDev = nullptr;
    ID3D11DeviceContext* tmpCtx = nullptr;

    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
        fl, 1, D3D11_SDK_VERSION, &sd, &tmpSwap, &tmpDev, &flOut, &tmpCtx);

    if (FAILED(hr)) {
        Log("[LL-INT] D3D11 creation FAILED: 0x%X\n", hr);
        DestroyWindow(hWnd);
        UnregisterClassW(L"DX_TEMP_LL", wc.hInstance);
        return false;
    }

    uintptr_t* vtable = *(uintptr_t**)tmpSwap;
    g_presentAddr = vtable[8];
    
    uint8_t firstByte = *(uint8_t*)g_presentAddr;
    Log("[LL-INT] Present at: 0x%llX (first byte: 0x%02X)\n", g_presentAddr, firstByte);

    tmpSwap->Release();
    tmpDev->Release();
    tmpCtx->Release();
    DestroyWindow(hWnd);
    UnregisterClassW(L"DX_TEMP_LL", wc.hInstance);

    if (firstByte == 0xE9) {
        g_originalE9Disp = *(int32_t*)(g_presentAddr + 1);
        uintptr_t steamTarget = g_presentAddr + 5 + (int64_t)g_originalE9Disp;
        g_nextHook = (PresentFn)steamTarget;
        
        Log("[LL-INT] Present hooked by Steam/Discord -> 0x%llX\n", steamTarget);
        
        g_relayMem = AllocNear(g_presentAddr, 4096);
        if (!g_relayMem) {
            Log("[LL-INT] Failed to alloc relay near Present!\n");
            return false;
        }
        Log("[LL-INT] Relay at: %p\n", g_relayMem);
        
        uint8_t* relay = (uint8_t*)g_relayMem;
        relay[0] = 0xFF;
        relay[1] = 0x25;
        *(uint32_t*)(relay + 2) = 0;
        *(uintptr_t*)(relay + 6) = (uintptr_t)&HookedPresent;
        
        int32_t newDisp = (int32_t)((uintptr_t)g_relayMem - (g_presentAddr + 5));
        
        DWORD oldProt;
        VirtualProtect((void*)(g_presentAddr + 1), 4, PAGE_EXECUTE_READWRITE, &oldProt);
        *(int32_t*)(g_presentAddr + 1) = newDisp;
        VirtualProtect((void*)(g_presentAddr + 1), 4, oldProt, &oldProt);
        
        Log("[LL-INT] E9 patched! (old disp: 0x%X, new disp: 0x%X)\n", g_originalE9Disp, newDisp);
    } else {
        Log("[LL-INT] Present not pre-hooked, using standard inline hook\n");
        
        void* trampMem = VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (!trampMem) { Log("[LL-INT] Failed to alloc trampoline!\n"); return false; }
        
        memcpy(trampMem, (void*)g_presentAddr, 14);
        uint8_t* t = (uint8_t*)trampMem;
        t[14] = 0xFF; t[15] = 0x25; *(uint32_t*)(t + 16) = 0;
        *(uintptr_t*)(t + 20) = g_presentAddr + 14;
        
        g_nextHook = (PresentFn)trampMem;
        g_relayMem = trampMem;
        
        DWORD oldProt;
        VirtualProtect((void*)g_presentAddr, 14, PAGE_EXECUTE_READWRITE, &oldProt);
        uint8_t jmp[14] = { 0xFF, 0x25, 0x00, 0x00, 0x00, 0x00 };
        *(uintptr_t*)&jmp[6] = (uintptr_t)&HookedPresent;
        memcpy((void*)g_presentAddr, jmp, 14);
        VirtualProtect((void*)g_presentAddr, 14, oldProt, &oldProt);
        
        Log("[LL-INT] Standard hook installed\n");
    }
    
    Log("[LL-INT] Present HOOKED!\n");
    return true;
}

// ============================================================================
//  Cleanup
// ============================================================================
inline void Shutdown() {
    // Restore WndProc
    if (g_originalWndProc && g_gameWindow) {
        SetWindowLongPtrW(g_gameWindow, GWLP_WNDPROC, (LONG_PTR)g_originalWndProc);
    }
    
    // Shutdown ImGui
    if (g_imguiReady) {
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        g_imguiReady = false;
    }
    
    if (g_presentAddr && g_originalE9Disp) {
        DWORD oldProt;
        VirtualProtect((void*)(g_presentAddr + 1), 4, PAGE_EXECUTE_READWRITE, &oldProt);
        *(int32_t*)(g_presentAddr + 1) = g_originalE9Disp;
        VirtualProtect((void*)(g_presentAddr + 1), 4, oldProt, &oldProt);
        Log("[LL-INT] E9 displacement restored\n");
    }
    
    if (g_depthDisabled) { g_depthDisabled->Release(); g_depthDisabled = nullptr; }
    if (g_renderTarget)  { g_renderTarget->Release();  g_renderTarget = nullptr; }
    g_initialized = false;
}

} // namespace hooks
