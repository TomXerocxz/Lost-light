#pragma once
// ============================================================================
//  Entity System — FILE-BASED IPC
//  Camera: native engine memory (proven working)
//  Entities: read from entity_data.bin written by Python wallhack.py
//  No ctypes needed — game Python doesn't have _ctypes module
// ============================================================================

#include "sdk.h"
#include "memory.h"
#include "logger.h"
#include <DirectXMath.h>
#include <cstdio>
#include <cmath>
#include <vector>
#include <mutex>
#include <string>

using namespace DirectX;

namespace entity {

// ============================================================================
//  Skeleton bone definitions
// ============================================================================
namespace skel {
    enum BoneIndex {
        Head, Neck, Chest, Spine, Pelvis,
        LUpperArm, LForearm,
        RUpperArm, RForearm,
        LThigh, LCalf,
        RThigh, RCalf,
        BONE_COUNT // = 13
    };
    
    struct BoneLine { int from, to; };
    
    inline constexpr BoneLine lines[] = {
        {Head, Neck},
        {Neck, Chest},
        {Chest, Spine},
        {Spine, Pelvis},
        {Neck, LUpperArm}, {LUpperArm, LForearm},
        {Neck, RUpperArm}, {RUpperArm, RForearm},
        {Pelvis, LThigh},  {LThigh, LCalf},
        {Pelvis, RThigh},  {RThigh, RCalf},
    };
    inline constexpr int LINE_COUNT = 12;
}

// ============================================================================
//  Binary file format — must match wallhack.py struct.pack layout
// ============================================================================
#pragma pack(push, 1)
struct FileSlot {
    float x, y, z;          // 0:  World position (12)
    float hx, hy, hz;       // 12: Head bone position (12)
    float hp;               // 24: Current HP (4)
    float maxHp;            // 28: Max HP (4)
    int   faction;          // 32: Team/faction ID (4)
    int   alive;            // 36: 1=alive 0=dead (4)
    char  name[32];         // 40: Entity name (32)
    int   isBot;            // 72: 1=bot 0=player (4)
    int   boneCount;        // 76: Valid bone count (4)
    float bones[13][3];     // 80: 13 bones x,y,z (156)
};                          // Total: 236 bytes per slot

struct FileHeader {
    int count;              // Number of valid entities
    int localFaction;       // Local player's faction
    float localX, localY, localZ;   // Local player position
    float camYaw, camPitch, camFov; // Camera angles (from Python)
};                          // Total: 32 bytes
#pragma pack(pop)

// Keep the old PyEntityBuffer for backward compat (g_pyBuf address still passed to Python)
#pragma pack(push, 1)
struct PyEntityBuffer {
    int count;
    int localFaction;
    float localX, localY, localZ;
    float camYaw, camPitch, camFov;
    FileSlot slots[64];
};
#pragma pack(pop)

inline PyEntityBuffer g_pyBuf = {};

// ============================================================================
//  Entity data structure
// ============================================================================
struct EntityData {
    uintptr_t   ptr;
    XMFLOAT3    position;
    float       matrix[12];
    XMFLOAT3    headPosition;
    float       distance;
    float       worldHeight;
    float       healthPct;
    bool        isEnemy;
    bool        isVisible;
    bool        hasSkeleton;
    bool        hasHeadBone;
    bool        isBot;
    int         posture;
    XMFLOAT3    boneWorldPos[skel::BONE_COUNT];
    bool        boneValid[skel::BONE_COUNT];
    char        name[64];
};

// State
inline std::vector<EntityData>  g_entities;
inline std::mutex               g_entityMutex;
inline XMFLOAT3                 g_localPos = {};
inline float                    g_localMatrix[12] = {};
inline uintptr_t                g_localEntity = 0;
inline uintptr_t                g_cachedGP = 0;
inline uintptr_t                g_cachedCP = 0;
inline uintptr_t                g_cachedCam = 0;

// Camera data (native)
inline float    g_camRaw[12] = {};  // full 3x4 TMatrix: [R0,R1,R2, U0,U1,U2, F0,F1,F2, PX,PY,PZ]
inline XMFLOAT3 g_camPos = {};
inline float    g_fov = 1.22f;
inline float    g_screenW = 1920.0f;
inline float    g_screenH = 1080.0f;

// File path for entity data
inline std::string g_entityFilePath;

// Diagnostic
inline int      g_frameCount = 0;
inline int      g_logTimer = 0;
inline bool     g_camValid = false;

// ============================================================================
//  World to Screen
// ============================================================================
inline bool WorldToScreen(const XMFLOAT3& wp, XMFLOAT2& sp) {
    if (!g_camValid) return false;
    
    // Transform world-space relative position to camera-local coordinates
    float rx = wp.x - g_camPos.x, ry = wp.y - g_camPos.y, rz = wp.z - g_camPos.z;
    float px = rx*g_camRaw[0] + ry*g_camRaw[1] + rz*g_camRaw[2];  // Right (X)
    float py = rx*g_camRaw[3] + ry*g_camRaw[4] + rz*g_camRaw[5];  // Up (Y)
    float pz = rx*g_camRaw[6] + ry*g_camRaw[7] + rz*g_camRaw[8];  // Forward (Z)
    
    if (pz >= -0.01f) return false;  // Behind camera
    
    // Perspective projection matching external project
    float thf = tanf(g_fov * 0.5f);
    if (thf < 0.001f) thf = 0.5f;
    float asp = g_screenW / g_screenH;
    float invZ = 1.0f / fmaxf(-pz, 0.000001f);
    
    // NDC coordinates [-1, 1]
    float ndcX = (px * invZ) / (asp * thf);
    float ndcY = (py * invZ) / thf;
    
    // Screen coordinates
    sp.x = (1.0f + ndcX) * g_screenW * 0.5f;
    sp.y = (1.0f - ndcY) * g_screenH * 0.5f;
    
    return sp.x > -200 && sp.x < g_screenW + 200 && sp.y > -200 && sp.y < g_screenH + 200;
}

// ============================================================================
//  Update camera from native engine memory
// ============================================================================
inline bool UpdateCamera() {
    uintptr_t ce = mem::ReadPtr(mem::gameBase + sdk::globals::GClientEngine);
    if (!ce) return false;
    uintptr_t gp = mem::ReadPtr(ce + sdk::ClientEngine::IGameplay);
    if (!gp) return false;
    uintptr_t cp = mem::ReadPtr(gp + sdk::IGameplay::ClientPlayer);
    if (!cp) return false;
    uintptr_t cam = mem::ReadPtr(cp + sdk::ClientPlayer::ICamera);
    if (!cam) return false;
    
    g_cachedGP = gp; g_cachedCP = cp; g_cachedCam = cam;
    
    // Read full 3x4 transform matrix from cam+0x58 (48 bytes = 12 floats)
    // Layout: [R0,R1,R2, U0,U1,U2, F0,F1,F2, PosX,PosY,PosZ]
    // Position is at indices [9,10,11] — same as external project
    float camMat[12];
    if (!mem::ReadBuf(cam + 0x58, camMat, 48)) return false;
    
    // Extract position from the matrix (indices 9,10,11)
    if (!isfinite(camMat[9]) || !isfinite(camMat[10]) || !isfinite(camMat[11])) return false;
    if (camMat[9] == 0 && camMat[10] == 0 && camMat[11] == 0) return false;
    g_camPos = { camMat[9], camMat[10], camMat[11] };
    
    // Validate rotation vectors (should be unit length)
    float len0 = sqrtf(camMat[0]*camMat[0] + camMat[1]*camMat[1] + camMat[2]*camMat[2]);
    float len1 = sqrtf(camMat[3]*camMat[3] + camMat[4]*camMat[4] + camMat[5]*camMat[5]);
    float len2 = sqrtf(camMat[6]*camMat[6] + camMat[7]*camMat[7] + camMat[8]*camMat[8]);
    if (len0 < 0.5f || len0 > 2.0f) return false;
    if (len1 < 0.5f || len1 > 2.0f) return false;
    if (len2 < 0.5f || len2 > 2.0f) return false;
    memcpy(g_camRaw, camMat, sizeof(float) * 12);
    
    // FOV: try 0x2B4 first (confirmed in working external), fallback 0x2B0
    float rawFov = mem::Read<float>(cam + 0x2B4);
    if (!isfinite(rawFov) || rawFov < 1.0f || rawFov > 180.0f) {
        rawFov = mem::Read<float>(cam + 0x2B0);
    }
    if (rawFov > 10.0f && rawFov < 180.0f) rawFov *= 0.017453292f;
    if (rawFov < 0.1f || rawFov > 3.14f) rawFov = 1.22f;
    g_fov = rawFov;
    
    return true;
}

// ============================================================================
//  Native skeleton reader — reads bone matrices from IEntity memory
//  Same pointer chain as the external project:
//  IE+compOff → skel+subOff → sub+arrOff → bone_array
//  Each bone = float[12] TMatrix4x3, position at [9,10,11]
// ============================================================================
inline bool ValidBoneMatrix(const float bm[12]) {
    float r0 = sqrtf(bm[0]*bm[0] + bm[1]*bm[1] + bm[2]*bm[2]);
    if (r0 < 0.3f || r0 > 2.0f) return false;
    if (!isfinite(bm[9]) || !isfinite(bm[10]) || !isfinite(bm[11])) return false;
    if (fabsf(bm[9]) > 100000.f || fabsf(bm[10]) > 100000.f || fabsf(bm[11]) > 100000.f) return false;
    return true;
}

// Transform bone local-space position to world-space using entity transform
inline void BoneToWorld(const float bm[12], const float em[12], XMFLOAT3& out) {
    float lx = bm[9], ly = bm[10], lz = bm[11];
    out.x = em[0]*lx + em[3]*ly + em[6]*lz + em[9];
    out.y = em[1]*lx + em[4]*ly + em[7]*lz + em[10];
    out.z = em[2]*lx + em[5]*ly + em[8]*lz + em[11];
}

// Cached skeleton path
struct SkelPath { int compOff; int subOff; int arrOff; int stride; int txOff; bool valid; };
inline SkelPath g_skelCache = {0, 0, 0, 0, 0, false};

// 25-bone skeleton mapping from sdk::bones to our 13-bone ESP
// sdk::bones indices → our skel::BoneIndex
inline int MapBone25to13(int sdk25) {
    switch (sdk25) {
        case 5:  return skel::Head;       // Head
        case 4:  return skel::Neck;       // Neck
        case 3:  return skel::Chest;      // Spine2 (upper chest)
        case 1:  return skel::Spine;      // Spine
        case 0:  return skel::Pelvis;     // Pelvis
        case 8:  return skel::LUpperArm;  // L_UpperArm
        case 9:  return skel::LForearm;   // L_Forearm
        case 13: return skel::RUpperArm;  // R_UpperArm
        case 14: return skel::RForearm;   // R_Forearm
        case 17: return skel::LThigh;     // L_Thigh
        case 18: return skel::LCalf;      // L_Calf
        case 21: return skel::RThigh;     // R_Thigh
        case 22: return skel::RCalf;      // R_Calf
        default: return -1;
    }
}

inline int ReadNativeSkeleton(uintptr_t ie, EntityData& ent) {
    // Read entity transform matrix at IE+0x58
    float entMat[12] = {};
    if (!mem::ReadBuf(ie + 0x58, entMat, 48)) return 0;
    float entX = entMat[9], entY = entMat[10], entZ = entMat[11];
    
    // Component offsets to try (from external project's probe results)
    static const int compOffsets[] = { 0x90, 0x98, 0xA0, 0xE0, 0xE8, 0xF0, 0xF8 };
    static const int subOffsets[]  = { 0xD0, 0xC8, 0xD8, 0xE0, 0x90, 0x98, 0xA0, 0x60, 0x68, 0xA8 };
    static const int arrOffsets[]  = { 0x10, 0x08, 0x18, 0x20, 0x98, 0xA0, 0xD8, 0xB0 };
    static const int strides[]    = { 160, 48 };
    static const int xformOffs[]  = { 0x30, 0x00 };
    
    // Try cached path first
    if (g_skelCache.valid) {
        uintptr_t comp = mem::ReadPtr(ie + g_skelCache.compOff);
        if (comp) {
            uintptr_t sub = mem::ReadPtr(comp + g_skelCache.subOff);
            if (sub) {
                uintptr_t arr = mem::ReadPtr(sub + g_skelCache.arrOff);
                if (arr) {
                    int count = 0;
                    for (int bi = 0; bi < 25; bi++) {
                        int mapped = MapBone25to13(bi);
                        if (mapped < 0) continue;
                        uintptr_t boneAddr = arr + (uintptr_t)bi * g_skelCache.stride + g_skelCache.txOff;
                        float bm[12] = {};
                        if (!mem::ReadBuf(boneAddr, bm, 48)) continue;
                        if (!ValidBoneMatrix(bm)) continue;
                        XMFLOAT3 wp;
                        BoneToWorld(bm, entMat, wp);
                        float dx = wp.x - entX, dz = wp.z - entZ, dy = wp.y - entY;
                        if (sqrtf(dx*dx + dz*dz) > 5.0f || dy < -1.0f || dy > 3.0f) continue;
                        ent.boneWorldPos[mapped] = wp;
                        ent.boneValid[mapped] = true;
                        count++;
                    }
                    if (count >= 4) return count;
                }
            }
        }
    }
    
    // Full scan
    for (int ci = 0; ci < (int)(sizeof(compOffsets)/sizeof(compOffsets[0])); ci++) {
        uintptr_t comp = mem::ReadPtr(ie + compOffsets[ci]);
        if (!comp || comp < 0x10000 || comp > 0x7FFFFFFFFFFF) continue;
        
        for (int si = 0; si < (int)(sizeof(subOffsets)/sizeof(subOffsets[0])); si++) {
            uintptr_t sub = mem::ReadPtr(comp + subOffsets[si]);
            if (!sub || sub < 0x10000 || sub > 0x7FFFFFFFFFFF) continue;
            
            for (int ai = 0; ai < (int)(sizeof(arrOffsets)/sizeof(arrOffsets[0])); ai++) {
                uintptr_t arr = mem::ReadPtr(sub + arrOffsets[ai]);
                if (!arr || arr < 0x10000 || arr > 0x7FFFFFFFFFFF) continue;
                
                for (int sti = 0; sti < 2; sti++) {
                    int stride = strides[sti];
                    int txOff = xformOffs[sti];
                    int count = 0;
                    XMFLOAT3 tmpBones[skel::BONE_COUNT] = {};
                    bool tmpValid[skel::BONE_COUNT] = {};
                    
                    for (int bi = 0; bi < 25; bi++) {
                        int mapped = MapBone25to13(bi);
                        if (mapped < 0) continue;
                        uintptr_t boneAddr = arr + (uintptr_t)bi * stride + txOff;
                        float bm[12] = {};
                        if (!mem::ReadBuf(boneAddr, bm, 48)) continue;
                        if (!ValidBoneMatrix(bm)) continue;
                        XMFLOAT3 wp;
                        BoneToWorld(bm, entMat, wp);
                        float dx = wp.x - entX, dz = wp.z - entZ, dy = wp.y - entY;
                        if (sqrtf(dx*dx + dz*dz) > 5.0f || dy < -1.0f || dy > 3.0f) continue;
                        tmpBones[mapped] = wp;
                        tmpValid[mapped] = true;
                        count++;
                    }
                    
                    if (count >= 4) {
                        memcpy(ent.boneWorldPos, tmpBones, sizeof(tmpBones));
                        memcpy(ent.boneValid, tmpValid, sizeof(tmpValid));
                        g_skelCache = { compOffsets[ci], subOffsets[si], arrOffsets[ai], stride, txOff, true };
                        return count;
                    }
                }
            }
        }
    }
    return 0;
}

// ============================================================================
//  Read entities from binary file (written by Python)
// ============================================================================
inline void Update() {
    g_frameCount++;
    bool shouldLog = (g_frameCount <= 5) || (++g_logTimer >= 300);
    if (shouldLog) g_logTimer = 0;
    
    // ==== 1. NATIVE CAMERA ====
    g_camValid = UpdateCamera();
    
    if (shouldLog) {
        if (g_camValid) {
            Log("[CAM] Frame %d: Pos=(%.2f,%.2f,%.2f) FOV=%.1fdeg\n",
                g_frameCount, g_camPos.x, g_camPos.y, g_camPos.z, g_fov * 57.2958f);
        } else {
            Log("[CAM] Frame %d: Camera not ready\n", g_frameCount);
        }
    }
    
    if (!g_camValid) {
        std::lock_guard<std::mutex> lk(g_entityMutex);
        g_entities.clear();
        return;
    }
    
    // ==== 2. READ ENTITY FILE ====
    if (g_entityFilePath.empty()) {
        if (shouldLog) Log("[ENT] Frame %d: No entity file path set\n", g_frameCount);
        std::lock_guard<std::mutex> lk(g_entityMutex);
        g_entities.clear();
        return;
    }
    
    FILE* fp = fopen(g_entityFilePath.c_str(), "rb");
    if (!fp) {
        if (shouldLog) Log("[ENT] Frame %d: Cannot open entity file\n", g_frameCount);
        std::lock_guard<std::mutex> lk(g_entityMutex);
        g_entities.clear();
        return;
    }
    
    // Read header
    FileHeader hdr = {};
    if (fread(&hdr, sizeof(FileHeader), 1, fp) != 1) {
        fclose(fp);
        if (shouldLog) Log("[ENT] Frame %d: Failed to read header\n", g_frameCount);
        std::lock_guard<std::mutex> lk(g_entityMutex);
        g_entities.clear();
        return;
    }
    
    int count = hdr.count;
    if (count <= 0 || count > 64) {
        fclose(fp);
        if (shouldLog) Log("[ENT] Frame %d: count=%d (no entities)\n", g_frameCount, count);
        std::lock_guard<std::mutex> lk(g_entityMutex);
        g_entities.clear();
        return;
    }
    
    g_localPos = { hdr.localX, hdr.localY, hdr.localZ };
    
    // Read slots
    std::vector<EntityData> newEntities;
    for (int i = 0; i < count; i++) {
        FileSlot slot = {};
        if (fread(&slot, sizeof(FileSlot), 1, fp) != 1) break;
        
        if (slot.x == 0 && slot.y == 0 && slot.z == 0) continue;
        if (!isfinite(slot.x) || !isfinite(slot.y) || !isfinite(slot.z)) continue;
        if (slot.alive == 0) continue;
        
        EntityData e = {};
        e.ptr = 0;
        e.position = { slot.x, slot.y, slot.z };
        e.headPosition = { slot.hx, slot.hy, slot.hz };
        
        if (e.headPosition.x == 0 && e.headPosition.y == 0 && e.headPosition.z == 0)
            e.headPosition = { slot.x, slot.y + 1.7f, slot.z };
        
        e.healthPct = (slot.maxHp > 0) ? (slot.hp / slot.maxHp) : 1.0f;
        e.isEnemy = (slot.faction != hdr.localFaction);
        
        float dx = slot.x - g_camPos.x, dy = slot.y - g_camPos.y, dz = slot.z - g_camPos.z;
        e.distance = sqrtf(dx*dx + dy*dy + dz*dz);
        if (e.distance > 500.0f) continue;
        
        

        
        memcpy(e.name, slot.name, 32);
        e.name[31] = '\0';
        e.name[63] = '\0';
        
        e.isBot = (slot.isBot != 0);
        
        // Validate head position from Python — prevent head-on-floor bug
        float headDy = e.headPosition.y - e.position.y;
        if (headDy < 0.3f || headDy > 3.0f || !isfinite(headDy)) {
            // Head position is bad (on floor or invalid) — use safe fallback
            e.headPosition = { slot.x, slot.y + 1.6f, slot.z };
            e.worldHeight = 1.6f;
        } else {
            e.worldHeight = headDy;
        }
        e.hasHeadBone = true;
        
        // Skeleton will be built AFTER native enrichment (see below)
        // Mark as needing estimation
        e.hasSkeleton = false;
        memset(e.boneWorldPos, 0, sizeof(e.boneWorldPos));
        memset(e.boneValid, 0, sizeof(e.boneValid));
        
        XMFLOAT2 sp;
        e.isVisible = WorldToScreen(e.position, sp);
        
        if (shouldLog && i < 5) {
            Log("[ENT] [%d] '%s' pos=(%.1f,%.1f,%.1f) dist=%.0f vis=%d enemy=%d\n",
                i, e.name, slot.x, slot.y, slot.z, e.distance, e.isVisible, e.isEnemy);
        }
        
        newEntities.push_back(e);
    }
    
    fclose(fp);
    
    // ==== 3. NATIVE SKELETON ENRICHMENT ====
    // Walk ALL entities in native linked list (no vtable filter!)
    // Match by position to Python-reported entities, then read native bones
    if (g_cachedGP) {
        uintptr_t localCP = g_cachedCP;
        uintptr_t localIE = localCP ? mem::ReadPtr(localCP + 0x218) : 0;
        
        uintptr_t listRoot = mem::ReadPtr(g_cachedGP + sdk::IGameplay::EntityListRoot);
        if (listRoot) {
            uintptr_t node = mem::ReadPtr(listRoot);
            int walked = 0, skelFound = 0, matched = 0, nativeValid = 0;
            
            while (node && node != listRoot && walked < 300) {
                uintptr_t nextNode = mem::ReadPtr(node);
                uintptr_t obj = mem::ReadPtr(node + 0x10);
                node = nextNode;
                walked++;
                
                if (!obj || obj < 0x10000 || obj > 0x7FFFFFFFFFFF) continue;
                
                // Try obj directly AND obj+0x40 as IEntity candidates
                uintptr_t candidates[2] = { obj, 0 };
                uintptr_t alt = mem::ReadPtr(obj + 0x40);
                if (alt && alt > 0x10000 && alt < 0x7FFFFFFFFFFF && alt != obj) candidates[1] = alt;
                
                for (int ci = 0; ci < 2; ci++) {
                    uintptr_t ie = candidates[ci];
                    if (!ie) continue;
                    if (ie == localIE) continue;
                    
                    // Must have a valid vtable pointer
                    uintptr_t vt = mem::ReadPtr(ie);
                    if (!vt || vt < 0x10000 || vt > 0x7FFFFFFFFFFF) continue;
                    
                    // Read transform matrix — position at [9,10,11]
                    float mat[12] = {};
                    if (!mem::ReadBuf(ie + 0x58, mat, 48)) continue;
                    float px = mat[9], py = mat[10], pz = mat[11];
                    if (!isfinite(px) || !isfinite(py) || !isfinite(pz)) continue;
                    if (fabsf(px) < 0.01f && fabsf(pz) < 0.01f) continue;
                    
                    // Validate rotation (rotation rows should be ~unit length)
                    float rLen = sqrtf(mat[0]*mat[0] + mat[1]*mat[1] + mat[2]*mat[2]);
                    if (rLen < 0.5f || rLen > 2.0f) continue;
                    nativeValid++;
                    
                    // Match to Python entities by position (within 8.0 units)
                    // Large radius needed: Python updates every ~100ms, native is real-time
                    for (auto& ent : newEntities) {
                        if (ent.ptr != 0) continue; // Already matched
                        float dx = ent.position.x - px, dz = ent.position.z - pz;
                        float dy = ent.position.y - py;
                        float hDist = sqrtf(dx*dx + dz*dz); // Horizontal distance
                        if (hDist < 8.0f && fabsf(dy) < 10.0f) {
                            ent.ptr = ie;
                            matched++;
                            
                            // Store transform for skeleton orientation
                            // mat layout: [R0,R1,R2, U0,U1,U2, F0,F1,F2, PX,PY,PZ]
                            float fwd[3] = { mat[6], mat[7], mat[8] };
                            float rgt[3] = { mat[0], mat[1], mat[2] };
                            float upY = mat[4]; // Up vector Y component = posture indicator
                            
                            // Try reading native skeleton
                            int boneCount = ReadNativeSkeleton(ie, ent);
                            if (boneCount >= 4) {
                                ent.hasSkeleton = true;
                                skelFound++;
                                // Update head from native bone
                                if (ent.boneValid[skel::Head]) {
                                    float bh = ent.boneWorldPos[skel::Head].y - ent.position.y;
                                    if (bh > 0.3f && bh < 3.0f) {
                                        ent.headPosition = ent.boneWorldPos[skel::Head];
                                        ent.worldHeight = bh;
                                    }
                                }
                            } else {
                                // ==== ORIENTED ESTIMATED SKELETON ====
                                // Use native transform matrix to orient the skeleton
                                // Scale based on upY (posture: 1.0=standing, 0.7=crouch, 0.3=prone)
                                float postureScale = fmaxf(fabsf(upY), 0.3f);
                                if (postureScale > 1.0f) postureScale = 1.0f;
                                float h = 1.7f * postureScale;
                                
                                // Normalize forward/right for offset calculation
                                float fLen = sqrtf(fwd[0]*fwd[0] + fwd[2]*fwd[2]);
                                if (fLen < 0.01f) fLen = 1.0f;
                                float fnx = fwd[0] / fLen, fnz = fwd[2] / fLen;
                                float rnx = rgt[0] / fLen, rnz = rgt[2] / fLen;
                                
                                float bx = px, by = py, bz = pz; // Use native position
                                
                                // Core spine (vertical, follows posture)
                                ent.boneWorldPos[skel::Pelvis] = {bx, by, bz};
                                ent.boneWorldPos[skel::Spine]  = {bx, by + h*0.35f, bz};
                                ent.boneWorldPos[skel::Chest]  = {bx, by + h*0.55f, bz};
                                ent.boneWorldPos[skel::Neck]   = {bx, by + h*0.85f, bz};
                                ent.boneWorldPos[skel::Head]   = {bx, by + h, bz};
                                
                                // Arms offset by right vector (follow entity orientation)
                                float armW = 0.35f * postureScale;
                                float armDrop = 0.15f * postureScale;
                                ent.boneWorldPos[skel::LUpperArm] = {bx - rnx*armW, by + h*0.75f, bz - rnz*armW};
                                ent.boneWorldPos[skel::LForearm]  = {bx - rnx*armW*1.8f, by + h*0.65f - armDrop, bz - rnz*armW*1.8f};
                                ent.boneWorldPos[skel::RUpperArm] = {bx + rnx*armW, by + h*0.75f, bz + rnz*armW};
                                ent.boneWorldPos[skel::RForearm]  = {bx + rnx*armW*1.8f, by + h*0.65f - armDrop, bz + rnz*armW*1.8f};
                                
                                // Legs offset by right vector
                                float legW = 0.15f;
                                ent.boneWorldPos[skel::LThigh] = {bx - rnx*legW, by + h*0.25f, bz - rnz*legW};
                                ent.boneWorldPos[skel::LCalf]  = {bx - rnx*legW, by + h*0.02f, bz - rnz*legW};
                                ent.boneWorldPos[skel::RThigh] = {bx + rnx*legW, by + h*0.25f, bz + rnz*legW};
                                ent.boneWorldPos[skel::RCalf]  = {bx + rnx*legW, by + h*0.02f, bz + rnz*legW};
                                
                                for (int b = 0; b < skel::BONE_COUNT; b++) ent.boneValid[b] = true;
                                ent.hasSkeleton = true;
                                
                                // Update head/height from oriented skeleton
                                ent.headPosition = ent.boneWorldPos[skel::Head];
                                ent.worldHeight = h;
                            }
                            break;
                        }
                    }
                }
            }
            
            if (shouldLog) {
                Log("[SKEL] Walked %d nodes, valid %d, matched %d, native skel %d\n", walked, nativeValid, matched, skelFound);
            }
        }
    }
    
    // ==== 4. FALLBACK: entities not matched to native get static skeleton ====
    for (auto& ent : newEntities) {
        if (!ent.hasSkeleton) {
            float h = ent.worldHeight;
            if (h < 0.5f || h > 3.0f) h = 1.6f;
            float bx = ent.position.x, by = ent.position.y, bz = ent.position.z;
            ent.boneWorldPos[skel::Pelvis]    = {bx, by, bz};
            ent.boneWorldPos[skel::Spine]     = {bx, by + h*0.35f, bz};
            ent.boneWorldPos[skel::Chest]     = {bx, by + h*0.55f, bz};
            ent.boneWorldPos[skel::Neck]      = {bx, by + h*0.85f, bz};
            ent.boneWorldPos[skel::Head]      = ent.headPosition;
            ent.boneWorldPos[skel::LUpperArm] = {bx - 0.35f, by + h*0.75f, bz};
            ent.boneWorldPos[skel::LForearm]  = {bx - 0.6f, by + h*0.6f, bz};
            ent.boneWorldPos[skel::RUpperArm] = {bx + 0.35f, by + h*0.75f, bz};
            ent.boneWorldPos[skel::RForearm]  = {bx + 0.6f, by + h*0.6f, bz};
            ent.boneWorldPos[skel::LThigh]    = {bx - 0.15f, by + h*0.25f, bz};
            ent.boneWorldPos[skel::LCalf]     = {bx - 0.15f, by + h*0.02f, bz};
            ent.boneWorldPos[skel::RThigh]    = {bx + 0.15f, by + h*0.25f, bz};
            ent.boneWorldPos[skel::RCalf]     = {bx + 0.15f, by + h*0.02f, bz};
            for (int b = 0; b < skel::BONE_COUNT; b++) ent.boneValid[b] = true;
            ent.hasSkeleton = true;
        }
    }
    
    if (shouldLog) {
        Log("[ENT] Frame %d: %d entities from file, %d processed\n",
            g_frameCount, count, (int)newEntities.size());
    }
    
    std::lock_guard<std::mutex> lock(g_entityMutex);
    g_entities = std::move(newEntities);
}

inline void SafeUpdate() {
    __try { Update(); }
    __except(EXCEPTION_EXECUTE_HANDLER) {}
}

} // namespace entity

