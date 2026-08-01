#pragma once
// ============================================================================
//  Config — Cheat settings + Save/Load system
// ============================================================================

#include <Windows.h>
#include <string>
#include <vector>
#include <fstream>
#include <filesystem>
#include <cstdio>

namespace config {

// ============================================================================
//  Key Modes
// ============================================================================
enum KeyMode : int {
    KEY_HOLD   = 0,   // Active while held
    KEY_TOGGLE = 1,   // Toggle on/off on press
    KEY_ALWAYS = 2    // Always active (no key needed)
};

inline const char* KeyModeNames[] = { "Hold", "Toggle", "Always" };

// ============================================================================
//  Settings
// ============================================================================
struct Settings {
    // --- Aimbot ---
    bool   aimbotEnabled     = true;
    int    aimbotMethod      = 0;        // 0 = Aimbot (screen-space), 1 = Silent Aim (Python)
    float  aimbotFov         = 30.0f;
    float  aimbotSmoothing   = 3.0f;
    int    aimbotBone        = 0;
    bool   aimbotVisCheck    = true;
    int    aimbotKey         = VK_RBUTTON;
    int    aimbotKeyMode     = KEY_HOLD;
    bool   autoFire          = true;
    bool   showFovCircle     = true;
    
    // --- Visuals ---
    bool   wallhackEnabled   = true;
    bool   chamsEnabled      = false;
    bool   outlineEnabled    = true;
    int    outlineColorIndex = 2;        // Engine outline color preset (0-5)
    bool   intelligenceOutline = true;
    bool   debugItemOutline  = true;
    
    // Chams Fill (2D filled rect behind player)
    bool   chamsFill         = false;
    float  chamsFillColor[4] = {0.8f, 0.2f, 0.8f, 0.35f};
    
    // ESP overlay
    bool   espEnabled        = true;
    bool   espBoxes          = true;
    bool   espSkeleton       = true;
    bool   espDistance        = true;
    bool   espHealth         = true;
    
    // Names
    bool   espNames          = true;
    bool   espBotNames       = true;
    bool   espPlayerNames    = true;
    
    // Colors
    float  enemyColor[4]     = {1.0f, 0.2f, 0.2f, 1.0f};
    float  teamColor[4]      = {0.2f, 1.0f, 0.2f, 1.0f};
    float  itemColor[4]      = {1.0f, 1.0f, 0.2f, 1.0f};
    float  skeletonColor[4]  = {1.0f, 1.0f, 1.0f, 0.8f};
    float  nameColor[4]      = {1.0f, 1.0f, 1.0f, 0.9f};
    
    // --- Exploits ---
    bool   noRecoil          = true;
    bool   noSpread          = true;
    bool   forceVisibility   = true;
    bool   silentAim         = false;
    bool   speedHack         = false;
    float  speedMultiplier   = 1.5f;
    bool   superJump         = false;
    float  jumpMultiplier    = 3.0f;
    bool   noclip            = false;
    float  noclipDistance     = 5.0f;
    int    noclipKey          = 'V';  // default V key
    
    // --- Item ESP ---
    bool   itemEsp           = false;
    bool   itemShowValues    = true;
    bool   itemDiamonds      = true;
    float  itemDiamondMin    = 0.0f;     // 0-5000 diamonds
    bool   itemMoney         = true;
    float  itemMoneyMinK     = 0.0f;     // 0-5000 (thousands)
    float  diamondColor[4]   = {0.6f, 0.4f, 1.0f, 1.0f};   // Purple/Blue
    float  moneyColor[4]     = {0.4f, 1.0f, 0.3f, 1.0f};    // Green/Yellow
    
    // --- Config ---
    int    menuKey           = VK_INSERT;
    char   configName[64]    = "default";
};

// Runtime toggle states (for Toggle mode keys)
inline bool g_aimbotToggleState = false;

inline Settings g_settings;
inline std::string g_configDir;

// ============================================================================
//  Init config directory
// ============================================================================
inline void InitConfigDir(const std::string& baseDir) {
    g_configDir = baseDir + "\\Scripts\\configs";
    std::filesystem::create_directories(g_configDir);
}

// ============================================================================
//  Save config to file
// ============================================================================
inline bool Save(const char* name) {
    std::string path = g_configDir + "\\" + name + ".cfg";
    std::ofstream file(path, std::ios::binary);
    if (!file.is_open()) return false;
    
    file.write("LLCFG1", 6); // magic + version
    file.write(reinterpret_cast<const char*>(&g_settings), sizeof(Settings));
    file.close();
    return true;
}

// ============================================================================
//  Load config from file
// ============================================================================
inline bool Load(const char* name) {
    std::string path = g_configDir + "\\" + name + ".cfg";
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) return false;
    
    char magic[6];
    file.read(magic, 6);
    if (memcmp(magic, "LLCFG1", 6) != 0) {
        file.close();
        return false;
    }
    
    file.read(reinterpret_cast<char*>(&g_settings), sizeof(Settings));
    file.close();
    return true;
}

// ============================================================================
//  List available configs
// ============================================================================
inline std::vector<std::string> ListConfigs() {
    std::vector<std::string> configs;
    if (!std::filesystem::exists(g_configDir)) return configs;
    
    for (const auto& entry : std::filesystem::directory_iterator(g_configDir)) {
        if (entry.path().extension() == ".cfg") {
            configs.push_back(entry.path().stem().string());
        }
    }
    return configs;
}

// ============================================================================
//  Delete config
// ============================================================================
inline bool Delete(const char* name) {
    std::string path = g_configDir + "\\" + name + ".cfg";
    return std::filesystem::remove(path);
}

} // namespace config
