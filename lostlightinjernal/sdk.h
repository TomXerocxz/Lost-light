#pragma once
// ============================================================================
//  MESSIAH ENGINE SDK — Lost Light Internal
//  Ported from external project + BloodStrike IDA analysis
//  Anti-cheat: VMProtect + NtProtectVirtualMemory hook
// ============================================================================

#include <cstdint>

namespace sdk {

// ============================================================================
//  GLOBALS (RVA from game_x64r.exe base)
// ============================================================================
namespace globals {
    inline uintptr_t GClientEngine   = 0x4DD0E08;
    inline uintptr_t GRenderSystem   = 0x4DD6008;
    inline uintptr_t GObjectManager  = 0x4DD2100;
    inline uintptr_t GEventDispatch  = 0x4DD3368;
}

// ============================================================================
//  ClientEngine → IGameplay → ClientPlayer → ICamera
// ============================================================================
namespace ClientEngine {
    constexpr uintptr_t IGameplay       = 0xA0;
    constexpr uintptr_t ThreadLock      = 0x330;
    constexpr uintptr_t FrameCounter    = 0x708;
}

namespace IGameplay {
    constexpr uintptr_t VTable          = 0x00;
    constexpr uintptr_t ClientPlayer    = 0x60;
    constexpr uintptr_t IWorld          = 0x68;
    constexpr uintptr_t EntityListRoot  = 0x78;
    constexpr uintptr_t EntityBuckets   = 0x88;
}

namespace ClientPlayer {
    constexpr uintptr_t VTable          = 0x00;
    constexpr uintptr_t ParentGameplay  = 0x40;
    constexpr uintptr_t ICamera         = 0x1D0;
    constexpr uintptr_t PlayerName      = 0x1E0;
}

namespace ICamera {
    constexpr uintptr_t ViewMatrixRaw   = 0x58;     // float[12] 3x4 matrix
    constexpr uintptr_t ViewMatrixComp  = 0x280;    // __m128[3] computed view
    constexpr uintptr_t FOV             = 0x2B0;    // float (radians)
    constexpr uintptr_t FarClip         = 0x2B4;    // float
    constexpr uintptr_t NearClip        = 0x2B8;    // float
    constexpr uintptr_t DrawDistance    = 0x2BC;    // float
    constexpr uintptr_t TotalSize       = 0x2F8;
}

// ============================================================================
//  Entity List Node
// ============================================================================
namespace EntityNode {
    constexpr uintptr_t Next            = 0x00;
    constexpr uintptr_t Prev            = 0x08;
    constexpr uintptr_t EntityObject    = 0x10;     // IEntity*
    constexpr uintptr_t EntityHash      = 0x18;     // uint64 ID
}

// ============================================================================
//  IEntity (base entity structure)
// ============================================================================
namespace IEntity {
    constexpr uintptr_t VTable          = 0x00;
    constexpr uintptr_t ObjFlags        = 0x30;     // LP=5 at runtime
    constexpr uintptr_t CompField40     = 0x40;     // IGameplay* back-ref
    constexpr uintptr_t TransformMatrix = 0x58;     // float[12] TMatrix4x3
    constexpr uintptr_t Position        = 0x7C;     // float[3] {X, Y, Z}
    constexpr uintptr_t RenderComp1     = 0x90;     // Skeleton/Render component
    constexpr uintptr_t RenderComp2     = 0x98;
    constexpr uintptr_t RenderComp3     = 0xA0;
    constexpr uintptr_t ScaleXYZ        = 0x148;    // float scale
    constexpr uintptr_t EntityActorData = 0x2E0;    // ptr (NOT mask in LL)
}

// ============================================================================
//  Key Engine Function RVAs
// ============================================================================
namespace functions {
    inline uintptr_t ViewCamera_Update          = 0x466190;
    inline uintptr_t GetCamera_ByName           = 0x1EEF40;
    inline uintptr_t GetCameraComponent         = 0x1E5620;
    inline uintptr_t ICamera_UpdateTransform    = 0x1E7160;
    
    // Skeleton / Bone
    inline uintptr_t GetBoneWorldTransform      = 0x15F8D60;   // Python wrapper
    inline uintptr_t GetBoneWorldTransform_Core = 0x14F90F0;   // Core bone read
    inline uintptr_t BoneTransformMultiply      = 0x14F8D60;
    inline uintptr_t GetBipedPoseBones          = 0x15F97B0;
    inline uintptr_t GetBipedPoseInternal       = 0x14F8170;
}

// ============================================================================
//  Python Interpreter (embedded CPython in Lost Light)
//  Offsets from UnknownCheats forum (xryzr, May 2026)
// ============================================================================
namespace python {
    inline uintptr_t PyGILState_Ensure      = 0x1F773C0;
    inline uintptr_t PyGILState_Release     = 0x1F774A0;
    inline uintptr_t PyImport_AddModule     = 0x1F5D500;
    inline uintptr_t PyModule_GetDict       = 0x1F40770;
    inline uintptr_t PyRun_String           = 0x1F4ADE0;
    inline uintptr_t Py_DecRef              = 0x1ED8DC0;
    inline uintptr_t PyErr_Occurred         = 0x1F417B0;
    inline uintptr_t PyErr_Print            = 0x1F4ADB0;
    inline uintptr_t Py_BuildValue          = 0x1F49CC0;
}

// ============================================================================
//  Bone Indices (25 bones, confirmed from IDA)
// ============================================================================
namespace bones {
    constexpr int Pelvis        = 0;
    constexpr int Spine         = 1;
    constexpr int Spine1        = 2;
    constexpr int Spine2        = 3;
    constexpr int Neck          = 4;
    constexpr int Head          = 5;    // PRIMARY AIMBOT TARGET
    constexpr int Face          = 6;
    constexpr int L_Clavicle    = 7;
    constexpr int L_UpperArm    = 8;
    constexpr int L_Forearm     = 9;
    constexpr int L_Hand        = 10;
    constexpr int L_Finger0     = 11;
    constexpr int R_Clavicle    = 12;
    constexpr int R_UpperArm    = 13;
    constexpr int R_Forearm     = 14;
    constexpr int R_Hand        = 15;
    constexpr int R_Finger0     = 16;
    constexpr int L_Thigh       = 17;
    constexpr int L_Calf        = 18;
    constexpr int L_Foot        = 19;
    constexpr int L_Toe0        = 20;
    constexpr int R_Thigh       = 21;
    constexpr int R_Calf        = 22;
    constexpr int R_Foot        = 23;
    constexpr int R_Toe0        = 24;
    constexpr int BONE_COUNT    = 25;

    struct BoneConnection { int from; int to; };
    constexpr BoneConnection skeleton_lines[] = {
        {0,1},{1,2},{2,3},{3,4},{4,5},           // Spine → Head
        {3,7},{7,8},{8,9},{9,10},                 // Left arm
        {3,12},{12,13},{13,14},{14,15},            // Right arm
        {0,17},{17,18},{18,19},                    // Left leg
        {0,21},{21,22},{22,23},                    // Right leg
    };
    constexpr int SKELETON_LINE_COUNT = sizeof(skeleton_lines) / sizeof(skeleton_lines[0]);
}

} // namespace sdk
