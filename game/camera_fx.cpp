
// ================================================================================
// Source archive verified by @imguisource_bot
// Channels:
// - ImGui Source (t.me/ImGui_Source_FIXNEY)
// - shit src 🧨 (t.me/il2cpp_src)
// ================================================================================

#include "camera_fx.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#if defined(__ANDROID__) || defined(__linux__)
#include <sys/uio.h>
#include <unistd.h>
#endif

#include "../build_config.h"
#include "../core/camera_effects.h"

namespace game {

static bool sane_perspective(const Mat4& m) {
    for (float v : m.m) if (!std::isfinite(v)) return false;
    // column-major Unity perspective matrix: m00 = x scale, m11 = y scale, m22 < 0, m32 = -1
    return m.m[0] > 0.1f && m.m[0] < 10.0f && m.m[5] > 0.1f && m.m[5] < 20.0f && m.m[10] < 0.0f && std::fabs(m.m[11] + 1.0f) < 1e-3f;
}

void CameraFx::apply_fov_stretch(uintptr_t cam, const esp::WorldFx& fx, bool scoped, float base_fov_hint) {
    // A previous library may have left a custom projection; reset once per camera.
    if(proj_dirty_){api_.reset_projection(cam);proj_dirty_=false;}
    const bool remove_zoom = fx.remove_scope_zoom && scoped;
    const bool want_fov = fx.fov || remove_zoom;
    const bool want = want_fov || fx.stretch;
    if(!want && !fov_applied_) return;
    const float cur = api_.get_fov(cam);
    const auto sane = [](float v){ return std::isfinite(v) && v >= 10.0f && v <= 170.0f; };
    const bool has_hint = sane(base_fov_hint);
    float fov = cur;
    if(want_fov) {
        if(!sane(cur) && !has_hint) return;
        // Preserve fresh game changes (e.g. zoom), rather than restoring an old baseline.
        if(has_hint) fov_original_ = base_fov_hint;
        else if(!fov_applied_ || cur != fov_last_) fov_original_ = cur;
        const float wanted = std::clamp(std::isfinite(fx.fov_deg) ? fx.fov_deg : 85.0f, 45.0f, 100.0f);
        float target = wanted;
        if (remove_zoom) {
            // Exact Nuar sub_26276AC / sub_2626228: 60 deg when custom FOV is off, wanted when custom FOV is on.
            if (!camfx::compute_camera_fov(fx.fov, true, has_hint ? base_fov_hint : fov_original_, wanted, target)) return;
        } else if (has_hint) {
            // Exact Nuar sub_2626228: when base FOV from yio+72 is known, scale zoom proportionally.
            if (!camfx::compute_camera_fov(true, false, base_fov_hint, wanted, target)) return;
        }
        fov = target;
        api_.set_fov(cam, fov);
        fov_last_ = fov;
        fov_applied_ = true;
    } else if(fov_applied_) {
        const float restore = has_hint ? base_fov_hint : fov_original_;
        if(cur == fov_last_ && sane(restore)) { api_.set_fov(cam, restore); fov = restore; }
        fov_applied_ = false;
    }
    if(!want || !sane(fov)) return;
    if (fx.stretch) {
        Mat4 m = api_.get_projection(cam);
        if (!sane_perspective(m)) {
            if (!logged_insane_ && api_.log) { logged_insane_ = true; api_.log("camera_fx: projection matrix looks wrong, stretch skipped"); }
            return;
        }
        const float k = std::clamp(std::isfinite(fx.stretch_factor) ? fx.stretch_factor : 0.75f, 0.5f, 2.0f);
        m.m[0] /= k;                                                   // aspect * k  ->  x scale / k
        api_.set_projection(cam, m);
        proj_dirty_ = true;
    }
    if (api_.log && !logged_matrix_) { logged_matrix_ = true; char b[160]; Mat4 m = api_.get_projection(cam); std::snprintf(b, sizeof b, "camera_fx: fov before=%.1f set=%.1f projection m00=%.3f m11=%.3f m22=%.3f m32=%.3f", cur, fov, m.m[0], m.m[5], m.m[10], m.m[11]); api_.log(b); }
}

void CameraFx::apply_fog(const esp::WorldFx& fx) {
    if (!fx.fog) {
        if (fog_applied_) {   // give the map its own fog back
            api_.set_fog(fog_orig_on_); api_.set_fog_color(fog_orig_color_); api_.set_fog_start(fog_orig_start_); api_.set_fog_end(fog_orig_end_); api_.set_fog_mode(fog_orig_mode_);
            fog_applied_ = false;fog_saved_=false;fog_age_=0;
        }
        return;
    }
    if (!fog_saved_) {
        fog_orig_on_ = api_.get_fog(); fog_orig_color_ = api_.get_fog_color(); fog_orig_start_ = api_.get_fog_start(); fog_orig_end_ = api_.get_fog_end(); fog_orig_mode_ = api_.get_fog_mode();
        fog_saved_ = true;
    }
    const bool changed = !fog_applied_ || fx.fog_color.r != fog_last_color_.r || fx.fog_color.g != fog_last_color_.g || fx.fog_color.b != fog_last_color_.b ||
                         fx.fog_start != fog_last_start_ || fx.fog_end != fog_last_end_;
    if (!changed && ++fog_age_ < 90) return;   // the map may reset its fog: re-assert every ~1.5 s
    fog_age_ = 0;
    auto c = [](float v) { return std::isfinite(v) ? std::clamp(v, 0.0f, 1.0f) : 0.0f; };
    const float start = std::isfinite(fx.fog_start) ? std::clamp(fx.fog_start, 0.0f, 500.0f) : 0.0f;
    const float end = std::isfinite(fx.fog_end) ? std::clamp(fx.fog_end, start + 1.0f, 1000.0f) : std::max(start+1.0f,60.0f);
    api_.set_fog_mode(build::kFogModeLinear);
    api_.set_fog_color({c(fx.fog_color.r), c(fx.fog_color.g), c(fx.fog_color.b), 1.0f});
    api_.set_fog_start(start);
    api_.set_fog_end(end);
    api_.set_fog(true);
    fog_applied_ = true;
    fog_last_color_ = fx.fog_color; fog_last_start_ = fx.fog_start; fog_last_end_ = fx.fog_end;
}

void CameraFx::apply_sky(uintptr_t cam, const esp::WorldFx& fx) {
    const bool has_flags = api_.get_clear_flags && api_.set_clear_flags;
    const bool has_mat = api_.get_skybox && api_.prop_to_id && api_.has_mat_prop && api_.get_mat_color && api_.set_mat_color;
    if (!has_flags && !has_mat) return;
    if (!fx.sky) {
        if (sky_applied_) {
            if (has_flags) api_.set_clear_flags(cam, sky_orig_flags_);
            if (api_.set_bg_color && sky_has_bg_) api_.set_bg_color(cam, sky_orig_bg_);
            if (has_mat && sky_orig_mat_ && sky_has_tint_ && sky_prop_id_ != 0)
                api_.set_mat_color(sky_orig_mat_, sky_prop_id_, sky_orig_tint_);
            sky_applied_ = false; sky_saved_ = false; sky_has_bg_ = false; sky_age_ = 0;
        }
        return;
    }
    const auto c = [](float v) { return std::isfinite(v) ? std::clamp(v, 0.0f, 1.0f) : 0.0f; };
    const uintptr_t mat = has_mat ? api_.get_skybox() : 0;
    if (!sky_saved_ || mat != sky_orig_mat_) {
        if (has_flags && !sky_saved_) sky_orig_flags_ = api_.get_clear_flags(cam);
        if (api_.get_bg_color && !sky_saved_) {
            RawColor bg{};
            sky_has_bg_ = api_.get_bg_color(cam, bg);
            if (sky_has_bg_) sky_orig_bg_ = bg;
        }
        sky_orig_mat_ = mat; sky_prop_id_ = 0; sky_has_tint_ = false;
        if (has_mat && mat) {
            for (const char* prop : {"_Tint", "_SkyTint", "_Color"}) {
                const int pid = api_.prop_to_id(prop);
                if (pid != 0 && api_.has_mat_prop(mat, pid)) {
                    sky_prop_id_ = pid;
                    sky_orig_tint_ = api_.get_mat_color(mat, pid);
                    sky_has_tint_ = true;
                    break;
                }
            }
        }
        sky_saved_ = true;
    }
    const bool changed = !sky_applied_ || fx.sky_mode != sky_last_mode_ ||
                         fx.sky_color.r != sky_last_color_.r || fx.sky_color.g != sky_last_color_.g || fx.sky_color.b != sky_last_color_.b;
    if (!changed && ++sky_age_ < 90) return;
    sky_age_ = 0;
    const RawColor tint{c(fx.sky_color.r), c(fx.sky_color.g), c(fx.sky_color.b), 1.0f};
    if (has_mat && mat && sky_has_tint_ && sky_prop_id_ != 0 && fx.sky_mode != 1) {
        api_.set_mat_color(mat, sky_prop_id_, tint);
        if (has_flags) api_.set_clear_flags(cam, build::kClearFlagsSkybox);
    } else if (has_flags) {
        api_.set_clear_flags(cam, build::kClearFlagsSolidColor);
        if (api_.set_bg_color) api_.set_bg_color(cam, tint);
    }
    sky_applied_ = true; sky_last_color_ = fx.sky_color; sky_last_mode_ = fx.sky_mode;
}

void CameraFx::apply_fullbright(const esp::WorldFx& fx) {
    if (!api_.get_ambient_mode || !api_.set_ambient_mode || !api_.get_ambient_light ||
        !api_.set_ambient_light || !api_.get_ambient_intensity || !api_.set_ambient_intensity) return;
    if (!fx.fullbright) {
        if (fb_applied_) {
            api_.set_ambient_mode(fb_orig_mode_);
            api_.set_ambient_light(fb_orig_light_);
            api_.set_ambient_intensity(fb_orig_intensity_);
            fb_applied_ = false; fb_saved_ = false; fb_age_ = 0;
        }
        return;
    }
    if (!fb_saved_) {
        fb_orig_mode_ = api_.get_ambient_mode();
        fb_orig_light_ = api_.get_ambient_light();
        fb_orig_intensity_ = api_.get_ambient_intensity();
        fb_saved_ = true;
    }
    if (fb_applied_ && ++fb_age_ < 90) return;
    fb_age_ = 0;
    api_.set_ambient_mode(build::kAmbientModeFlat);
    api_.set_ambient_light({0.92f, 0.92f, 0.92f, 1.0f});
    api_.set_ambient_intensity(1.85f);
    fb_applied_ = true;
}

void CameraFx::on_tick(uintptr_t cam, bool scoped, float base_fov_hint) {
    const auto fx = std::atomic_load(&cur_);
    if (!fx || !cam) return;
    if (!api_.is_main_camera(cam)) return;
    if(camera_!=cam){camera_=cam;proj_dirty_=true;fov_applied_=false;logged_matrix_=false;sky_saved_=false;sky_applied_=false;}
    if (!esp::camera_fx_enabled(*fx) && !proj_dirty_ && !fov_applied_ && !fog_applied_ && !sky_applied_ && !fb_applied_) return;
    apply_fov_stretch(cam, *fx, scoped, base_fov_hint);
    apply_fog(*fx);
    apply_sky(cam, *fx);
    apply_fullbright(*fx);
    ++applied_;
}

CameraApi make_unity_camera_api(const platform::Module& m, std::function<uintptr_t()> main_camera) {
    using SetF = void (*)(void*, float, const void*);
    using GetF = float (*)(void*, const void*);
    using GetP = Mat4 (*)(void*, const void*);
    using SetP = void (*)(void*, Mat4, const void*);
    auto at = [&](uint64_t rva) { return m.base + rva; };
    auto set_fov = reinterpret_cast<SetF>(at(build::kCamera_set_fieldOfView));
    auto get_fov = reinterpret_cast<GetF>(at(build::kCamera_get_fieldOfView));
    auto get_proj = reinterpret_cast<GetP>(at(build::kCamera_get_projectionMatrix));
    auto set_proj = reinterpret_cast<SetP>(at(build::kCamera_set_projectionMatrix));
    auto reset_proj = reinterpret_cast<void (*)(void*, const void*)>(at(build::kCamera_ResetProjectionMatrix));
    auto s_fog = reinterpret_cast<void (*)(bool, const void*)>(at(build::kRS_set_fog));
    auto s_col = reinterpret_cast<void (*)(RawColor, const void*)>(at(build::kRS_set_fogColor));
    auto s_start = reinterpret_cast<void (*)(float, const void*)>(at(build::kRS_set_fogStart));
    auto s_end = reinterpret_cast<void (*)(float, const void*)>(at(build::kRS_set_fogEnd));
    auto s_mode = reinterpret_cast<void (*)(int, const void*)>(at(build::kRS_set_fogMode));
    auto g_fog = reinterpret_cast<bool (*)(const void*)>(at(build::kRS_get_fog));
    auto g_col = reinterpret_cast<RawColor (*)(const void*)>(at(build::kRS_get_fogColor));
    auto g_start = reinterpret_cast<float (*)(const void*)>(at(build::kRS_get_fogStart));
    auto g_end = reinterpret_cast<float (*)(const void*)>(at(build::kRS_get_fogEnd));
    auto g_mode = reinterpret_cast<int (*)(const void*)>(at(build::kRS_get_fogMode));
    // Verified clearFlags / skybox / material / ambient RVAs
    auto g_cf = reinterpret_cast<int (*)(void*, const void*)>(at(build::kCamera_get_clearFlags));
    auto s_cf = reinterpret_cast<void (*)(void*, int, const void*)>(at(build::kCamera_set_clearFlags));
    auto g_sky = reinterpret_cast<void* (*)(const void*)>(at(build::kRS_get_skybox));
    auto g_amode = reinterpret_cast<int (*)(const void*)>(at(build::kRS_get_ambientMode));
    auto s_amode = reinterpret_cast<void (*)(int, const void*)>(at(build::kRS_set_ambientMode));
    auto g_alight = reinterpret_cast<RawColor (*)(const void*)>(at(build::kRS_get_ambientLight));
    auto s_alight = reinterpret_cast<void (*)(RawColor, const void*)>(at(build::kRS_set_ambientLight));
    auto g_aint = reinterpret_cast<float (*)(const void*)>(at(build::kRS_get_ambientIntensity));
    auto s_aint = reinterpret_cast<void (*)(float, const void*)>(at(build::kRS_set_ambientIntensity));
    auto p2id = reinterpret_cast<int (*)(void*, const void*)>(at(build::kShader_PropertyToID));
    auto m_has = reinterpret_cast<bool (*)(void*, int, const void*)>(at(build::kMaterial_HasProperty_Int));
    auto m_get = reinterpret_cast<RawColor (*)(void*, int, const void*)>(at(build::kMaterial_GetColor_Int));
    auto m_set = reinterpret_cast<void (*)(void*, int, RawColor, const void*)>(at(build::kMaterial_SetColor_Int));
    auto mk_str = reinterpret_cast<void* (*)(int, const void*)>(at(build::kString_FastAllocate));
    CameraApi a;
    a.is_main_camera = [main_camera](uintptr_t cam) { return cam == main_camera(); };
    a.get_fov = [get_fov](uintptr_t c) { return get_fov(reinterpret_cast<void*>(c), nullptr); };
    a.set_fov = [set_fov](uintptr_t c, float v) { set_fov(reinterpret_cast<void*>(c), v, nullptr); };
    a.get_projection = [get_proj](uintptr_t c) { return get_proj(reinterpret_cast<void*>(c), nullptr); };
    a.set_projection = [set_proj](uintptr_t c, const Mat4& mm) { set_proj(reinterpret_cast<void*>(c), mm, nullptr); };
    a.reset_projection = [reset_proj](uintptr_t c) { reset_proj(reinterpret_cast<void*>(c), nullptr); };
    a.get_fog = [g_fog] { return g_fog(nullptr); };
    a.get_fog_color = [g_col] { return g_col(nullptr); };
    a.get_fog_start = [g_start] { return g_start(nullptr); };
    a.get_fog_end = [g_end] { return g_end(nullptr); };
    a.get_fog_mode = [g_mode] { return g_mode(nullptr); };
    a.set_fog = [s_fog](bool v) { s_fog(v, nullptr); };
    a.set_fog_color = [s_col](const RawColor& c) { s_col(c, nullptr); };
    a.set_fog_start = [s_start](float v) { s_start(v, nullptr); };
    a.set_fog_end = [s_end](float v) { s_end(v, nullptr); };
    a.set_fog_mode = [s_mode](int v) { s_mode(v, nullptr); };
    a.get_clear_flags = [g_cf](uintptr_t c) { return g_cf(reinterpret_cast<void*>(c), nullptr); };
    a.set_clear_flags = [s_cf](uintptr_t c, int f) { s_cf(reinterpret_cast<void*>(c), f, nullptr); };
#if defined(__ANDROID__) || defined(__linux__)
    a.get_bg_color = [](uintptr_t cam, RawColor& out) -> bool {
        uint64_t native = 0;
        if (!cam || !platform::read_u64(cam + build::kUnityObject_CachedPtr, native) || native <= 0x100000000ull || (native & 7u) != 0) return false;
        RawColor v{};
        if (!platform::read_bytes(static_cast<uintptr_t>(native + build::kCameraNative_BackgroundColor), &v, sizeof v)) return false;
        if (!std::isfinite(v.r) || !std::isfinite(v.g) || !std::isfinite(v.b) || !std::isfinite(v.a)) return false;
        out = v;
        return true;
    };
    a.set_bg_color = [](uintptr_t cam, const RawColor& c) -> bool {
        uint64_t native = 0;
        if (!cam || !platform::read_u64(cam + build::kUnityObject_CachedPtr, native) || native <= 0x100000000ull || (native & 7u) != 0) return false;
        if (!std::isfinite(c.r) || !std::isfinite(c.g) || !std::isfinite(c.b) || !std::isfinite(c.a)) return false;
        const uintptr_t dst = static_cast<uintptr_t>(native + build::kCameraNative_BackgroundColor);
        RawColor cur{};
        if (!platform::read_bytes(dst, &cur, sizeof cur)) return false;
        iovec local{const_cast<RawColor*>(&c), sizeof c}, remote{reinterpret_cast<void*>(dst), sizeof c};
        return process_vm_writev(getpid(), &local, 1, &remote, 1, 0) == ssize_t(sizeof c);
    };
#endif
    a.get_skybox = [g_sky] { return reinterpret_cast<uintptr_t>(g_sky(nullptr)); };
    a.prop_to_id = [p2id, mk_str](const char* ascii) -> int {
        if (!ascii) return 0;
        const int n = int(std::strlen(ascii));
        void* s = mk_str(n, nullptr);
        if (!s) return 0;
        auto* chars = reinterpret_cast<uint16_t*>(reinterpret_cast<uint8_t*>(s) + 0x14);
        for (int i = 0; i < n; ++i) chars[i] = static_cast<uint8_t>(ascii[i]);
        return p2id(s, nullptr);
    };
    a.has_mat_prop = [m_has](uintptr_t mat, int pid) { return m_has(reinterpret_cast<void*>(mat), pid, nullptr); };
    a.get_mat_color = [m_get](uintptr_t mat, int pid) { return m_get(reinterpret_cast<void*>(mat), pid, nullptr); };
    a.set_mat_color = [m_set](uintptr_t mat, int pid, const RawColor& c) { m_set(reinterpret_cast<void*>(mat), pid, c, nullptr); };
    a.get_ambient_mode = [g_amode] { return g_amode(nullptr); };
    a.set_ambient_mode = [s_amode](int v) { s_amode(v, nullptr); };
    a.get_ambient_light = [g_alight] { return g_alight(nullptr); };
    a.set_ambient_light = [s_alight](const RawColor& c) { s_alight(c, nullptr); };
    a.get_ambient_intensity = [g_aint] { return g_aint(nullptr); };
    a.set_ambient_intensity = [s_aint](float v) { s_aint(v, nullptr); };
    return a;
}

}  // namespace game
