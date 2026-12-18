
// ================================================================================
// Source code from @imguisource_bot
// Primary: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Secondary: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#include "unity_api.h"

#include <cmath>

#include "../build_config.h"
#include "../platform/log.h"

namespace game {

bool UnityApi::init(const platform::Module& m) {
    get_main_ = reinterpret_cast<GetMain>(m.base + build::kCamera_get_main);
    w2s_ = reinterpret_cast<W2S>(m.base + build::kCamera_WorldToScreenPoint_Injected);
    width_ = reinterpret_cast<ScreenInt>(m.base + build::kScreen_get_width);
    height_ = reinterpret_cast<ScreenInt>(m.base + build::kScreen_get_height);
    get_pos_ = reinterpret_cast<GetPos>(m.base + build::kTransform_get_position_Injected);
    linecast_ = reinterpret_cast<Linecast>(m.base + build::kPhysics_Linecast);
    return true;
}

static void* native_of(uintptr_t managed) {
    uint64_t nat = 0;
    if (!UnityApi::plausible_pointer(managed) || !platform::read_u64(managed + build::kUnityObject_CachedPtr, nat)) return nullptr;
    return UnityApi::plausible_pointer(nat) ? reinterpret_cast<void*>(nat) : nullptr;
}

void* UnityApi::main_camera_native() {
    void* cam = get_main_(nullptr);
    return native_of(reinterpret_cast<uintptr_t>(cam));
}

bool UnityApi::screen_size(float& w, float& h) {
    const int iw = width_(nullptr), ih = height_(nullptr);
    if (iw <= 0 || ih <= 0 || iw > 16384 || ih > 16384) return false;
    w = float(iw); h = float(ih);
    return true;
}

bool UnityApi::world_to_screen(void* cam, const esp::Vec3& world, esp::Vec3& out) {
    if (!cam) return false;
    esp::Vec3 in = world;
    out = {};
    w2s_(cam, &in, build::kMonoEye, &out, nullptr);
    return std::isfinite(out.x) && std::isfinite(out.y) && std::isfinite(out.z);
}

bool UnityApi::transform_position(uintptr_t managed_transform, esp::Vec3& out) {
    void* nat = native_of(managed_transform);
    if (!nat) return false;
    out = {};
    get_pos_(nat, &out, nullptr);
    return std::isfinite(out.x) && std::isfinite(out.y) && std::isfinite(out.z) && std::fabs(out.x) < 1e5f && std::fabs(out.y) < 1e5f && std::fabs(out.z) < 1e5f;
}

bool UnityApi::linecast_blocked(const esp::Vec3& a, const esp::Vec3& b) {
    return linecast_({a.x, a.y, a.z}, {b.x, b.y, b.z}, build::kLayersDefaultRaycast, build::kQueryTriggersIgnore, nullptr);
}

}  // namespace game
