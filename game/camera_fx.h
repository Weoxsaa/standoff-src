
// ================================================================================
// -----------------[ TELEGRAM SOURCE ]-----------------
// * BOT:     t.me/imguisource_bot
// * CHANNEL: t.me/ImGui_Source_FIXNEY (ImGui Source)
// * CH 2:    t.me/il2cpp_src (shit src 🧨)
// -----------------------------------------------------
// ================================================================================

// Camera and fog effects applied on the game thread (apr.ouni and, when installed, after ntp.ordq). The settings come from the render thread through an
// atomically published copy. All Unity access goes through a function table so that the call sequence is host-testable.
#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>

#include "../esp/world_fx.h"
#include "../platform/module.h"

namespace game {

struct Mat4 { float m[16]; };
struct RawColor { float r, g, b, a; };

struct CameraApi {
    std::function<bool(uintptr_t cam)> is_main_camera;
    std::function<float(uintptr_t cam)> get_fov;
    std::function<void(uintptr_t cam, float)> set_fov;               // changes the FOV property; reset_projection separately drops a custom matrix
    std::function<Mat4(uintptr_t cam)> get_projection;
    std::function<void(uintptr_t cam, const Mat4&)> set_projection;
    std::function<void(uintptr_t cam)> reset_projection;             // Camera.ResetProjectionMatrix: the only way to drop a custom projection
    std::function<void(const char*)> log;                           // optional diagnostics
    std::function<bool()> get_fog;
    std::function<RawColor()> get_fog_color;
    std::function<float()> get_fog_start, get_fog_end;
    std::function<int()> get_fog_mode;
    std::function<void(bool)> set_fog;
    std::function<void(const RawColor&)> set_fog_color;
    std::function<void(float)> set_fog_start, set_fog_end;
    std::function<void(int)> set_fog_mode;
    // Optional Unity callbacks for Sky (clearFlags / RenderSettings.skybox tint) and Ambient Fullbright:
    std::function<int(uintptr_t cam)> get_clear_flags;
    std::function<void(uintptr_t cam, int)> set_clear_flags;
    std::function<bool(uintptr_t cam, RawColor& out)> get_bg_color;
    std::function<bool(uintptr_t cam, const RawColor&)> set_bg_color;
    std::function<uintptr_t()> get_skybox;
    std::function<int(const char*)> prop_to_id;
    std::function<bool(uintptr_t mat, int prop_id)> has_mat_prop;
    std::function<RawColor(uintptr_t mat, int prop_id)> get_mat_color;
    std::function<void(uintptr_t mat, int prop_id, const RawColor&)> set_mat_color;
    std::function<int()> get_ambient_mode;
    std::function<void(int)> set_ambient_mode;
    std::function<RawColor()> get_ambient_light;
    std::function<void(const RawColor&)> set_ambient_light;
    std::function<float()> get_ambient_intensity;
    std::function<void(float)> set_ambient_intensity;
};

class CameraFx {
public:
    explicit CameraFx(CameraApi api) : api_(std::move(api)) {}
    void publish(const esp::WorldFx& fx) { std::atomic_store(&cur_, std::make_shared<const esp::WorldFx>(fx)); }   // render thread
    // game thread: `cam` = managed UnityEngine.Camera driven by the system that just ticked. Only the main camera is touched.
    // `scoped` = local player currently aiming through a scope; `base_fov_hint` = unmodified game FOV (yio+0x48) when known (>0).
    void on_tick(uintptr_t cam, bool scoped = false, float base_fov_hint = 0.0f);
    uint32_t ticks_applied() const { return applied_; }
private:
    void apply_fov_stretch(uintptr_t cam, const esp::WorldFx& fx, bool scoped, float base_fov_hint);
    void apply_fog(const esp::WorldFx& fx);
    void apply_sky(uintptr_t cam, const esp::WorldFx& fx);
    void apply_fullbright(const esp::WorldFx& fx);
    CameraApi api_;
    std::shared_ptr<const esp::WorldFx> cur_;
    bool proj_dirty_ = true;             // a custom projection may be installed on the main camera (true at start: a previous copy of the library may have left one)
    bool logged_matrix_ = false, logged_insane_ = false;
    uintptr_t camera_=0;
    bool fov_applied_=false;
    float fov_original_=0,fov_last_=0;
    bool fog_saved_ = false, fog_applied_ = false;
    bool fog_orig_on_ = false; RawColor fog_orig_color_{}; float fog_orig_start_ = 0, fog_orig_end_ = 0; int fog_orig_mode_ = 0;
    esp::Rgba fog_last_color_; float fog_last_start_ = -1, fog_last_end_ = -1; uint32_t fog_age_ = 0;
    // Sky & ambient state for clean restore on disable:
    bool sky_saved_ = false, sky_applied_ = false;
    int sky_orig_flags_ = 1; uintptr_t sky_orig_mat_ = 0; int sky_prop_id_ = 0; bool sky_has_tint_ = false; RawColor sky_orig_tint_{};
    bool sky_has_bg_ = false; RawColor sky_orig_bg_{};
    esp::Rgba sky_last_color_{}; int sky_last_mode_ = -1; uint32_t sky_age_ = 0;
    bool fb_saved_ = false, fb_applied_ = false;
    int fb_orig_mode_ = 0; RawColor fb_orig_light_{}; float fb_orig_intensity_ = 1.0f; uint32_t fb_age_ = 0;
    uint32_t applied_ = 0;
};

// The real Unity-backed table of this build (addresses from build_config.h).
CameraApi make_unity_camera_api(const platform::Module& m, std::function<uintptr_t()> main_camera);

}  // namespace game
