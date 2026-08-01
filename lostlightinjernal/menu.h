#pragma once
// ============================================================================
//  ImGui Menu — Modern cheat UI with 4 tabs
// ============================================================================

#include "imgui.h"
#include "config.h"
#include "entity.h"
#include <string>
#include <vector>

// Defined in dllmain.cpp
extern bool g_modsApplied;

namespace menu {

// Key name lookup
inline const char* GetKeyName(int vk) {
    switch (vk) {
        case VK_INSERT: return "INSERT";
        case VK_DELETE: return "DELETE";
        case VK_HOME:   return "HOME";
        case VK_END:    return "END";
        case VK_F1:     return "F1";
        case VK_F2:     return "F2";
        case VK_F3:     return "F3";
        case VK_F4:     return "F4";
        case VK_F5:     return "F5";
        case VK_F6:     return "F6";
        case VK_F7:     return "F7";
        case VK_F8:     return "F8";
        case VK_F9:     return "F9";
        case VK_F10:    return "F10";
        case VK_F11:    return "F11";
        case VK_F12:    return "F12";
        case VK_LBUTTON: return "LMB";
        case VK_RBUTTON: return "RMB";
        case VK_MBUTTON: return "MMB";
        case VK_XBUTTON1: return "Mouse4";
        case VK_XBUTTON2: return "Mouse5";
        case VK_CAPITAL: return "CAPSLOCK";
        case VK_TAB:    return "TAB";
        case VK_SHIFT:  return "SHIFT";
        case VK_CONTROL: return "CTRL";
        case VK_MENU:   return "ALT";
        case VK_SPACE:  return "SPACE";
        default:
            if (vk >= 0x30 && vk <= 0x5A) {
                static char buf[2] = {};
                buf[0] = (char)vk;
                return buf;
            }
            return "???";
    }
}

// State
inline int  g_activeTab = 0;
inline bool g_waitingForKey = false;
inline int* g_keyTarget = nullptr;
inline int  g_selectedConfig = -1;
inline ULONGLONG g_keyBindStartTime = 0; // Timer-based delay

// ============================================================================
//  Key bind button with right-click mode popup
//  Left-click: assign new key (waits 500ms then captures next key press)
//  Right-click: popup to select Hold/Toggle/Always
// ============================================================================
inline void KeyBind(const char* label, int* key, int* mode = nullptr) {
    ImGui::PushID(label);
    
    if (g_waitingForKey && g_keyTarget == key) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.8f, 0.3f, 0.3f, 1.0f));
        ImGui::Button("[Press a key...]", ImVec2(200, 0));
        ImGui::PopStyleColor();
        
        // Wait 500ms before accepting input
        if (GetTickCount64() - g_keyBindStartTime < 500) {
            // Still in cooldown, do nothing
        } else {
            // Escape cancels
            if (GetAsyncKeyState(VK_ESCAPE) & 0x8000) {
                g_waitingForKey = false;
                g_keyTarget = nullptr;
            } else {
                for (int vk = 1; vk < 256; vk++) {
                    if (vk == VK_ESCAPE) continue;
                    // Only capture keys that are CURRENTLY held (0x8000), not just transitioned
                    if (GetAsyncKeyState(vk) & 0x8000) {
                        *key = vk;
                        g_waitingForKey = false;
                        g_keyTarget = nullptr;
                        break;
                    }
                }
            }
        }
    } else {
        // Build button text
        char btnText[128];
        if (mode) {
            snprintf(btnText, sizeof(btnText), "%s: [%s] (%s)", label, GetKeyName(*key), 
                     config::KeyModeNames[*mode]);
        } else {
            snprintf(btnText, sizeof(btnText), "%s: [%s]", label, GetKeyName(*key));
        }
        
        if (ImGui::Button(btnText, ImVec2(280, 0))) {
            g_waitingForKey = true;
            g_keyTarget = key;
            g_keyBindStartTime = GetTickCount64();
        }
        
        // Right-click popup for mode selection
        if (mode) {
            if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
                ImGui::OpenPopup("KeyModePopup");
            }
            
            if (ImGui::BeginPopup("KeyModePopup")) {
                ImGui::TextDisabled("Key Mode");
                ImGui::Separator();
                if (ImGui::Selectable("Hold",   *mode == config::KEY_HOLD))   *mode = config::KEY_HOLD;
                if (ImGui::Selectable("Toggle", *mode == config::KEY_TOGGLE)) *mode = config::KEY_TOGGLE;
                if (ImGui::Selectable("Always", *mode == config::KEY_ALWAYS)) *mode = config::KEY_ALWAYS;
                ImGui::EndPopup();
            }
        }
    }
    
    ImGui::PopID();
}

// ============================================================================
//  Style — Dark modern theme
// ============================================================================
inline void ApplyStyle() {
    ImGuiStyle& style = ImGui::GetStyle();
    ImVec4* colors = style.Colors;
    
    style.WindowRounding    = 8.0f;
    style.FrameRounding     = 4.0f;
    style.GrabRounding      = 4.0f;
    style.TabRounding       = 4.0f;
    style.ScrollbarRounding = 4.0f;
    style.WindowBorderSize  = 1.0f;
    style.FrameBorderSize   = 0.0f;
    style.PopupBorderSize   = 1.0f;
    style.WindowPadding     = ImVec2(12, 12);
    style.FramePadding      = ImVec2(8, 4);
    style.ItemSpacing       = ImVec2(8, 6);
    style.ItemInnerSpacing  = ImVec2(6, 4);
    style.IndentSpacing     = 20.0f;
    style.ScrollbarSize     = 12.0f;
    style.GrabMinSize       = 8.0f;
    
    ImVec4 accent  = ImVec4(0.45f, 0.35f, 0.85f, 1.0f);
    ImVec4 accentH = ImVec4(0.55f, 0.45f, 0.95f, 1.0f);
    ImVec4 accentA = ImVec4(0.40f, 0.30f, 0.75f, 1.0f);
    
    colors[ImGuiCol_WindowBg]           = ImVec4(0.06f, 0.06f, 0.09f, 0.96f);
    colors[ImGuiCol_ChildBg]            = ImVec4(0.08f, 0.08f, 0.12f, 0.60f);
    colors[ImGuiCol_PopupBg]            = ImVec4(0.08f, 0.08f, 0.12f, 0.94f);
    colors[ImGuiCol_Border]             = ImVec4(0.20f, 0.20f, 0.30f, 0.50f);
    colors[ImGuiCol_BorderShadow]       = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    
    colors[ImGuiCol_FrameBg]            = ImVec4(0.12f, 0.12f, 0.18f, 1.00f);
    colors[ImGuiCol_FrameBgHovered]     = ImVec4(0.16f, 0.16f, 0.24f, 1.00f);
    colors[ImGuiCol_FrameBgActive]      = ImVec4(0.20f, 0.18f, 0.30f, 1.00f);
    
    colors[ImGuiCol_TitleBg]            = ImVec4(0.05f, 0.05f, 0.08f, 1.00f);
    colors[ImGuiCol_TitleBgActive]      = ImVec4(0.08f, 0.07f, 0.14f, 1.00f);
    colors[ImGuiCol_TitleBgCollapsed]   = ImVec4(0.00f, 0.00f, 0.00f, 0.51f);
    
    colors[ImGuiCol_MenuBarBg]          = ImVec4(0.10f, 0.10f, 0.15f, 1.00f);
    colors[ImGuiCol_ScrollbarBg]        = ImVec4(0.05f, 0.05f, 0.08f, 0.53f);
    colors[ImGuiCol_ScrollbarGrab]      = ImVec4(0.20f, 0.20f, 0.30f, 1.00f);
    colors[ImGuiCol_ScrollbarGrabHovered]= ImVec4(0.30f, 0.28f, 0.42f, 1.00f);
    colors[ImGuiCol_ScrollbarGrabActive]= ImVec4(0.35f, 0.33f, 0.50f, 1.00f);
    
    colors[ImGuiCol_CheckMark]          = accent;
    colors[ImGuiCol_SliderGrab]         = accent;
    colors[ImGuiCol_SliderGrabActive]   = accentH;
    
    colors[ImGuiCol_Button]             = ImVec4(0.15f, 0.14f, 0.22f, 1.00f);
    colors[ImGuiCol_ButtonHovered]      = accentA;
    colors[ImGuiCol_ButtonActive]       = accent;
    
    colors[ImGuiCol_Header]             = ImVec4(0.15f, 0.14f, 0.22f, 1.00f);
    colors[ImGuiCol_HeaderHovered]      = accentA;
    colors[ImGuiCol_HeaderActive]       = accent;
    
    colors[ImGuiCol_Separator]          = ImVec4(0.20f, 0.20f, 0.30f, 0.50f);
    colors[ImGuiCol_SeparatorHovered]   = accent;
    colors[ImGuiCol_SeparatorActive]    = accentH;
    
    colors[ImGuiCol_ResizeGrip]         = ImVec4(0.20f, 0.18f, 0.30f, 0.20f);
    colors[ImGuiCol_ResizeGripHovered]  = accent;
    colors[ImGuiCol_ResizeGripActive]   = accentH;
    
    colors[ImGuiCol_Tab]                = ImVec4(0.10f, 0.10f, 0.16f, 1.00f);
    colors[ImGuiCol_TabHovered]         = accent;
    colors[ImGuiCol_TabActive]          = accentA;
    colors[ImGuiCol_TabUnfocused]       = ImVec4(0.08f, 0.08f, 0.12f, 1.00f);
    colors[ImGuiCol_TabUnfocusedActive] = ImVec4(0.12f, 0.11f, 0.18f, 1.00f);
    
    colors[ImGuiCol_Text]               = ImVec4(0.90f, 0.90f, 0.95f, 1.00f);
    colors[ImGuiCol_TextDisabled]       = ImVec4(0.40f, 0.40f, 0.50f, 1.00f);
}

// ============================================================================
//  Section header helper
// ============================================================================
inline void SectionHeader(const char* text) {
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.45f, 0.35f, 0.85f, 1.0f));
    ImGui::Text("%s", text);
    ImGui::PopStyleColor();
    ImGui::Separator();
    ImGui::Spacing();
}

// ============================================================================
//  Tab: Aimbot
// ============================================================================
inline void RenderAimbot() {
    auto& s = config::g_settings;
    
    SectionHeader("AIMBOT SETTINGS");
    
    ImGui::Checkbox("Enable Aimbot", &s.aimbotEnabled);
    
    if (s.aimbotEnabled) {
        ImGui::Spacing();
        
        // Method selector — just switches logic, doesn't hide settings
        const char* methods[] = { "Aimbot (Screen)", "Silent Aim (Bullet)" };
        ImGui::Combo("Method", &s.aimbotMethod, methods, IM_ARRAYSIZE(methods));
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip(s.aimbotMethod == 0 
                ? "Moves your crosshair to the target" 
                : "Redirects bullets to target head without moving crosshair");
        
        ImGui::Spacing();
        
        KeyBind("Aim Key", &s.aimbotKey, &s.aimbotKeyMode);
        ImGui::SameLine();
        ImGui::TextDisabled("(Right-click for mode)");
        
        ImGui::SliderFloat("FOV", &s.aimbotFov, 1.0f, 180.0f, "%.1f deg");
        ImGui::SliderFloat("Smoothing", &s.aimbotSmoothing, 1.0f, 20.0f, "%.1f");
        
        const char* bones[] = { "Head", "Chest", "Pelvis" };
        ImGui::Combo("Target Bone", &s.aimbotBone, bones, IM_ARRAYSIZE(bones));
        
        ImGui::Checkbox("Visibility Check", &s.aimbotVisCheck);
        ImGui::Checkbox("Show FOV Circle", &s.showFovCircle);
    }
    
    SectionHeader("TRIGGERBOT");
    ImGui::Checkbox("Auto Fire", &s.autoFire);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Automatically fires when crosshair is on enemy");
    
    SectionHeader("STATUS");
    {
        ImGui::Text("Entities: %d", (int)entity::g_entities.size());
        ImGui::Text("Method: %s", s.aimbotMethod == 0 ? "Screen Aimbot" : "Silent Aim");
        ImGui::Text("Mods: %s", ::g_modsApplied ? "Applied" : "Pending (press F1)");
        ImGui::TextDisabled("F5 = Re-apply settings");
    }
}

// ============================================================================
//  Tab: Visuals
// ============================================================================
inline void RenderVisuals() {
    auto& s = config::g_settings;
    
    // ── CHAMS (Engine Outline) ──
    SectionHeader("CHAMS (OUTLINE)");
    
    ImGui::Checkbox("Enable Outline", &s.outlineEnabled);
    if (s.outlineEnabled) {
        ImGui::Indent(16.0f);
        ImGui::Checkbox("Thermal Glow", &s.chamsEnabled);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Adds a thermal/heat glow effect through walls");
        
        const char* colorPresets[] = { "White", "Red", "Green", "Blue", "Yellow", "Purple" };
        ImGui::Combo("Outline Color", &s.outlineColorIndex, colorPresets, IM_ARRAYSIZE(colorPresets));
        
        ImGui::Checkbox("Item Outlines", &s.debugItemOutline);
        ImGui::Unindent(16.0f);
    }
    
    // ── CHAMS FILL (2D) ──
    SectionHeader("CHAMS FILL");
    
    ImGui::Checkbox("Enable Fill", &s.chamsFill);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Draws a colored fill behind enemy models (2D overlay)");
    if (s.chamsFill) {
        ImGui::Indent(16.0f);
        ImGui::ColorEdit4("Fill Color", s.chamsFillColor, 
            ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar);
        ImGui::Unindent(16.0f);
    }
    
    // ── SKELETON ──
    SectionHeader("SKELETON");
    
    ImGui::Checkbox("Enable Skeleton", &s.espSkeleton);
    if (s.espSkeleton) {
        ImGui::Indent(16.0f);
        ImGui::ColorEdit4("Bone Color", s.skeletonColor, 
            ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar);
        ImGui::Unindent(16.0f);
    }
    
    // ── NAMES ──
    SectionHeader("NAMES");
    
    ImGui::Checkbox("Enable Names", &s.espNames);
    if (s.espNames) {
        ImGui::Indent(16.0f);
        ImGui::Checkbox("Bot Names", &s.espBotNames);
        ImGui::SameLine();
        ImGui::Checkbox("Player Names", &s.espPlayerNames);
        ImGui::ColorEdit4("Name Color", s.nameColor, 
            ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar);
        ImGui::Unindent(16.0f);
    }
    
    // ── ESP OVERLAY ──
    SectionHeader("ESP OVERLAY");
    
    ImGui::Checkbox("Enable ESP", &s.espEnabled);
    if (s.espEnabled) {
        ImGui::Indent(16.0f);
        ImGui::Checkbox("Boxes", &s.espBoxes);
        ImGui::SameLine();
        ImGui::Checkbox("Distance", &s.espDistance);
        ImGui::Checkbox("Health Bar", &s.espHealth);
        ImGui::Checkbox("Wallhack (Depth)", &s.wallhackEnabled);
        ImGui::ColorEdit4("Enemy Color", s.enemyColor, 
            ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar);
        ImGui::ColorEdit4("Team Color", s.teamColor, 
            ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar);
        ImGui::Unindent(16.0f);
    }
    
    // ── ITEM ESP ──
    SectionHeader("ITEM ESP");
    
    ImGui::Checkbox("Enable Item ESP", &s.itemEsp);
    if (s.itemEsp) {
        ImGui::SameLine();
        ImGui::Checkbox("See Values", &s.itemShowValues);
        
        ImGui::Indent(16.0f);
        
        // Diamonds
        ImGui::Checkbox("Diamonds", &s.itemDiamonds);
        if (s.itemDiamonds) {
            ImGui::SameLine();
            ImGui::ColorEdit4("##DiamondCol", s.diamondColor, 
                ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar);
            ImGui::Indent(16.0f);
            ImGui::SliderFloat("Min Diamond Value", &s.itemDiamondMin, 0.0f, 5000.0f, "%.0f");
            ImGui::Unindent(16.0f);
        }
        
        // Money
        ImGui::Checkbox("Money", &s.itemMoney);
        if (s.itemMoney) {
            ImGui::SameLine();
            ImGui::ColorEdit4("##MoneyCol", s.moneyColor, 
                ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar);
            ImGui::Indent(16.0f);
            ImGui::SliderFloat("Min Money Value (K)", &s.itemMoneyMinK, 0.0f, 5000.0f, "%.0fK");
            ImGui::Unindent(16.0f);
        }
        
        ImGui::Unindent(16.0f);
    }
    
    ImGui::Spacing();
    ImGui::TextDisabled("F5 = Re-apply Python visual settings");
}

// ============================================================================
//  Tab: Exploits
// ============================================================================
inline void RenderExploits() {
    auto& s = config::g_settings;
    
    SectionHeader("WEAPON MODS");
    
    ImGui::Checkbox("No Recoil", &s.noRecoil);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Removes weapon recoil");
    
    ImGui::Checkbox("No Spread", &s.noSpread);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Reduces weapon spread to minimum");
    
    SectionHeader("PLAYER MODS");
    
    ImGui::Checkbox("Force Visibility", &s.forceVisibility);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Bypass invisible buffs on enemies");
    
    ImGui::Checkbox("Speed Hack", &s.speedHack);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Modify player movement speed\n1x=normal, 5x=sweet spot, 10x=max safe");
    if (s.speedHack) {
        ImGui::Indent(16.0f);
        ImGui::SliderFloat("Speed Multiplier", &s.speedMultiplier, 1.0f, 10.0f, "%.1fx");
        ImGui::Unindent(16.0f);
    }
    
    ImGui::Checkbox("Super Jump", &s.superJump);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Multiplies jump height");
    if (s.superJump) {
        ImGui::Indent(16.0f);
        ImGui::SliderFloat("Jump Multiplier", &s.jumpMultiplier, 1.0f, 10.0f, "%.1fx");
        ImGui::Unindent(16.0f);
    }
    
    ImGui::Checkbox("Noclip (Teleport)", &s.noclip);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Press key to blink forward through walls");
    if (s.noclip) {
        ImGui::Indent(16.0f);
        ImGui::SliderFloat("Teleport Distance", &s.noclipDistance, 1.0f, 20.0f, "%.1fm");
        KeyBind("Teleport Key", &s.noclipKey);
        ImGui::Unindent(16.0f);
    }
    
    ImGui::Spacing();
    ImGui::TextDisabled("F5 = Re-apply Python exploit settings");
}

// ============================================================================
//  Tab: Config
// ============================================================================
inline void RenderConfig() {
    auto& s = config::g_settings;
    
    SectionHeader("MENU SETTINGS");
    KeyBind("Menu Toggle", &s.menuKey);
    
    SectionHeader("CONFIG MANAGEMENT");
    
    ImGui::InputText("Config Name", s.configName, sizeof(s.configName));
    
    ImGui::Spacing();
    
    if (ImGui::Button("Save", ImVec2(100, 28))) {
        config::Save(s.configName);
    }
    ImGui::SameLine();
    if (ImGui::Button("Load", ImVec2(100, 28))) {
        config::Load(s.configName);
    }
    ImGui::SameLine();
    if (ImGui::Button("Delete", ImVec2(100, 28))) {
        config::Delete(s.configName);
    }
    
    ImGui::Spacing();
    SectionHeader("SAVED CONFIGS");
    
    auto configs = config::ListConfigs();
    
    if (configs.empty()) {
        ImGui::TextDisabled("No configs saved yet");
    } else {
        for (int i = 0; i < (int)configs.size(); i++) {
            bool selected = (g_selectedConfig == i);
            if (ImGui::Selectable(configs[i].c_str(), selected)) {
                g_selectedConfig = i;
                strncpy_s(s.configName, configs[i].c_str(), sizeof(s.configName) - 1);
            }
            if (selected && ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) {
                config::Load(configs[i].c_str());
            }
        }
    }
    
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.4f, 0.4f, 0.5f, 1.0f));
    ImGui::Text("Lost Light Internal v1.0");
    ImGui::Text("Double-click a config to load it");
    ImGui::PopStyleColor();
}

// ============================================================================
//  Draw ESP overlay — boxes, skeleton, distance, health
// ============================================================================
inline void DrawESP(float screenW, float screenH) {
    auto& s = config::g_settings;
    bool anyVisual = s.espEnabled || s.espSkeleton || s.espNames || s.chamsFill || s.itemEsp;
    if (!anyVisual) return;
    
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImU32 enemyCol = ImGui::ColorConvertFloat4ToU32(
        ImVec4(s.enemyColor[0], s.enemyColor[1], s.enemyColor[2], s.enemyColor[3]));
    ImU32 skelCol = ImGui::ColorConvertFloat4ToU32(
        ImVec4(s.skeletonColor[0], s.skeletonColor[1], s.skeletonColor[2], s.skeletonColor[3]));
    ImU32 nameCol = ImGui::ColorConvertFloat4ToU32(
        ImVec4(s.nameColor[0], s.nameColor[1], s.nameColor[2], s.nameColor[3]));
    ImU32 fillCol = ImGui::ColorConvertFloat4ToU32(
        ImVec4(s.chamsFillColor[0], s.chamsFillColor[1], s.chamsFillColor[2], s.chamsFillColor[3]));
    ImU32 healthBg = IM_COL32(0, 0, 0, 140);
    
    std::lock_guard<std::mutex> lock(entity::g_entityMutex);
    
    for (const auto& e : entity::g_entities) {
        // W2S for feet and head
        XMFLOAT2 feetScreen, headScreen;
        if (!entity::WorldToScreen(e.position, feetScreen)) continue;
        if (!entity::WorldToScreen(e.headPosition, headScreen)) continue;
        
        float boxH = fabsf(feetScreen.y - headScreen.y);
        if (boxH < 5.0f) continue;
        float boxW = boxH * 0.45f;
        
        float topY = fminf(feetScreen.y, headScreen.y);
        float botY = fmaxf(feetScreen.y, headScreen.y);
        float centerX = (feetScreen.x + headScreen.x) * 0.5f;
        
        // ── Chams Fill (2D colored rectangle) ──
        if (s.chamsFill) {
            dl->AddRectFilled(
                ImVec2(centerX - boxW/2, topY - 4),
                ImVec2(centerX + boxW/2, botY + 2),
                fillCol, 2.0f
            );
        }
        
        // ── Box ESP ──
        if (s.espEnabled && s.espBoxes) {
            dl->AddRect(
                ImVec2(centerX - boxW/2, topY - 4),
                ImVec2(centerX + boxW/2, botY + 2),
                enemyCol, 2.0f, 0, 1.5f
            );
            // Corner lines
            float cornerLen = boxW * 0.25f;
            ImU32 cornerCol = IM_COL32(255, 255, 255, 200);
            dl->AddLine(ImVec2(centerX - boxW/2, topY - 4), ImVec2(centerX - boxW/2 + cornerLen, topY - 4), cornerCol, 2.0f);
            dl->AddLine(ImVec2(centerX - boxW/2, topY - 4), ImVec2(centerX - boxW/2, topY - 4 + cornerLen), cornerCol, 2.0f);
            dl->AddLine(ImVec2(centerX + boxW/2, topY - 4), ImVec2(centerX + boxW/2 - cornerLen, topY - 4), cornerCol, 2.0f);
            dl->AddLine(ImVec2(centerX + boxW/2, topY - 4), ImVec2(centerX + boxW/2, topY - 4 + cornerLen), cornerCol, 2.0f);
            dl->AddLine(ImVec2(centerX - boxW/2, botY + 2), ImVec2(centerX - boxW/2 + cornerLen, botY + 2), cornerCol, 2.0f);
            dl->AddLine(ImVec2(centerX - boxW/2, botY + 2), ImVec2(centerX - boxW/2, botY + 2 - cornerLen), cornerCol, 2.0f);
            dl->AddLine(ImVec2(centerX + boxW/2, botY + 2), ImVec2(centerX + boxW/2 - cornerLen, botY + 2), cornerCol, 2.0f);
            dl->AddLine(ImVec2(centerX + boxW/2, botY + 2), ImVec2(centerX + boxW/2, botY + 2 - cornerLen), cornerCol, 2.0f);
        }
        
        // ── Skeleton (screen-space proportional) ──
        if (s.espSkeleton) {
            // Draw skeleton proportionally inside the box (screen-space)
            // This ensures it always matches the box size at any distance
            float sW = boxW;  // box width
            float sH = boxH;  // box height (topY to botY)
            float cx = centerX;
            
            // Define screen-space bone positions as proportions of box
            ImVec2 screenBones[13]; // same order as skel:: enum
            // Head
            screenBones[0] = ImVec2(cx, topY + sH * 0.02f);
            // Neck  
            screenBones[1] = ImVec2(cx, topY + sH * 0.12f);
            // Chest
            screenBones[2] = ImVec2(cx, topY + sH * 0.30f);
            // Spine
            screenBones[3] = ImVec2(cx, topY + sH * 0.50f);
            // Pelvis
            screenBones[4] = ImVec2(cx, topY + sH * 0.58f);
            // L Upper Arm
            screenBones[5] = ImVec2(cx - sW * 0.30f, topY + sH * 0.18f);
            // L Forearm
            screenBones[6] = ImVec2(cx - sW * 0.45f, topY + sH * 0.38f);
            // R Upper Arm
            screenBones[7] = ImVec2(cx + sW * 0.30f, topY + sH * 0.18f);
            // R Forearm
            screenBones[8] = ImVec2(cx + sW * 0.45f, topY + sH * 0.38f);
            // L Thigh
            screenBones[9] = ImVec2(cx - sW * 0.15f, topY + sH * 0.72f);
            // L Calf
            screenBones[10] = ImVec2(cx - sW * 0.18f, topY + sH * 0.95f);
            // R Thigh
            screenBones[11] = ImVec2(cx + sW * 0.15f, topY + sH * 0.72f);
            // R Calf
            screenBones[12] = ImVec2(cx + sW * 0.18f, topY + sH * 0.95f);
            
            // Draw bone connections
            struct BoneLine { int from, to; };
            static const BoneLine skelLines[] = {
                {0,1}, {1,2}, {2,3}, {3,4},          // Spine
                {1,5}, {5,6}, {1,7}, {7,8},          // Arms
                {4,9}, {9,10}, {4,11}, {11,12}       // Legs
            };
            
            for (const auto& line : skelLines) {
                dl->AddLine(screenBones[line.from], screenBones[line.to], skelCol, 1.8f);
            }
            
            // Joint dots
            for (int bi = 0; bi < 13; bi++) {
                dl->AddCircleFilled(screenBones[bi], 2.5f, skelCol);
            }
        }
        
        // ── Names ──
        if (s.espNames && e.name[0] != '\0') {
            // Filter by bot/player
            bool showName = false;
            if (e.isBot && s.espBotNames) showName = true;
            if (!e.isBot && s.espPlayerNames) showName = true;
            
            if (showName) {
                ImVec2 textSize = ImGui::CalcTextSize(e.name);
                float nameX = centerX - textSize.x / 2;
                float nameY = topY - textSize.y - 6;
                
                // Background for readability
                dl->AddRectFilled(
                    ImVec2(nameX - 2, nameY - 1),
                    ImVec2(nameX + textSize.x + 2, nameY + textSize.y + 1),
                    IM_COL32(0, 0, 0, 120), 2.0f
                );
                
                // Bot indicator
                ImU32 displayCol = nameCol;
                if (e.isBot) {
                    displayCol = IM_COL32(180, 180, 180, 200); // Gray for bots
                }
                
                dl->AddText(ImVec2(nameX, nameY), displayCol, e.name);
            }
        }
        
        // ── Distance ──
        if (s.espEnabled && s.espDistance) {
            char label[64];
            snprintf(label, sizeof(label), "%dm", (int)e.distance);
            ImVec2 textSize = ImGui::CalcTextSize(label);
            dl->AddText(ImVec2(centerX - textSize.x/2, botY + 4), IM_COL32(255, 255, 255, 220), label);
        }
        
        // ── Health bar (left side) ──
        if (s.espEnabled && s.espHealth && s.espBoxes) {
            float barW = 4.0f;
            float barX = centerX - boxW/2 - barW - 3;
            float barH = botY - topY + 6;
            float healthPct = e.healthPct;
            if (healthPct < 0.0f) healthPct = 0.0f;
            if (healthPct > 1.0f) healthPct = 1.0f;
            
            dl->AddRectFilled(ImVec2(barX, topY - 4), ImVec2(barX + barW, topY - 4 + barH), healthBg);
            float fillH = barH * healthPct;
            
            // Color: green → yellow → red based on health
            int r = (int)(255 * (1.0f - healthPct));
            int g = (int)(255 * healthPct);
            ImU32 healthCol = IM_COL32(r, g, 40, 220);
            
            dl->AddRectFilled(
                ImVec2(barX, topY - 4 + barH - fillH),
                ImVec2(barX + barW, topY - 4 + barH),
                healthCol
            );
        }
    }
    
    // ── ITEM ESP ──
    if (s.itemEsp) {
        static std::string itemFilePath;
        if (itemFilePath.empty()) {
            itemFilePath = debuglog::g_basePath + "Scripts\\item_data.bin";
        }
        
        FILE* itemFile = fopen(itemFilePath.c_str(), "rb");
        if (itemFile) {
            int header[2] = {0, 0};
            if (fread(header, sizeof(int), 2, itemFile) == 2 && header[0] > 0) {
                int itemCount = header[0];
                if (itemCount > 200) itemCount = 200;
                
                struct ItemSlot {
                    float x, y, z;
                    int sell_price;
                    int drop_value;
                    char name[32];
                    float distance;
                };
                
                ImU32 diamondCol = ImGui::ColorConvertFloat4ToU32(
                    ImVec4(s.diamondColor[0], s.diamondColor[1], s.diamondColor[2], s.diamondColor[3]));
                ImU32 moneyCol = ImGui::ColorConvertFloat4ToU32(
                    ImVec4(s.moneyColor[0], s.moneyColor[1], s.moneyColor[2], s.moneyColor[3]));
                
                for (int i = 0; i < itemCount; i++) {
                    ItemSlot item;
                    if (fread(&item, sizeof(ItemSlot), 1, itemFile) != 1) break;
                    item.name[31] = '\0';
                    
                    DirectX::XMFLOAT3 worldPos(item.x, item.y + 0.3f, item.z);
                    DirectX::XMFLOAT2 screenPos;
                    if (!entity::WorldToScreen(worldPos, screenPos)) continue;
                    
                    // Determine color: diamond or money
                    bool isDiamond = item.drop_value > 0;
                    ImU32 col = isDiamond ? diamondCol : moneyCol;
                    
                    float textX = screenPos.x;
                    float textY = screenPos.y;
                    float yOff = 0;
                    
                    // Value text (main display — replaces name)
                    char valBuf[64];
                    if (isDiamond && item.drop_value > 0) {
                        if (item.drop_value >= 1000000)
                            snprintf(valBuf, sizeof(valBuf), ">> %.1fM", item.drop_value / 1000000.0f);
                        else if (item.drop_value >= 1000)
                            snprintf(valBuf, sizeof(valBuf), ">> %.1fK", item.drop_value / 1000.0f);
                        else
                            snprintf(valBuf, sizeof(valBuf), ">> %d", item.drop_value);
                    } else if (item.sell_price > 0) {
                        if (item.sell_price >= 1000000)
                            snprintf(valBuf, sizeof(valBuf), "$ %.1fM", item.sell_price / 1000000.0f);
                        else if (item.sell_price >= 1000)
                            snprintf(valBuf, sizeof(valBuf), "$ %.1fK", item.sell_price / 1000.0f);
                        else
                            snprintf(valBuf, sizeof(valBuf), "$ %d", item.sell_price);
                    } else {
                        snprintf(valBuf, sizeof(valBuf), "???");
                    }
                    dl->AddText(ImVec2(textX + 1, textY + 1), IM_COL32(0, 0, 0, 200), valBuf);
                    dl->AddText(ImVec2(textX, textY), col, valBuf);
                    yOff += 14;
                    
                    // Distance
                    if (item.distance > 0) {
                        char distBuf[32];
                        snprintf(distBuf, sizeof(distBuf), "[%.0fm]", item.distance);
                        dl->AddText(ImVec2(textX + 1, textY + yOff + 1), IM_COL32(0, 0, 0, 150), distBuf);
                        dl->AddText(ImVec2(textX, textY + yOff), IM_COL32(200, 200, 200, 200), distBuf);
                    }
                }
            }
            fclose(itemFile);
        }
    }
}

// ============================================================================
//  Draw FOV circle on screen (always visible when aimbot enabled)
// ============================================================================
inline void DrawFovCircle(float screenW, float screenH) {
    auto& s = config::g_settings;
    if (!s.aimbotEnabled || !s.showFovCircle) return;
    
    float centerX = screenW / 2.0f;
    float centerY = screenH / 2.0f;
    
    // Convert FOV degrees to pixel radius (approximate)
    // At 90 deg game FOV, screen half-width covers ~45 degrees
    float pixelRadius = (s.aimbotFov / 90.0f) * (screenW / 2.0f);
    if (pixelRadius < 5.0f) pixelRadius = 5.0f;
    if (pixelRadius > screenW) pixelRadius = screenW;
    
    ImDrawList* drawList = ImGui::GetBackgroundDrawList();
    drawList->AddCircle(
        ImVec2(centerX, centerY),
        pixelRadius,
        IM_COL32(255, 255, 255, 80), // White with low alpha
        64,   // segments
        1.5f  // thickness
    );
}

// ============================================================================
//  Main render function — called from HookedPresent
// ============================================================================
inline void Render() {
    auto& s = config::g_settings;
    
    ImGui::SetNextWindowSize(ImVec2(520, 420), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(100, 100), ImGuiCond_FirstUseEver);
    
    ImGui::Begin("Lost Light Internal", nullptr,
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar);
    
    // Tab bar
    const char* tabs[] = { " Aimbot", " Visuals", " Exploits", " Config" };
    
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(2, 0));
    float tabW = (ImGui::GetContentRegionAvail().x - 6) / 4.0f;
    
    for (int i = 0; i < 4; i++) {
        if (i > 0) ImGui::SameLine();
        
        bool active = (g_activeTab == i);
        if (active) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.45f, 0.35f, 0.85f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.55f, 0.45f, 0.95f, 1.0f));
        } else {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.12f, 0.12f, 0.18f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.20f, 0.18f, 0.30f, 1.0f));
        }
        
        if (ImGui::Button(tabs[i], ImVec2(tabW, 32))) {
            g_activeTab = i;
        }
        
        ImGui::PopStyleColor(2);
    }
    ImGui::PopStyleVar();
    
    ImGui::Spacing();
    ImGui::Separator();
    
    // Tab content
    ImGui::BeginChild("TabContent", ImVec2(0, 0), false);
    
    switch (g_activeTab) {
        case 0: RenderAimbot();   break;
        case 1: RenderVisuals();  break;
        case 2: RenderExploits(); break;
        case 3: RenderConfig();   break;
    }
    
    ImGui::EndChild();
    ImGui::End();
}

} // namespace menu
