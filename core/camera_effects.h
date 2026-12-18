
// ================================================================================
// Do not re-upload without credits:
// Bot: @imguisource_bot
// ImGui Source: @ImGui_Source_FIXNEY
// shit src 🧨: @il2cpp_src
// ================================================================================

// Scope-overlay hiding and camera-shake removal (Nuar publisher sub_26213A0, handlers sub_2622B0C / sub_2628350 / sub_2628260, helper sub_2628054;
// named.c:2642234, 2643046, 2646269, 2646201, 2646138). Pure logic: every game access goes through an injected API so the call order is host-testable.
//
// Nuar's mask word (qword_441A898, bit values checked against the file's constants): bit0 hide_scope, bit1 hide_scope && remove_scope_zoom, bit2 no_camera_shake.
//   hide_scope      hooks SniperScopeComponent.alfg (and a second HUD component with the same layout): after the original ran, remember the alpha of the
//                   CanvasGroup at +80 and set it to 0; before the next original, put the remembered alpha back if it is still 0 (so the game's own fade
//                   logic keeps working on real values).
//   no_camera_shake hooks zah.LateTick: while the original runs, the shake animator (zah+16) is the "current" one; Animator.Play(int) on exactly that
//                   animator is skipped. Once per setting generation the animator is also reset: Play(neutral state, layer 0, t=0) + Update(0).
#pragma once
#include <cmath>
#include <cstdint>

#include "view_effects.h"

namespace camfx {

inline constexpr uint64_t kScopeGroupOffset = 80;      // SniperScopeComponent._sniperSight, CollimatorSightComponent._canvasGroup
inline constexpr uint64_t kShakeAnimatorOffset = 16;   // zah.cpxl (UnityEngine.Animator)
inline constexpr int32_t kNeutralStateHash = 1432961145;  // Animator state Nuar replays to wipe a running shake (sub_2628054)
inline constexpr float kDefaultCameraFov = 60.0f;      // Nuar sub_2626228 / sub_26276AC unzoomed reference FOV

// Exact port of Nuar sub_2626228 (named.c:2644945): combines camera_fov and remove_scope_zoom.
//   - remove_zoom_active && fov_enabled  -> wanted_fov (zoom suppressed, custom FOV kept)
//   - remove_zoom_active && !fov_enabled -> 60.0 (exact sub_26276AC unzoomed FOV)
//   - !remove_zoom_active && fov_enabled -> 2*atan(tan(base/2)*tan(wanted/2)/tan(30 deg)) (scales zoom proportionally)
//   - neither                            -> base_fov
inline bool compute_camera_fov(bool fov_enabled, bool remove_zoom_active, float base_fov, float wanted_fov, float& out_fov) {
    if (!std::isfinite(base_fov) || base_fov <= 0.0f || base_fov >= 180.0f) return false;
    double result = 0.0;
    if (fov_enabled) {
        if (!std::isfinite(wanted_fov) || wanted_fov <= 0.0f || wanted_fov >= 180.0f) return false;
        if (remove_zoom_active) {
            result = double(wanted_fov);
        } else {
            constexpr double kDegToHalfRad = 3.14159265 / 360.0;
            constexpr double kHalfRadToDeg = 360.0 / 3.14159265;
            const double t_base = std::tan(double(base_fov) * kDegToHalfRad);
            const double t_want = std::tan(double(wanted_fov) * kDegToHalfRad);
            const double t_ref = std::tan(0.523598776);  // tan(30 deg)
            result = std::atan(t_base * t_want / t_ref) * kHalfRadToDeg;
        }
    } else {
        result = remove_zoom_active ? double(kDefaultCameraFov) : double(base_fov);
    }
    if (!std::isfinite(result) || result <= 0.0 || result >= 180.0) return false;
    const float f = float(result);
    if (!std::isfinite(f) || f <= 0.0f || f >= 180.0f) return false;
    out_fov = f;
    return true;
}

struct Flags { bool hide_scope = false, no_shake = false; };

// ---- scope -------------------------------------------------------------------------------------------------------------------------------
template <class Api>
class ScopeHider {
public:
    // Before the game's own update: undo our previous zeroing when nobody else changed the alpha since.
    void before(Api& api) {
        if (!applied_) return;
        if (api.alive(group_) && api.get_alpha(group_) == 0.0f) api.set_alpha(group_, saved_);
        applied_ = false;
        group_ = 0;
    }
    // After the game's own update.
    void after(uint64_t self, bool enabled, Api& api) {
        if (!enabled || !view::managed_pointer(self)) return;
        uint64_t group = 0;
        if (!api.read_u64(self + kScopeGroupOffset, group) || !api.alive(group)) return;
        const float value = api.get_alpha(group);
        if (!std::isfinite(value)) return;
        saved_ = value;
        api.set_alpha(group, 0.0f);
        group_ = group;
        applied_ = true;
    }
    bool applied() const { return applied_; }
    float saved() const { return saved_; }
private:
    uint64_t group_ = 0;
    float saved_ = 1.0f;
    bool applied_ = false;
};

// ---- camera shake ------------------------------------------------------------------------------------------------------------------------
// Animator.Play(int) is skipped only for the animator that the current zah.LateTick call published (and only while the feature is on).
inline bool skip_play(uint64_t animator, uint64_t current, bool enabled) { return enabled && animator != 0 && animator == current; }

template <class Api>
class ShakeReset {
public:
    // true when `animator` is a usable shake animator; resets it once per (animator, generation).
    bool ready(uint64_t animator, uint32_t generation, Api& api) {
        if (!api.alive(animator)) return false;
        if (animator_ == animator && generation_ == generation) return true;
        animator_ = 0;
        if (!api.has_state(animator, 0, kNeutralStateHash)) return false;
        api.play(animator, kNeutralStateHash, 0, 0.0f);
        api.update(animator, 0.0f);
        animator_ = animator;
        generation_ = generation;
        return true;
    }
private:
    uint64_t animator_ = 0;
    uint32_t generation_ = 0;
};

// ---- camera recoil kick (mnx.uoff, registry 85, Nuar sub_2627E1C) -----------------------------------------------------------------------
// Skips mnx.uoff when no_camera_shake is enabled and mnx->cimj (vvh, +0x38)->vxvs (yio, +0x10) equals the local main camera's yio.
inline constexpr uint64_t kMnxViewStateOffset = 0x38;
inline constexpr uint64_t kVvhMainYioOffset = 0x10;
inline constexpr uint64_t kSprTransformOffset = 0x18;
inline constexpr uint64_t kYioEulerOffset = 0x1C;

template <class ReadU64>
bool skip_recoil_kick(uint64_t mnx, uint64_t local_main_yio, bool no_shake_enabled, ReadU64&& read_u64) {
    if (!no_shake_enabled || !view::managed_pointer(mnx) || !view::managed_pointer(local_main_yio)) return false;
    uint64_t vvh = 0, yio = 0;
    return read_u64(mnx + kMnxViewStateOffset, vvh) && view::managed_pointer(vvh)
        && read_u64(vvh + kVvhMainYioOffset, yio) && yio == local_main_yio;
}

// ---- camera recoil offset cancellation (Nuar sub_2627404 + restore sub_26218F4) ---------------------------------------------------------
// When no_camera_shake is enabled and recoil compensation has applied (pitch, yaw) to aim angles, subtracts that offset from the camera
// Transform (spr.qawl, +0x18) euler angles relative to yio.wnvc.euler (+0x1C) so visual aim stays level; restores yio.wnvc.euler on disable.
struct RecoilCameraOffset {
    uint64_t yio = 0;
    float pitch = 0.0f;
    float yaw = 0.0f;
    bool active = false;
};

template <class Api>
class CameraRecoilCancel {
public:
    bool apply(uint64_t spr, uint64_t yio, bool no_shake_enabled, const RecoilCameraOffset& offset, Api& api) {
        const bool want = no_shake_enabled
            && view::managed_pointer(spr)
            && view::managed_pointer(yio)
            && offset.active
            && offset.yio == yio
            && std::isfinite(offset.pitch) && std::isfinite(offset.yaw)
            && (std::fabs(offset.pitch) > 0.0001f || std::fabs(offset.yaw) > 0.0001f);
        if (!want) {
            restore(spr, yio, api);
            return false;
        }
        uint64_t transform = 0;
        float euler[3] = {};
        if (!api.read_u64(spr + kSprTransformOffset, transform) || !api.alive(transform)
            || !api.read_vec3(yio + kYioEulerOffset, euler)) {
            restore(spr, yio, api);
            return false;
        }
        const float target[3] = {euler[0] - offset.pitch, euler[1] - offset.yaw, euler[2]};
        if (!std::isfinite(target[0]) || !std::isfinite(target[1]) || !std::isfinite(target[2])) {
            restore(spr, yio, api);
            return false;
        }
        if (applied_ && (transform_ != transform || yio_ != yio)) restore(spr, yio, api);
        api.set_euler(transform, target);
        float readback[3] = {};
        if (api.get_euler(transform, readback)
            && std::isfinite(readback[0]) && std::isfinite(readback[1]) && std::isfinite(readback[2])) {
            last_euler_[0] = readback[0];
            last_euler_[1] = readback[1];
            last_euler_[2] = readback[2];
        } else {
            last_euler_[0] = target[0];
            last_euler_[1] = target[1];
            last_euler_[2] = target[2];
        }
        transform_ = transform;
        yio_ = yio;
        applied_ = true;
        return true;
    }

    // Exact Nuar sub_26218F4: restore yio.wnvc.euler if Transform still matches our last write within 0.001 deg.
    void restore(uint64_t current_spr, uint64_t current_yio, Api& api) {
        if (applied_ && api.alive(transform_)) {
            float cur[3] = {};
            if (api.get_euler(transform_, cur)
                && std::isfinite(cur[0]) && std::isfinite(cur[1]) && std::isfinite(cur[2])
                && std::fabs(std::remainder(cur[0] - last_euler_[0], 360.0f)) < 0.001f
                && std::fabs(std::remainder(cur[1] - last_euler_[1], 360.0f)) < 0.001f
                && std::fabs(std::remainder(cur[2] - last_euler_[2], 360.0f)) < 0.001f) {
                uint64_t source_yio = yio_;
                uint64_t cur_t = 0;
                if (view::managed_pointer(current_spr) && api.read_u64(current_spr + kSprTransformOffset, cur_t)
                    && cur_t == transform_ && view::managed_pointer(current_yio)) {
                    source_yio = current_yio;
                }
                float orig[3] = {};
                if (view::managed_pointer(source_yio) && api.read_vec3(source_yio + kYioEulerOffset, orig)
                    && std::isfinite(orig[0]) && std::isfinite(orig[1]) && std::isfinite(orig[2])) {
                    api.set_euler(transform_, orig);
                }
            }
        }
        applied_ = false;
        transform_ = 0;
        yio_ = 0;
    }

    bool applied() const { return applied_; }
private:
    uint64_t transform_ = 0;
    uint64_t yio_ = 0;
    float last_euler_[3] = {};
    bool applied_ = false;
};

}  // namespace camfx

// ---- weapon sway -------------------------------------------------------------------------------------------------------------------------
// Nuar sub_26286A8 (rjd.umdj(Transform, yio)) and sub_26289B0 (rjd.umed(GunSightViewParameters, yio)) call the original and, when the call belongs to the
// local first-person arms, put back what it changed: the Transform's world position + euler angles (umdj) / the 24 bytes of the yio at +16 (umed).
// "Local" (sub_2628540): PlayerAnimationData of the local player has IsFirstPerson (+164), its ArmsShaker (+232) is the caller and its ArmsCamera (+144) is the yio.
namespace sway {
inline constexpr uint64_t kAnimArmsCamera = 144, kAnimIsFirstPerson = 164, kAnimArmsShaker = 232;   // PlayerAnimationData [dump]
inline constexpr uint64_t kYioPoseOffset = 16, kYioPoseBytes = 24;                                 // yio.wnvc (ValueTransform)

struct Vec3 { float x = 0, y = 0, z = 0; };
inline bool finite3(const Vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }   // sub_26FF1AC

template <class ReadU8, class ReadU64>
bool is_local_arms(uint64_t anim, uint64_t shaker, uint64_t yio, ReadU8&& read_u8, ReadU64&& read_u64) {
    if (!view::managed_pointer(anim) || !shaker || !yio) return false;
    uint8_t first_person = 0;
    uint64_t current_shaker = 0, current_yio = 0;
    return read_u8(anim + kAnimIsFirstPerson, first_person) && first_person == 1 && read_u64(anim + kAnimArmsShaker, current_shaker) && current_shaker == shaker &&
           read_u64(anim + kAnimArmsCamera, current_yio) && current_yio == yio;
}

// Transform pose snapshot / restore around the original (umdj). Api: alive(obj), get_position/get_euler(obj) -> Vec3, set_position/set_euler(obj, Vec3).
template <class Api>
struct PoseGuard {
    Vec3 position, euler;
    bool valid = false;
    bool capture(uint64_t transform, Api& api) {
        valid = false;
        if (!api.alive(transform)) return false;
        position = api.get_position(transform);
        euler = api.get_euler(transform);
        valid = finite3(position) && finite3(euler);
        return valid;
    }
    // `still_local` is re-evaluated after the original; the pose is only restored when the arms are still the local ones and the Transform is alive.
    void restore(uint64_t transform, bool still_local, Api& api) {
        if (!valid || !still_local || !api.alive(transform)) return;
        api.set_position(transform, position);
        api.set_euler(transform, euler);
    }
};

// yio pose bytes (umed): 24 bytes copied before, written back after.
struct YioPose {
    float v[6] = {};
    bool valid = false;
    template <class ReadBytes>
    bool capture(uint64_t yio, ReadBytes&& read_bytes) {
        valid = false;
        if (!view::managed_pointer(yio) || !read_bytes(yio + kYioPoseOffset, v, sizeof v)) return false;
        valid = finite3({v[0], v[1], v[2]}) && finite3({v[3], v[4], v[5]});
        return valid;
    }
};
}  // namespace sway

// ---- viewmodel x/y/z/fov -----------------------------------------------------------------------------------------------------------------
// Nuar sub_262EA30 (named.c:2650463), publisher sub_26395A0 (named.c:2659804, globals 2E411D0..E4 from visuals block +980..+996).
//   - Checks PlayerAnimationData.IsFirstPerson (+164) != 0 and reads ArmsCamera yio (+144).
//   - FOV: writes viewmodel_fov_value into yio+72 (qaud); restored when turned off if the game has not overwritten it.
//   - Offset (x,y,z): reads ziy+48 (CharacterBindings) -> +48 (Animator), calls Animator.GetBoneTransform(54) (UpperChest),
//     composes ValueTransform{{x,y,z},{0,0,0}} against yio+16 (wnvc) via rge.hgiz, and shifts bone position by (composed.pos - yio.pos).
namespace viewmodel {
inline constexpr uint64_t kAnimArmsCamera = 144, kAnimIsFirstPerson = 164;   // PlayerAnimationData [dump]
inline constexpr uint64_t kYioPoseOffset = 16, kYioFovOffset = 72;           // yio.wnvc, yio.qaud [dump]
inline constexpr uint64_t kZiyBindingsOffset = 48, kBindingsAnimatorOffset = 48; // ziy.ixuo, CharacterBindings.Animator [dump]
inline constexpr int32_t kUpperChestBone = 54;                               // sub_262EA30: GetBoneTransform(animator, 54)
inline constexpr float kFovMin = 45.0f, kFovMax = 100.0f, kFovDefault = 45.0f;

struct ValueTransform { sway::Vec3 pos{}, rot{}; };

struct Config {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    bool fov_enabled = false;
    float fov_value = kFovDefault;
    bool offset_active() const {
        return std::isfinite(x) && std::isfinite(y) && std::isfinite(z)
            && (std::fabs(x) >= 0.0001f || std::fabs(y) >= 0.0001f || std::fabs(z) >= 0.0001f);
    }
    bool any_enabled() const { return fov_enabled || offset_active(); }
};

template <class Api>
class ViewmodelController {
public:
    // Applies viewmodel FOV and/or bone offset; restores FOV when disabled if unmodified since our write.
    bool apply(uint64_t anim, uint64_t ziy, const Config& cfg, Api& api) {
        if (!cfg.any_enabled() && !fov_applied_) return false;
        if (!view::managed_pointer(anim)) return false;
        uint8_t first_person = 0;
        uint64_t yio = 0;
        if (!api.read_u8(anim + kAnimIsFirstPerson, first_person) || first_person == 0) return false;
        if (!api.read_u64(anim + kAnimArmsCamera, yio) || !view::managed_pointer(yio)) return false;

        bool touched = false;
        if (cfg.fov_enabled) {
            float cur = 0.0f;
            if (std::isfinite(cfg.fov_value) && api.read_f32(yio + kYioFovOffset, cur)) {
                const float wanted = cfg.fov_value < kFovMin ? kFovMin : (cfg.fov_value > kFovMax ? kFovMax : cfg.fov_value);
                if (!fov_applied_ || fov_yio_ != yio || cur != fov_last_) {
                    if (std::isfinite(cur) && cur >= 10.0f && cur <= 170.0f) fov_orig_ = cur;
                    else fov_orig_ = 0.0f;
                }
                if (api.write_f32(yio + kYioFovOffset, wanted)) {
                    fov_yio_ = yio;
                    fov_last_ = wanted;
                    fov_applied_ = true;
                    touched = true;
                }
            }
        } else if (fov_applied_) {
            if (yio == fov_yio_ && fov_orig_ >= 10.0f && fov_orig_ <= 170.0f) {
                float cur = 0.0f;
                if (api.read_f32(yio + kYioFovOffset, cur) && cur == fov_last_) {
                    api.write_f32(yio + kYioFovOffset, fov_orig_);
                    touched = true;
                }
            }
            fov_applied_ = false;
            fov_yio_ = 0;
        }

        if (cfg.offset_active() && view::managed_pointer(ziy)) {
            const float ox = cfg.x < -1.0f ? -1.0f : (cfg.x > 1.0f ? 1.0f : cfg.x);
            const float oy = cfg.y < -1.0f ? -1.0f : (cfg.y > 1.0f ? 1.0f : cfg.y);
            const float oz = cfg.z < -1.0f ? -1.0f : (cfg.z > 1.0f ? 1.0f : cfg.z);
            uint64_t bindings = 0, animator = 0;
            if (api.read_u64(ziy + kZiyBindingsOffset, bindings) && view::managed_pointer(bindings)
                && api.read_u64(bindings + kBindingsAnimatorOffset, animator) && api.alive(animator)) {
                const uint64_t bone = api.get_bone_transform(animator, kUpperChestBone);
                ValueTransform yio_vt{};
                if (api.alive(bone) && api.read_vt(yio + kYioPoseOffset, yio_vt)
                    && sway::finite3(yio_vt.pos) && sway::finite3(yio_vt.rot)) {
                    const ValueTransform composed = api.compose({{ox, oy, oz}, {}}, yio_vt);
                    if (sway::finite3(composed.pos)) {
                        const sway::Vec3 bone_pos = api.get_position(bone);
                        if (sway::finite3(bone_pos)) {
                            const sway::Vec3 next{
                                bone_pos.x + composed.pos.x - yio_vt.pos.x,
                                bone_pos.y + composed.pos.y - yio_vt.pos.y,
                                bone_pos.z + composed.pos.z - yio_vt.pos.z
                            };
                            if (sway::finite3(next)) {
                                api.set_position(bone, next);
                                touched = true;
                            }
                        }
                    }
                }
            }
        }
        return touched;
    }

    bool fov_applied() const { return fov_applied_; }
    float fov_saved() const { return fov_orig_; }
private:
    bool fov_applied_ = false;
    uint64_t fov_yio_ = 0;
    float fov_orig_ = 0.0f;
    float fov_last_ = 0.0f;
};
}  // namespace viewmodel
