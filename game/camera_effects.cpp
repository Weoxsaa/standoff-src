
// ================================================================================
// Find more on @imguisource_bot | @ImGui_Source_FIXNEY | @il2cpp_src
// ================================================================================

#include <chrono>
#include "camera_effects.h"

#include <atomic>
#include <cstring>
#include <memory>
#include <sys/uio.h>
#include <unistd.h>

#include <shadowhook.h>

#include "../build_config.h"
#include "../core/camera_effects.h"
#include "../platform/log.h"
#include "../platform/module.h"
#include "third_person_native.h"

namespace game {
namespace {

std::atomic<uint32_t> g_flags{0};        // bit0 hide_scope, bit1 no_camera_shake, bit2 no_weapon_sway
std::atomic<uint32_t> g_shake_generation{1};
std::atomic<uint64_t> g_recoil_cam_until{0};   // recoil control is compensating the view: keep the camera still (cancel the offset + skip the game's own kick) until this time
uint64_t cam_now_ms() { return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count()); }
bool recoil_cam_hold() { return cam_now_ms() < g_recoil_cam_until.load(std::memory_order_relaxed); }
std::shared_ptr<const viewmodel::Config> g_viewmodel_cfg;
std::atomic<uint64_t> g_local_ziy{0};
std::atomic<uint64_t> g_main_yio{0};     // local main camera yio (spr.wnwq), refreshed in ntp.ordq
std::shared_ptr<const camfx::RecoilCameraOffset> g_recoil_cam_offset;

using ComponentFn = void (*)(void* self, const void* method);
using GetAlphaFn = float (*)(void* group, const void* method);
using SetAlphaFn = void (*)(void* group, float alpha, const void* method);
using HasStateFn = bool (*)(void* animator, int layer, int hash, const void* method);
using PlayHashFn = void (*)(void* animator, int hash, const void* method);
using Play3Fn = void (*)(void* animator, int hash, int layer, float time, const void* method);
using UpdateFn = void (*)(void* animator, float dt, const void* method);
using BoneFn = void* (*)(void* animator, int bone, const void* method);
using GetPosInjectedFn = void (*)(void* native_transform, sway::Vec3* out, const void* method);

GetAlphaFn get_alpha = nullptr;
SetAlphaFn set_alpha = nullptr;
HasStateFn has_state = nullptr;
Play3Fn play3 = nullptr;
UpdateFn animator_update = nullptr;
BoneFn get_bone_transform = nullptr;
GetPosInjectedFn get_pos_injected = nullptr;
third_native::Compose compose_vt = nullptr;

struct GameApi {
    bool alive(uint64_t object) const { return view::unity_alive(object, [](uint64_t a, uint64_t& o) { return platform::read_u64(static_cast<uintptr_t>(a), o); }); }
    bool read_u64(uint64_t address, uint64_t& out) const { return platform::read_u64(static_cast<uintptr_t>(address), out); }
    float get_alpha(uint64_t group) const { return game::get_alpha(reinterpret_cast<void*>(group), nullptr); }
    void set_alpha(uint64_t group, float v) const { game::set_alpha(reinterpret_cast<void*>(group), v, nullptr); }
    bool has_state(uint64_t animator, int layer, int hash) const { return game::has_state(reinterpret_cast<void*>(animator), layer, hash, nullptr); }
    void play(uint64_t animator, int hash, int layer, float t) const { game::play3(reinterpret_cast<void*>(animator), hash, layer, t, nullptr); }
    void update(uint64_t animator, float dt) const { game::animator_update(reinterpret_cast<void*>(animator), dt, nullptr); }
};

// One hider per hooked component class: each keeps its own remembered alpha.
camfx::ScopeHider<GameApi> g_sniper, g_collimator;
ComponentFn orig_sniper = nullptr, orig_collimator = nullptr, orig_shake_tick = nullptr, orig_recoil_kick = nullptr;
PlayHashFn orig_play = nullptr;
void *stub_sniper = nullptr, *stub_collimator = nullptr, *stub_shake_tick = nullptr, *stub_play = nullptr, *stub_recoil_kick = nullptr;
camfx::ShakeReset<GameApi> g_reset;
thread_local uint64_t t_current_shake = 0;     // the animator of the zah that is ticking on this thread (Nuar: TLS cell qword_327C3D0)

void scope_hook(camfx::ScopeHider<GameApi>& hider, ComponentFn original, void* self, const void* method) {
    GameApi api;
    hider.before(api);
    original(self, method);
    hider.after(reinterpret_cast<uint64_t>(self), (g_flags.load(std::memory_order_relaxed) & 1u) != 0, api);
}
void hk_sniper(void* self, const void* method) { scope_hook(g_sniper, orig_sniper, self, method); }
void hk_collimator(void* self, const void* method) { scope_hook(g_collimator, orig_collimator, self, method); }

// Nuar sub_2627E1C (registry 85, mnx.uoff): skip local weapon-recoil camera kick when no_camera_shake is enabled.
void hk_recoil_kick(void* self, const void* method) {
    const bool no_shake = (g_flags.load(std::memory_order_relaxed) & 2u) != 0 || recoil_cam_hold();
    if (camfx::skip_recoil_kick(reinterpret_cast<uint64_t>(self), g_main_yio.load(std::memory_order_relaxed), no_shake,
                                [](uint64_t a, uint64_t& o) { return platform::read_u64(static_cast<uintptr_t>(a), o); })) {
        return;
    }
    orig_recoil_kick(self, method);
}

void hk_shake_tick(void* self, const void* method) {
    if (!(g_flags.load(std::memory_order_relaxed) & 2u)) { orig_shake_tick(self, method); return; }
    uint64_t animator = 0;
    GameApi api;
    const uint64_t previous = t_current_shake;
    t_current_shake = 0;
    if (view::managed_pointer(reinterpret_cast<uint64_t>(self)) && api.read_u64(reinterpret_cast<uint64_t>(self) + camfx::kShakeAnimatorOffset, animator) &&
        g_reset.ready(animator, g_shake_generation.load(std::memory_order_relaxed), api))
        t_current_shake = animator;
    orig_shake_tick(self, method);
    t_current_shake = previous;
}

void hk_play(void* animator, int hash, const void* method) {
    if (camfx::skip_play(reinterpret_cast<uint64_t>(animator), t_current_shake, (g_flags.load(std::memory_order_relaxed) & 2u) != 0)) return;
    orig_play(animator, hash, method);
}


// ---- weapon sway ---------------------------------------------------------------------------------------------------------------------------
using Vec3Get = sway::Vec3 (*)(void* transform, const void* method);
using Vec3Set = void (*)(void* transform, sway::Vec3 value, const void* method);
using SwayFn = void (*)(void* self, void* first, void* yio, const void* method);
Vec3Get transform_get_position = nullptr, transform_get_euler = nullptr;
Vec3Set transform_set_position = nullptr, transform_set_euler = nullptr;
SwayFn orig_sway_transform = nullptr, orig_sway_sight = nullptr;
void *stub_sway_transform = nullptr, *stub_sway_sight = nullptr;
std::atomic<uint64_t> g_local_anim{0};         // PlayerAnimationData of the local player (lqg+0xA0), refreshed every frame from main.cpp's single lqg.hmij hook
thread_local bool t_in_sway = false;           // Nuar's TLS re-entrancy cell qword_327C490

struct SwayApi {
    bool alive(uint64_t object) const { return GameApi{}.alive(object); }
    sway::Vec3 get_position(uint64_t t) const { return transform_get_position(reinterpret_cast<void*>(t), nullptr); }
    sway::Vec3 get_euler(uint64_t t) const { return transform_get_euler(reinterpret_cast<void*>(t), nullptr); }
    void set_position(uint64_t t, sway::Vec3 v) const { transform_set_position(reinterpret_cast<void*>(t), v, nullptr); }
    void set_euler(uint64_t t, sway::Vec3 v) const { transform_set_euler(reinterpret_cast<void*>(t), v, nullptr); }
};

struct RecoilCancelApi {
    bool alive(uint64_t object) const { return GameApi{}.alive(object); }
    bool read_u64(uint64_t address, uint64_t& out) const { return platform::read_u64(static_cast<uintptr_t>(address), out); }
    bool read_vec3(uint64_t address, float out[3]) const { return platform::read_bytes(static_cast<uintptr_t>(address), out, 12); }
    bool get_euler(uint64_t t, float out[3]) const {
        if (!transform_get_euler) return false;
        const sway::Vec3 v = transform_get_euler(reinterpret_cast<void*>(t), nullptr);
        out[0] = v.x; out[1] = v.y; out[2] = v.z;
        return true;
    }
    void set_euler(uint64_t t, const float v[3]) const {
        if (transform_set_euler) transform_set_euler(reinterpret_cast<void*>(t), {v[0], v[1], v[2]}, nullptr);
    }
};

camfx::CameraRecoilCancel<RecoilCancelApi> g_recoil_cancel;

struct ViewmodelApi {
    bool alive(uint64_t object) const { return GameApi{}.alive(object); }
    bool read_u8(uint64_t address, uint8_t& out) const { return platform::read_bytes(static_cast<uintptr_t>(address), &out, 1); }
    bool read_u64(uint64_t address, uint64_t& out) const { return platform::read_u64(static_cast<uintptr_t>(address), out); }
    bool read_f32(uint64_t address, float& out) const { return platform::read_bytes(static_cast<uintptr_t>(address), &out, sizeof out); }
    bool write_f32(uint64_t address, float value) const {
        iovec local{&value, sizeof value}, remote{reinterpret_cast<void*>(static_cast<uintptr_t>(address)), sizeof value};
        return process_vm_writev(getpid(), &local, 1, &remote, 1, 0) == static_cast<ssize_t>(sizeof value);
    }
    bool read_vt(uint64_t address, viewmodel::ValueTransform& out) const {
        return platform::read_bytes(static_cast<uintptr_t>(address), &out, sizeof out);
    }
    uint64_t get_bone_transform(uint64_t animator, int32_t bone) const {
        return get_bone_transform_fn ? reinterpret_cast<uint64_t>(get_bone_transform_fn(reinterpret_cast<void*>(animator), bone, nullptr)) : 0;
    }
    viewmodel::ValueTransform compose(viewmodel::ValueTransform child, viewmodel::ValueTransform parent) const {
        if (!compose_vt) return {};
        const ThirdValueTransform c{{child.pos.x, child.pos.y, child.pos.z}, {child.rot.x, child.rot.y, child.rot.z}};
        const ThirdValueTransform p{{parent.pos.x, parent.pos.y, parent.pos.z}, {parent.rot.x, parent.rot.y, parent.rot.z}};
        const ThirdValueTransform r = third_native::compose(compose_vt, c, p);
        return {{r.position.x, r.position.y, r.position.z}, {r.euler.x, r.euler.y, r.euler.z}};
    }
    sway::Vec3 get_position(uint64_t transform) const {
        uint64_t native = 0;
        if (!get_pos_injected || !platform::read_u64(static_cast<uintptr_t>(transform + build::kUnityObject_CachedPtr), native) || !native)
            return {NAN, NAN, NAN};
        sway::Vec3 out{};
        get_pos_injected(reinterpret_cast<void*>(native), &out, nullptr);
        return out;
    }
    void set_position(uint64_t transform, sway::Vec3 value) const {
        if (transform_set_position) transform_set_position(reinterpret_cast<void*>(transform), value, nullptr);
    }
    BoneFn get_bone_transform_fn = nullptr;
};

viewmodel::ViewmodelController<ViewmodelApi> g_viewmodel;

bool local_arms(void* self, void* yio) {
    return sway::is_local_arms(g_local_anim.load(std::memory_order_relaxed), reinterpret_cast<uint64_t>(self), reinterpret_cast<uint64_t>(yio),
                               [](uint64_t a, uint8_t& o) { return platform::read_bytes(static_cast<uintptr_t>(a), &o, 1); },
                               [](uint64_t a, uint64_t& o) { return platform::read_u64(static_cast<uintptr_t>(a), o); });
}

void hk_sway_transform(void* self, void* transform, void* yio, const void* method) {
    if (!(g_flags.load(std::memory_order_relaxed) & 4u) || t_in_sway || !local_arms(self, yio)) { orig_sway_transform(self, transform, yio, method); return; }
    t_in_sway = true;
    SwayApi api;
    sway::PoseGuard<SwayApi> pose;
    pose.capture(reinterpret_cast<uint64_t>(transform), api);
    orig_sway_transform(self, transform, yio, method);
    pose.restore(reinterpret_cast<uint64_t>(transform), local_arms(self, yio), api);
    t_in_sway = false;
}

void hk_sway_sight(void* self, void* params, void* yio, const void* method) {
    if (!(g_flags.load(std::memory_order_relaxed) & 4u) || t_in_sway || !local_arms(self, yio)) { orig_sway_sight(self, params, yio, method); return; }
    t_in_sway = true;
    sway::YioPose pose;
    pose.capture(reinterpret_cast<uint64_t>(yio), [](uint64_t a, void* d, size_t n) { return platform::read_bytes(static_cast<uintptr_t>(a), d, n); });
    orig_sway_sight(self, params, yio, method);
    if (pose.valid && local_arms(self, yio)) std::memcpy(reinterpret_cast<void*>(reinterpret_cast<uint64_t>(yio) + sway::kYioPoseOffset), pose.v, sizeof pose.v);
    t_in_sway = false;
}

void* hook(uintptr_t base, uint64_t rva, void* handler, void** original, const char* name) {
    void* stub = shadowhook_hook_func_addr(reinterpret_cast<void*>(base + rva), handler, original);
    if (!stub) LOGE("camera effects: %s hook failed: %s", name, shadowhook_to_errmsg(shadowhook_get_errno()));
    return stub;
}

}  // namespace

bool install_camera_effects(uintptr_t base) {
    if (!base) return false;
    if (stub_sniper || stub_collimator || stub_shake_tick || stub_sway_sight) return true;
    get_alpha = reinterpret_cast<GetAlphaFn>(base + build::kCanvasGroupGetAlpha);
    set_alpha = reinterpret_cast<SetAlphaFn>(base + build::kCanvasGroupSetAlpha);
    has_state = reinterpret_cast<HasStateFn>(base + build::kAnimatorHasState);
    play3 = reinterpret_cast<Play3Fn>(base + build::kAnimatorPlay3);
    animator_update = reinterpret_cast<UpdateFn>(base + build::kAnimatorUpdate);
    get_bone_transform = reinterpret_cast<BoneFn>(base + build::kAnimator_GetBoneTransform);
    get_pos_injected = reinterpret_cast<GetPosInjectedFn>(base + build::kTransform_get_position_Injected);
    compose_vt = reinterpret_cast<third_native::Compose>(base + build::kValueTransform_Compose);
    bool any = false;
    // hide_scope: the sniper overlay is certain (unique registry row 84); the collimator overlay is inferred (same base class, same field layout).
    stub_sniper = hook(base, build::kHookSniperScope, reinterpret_cast<void*>(hk_sniper), reinterpret_cast<void**>(&orig_sniper), "SniperScopeComponent.alfg");
    stub_collimator = hook(base, build::kHookCollimatorSight, reinterpret_cast<void*>(hk_collimator), reinterpret_cast<void**>(&orig_collimator), "CollimatorSightComponent.alfg");
    any = stub_sniper || stub_collimator;
    // no_camera_shake: mnx.uoff (registry 85) removes weapon-recoil camera kick; zah.LateTick + Animator.Play removes animator shake.
    stub_recoil_kick = hook(base, build::kHookCameraRecoilKick, reinterpret_cast<void*>(hk_recoil_kick), reinterpret_cast<void**>(&orig_recoil_kick), "mnx.uoff");
    any = any || stub_recoil_kick;
    stub_shake_tick = hook(base, build::kHookCameraShakeTick, reinterpret_cast<void*>(hk_shake_tick), reinterpret_cast<void**>(&orig_shake_tick), "zah.LateTick");
    if (stub_shake_tick) {
        stub_play = hook(base, build::kHookAnimatorPlay, reinterpret_cast<void*>(hk_play), reinterpret_cast<void**>(&orig_play), "Animator.Play(int)");
        if (!stub_play) { shadowhook_unhook(stub_shake_tick); stub_shake_tick = nullptr; }
    }
    any = any || stub_shake_tick;
    // no_weapon_sway: the local PlayerAnimationData comes from main.cpp's lqg.hmij hook (observe_local_animation); both rjd hooks or neither.
    transform_get_position = reinterpret_cast<Vec3Get>(base + build::kTransformGetPosition);
    transform_set_position = reinterpret_cast<Vec3Set>(base + build::kTransformSetPosition);
    transform_get_euler = reinterpret_cast<Vec3Get>(base + build::kTransformGetEuler);
    transform_set_euler = reinterpret_cast<Vec3Set>(base + build::kTransformSetEuler);
    stub_sway_transform = hook(base, build::kHookArmsShakerTransform, reinterpret_cast<void*>(hk_sway_transform), reinterpret_cast<void**>(&orig_sway_transform), "rjd.umdj");
    if (stub_sway_transform) {
        stub_sway_sight = hook(base, build::kHookArmsShakerSight, reinterpret_cast<void*>(hk_sway_sight), reinterpret_cast<void**>(&orig_sway_sight), "rjd.umed");
        if (!stub_sway_sight) { shadowhook_unhook(stub_sway_transform); stub_sway_transform = nullptr; }
    }
    any = any || stub_sway_sight;
    LOGI("camera effects installed: sniper=%p collimator=%p recoil_kick=%p shake_tick=%p animator_play=%p sway=%p/%p",
         stub_sniper, stub_collimator, stub_recoil_kick, stub_shake_tick, stub_play, stub_sway_transform, stub_sway_sight);
    return any;
}

void observe_local_animation(uintptr_t lqg) {
    uint64_t anim = 0;
    if (lqg && platform::read_u64(lqg + build::kLqg_AnimationData, anim) && view::managed_pointer(anim)) g_local_anim.store(anim, std::memory_order_relaxed);
}

void observe_local_ziy(uintptr_t ziy) {
    g_local_ziy.store(view::managed_pointer(ziy) ? uint64_t(ziy) : 0ull, std::memory_order_relaxed);
}

void observe_main_yio(uintptr_t yio) {
    g_main_yio.store(view::managed_pointer(yio) ? uint64_t(yio) : 0ull, std::memory_order_relaxed);
}

void publish_camera_recoil_offset(uintptr_t yio, float pitch, float yaw, bool active) {
    auto next = std::make_shared<camfx::RecoilCameraOffset>();
    next->yio = view::managed_pointer(yio) ? uint64_t(yio) : 0ull;
    next->pitch = pitch;
    next->yaw = yaw;
    next->active = active && next->yio != 0;
    if (next->active) g_recoil_cam_until.store(cam_now_ms() + 400, std::memory_order_relaxed);
    std::atomic_store(&g_recoil_cam_offset, std::shared_ptr<const camfx::RecoilCameraOffset>(std::move(next)));
}

void apply_camera_recoil_offset(uintptr_t spr, uintptr_t yio) {
    if (!transform_set_euler || !transform_get_euler) return;
    const auto off = std::atomic_load(&g_recoil_cam_offset);
    const camfx::RecoilCameraOffset current = off ? *off : camfx::RecoilCameraOffset{};
    const bool no_shake = (g_flags.load(std::memory_order_relaxed) & 2u) != 0 || recoil_cam_hold();
    RecoilCancelApi api;
    g_recoil_cancel.apply(static_cast<uint64_t>(spr), static_cast<uint64_t>(yio), no_shake, current, api);
}

void publish_camera_effects(const CameraEffectsConfig& c) {
    const uint32_t flags = (c.hide_scope ? 1u : 0u) | (c.no_camera_shake ? 2u : 0u) | (c.no_weapon_sway ? 4u : 0u);
    const uint32_t before = g_flags.exchange(flags, std::memory_order_relaxed);
    if (((before ^ flags) & 2u) != 0) g_shake_generation.fetch_add(1, std::memory_order_relaxed);   // Nuar re-arms the animator reset whenever the bit flips
}

void publish_viewmodel(const ViewmodelConfig& c) {
    auto next = std::make_shared<viewmodel::Config>();
    next->x = c.x;
    next->y = c.y;
    next->z = c.z;
    next->fov_enabled = c.fov_enabled;
    next->fov_value = c.fov_value;
    std::atomic_store(&g_viewmodel_cfg, std::shared_ptr<const viewmodel::Config>(std::move(next)));
}

void apply_viewmodel() {
    if (!transform_set_position) return;
    const auto cfg = std::atomic_load(&g_viewmodel_cfg);
    if (!cfg) return;
    ViewmodelApi api;
    api.get_bone_transform_fn = get_bone_transform;
    g_viewmodel.apply(g_local_anim.load(std::memory_order_relaxed), g_local_ziy.load(std::memory_order_relaxed), *cfg, api);
}

bool local_scoped_for_camera(uintptr_t main_yio, bool boe_scoped) {
    // Mirrors Nuar sub_26234A8: verify PlayerAnimationData matches main_yio (+256), IsFirstPerson (+164), WeaponId (+208 != 0),
    // and WeaponCurAimState (+241 == 1) or boe.AimState == 1.
    const uint64_t anim = g_local_anim.load(std::memory_order_relaxed);
    if (!view::managed_pointer(anim)) return boe_scoped;
    uint64_t anim_cam = 0;
    uint8_t first_person = 0, weapon_id = 0, aim_state = 0;
    if (!platform::read_u64(static_cast<uintptr_t>(anim + 256), anim_cam)
        || (main_yio && anim_cam != main_yio)
        || !platform::read_bytes(static_cast<uintptr_t>(anim + 164), &first_person, 1) || !(first_person & 1)
        || !platform::read_bytes(static_cast<uintptr_t>(anim + 208), &weapon_id, 1) || weapon_id == 0
        || !platform::read_bytes(static_cast<uintptr_t>(anim + 241), &aim_state, 1))
        return false;
    return boe_scoped || aim_state == 1;
}

}  // namespace game
