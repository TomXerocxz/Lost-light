#pragma once
// ============================================================================
//  Aimbot — Screen-space targeting (reworked)
//  Projects target bones to screen via W2S, calculates pixel delta
//  Same approach as BloodStrike aimbot (proven to work with Messiah engine)
// ============================================================================

#include "entity.h"
#include "config.h"
#include "logger.h"
#include <cmath>
#include <Windows.h>

namespace aimbot {

// ============================================================================
//  Main aimbot tick — screen-space approach
// ============================================================================
inline void Tick() {
    auto& s = config::g_settings;
    if (!s.aimbotEnabled) return;
    
    // Check aim key based on mode
    bool aimActive = false;
    switch (s.aimbotKeyMode) {
        case config::KEY_HOLD:
            aimActive = (GetAsyncKeyState(s.aimbotKey) & 0x8000) != 0;
            break;
        case config::KEY_TOGGLE:
            if (GetAsyncKeyState(s.aimbotKey) & 1) {
                config::g_aimbotToggleState = !config::g_aimbotToggleState;
            }
            aimActive = config::g_aimbotToggleState;
            break;
        case config::KEY_ALWAYS:
            aimActive = true;
            break;
    }
    if (!aimActive) return;
    
    float screenCenterX = entity::g_screenW * 0.5f;
    float screenCenterY = entity::g_screenH * 0.5f;
    
    // Convert aimbot FOV (degrees) to pixel radius on screen
    // Formula: tan(aimFov_rad/2) / tan(gameFov_rad/2) * screenH/2
    float aimFovRad = s.aimbotFov * 3.14159265f / 180.0f;
    float gameFov = entity::g_fov;
    if (gameFov < 0.1f) gameFov = 1.22f;
    float fovPixelRadius = tanf(aimFovRad * 0.5f) / tanf(gameFov * 0.5f) * (entity::g_screenH * 0.5f);
    if (fovPixelRadius < 10.0f) fovPixelRadius = 10.0f;
    
    float closestDist = fovPixelRadius;
    XMFLOAT2 bestScreenPos = {0, 0};
    bool foundTarget = false;
    
    {
        std::lock_guard<std::mutex> lock(entity::g_entityMutex);
        
        for (const auto& e : entity::g_entities) {
            if (!e.isEnemy) continue;
            
            // Get target bone position based on setting
            XMFLOAT3 targetPos;
            switch (s.aimbotBone) {
                case 0: // Head
                    targetPos = e.boneValid[entity::skel::Head] ? 
                                e.boneWorldPos[entity::skel::Head] : e.headPosition;
                    break;
                case 1: // Chest
                    targetPos = e.boneValid[entity::skel::Chest] ? 
                                e.boneWorldPos[entity::skel::Chest] :
                                XMFLOAT3{e.position.x, e.position.y + e.worldHeight * 0.7f, e.position.z};
                    break;
                case 2: // Pelvis
                    targetPos = e.boneValid[entity::skel::Pelvis] ? 
                                e.boneWorldPos[entity::skel::Pelvis] : e.position;
                    break;
                default:
                    targetPos = e.headPosition;
                    break;
            }
            
            // Project target to screen
            XMFLOAT2 screenPos;
            if (!entity::WorldToScreen(targetPos, screenPos)) continue;
            
            // Skip if off-screen
            if (screenPos.x < 0 || screenPos.x > entity::g_screenW ||
                screenPos.y < 0 || screenPos.y > entity::g_screenH) continue;
            
            // Distance from crosshair (screen center)
            float dx = screenPos.x - screenCenterX;
            float dy = screenPos.y - screenCenterY;
            float dist = sqrtf(dx * dx + dy * dy);
            
            if (dist < closestDist) {
                closestDist = dist;
                bestScreenPos = screenPos;
                foundTarget = true;
            }
        }
    }
    
    if (!foundTarget) return;
    
    // Calculate pixel delta from crosshair to target
    float deltaX = bestScreenPos.x - screenCenterX;
    float deltaY = bestScreenPos.y - screenCenterY;
    
    // Skip if already on target (within 2 pixels)
    if (fabsf(deltaX) < 2.0f && fabsf(deltaY) < 2.0f) return;
    
    // Apply smoothing: higher value = slower movement
    if (s.aimbotSmoothing > 1.0f) {
        deltaX /= s.aimbotSmoothing;
        deltaY /= s.aimbotSmoothing;
    }
    
    // Clamp to prevent insane movements (max 150 pixels per tick)
    float maxMove = 150.0f;
    deltaX = fmaxf(-maxMove, fminf(maxMove, deltaX));
    deltaY = fmaxf(-maxMove, fminf(maxMove, deltaY));
    
    int mx = (int)deltaX;
    int my = (int)deltaY;
    
    if (mx != 0 || my != 0) {
        INPUT input = {};
        input.type = INPUT_MOUSE;
        input.mi.dx = mx;
        input.mi.dy = my;
        input.mi.dwFlags = MOUSEEVENTF_MOVE;
        SendInput(1, &input, sizeof(INPUT));
    }
}

// SEH-safe wrapper
inline void SafeTick() {
    __try {
        Tick();
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        // Skip frame on error
    }
}

} // namespace aimbot
