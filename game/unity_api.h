
// ================================================================================
// Exclusive release:
// TG Bot: t.me/imguisource_bot
// TG 1: t.me/ImGui_Source_FIXNEY (ImGui Source)
// TG 2: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

// Calls into Unity/IL2CPP code of the measured libunity.so build (addresses from build_config.h).
// Every call must happen on the game's main thread (we make them from inside the hooked game methods).
#pragma once
#include <cstdint>

#include "../core/projection.h"
#include "../platform/module.h"

namespace game {

class UnityApi {
public:
    bool init(const platform::Module& m);                      // resolves addresses; assumes platform::verify_build() passed
    void* main_camera_native();
    uintptr_t main_camera_managed() { return reinterpret_cast<uintptr_t>(get_main_(nullptr)); }   // Camera.main (managed object)                                 // Camera.main -> native pointer (m_CachedPtr), or nullptr
    bool screen_size(float& w, float& h);                       // Screen.width/height
    bool world_to_screen(void* native_camera, const esp::Vec3& world, esp::Vec3& out);  // Unity screen space: origin bottom-left, z = depth
    bool transform_position(uintptr_t managed_transform, esp::Vec3& out);              // managed Transform object -> world position
    bool linecast_blocked(const esp::Vec3& a, const esp::Vec3& b);                     // Physics.Linecast: true when a collider (triggers ignored) lies on the segment
    static bool plausible_pointer(uint64_t p) { return p >= 0x10000 && (p & 7) == 0 && p < 0x0000800000000000ull; }
private:
    using GetMain = void* (*)(const void*);
    using W2S = void (*)(void*, const esp::Vec3*, int, esp::Vec3*, const void*);
    using ScreenInt = int (*)(const void*);
    using GetPos = void (*)(void*, esp::Vec3*, const void*);
    struct RawV3 { float x, y, z; };   // plain 3-float aggregate: passed in s0-s2 / s3-s5 (AAPCS64 HFA), like UnityEngine.Vector3
    using Linecast = bool (*)(RawV3, RawV3, int, int, const void*);
    GetMain get_main_ = nullptr;
    W2S w2s_ = nullptr;
    ScreenInt width_ = nullptr, height_ = nullptr;
    GetPos get_pos_ = nullptr;
    Linecast linecast_ = nullptr;
};

}  // namespace game
