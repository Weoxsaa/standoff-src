
// ================================================================================
// Telegram Hub: @imguisource_bot / ImGui Source @ImGui_Source_FIXNEY / shit src 🧨 @il2cpp_src
// ================================================================================

#include "aim_runtime.h"
#include "platform/log.h"
#include <chrono>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include "build_config.h"
#include "anti_aim_runtime.h"
#include "camera_effects.h"
#include "movement.h"
#include "world_source.h"
#include "core/aim_scope.h"
#include "core/spread_solve.h"
#include "core/trigger_chance.h"
#include "core/trigger_damage.h"
#include "penetration.h"
#include "smoke_service.h"
#include "shot_probe.h"
#include "trigger_build.gen.h"

namespace game {
namespace {

esp::Vec3 scaled_sum(const esp::Vec3& a, float scale_a, const esp::Vec3& b, float scale_b) {
    return {a.x*scale_a+b.x*scale_b, a.y*scale_a+b.y*scale_b, a.z*scale_a+b.z*scale_b};
}

template<class Quaternion>
bool basis(const Quaternion& q, esp::Vec3& right, esp::Vec3& up, esp::Vec3& forward) {
    if (!std::isfinite(q.x) || !std::isfinite(q.y) || !std::isfinite(q.z) || !std::isfinite(q.w)) return false;
    // Payload 0x255C6F4 and 0x255C73C, followed by 0x2586D6C.
    right = {1-2*(q.y*q.y+q.z*q.z), 2*(q.x*q.y+q.z*q.w), 2*(q.x*q.z-q.y*q.w)};
    up = {2*(q.x*q.y-q.z*q.w), 1-2*(q.x*q.x+q.z*q.z), 2*(q.y*q.z+q.x*q.w)};
    forward = {right.y*up.z-right.z*up.y, right.z*up.x-right.x*up.z, right.x*up.y-right.y*up.x};
    return aim::normalize_direction(right) && aim::normalize_direction(up)
        && aim::normalize_direction(forward) && std::fabs(aim::dot(right, up)) < 0.001f;
}

struct WeaponBallistics {
    trigger::WeaponDamageParams dmg{};
    uintptr_t curve = 0;
    float range = 0.0f;
    bool valid = false;
};

WeaponBallistics read_weapon_ballistics(const net::NetReader& mem, uintptr_t unity_base, uintptr_t parameters) {
    WeaponBallistics out{};
    if (!parameters || !unity_base) return out;
    uintptr_t klass = 0, mi = 0, damage = 0, curve = 0, native = 0;
    uint64_t dist_fn = 0;
    std::string cls;
    uint16_t h = 0, c = 0, s = 0, l = 0;
    int32_t power = 0, pen = 0;
    if (!mem.read_ptr(parameters, klass)
        || !mem.read_u64(klass + 408 + 130 * 16, dist_fn) || dist_fn != unity_base + build::kThirdGunDistance
        || !mem.read_ptr(klass + 408 + 130 * 16 + 8, mi)) return out;
    const float range = reinterpret_cast<float (*)(void*, const void*)>(dist_fn)(
        reinterpret_cast<void*>(parameters), reinterpret_cast<void*>(mi));
    if (!std::isfinite(range) || range <= 0.0f || range > 10000.0f) return out;
    if (!mem.read_ptr(parameters + build::kGun_Damage, damage) || !damage
        || !mem.class_name(damage, cls) || cls != "WeaponDamage"
        || !mem.read_u16(damage + build::kDmg_Head, h) || !mem.read_u16(damage + build::kDmg_ChestArms, c)
        || !mem.read_u16(damage + build::kDmg_Stomach, s) || !mem.read_u16(damage + build::kDmg_Legs, l)
        || !mem.read_i32(damage + build::kDmg_Penetration, power) || power < 1
        || !mem.read_i32(damage + build::kDmg_ArmorPen, pen) || !mem.read_ptr(damage + build::kDmg_Curve, curve)) return out;
    if (curve) {
        if (!mem.class_name(curve, cls) || cls != "AnimationCurve"
            || !mem.read_ptr(curve + build::kCurve_Native, native) || !native) return out;
    }
    out.dmg.head = int16_t(h);
    out.dmg.chest_arms = int16_t(c);
    out.dmg.stomach = int16_t(s);
    out.dmg.legs = int16_t(l);
    out.dmg.penetration_power = power;
    out.dmg.armor_penetration = pen;
    out.curve = curve;
    out.range = range;
    out.valid = true;
    return out;
}

bool eval_weapon_damage(const WeaponBallistics& b, uintptr_t unity_base, int bone,
                        uint16_t armor, bool helmet, float distance, float falloff, float& out_dmg) {
    if (!b.valid || !std::isfinite(distance) || distance < 0.0f) return false;
    float scale = 1.0f;
    if (b.curve) {
        scale = reinterpret_cast<float (*)(void*, float, const void*)>(
            unity_base + build::kAnimationCurve_Evaluate)(reinterpret_cast<void*>(b.curve), distance / 100.0f, nullptr);
    }
    int32_t value = 0;
    if (!trigger::damage_for_hit(b.dmg, bone, armor, helmet, scale, value, falloff) || value < 0) return false;
    out_dmg = float(value);
    return true;
}

}  // namespace

AimRuntime::AimRuntime(const platform::Module& module, UnityApi& api)
    : api_(api), unity_base_(module.base), collider_geometry_(module.base) {
    get_rotation_ = reinterpret_cast<Rotation>(module.base + build::kTransform_get_rotation_Injected);
    get_local_rotation_ = reinterpret_cast<Rotation>(module.base + build::kTransform_get_localRotation_Injected);
    set_view_ = reinterpret_cast<SetAngles>(module.base + build::kApr_SetAngles);
    set_simulation_ = reinterpret_cast<SetAngles>(module.base + build::kFlt_SetAngles);
    smoke_linecast_ = reinterpret_cast<SmokeLinecast>(module.base + build::kSmoke_Linecast);
    apply_shot_ = reinterpret_cast<ApplyShot>(module.base + build::kRax_ApplyShot);
    fill_rays_ = reinterpret_cast<FillRays>(module.base + build::kAhl_FillRays);
    uint8_t can_attack_bytes[16];
    can_attack_ready_ = platform::read_bytes(module.base + trigger_native::CanAttack, can_attack_bytes, 16)
        && std::memcmp(can_attack_bytes, trigger_native::CanAttackBytes.data(), 16) == 0;
    using GetArray=void* (*)(void*,const void*);
    using Enabled=bool (*)(void*,const void*);
    using Bounds=void (*)(void*,hitbox::Bounds*,const void*);
    using Closest=void (*)(void*,const esp::Vec3*,esp::Vec3*,const void*);
    const auto ziy=reinterpret_cast<GetArray>(module.base+build::kZiy_Hitboxes);
    const auto rvj=reinterpret_cast<GetArray>(module.base+build::kRvj_Hitboxes);
    const auto enabled=reinterpret_cast<Enabled>(module.base+build::kCollider_get_enabled_Injected);
    const auto bounds=reinterpret_cast<Bounds>(module.base+build::kCollider_get_bounds_Injected);
    const auto closest=reinterpret_cast<Closest>(module.base+build::kCollider_ClosestPoint_Injected);
    hitboxes_={
        [ziy,rvj](uintptr_t owner,bool mannequin) {
            return reinterpret_cast<uintptr_t>((mannequin ? rvj : ziy)(reinterpret_cast<void*>(owner),nullptr));
        },
        [enabled](uintptr_t native) { return enabled(reinterpret_cast<void*>(native),nullptr); },
        [bounds](uintptr_t native,hitbox::Bounds& out) {
            out={}; bounds(reinterpret_cast<void*>(native),&out,nullptr); return true;
        },
        [closest](uintptr_t native,const esp::Vec3& query,esp::Vec3& out) {
            out={}; closest(reinterpret_cast<void*>(native),&query,&out,nullptr); return true;
        },
        [this](const hitbox::Reference& ref,aim::geometry::Shape& output) { return collider_geometry_.read(memory_,ref,output); }
    };
}

uintptr_t AimRuntime::selected_target() const {
    const auto value=feedback();const auto time=now_ms();
    return value&&value->state==aim::State::Ready&&time>=value->timestamp_ms&&time-value->timestamp_ms<=100?value->target_pawn:0;
}
void AimRuntime::publish(const aim::Config& config, uint64_t timestamp) {
    std::atomic_store(&settings_, std::make_shared<const Settings>(Settings{config, timestamp}));
}

namespace {
// Rate-limited diagnostics (logcat tag espFULL, lines start with "dbg:").
bool dbg_tick(int slot, uint64_t period_ms = 1000) {
    static uint64_t last[16] = {};
    const uint64_t t = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    if (t - last[slot & 15] < period_ms) return false;
    last[slot & 15] = t;
    return true;
}
}  // namespace

void AimRuntime::report(AimFeedback value) {
    if (value.has_settings && dbg_tick(0, 1500))
        LOGI("dbg: aim state=%d reason='%s' aim=%d recoil=%d aimonly=%d spread=%d weapon(game)=%u weapon(cfg)=%u known=%d",
             int(value.state), value.reason.c_str(), int(value.config.enabled), int(value.config.recoil.enabled),
             int(value.config.recoil.with_aimbot_only), int(value.config.no_spread), unsigned(value.weapon_id),
             unsigned(value.config.weapon_id), int(value.weapon_known));
    std::atomic_store(&feedback_, std::make_shared<const AimFeedback>(std::move(value)));
}

bool AimRuntime::rotation(uintptr_t transform, Rotation getter, Quaternion& value) const {
    uintptr_t native = 0;
    std::string name;
    if (!memory_.class_name(transform, name) || name != "Transform"
        || !memory_.read_ptr(transform + build::kUnityObject_CachedPtr, native)) return false;
    getter(reinterpret_cast<void*>(native), &value, nullptr);
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z) && std::isfinite(value.w);
}

bool AimRuntime::read_pose(uintptr_t self, Pose& pose) const {
    Pose next;
    auto& id = next.identity;
    id.self = self;
    uintptr_t limits = 0;
    std::string name;
    net::NetId net_id;
    if (!memory_.class_name(self, name) || name != "rxm"
        || !memory_.read_ptr(self + build::kAim_SystemPawn, id.pawn)
        || !memory_.read_ptr(self + build::kAim_SystemWorld, id.world)
        || !memory_.net_id(id.pawn, net_id) || !net_id.consistent() || net_id.type != 1 || net_id.owner == 0
        || !memory_.read_ptr(self + build::kApr_CameraTransform, id.camera)
        || !memory_.read_ptr(self + build::kApr_BodyTransform, id.body)
        || !memory_.read_ptr(self + build::kApr_AimConfiguration, limits)
        || !memory_.read_f32(limits + build::kAim_MinimumPitch, next.frame.minimum_pitch)
        || !memory_.read_f32(limits + build::kAim_MaximumPitch, next.frame.maximum_pitch)
        || !std::isfinite(next.frame.minimum_pitch) || !std::isfinite(next.frame.maximum_pitch)
        || next.frame.minimum_pitch >= next.frame.maximum_pitch
        || next.frame.minimum_pitch < -180 || next.frame.maximum_pitch > 180) return false;
    id.raw_id = net_id.raw;
    Quaternion camera, body, local_camera, local_body;
    if (!api_.transform_position(id.camera, next.eye)
        || !rotation(id.camera, get_rotation_, camera) || !rotation(id.body, get_rotation_, body)
        || !rotation(id.camera, get_local_rotation_, local_camera)
        || !rotation(id.body, get_local_rotation_, local_body)) return false;
    next.frame.current = {aim::normalize_degrees(2*std::atan2(local_camera.x, local_camera.w)*57.296f),
                          aim::normalize_degrees(2*std::atan2(local_body.y, local_body.w)*57.296f)};
    auto& rows = next.frame.rows;
    esp::Vec3 body_right, body_up, body_forward;
    if (!basis(camera, rows[0], rows[1], rows[2]) || !basis(body, body_right, body_up, body_forward)) return false;
    const float yaw = next.frame.current.yaw/57.296f;
    const float pitch = next.frame.current.pitch/57.296f;
    // Remove local yaw from the body basis, as in payload 0x2584D2C.
    rows[3] = scaled_sum(body_right, std::cos(yaw), body_forward, std::sin(yaw));
    rows[4] = body_up;
    rows[5] = scaled_sum(body_right, -std::sin(yaw), body_forward, std::cos(yaw));
    const esp::Vec3 expected_up = scaled_sum(body_up, std::cos(pitch), body_forward, std::sin(pitch));
    const esp::Vec3 expected_forward = scaled_sum(body_up, -std::sin(pitch), body_forward, std::cos(pitch));
    if (aim::dot(rows[0], body_right) < 0.99999f || aim::dot(rows[1], expected_up) < 0.99999f
        || aim::dot(rows[2], expected_forward) < 0.99999f || !identity_current(id)) return false;
    pose = next;
    return true;
}

bool AimRuntime::identity_current(const Identity& expected) const {
    uintptr_t world = 0, pawn = 0, camera = 0, body = 0;
    net::NetId id;
    return memory_.read_ptr(expected.self + build::kAim_SystemWorld, world) && world == expected.world
        && memory_.read_ptr(expected.self + build::kAim_SystemPawn, pawn) && pawn == expected.pawn
        && memory_.net_id(pawn, id) && id.consistent() && id.raw == expected.raw_id
        && memory_.read_ptr(expected.self + build::kApr_CameraTransform, camera) && camera == expected.camera
        && memory_.read_ptr(expected.self + build::kApr_BodyTransform, body) && body == expected.body;
}

bool AimRuntime::set_angles(const Pose& pose, aim::Angles angles, aim::Angles* written) const {
    if (!std::isfinite(angles.pitch) || !std::isfinite(angles.yaw) || !identity_current(pose.identity)) return false;
    uintptr_t state = 0, body_rotation = 0, camera_rotation = 0;
    uint8_t bytes[32];
    if (!memory_.read_ptr(pose.identity.self + build::kApr_ViewState, state)
        || !memory_.read_ptr(state + build::kVvh_BodyRotation, body_rotation)
        || !memory_.read_ptr(state + build::kVvh_CameraRotation, camera_rotation)
        || !memory_.read_bytes(body_rotation + 0x10, bytes, sizeof bytes)
        || !memory_.read_bytes(camera_rotation + 0x10, bytes, sizeof bytes)) return false;
    angles.pitch = std::clamp(angles.pitch, pose.frame.minimum_pitch, pose.frame.maximum_pitch);
    angles.yaw = aim::normalize_degrees(angles.yaw);
    set_view_(reinterpret_cast<void*>(pose.identity.self), angles, nullptr);
    if (written) *written = angles;
    return true;
}

bool AimRuntime::read_recoil(uintptr_t boe, uint8_t weapon_id, bool firing, aim::RecoilSample& out) const {
    out = {};
    if (!boe || !weapon_id) return false;
    float mult = 0, progress = 0, last_shot = 0;
    float prev_xy[2] = {}, actual_xy[2] = {};
    if (!memory_.read_f32(boe + build::kBoe_AccuracyMult, mult)
        || !memory_.read_f32(boe + build::kBoe_RecoilProgress, progress)
        || !memory_.read_bytes(boe + build::kBoe_RecoilPrev, prev_xy, sizeof prev_xy)
        || !memory_.read_bytes(boe + build::kBoe_RecoilActual, actual_xy, sizeof actual_xy)
        || !memory_.read_f32(boe + build::kBoe_RecoilLastShot, last_shot)) return false;
    if (!std::isfinite(mult) || mult < 0.0f || mult > 10.0f
        || !std::isfinite(progress) || !std::isfinite(last_shot)
        || !std::isfinite(prev_xy[0]) || !std::isfinite(prev_xy[1])
        || !std::isfinite(actual_xy[0]) || !std::isfinite(actual_xy[1])
        || std::fabs(prev_xy[0]) > 90.0f || std::fabs(prev_xy[1]) > 90.0f
        || std::fabs(actual_xy[0]) > 90.0f || std::fabs(actual_xy[1]) > 90.0f) return false;
    out.actual_x = actual_xy[0];
    out.actual_y = actual_xy[1];
    out.prev_x = prev_xy[0];
    out.prev_y = prev_xy[1];
    out.accuracy_mult = mult;
    out.last_shot_time = last_shot;
    out.progress = progress;
    out.weapon_id = weapon_id;
    out.firing = firing;
    out.valid = true;
    return true;
}

uintptr_t AimRuntime::read_main_yio(uintptr_t self) const {
    uintptr_t state = 0, yio = 0;
    if (!self || !memory_.read_ptr(self + build::kApr_ViewState, state)
        || !memory_.read_ptr(state + build::kVvh_MainCameraData, yio)) return 0;
    return yio;
}

void AimRuntime::apply_recoil_only(const Pose& pose, const aim::RecoilStep& step) {
    if (!step.should_apply) return;
    const aim::Angles target{pose.frame.current.pitch + step.delta.pitch,
                             aim::normalize_degrees(pose.frame.current.yaw + step.delta.yaw)};
    aim::Angles written{};
    if (set_angles(pose, target, &written)) {
        const aim::Angles base{pose.frame.current.pitch - step.prev_applied.pitch,
                               aim::normalize_degrees(pose.frame.current.yaw - step.prev_applied.yaw)};
        recoil_.commit(written, base, pose.frame.minimum_pitch, pose.frame.maximum_pitch);
        const aim::Angles app = recoil_.applied();
        publish_camera_recoil_offset(read_main_yio(pose.identity.self), app.pitch, app.yaw, recoil_.has_applied());
    }
}

void AimRuntime::unwind_recoil(uintptr_t self) {
    // Exact Nuar sub_256AA98: restore previously applied recoil offset when disabled or invalidated.
    if (recoil_.has_applied()) {
        Pose pose;
        if (read_pose(self, pose)) {
            const aim::Angles applied = recoil_.applied();
            const aim::Angles target{pose.frame.current.pitch - applied.pitch,
                                     aim::normalize_degrees(pose.frame.current.yaw - applied.yaw)};
            aim::Angles written{};
            if (set_angles(pose, target, &written))
                recoil_.commit(written, target, pose.frame.minimum_pitch, pose.frame.maximum_pitch);
        }
    }
    recoil_.reset();
    recoil_burst_.reset();
    publish_camera_recoil_offset(0, 0.0f, 0.0f, false);
}

bool AimRuntime::weapon_can_attack(uintptr_t pawn, uintptr_t world, uintptr_t boe) const {
    if (!can_attack_ready_ || !pawn || !world || !boe || !unity_base_) return false;
    uintptr_t store = 0, array = 0;
    uint64_t count = 0;
    std::string cls;
    if (!memory_.read_ptr(pawn + 32, store) || !memory_.class_name(store, cls) || cls != "hoe"
        || !memory_.read_ptr(store + 16, array) || !memory_.read_u64(array + 24, count) || count > 256) return false;
    uintptr_t sys = 0;
    for (uint64_t i = 0; i < count; ++i) {
        uintptr_t s = 0, p = 0, w = 0;
        if (memory_.read_ptr(array + 32 + 8 * i, s) && memory_.class_name(s, cls) && cls == "nau"
            && memory_.read_ptr(s + 24, p) && p == pawn && memory_.read_ptr(s + 32, w) && w == world) {
            sys = s;
            break;
        }
    }
    uintptr_t sys_boe = 0, controller = 0, klass = 0, mi = 0;
    uint64_t fn = 0;
    alignas(8) std::array<uint8_t, build::kCtx_Size> snapshot{};
    if (!sys || !memory_.read_ptr(sys + 80, sys_boe) || sys_boe != boe
        || !memory_.read_ptr(sys + 64, controller) || !memory_.read_ptr(controller, klass)
        || !memory_.read_u64(klass + 408 + 4 * 16, fn) || fn != unity_base_ + trigger_native::CanAttack
        || !memory_.read_ptr(klass + 408 + 4 * 16 + 8, mi)
        || !memory_.read_bytes(boe + 48, snapshot.data(), snapshot.size())) return false;
    return reinterpret_cast<bool (*)(void*, void*, const void*)>(fn)(
        reinterpret_cast<void*>(controller), snapshot.data(), reinterpret_cast<void*>(mi));
}

void AimRuntime::observe_command(uintptr_t system, uintptr_t command) {
    uintptr_t input = 0, own_input = 0;
    uint8_t firing = 0;
    int32_t blocked = 0;
    uint32_t tick = 0;
    std::string name;
    if (!identity_.self || !identity_current(identity_)
        || !memory_.read_ptr(system + build::kKjn_InputProvider, input)
        || !memory_.read_ptr(identity_.self + build::kApr_InputProvider, own_input) || input != own_input
        || !memory_.class_name(command, name) || name != "rbq"
        || !memory_.read_u8(command + build::kXws_Attack, firing) || firing > 1
        || !memory_.read_i32(system + build::kKjn_BlockedActions,blocked) || blocked < 0 || blocked > 15) {
        fire_known_ = false; moving_known_ = false; return;
    }
    command_ptr_ = command;
    if (memory_.read_bytes(command + build::kXws_Tick, &tick, sizeof tick) && tick != 0) command_tick_ = tick;
    float move[2] = {};
    if (memory_.read_bytes(command + build::kXws_Move, move, sizeof move)
        && std::isfinite(move[0]) && std::isfinite(move[1])) {
        moving_known_ = true;
        moving_ = (move[0] * move[0] + move[1] * move[1]) > 0.0001f;
    } else {
        moving_known_ = false;
    }
    fire_known_ = true;
    firing_ = firing != 0;
    input_allowed_ = (blocked & build::kKjn_BlockAttack) == 0;
    fire_ms_ = now_ms();

    const uint64_t state_ms = aim_state_ms_.load(std::memory_order_relaxed);
    const bool state_fresh = state_ms != 0 && fire_ms_ >= state_ms && (fire_ms_ - state_ms) <= 250;
    if (state_fresh && aim_auto_scope_.load(std::memory_order_relaxed) && input_allowed_) {
        uint8_t aim_btn = 0, scope_btn = 0;
        if (memory_.read_u8(command + build::kXws_Aim, aim_btn)
            && memory_.read_u8(command + build::kXws_ScopeToggle, scope_btn)) {
            auto_scope::Input sc_in{};
            sc_in.now_ms = fire_ms_;
            sc_in.generation = generation_;
            sc_in.tick = command_tick_;
            sc_in.weapon_id = aim_weapon_id_.load(std::memory_order_relaxed);
            sc_in.enabled = true;
            sc_in.alive = aim_local_alive_.load(std::memory_order_relaxed);
            sc_in.input_active = true;
            sc_in.weapon_has_scope = aim_weapon_has_scope_.load(std::memory_order_relaxed);
            sc_in.weapon_ready = aim_weapon_ready_.load(std::memory_order_relaxed);
            sc_in.ammo_available = true;
            sc_in.currently_scoped = aim_local_scoped_.load(std::memory_order_relaxed);
            sc_in.target_active = aim_want_scope_.load(std::memory_order_relaxed);
            sc_in.manual_aim_pressed = aim_btn != 0;
            sc_in.manual_scope_pressed = scope_btn != 0;
            const auto sc_out = auto_scope_.step(sc_in);
            if (sc_out.request_scope && scope_btn == 0 && aim_btn == 0) {
                const uint8_t one = 1;
                if (const auto writer = make_unity_anti_aim_api(unity_base_).write) {
                    writer(command + build::kXws_ScopeToggle, &one, 1);
                    writer(command + build::kXws_ScopedState, &one, 1);
                }
            }
        }
    } else if (!aim_auto_scope_.load(std::memory_order_relaxed)) {
        auto_scope_.reset();
    }
    if (state_fresh) {
        game::movement_report_aim(fire_ms_, aim_has_target_.load(std::memory_order_relaxed),
            firing_ && input_allowed_, aim_weapon_ready_.load(std::memory_order_relaxed));
    }
}

void AimRuntime::on_local(uintptr_t self, float dt, const PlayerReader& reader) {
    armed_ms_ = 0;
    const uint64_t now = now_ms();
    AimFeedback feedback;
    feedback.timestamp_ms = now;
    uintptr_t current_world = 0, current_pawn = 0, local_boe = 0, local_weapon_params = 0;
    bool local_weapon_has_scope = false;
    if (memory_.read_ptr(self + build::kAim_SystemWorld, current_world) && current_world == reader.world()
        && memory_.read_ptr(self + build::kAim_SystemPawn,current_pawn)) {
        for (const auto& player : reader.players()) if (player.is_local && player.pawn == current_pawn) {
            local_boe = player.boe;
            uintptr_t weapon = 0;
            feedback.weapon_known = memory_.read_ptr(player.boe + build::kBoe_CurrentWeapon, weapon)
                && memory_.read_u8(weapon + build::kLhp_WeaponId, feedback.weapon_id);
            std::string params_cls;
            if (weapon && memory_.read_ptr(weapon + 96, local_weapon_params) && local_weapon_params) {
                local_weapon_has_scope = memory_.class_name(local_weapon_params, params_cls)
                    && params_cls == "GunWithScopeParameters";
            }
            break;
        }
    }
    auto clear_scope_state = [&] {
        aim_auto_scope_.store(false, std::memory_order_relaxed);
        aim_has_target_.store(false, std::memory_order_relaxed);
        aim_want_scope_.store(false, std::memory_order_relaxed);
        aim_weapon_ready_.store(false, std::memory_order_relaxed);
        aim_weapon_has_scope_.store(false, std::memory_order_relaxed);
        aim_local_alive_.store(false, std::memory_order_relaxed);
        aim_local_scoped_.store(false, std::memory_order_relaxed);
        aim_weapon_id_.store(0, std::memory_order_relaxed);
        aim_state_ms_.store(0, std::memory_order_relaxed);
        game::movement_report_aim(now, false, fire_known_ && firing_ && input_allowed_ && now >= fire_ms_ && (now - fire_ms_ <= 150), false);
    };
    const auto settings = std::atomic_load(&settings_);
    if (!settings || now < settings->timestamp_ms || now-settings->timestamp_ms > 250) {
        controller_.reset(); unwind_recoil(self); clear_scope_state(); report(feedback); return;
    }
    feedback.has_settings = true;
    feedback.config = settings->config;
    const bool recoil_wanted = aim::RecoilController::active_for(settings->config.recoil, settings->config.enabled);
    const bool standalone_spread = settings->config.no_spread;
    if (!settings->config.enabled && !recoil_wanted && !standalone_spread) {
        controller_.reset(); unwind_recoil(self); clear_scope_state(); report(feedback); return;
    }
    if (!settings->config.unavailable_setting.empty()) {
        controller_.reset(); unwind_recoil(self); clear_scope_state(); feedback.state = aim::State::UnavailableSetting;
        feedback.reason = settings->config.unavailable_setting; report(feedback); return;
    }
    if (!feedback.weapon_known || settings->config.weapon_id != feedback.weapon_id) {
        controller_.reset(); unwind_recoil(self); clear_scope_state(); feedback.state = aim::State::InvalidFrame;
        feedback.reason = "Ожидание профиля оружия"; report(feedback); return;
    }
    Pose pose;
    if (!read_pose(self, pose) || reader.world() != pose.identity.world) {
        controller_.reset(); unwind_recoil(self); clear_scope_state(); feedback.state = aim::State::InvalidFrame;
        feedback.reason = "Не удалось проверить положение игрока и камеры"; report(feedback); return;
    }
    if (!(identity_ == pose.identity)) {
        unwind_recoil(self);
        motion_tracker_.reset();
        identity_ = pose.identity;
        ++generation_;
        if (!generation_) ++generation_;
        fire_known_ = false;
        command_tick_ = 0;
    }
    // Step recoil controller (exact Nuar sub_256ADA8 / sub_256DE18), running even when Aim is off and with_aimbot_only is false.
    aim::RecoilStep recoil_step{};
    if (recoil_wanted) {
        aim::RecoilSample rsample;
        const bool fire_fresh = fire_known_ && now >= fire_ms_ && now - fire_ms_ <= 150;
        read_recoil(local_boe, feedback.weapon_id, fire_fresh && firing_, rsample);
        aim::BurstSnapshot burst;
        const aim::BurstSnapshot* burst_ptr = nullptr;
        if (settings->config.recoil.start_after_shots > 0) {
            const aim::Angles cur_target = recoil_.target();
            burst = recoil_burst_.observe(rsample, settings->config.recoil.start_after_shots, &cur_target, recoil_.axis_active());
            burst_ptr = &burst;
        }
        const uint64_t frame_seed = (generation_ << 32) ^ (now / 16u) ^ uint64_t(pose.identity.raw_id);
        recoil_step = recoil_.update(settings->config.recoil, settings->config.enabled, rsample, burst_ptr, dt, frame_seed);
        if (dbg_tick(1, 700))
            LOGI("dbg: recoil valid=%d fire_fresh=%d firing=%d mult=%.3f prog=%.3f act=(%.3f,%.3f) prev=(%.3f,%.3f) lastshot=%.3f -> apply=%d delta=(%.3f,%.3f) reset=%d boe=%p",
                 int(rsample.valid), int(fire_fresh), int(firing_), rsample.accuracy_mult, rsample.progress, rsample.actual_x, rsample.actual_y,
                 rsample.prev_x, rsample.prev_y, rsample.last_shot_time, int(recoil_step.should_apply), recoil_step.delta.pitch, recoil_step.delta.yaw,
                 int(recoil_step.reset_needed), reinterpret_cast<void*>(local_boe));
    } else if (recoil_.has_applied()) {
        unwind_recoil(self);
    }
    if (!settings->config.enabled) {
        controller_.reset();
        clear_scope_state();
        apply_recoil_only(pose, recoil_step);
        report(feedback);
        return;
    }

    aim::Frame frame;
    frame.now_ms = now; frame.generation = generation_; frame.eye = pose.eye; frame.pose = pose.frame;
    frame.recoil_applied = recoil_step.prev_applied;
    frame.weapon_has_scope = local_weapon_has_scope;
    frame.fire_known = fire_known_ && now >= fire_ms_ && now-fire_ms_ <= 150;
    frame.input_active = frame.fire_known && input_allowed_;
    frame.firing = firing_;
    frame.moving_known = frame.fire_known && moving_known_;
    frame.moving = moving_;
    const bool need_ready_check = settings->config.ready_only || settings->config.buffer_shot
        || (settings->config.auto_scope && local_weapon_has_scope)
        || (settings->config.auto_stop.enabled && settings->config.auto_stop.on_shot && settings->config.auto_stop.lead);
    if (need_ready_check) {
        frame.weapon_ready_known = can_attack_ready_ && local_boe != 0;
        frame.weapon_ready = frame.weapon_ready_known
            && weapon_can_attack(pose.identity.pawn, pose.identity.world, local_boe);
    }
    if (settings->config.pause_mode == 1) {
        net::NetObject local_object;
        uint8_t grounded = 0, jumped = 0;
        if (memory_.net_object(pose.identity.pawn, local_object)) {
            if (const auto* movement = local_object.find("dcx")) {
                frame.grounded_known = memory_.read_u8(movement->obj + 96, grounded) && grounded <= 1
                    && memory_.read_u8(movement->obj + 108, jumped) && jumped <= 1;
                frame.grounded = grounded == 1 && jumped == 0;
            }
        }
    }
    const auto flush_recoil_on_aim_skip = [&] {
        if (!settings->config.recoil.with_aimbot_only && recoil_wanted) apply_recoil_only(pose, recoil_step);
        else if (recoil_.has_applied()) unwind_recoil(self);
    };
    if (!frame.input_active) {
        controller_.reset(); clear_scope_state(); flush_recoil_on_aim_skip(); feedback.state = aim::State::InvalidFrame;
        feedback.reason = "Игровое управление неактивно"; report(feedback); return;
    }
    const SmokeService smoke = settings->config.through_smoke ? SmokeService{}
        : find_smoke_service(memory_,pose.identity.pawn);
    if (!settings->config.through_smoke && smoke.kind == SmokeService::Unavailable) {
        controller_.reset(); clear_scope_state(); flush_recoil_on_aim_skip(); feedback.state = aim::State::InvalidFrame;
        feedback.reason = "Проверка дыма недоступна"; report(feedback); return;
    }
    float width = 0, height = 0;
    void* camera = api_.main_camera_native();
    if (!camera || !api_.screen_size(width, height)) {
        clear_scope_state(); flush_recoil_on_aim_skip(); feedback.state = aim::State::InvalidFrame; report(feedback); return;
    }
    feedback.viewport = {width, height};
    if (settings->config.draw_fov && settings->config.area == 0) {
        const float radius = std::tan(settings->config.fov_degrees/57.296f);
        for (int i = 0; i < 64; ++i) {
            const float angle = float(i)*6.28318530718f/64;
            esp::Vec3 ray = scaled_sum(pose.frame.rows[0], radius*std::cos(angle),
                                       pose.frame.rows[1], radius*std::sin(angle));
            const auto& forward = pose.frame.rows[2];
            const esp::Vec3 point{pose.eye.x+forward.x+ray.x, pose.eye.y+forward.y+ray.y, pose.eye.z+forward.z+ray.z};
            esp::Vec3 screen;
            if (!api_.world_to_screen(camera, point, screen) || screen.z <= 0) {
                feedback.fov_contour.clear(); break;
            }
            feedback.fov_contour.push_back({screen.x, height-screen.y});
        }
    }
    struct PointSource { uint64_t id; uint32_t point_id; hitbox::Reference ref; };
    std::vector<PointSource> point_sources;
    const bool need_ballistics = settings->config.through_walls || settings->config.min_damage > 0.0f
        || settings->config.point_priority == 0;
    const WeaponBallistics ballistics = need_ballistics
        ? read_weapon_ballistics(memory_, unity_base_, local_weapon_params)
        : WeaponBallistics{};
    const bool pen_ready = settings->config.through_walls && game::penetration_ready();
    const aim::BacktrackConfig bt_cfg{settings->config.backtrack,
                                      aim::BacktrackConfig::kMaxRecords,
                                      aim::BacktrackConfig::kMaxAgeMs};
    if (!bt_cfg.enabled) backtrack_tracker_.reset();
    size_t missing_hitboxes=0,invalid_geometry=0;
    for (const auto& player : reader.players()) {
        net::NetObject object;
        uint16_t health = 0;
        if (!memory_.net_object(player.pawn, object) || !object.id.consistent() || object.id.owner != player.id
            || object.id.instance != player.instance) continue;
        const auto* vitals = object.find("efo");
        if (!vitals || vitals->obj != player.nlo || !memory_.read_u16(vitals->obj + 0x10, health) || health > 10000) continue;
        if (player.is_local) {
            if (player.pawn == pose.identity.pawn) { frame.local_alive = health > 0; frame.scoped = player.scoped; }
            continue;
        }
        if (!player.has_actor || !player.team || !reader.local_team() || player.team==reader.local_team() || !health) continue;
        // Silent keeps candidates even without fire: the trigger "by aim" needs an armed target, and
        // the on_fire gate is checked at shot time in capture().
        if (settings->config.mode != 2 && settings->config.on_fire && (!frame.fire_known || !frame.firing)) continue;
        // The original point evaluator also has a 256-query budget. Preserve a
        // finite per-frame ceiling when enabling multiple samples per collider.
        if (frame.candidates.size()>=256) continue;
        const BlockedFn blocked = [&](const esp::Vec3& a, const esp::Vec3& b) { return api_.linecast_blocked(a,b); };
        uint8_t protected_flag = 0;
        const auto* protection = object.find("whi");
        const bool protection_known = protection && memory_.read_u8(protection->obj + build::kUmw_Untouchable, protected_flag)
                                      && protected_flag <= 1;
        if (settings->config.ignore_invulnerable && (!protection_known || protected_flag)) continue;
        std::vector<hitbox::Reference> colliders;
        if (!hitbox::collect(memory_,object,hitboxes_,settings->config.hitbox_mode,colliders)) {
            ++missing_hitboxes; continue;
        }
        const auto id=(uint64_t(player.id)<<16)|player.instance;
        for (const auto& ref : colliders) {
            if (frame.candidates.size()>=256) break;
            std::vector<esp::Vec3> samples;
            if (!hitbox::sample_points(memory_,object,hitboxes_,ref,pose.eye,pose.frame.rows[2],settings->config.hitbox_center,settings->config.multipoint_percent,samples)) {
                ++invalid_geometry; continue;
            }
            const aim::MotionConfig motion_cfg{settings->config.interpolation, settings->config.extrapolation, 0.02f, 12.0f};
            for(size_t sample=0;sample<samples.size() && frame.candidates.size()<256;++sample) {
                if (settings->config.multipoint_percent>0 && !hitbox::contains_point(memory_,object,hitboxes_,ref,samples[sample])) {
                    ++invalid_geometry; continue;
                }
                const uint32_t point_id=ref.slot*32+uint32_t(sample)+1;
                if (bt_cfg.enabled) {
                    backtrack_tracker_.push(generation_, now, id, point_id, samples[sample], dt, bt_cfg);
                }
                // Silent aims at the live collider point: interpolation lags fast targets (misses scale with
                // target speed) and the shot point is refreshed again in capture() anyway.
                const auto live_point = settings->config.mode != 2
                    && (settings->config.interpolation || settings->config.extrapolation)
                    ? motion_tracker_.filter(generation_, now, id, point_id, samples[sample], motion_cfg)
                    : samples[sample];
                auto eval_point = [&](const esp::Vec3& point, uint8_t bt_offset) -> bool {
                    if (frame.candidates.size() >= aim::BacktrackConfig::kBudgetMaxEvals) return false;
                    esp::Vec3 screen;
                    const esp::Vec3 delta{point.x-pose.eye.x,point.y-pose.eye.y,point.z-pose.eye.z};
                    const float distance=std::sqrt(aim::dot(delta,delta));
                    if (!std::isfinite(distance) || distance<0.000001f
                        || (settings->config.max_distance>0 && settings->config.max_distance<200 && distance>settings->config.max_distance)) return false;
                    if (settings->config.area==0 && std::acos(std::clamp(aim::dot(delta,pose.frame.rows[2])/distance,-1.f,1.f))*57.296f>settings->config.fov_degrees) return false;
                    const bool projected=api_.world_to_screen(camera,point,screen);
                    const bool on_screen=projected && screen.z>0 && screen.x>=0 && screen.x<=width && screen.y>=0 && screen.y<=height;
                    if (settings->config.area==1 && !on_screen) return false;
                    const bool smoke_blocked=smoke.kind==SmokeService::VolumeQuery
                        && smoke_linecast_(reinterpret_cast<void*>(smoke.object),pose.eye,point,nullptr);
                    const bool direct_visible=point_visible(pose.eye,point,blocked);
                    bool visible=direct_visible;
                    float falloff=1.0f;
                    bool wall_pen_known=direct_visible;
                    if (!direct_visible) {
                        if (!settings->config.through_walls) {
                            visible=false;
                        } else if (pen_ready && ballistics.valid) {
                            const esp::Vec3 dir{delta.x/distance,delta.y/distance,delta.z/distance};
                            pen::TraceResult pen_res{};
                            if (game::trace_penetration_to_point(pose.eye,dir,distance,ballistics.range,
                                    float(ballistics.dmg.penetration_power),pen_res)
                                && pen_res.reached && pen_res.falloff>0.0f) {
                                visible=true;
                                falloff=pen_res.falloff;
                                wall_pen_known=true;
                            } else {
                                return false;
                            }
                        } else {
                            visible=true;
                            wall_pen_known=false;
                        }
                    }
                    bool damage_known=false;
                    float expected_dmg=0.0f;
                    if ((settings->config.min_damage>0.0f || settings->config.point_priority==0)
                        && wall_pen_known && player.has_hp && ballistics.valid) {
                        damage_known=eval_weapon_damage(ballistics,unity_base_,ref.bone,player.armor,player.helmet,
                            distance,falloff,expected_dmg);
                    }
                    frame.candidates.push_back({id,point,health,true,visible,on_screen,protection_known,protected_flag!=0,
                        smoke.kind!=SmokeService::Unavailable,smoke_blocked,point_id,damage_known,expected_dmg,
                        direct_visible,bt_offset});
                    point_sources.push_back({id,point_id,ref});
                    return true;
                };
                eval_point(live_point, 0);
                if (bt_cfg.enabled && frame.candidates.size() < aim::BacktrackConfig::kBudgetMaxEvals
                    && (now_ms() - now) <= 3) {
                    esp::Vec3 hist_pts[aim::BacktrackConfig::kSilentSearchRecords];
                    uint8_t hist_offs[aim::BacktrackConfig::kSilentSearchRecords];
                    const size_t hist_n = backtrack_tracker_.collect_history(
                        generation_, now, id, point_id, bt_cfg,
                        hist_pts, hist_offs, aim::BacktrackConfig::kSilentSearchRecords);
                    for (size_t hi = 0; hi < hist_n && frame.candidates.size() < aim::BacktrackConfig::kBudgetMaxEvals; ++hi) {
                        if ((now_ms() - now) > 3) break;
                        eval_point(hist_pts[hi], hist_offs[hi]);
                    }
                }
            }
        }
    }
    const aim::Decision decision = controller_.update(settings->config, frame, dt);
    // Menu edits can arrive while candidate collection calls into Unity.
    // Never commit output computed from settings that have since changed.
    const auto latest = std::atomic_load(&settings_);
    const uint64_t commit_time=now_ms();
    if (!latest || commit_time<now || commit_time-now>250
        || commit_time<latest->timestamp_ms || commit_time-latest->timestamp_ms>250) {
        controller_.reset(); unwind_recoil(self); clear_scope_state(); feedback.state=aim::State::InvalidFrame;
        feedback.reason="Истёк срок данных наведения"; report(feedback); return;
    }
    if (!aim::same_control_settings(latest->config,settings->config)) {
        controller_.reset(); unwind_recoil(self); clear_scope_state(); feedback.state = aim::State::InvalidFrame;
        feedback.reason = "Настройки изменились во время выбора цели"; report(feedback); return;
    }
    aim_auto_scope_.store(latest->config.auto_scope, std::memory_order_relaxed);
    aim_has_target_.store(decision.target_detected, std::memory_order_relaxed);
    aim_want_scope_.store(decision.want_scope, std::memory_order_relaxed);
    aim_weapon_ready_.store(frame.weapon_ready_known ? frame.weapon_ready : true, std::memory_order_relaxed);
    aim_weapon_has_scope_.store(frame.weapon_has_scope, std::memory_order_relaxed);
    aim_local_alive_.store(frame.local_alive, std::memory_order_relaxed);
    aim_local_scoped_.store(frame.scoped, std::memory_order_relaxed);
    aim_weapon_id_.store(feedback.weapon_id, std::memory_order_relaxed);
    aim_state_ms_.store(now, std::memory_order_relaxed);
    game::movement_report_aim(now, decision.target_detected, frame.fire_known && frame.firing && frame.input_active,
                              frame.weapon_ready_known ? frame.weapon_ready : true);
    feedback.state = decision.state;
    feedback.aim_settled = decision.aim_settled;
    if (decision.state==aim::State::NoTarget && missing_hitboxes && frame.candidates.empty()) {
        feedback.state=aim::State::InvalidFrame;
        feedback.reason="Коллайдеры хитбоксов недоступны";
    } else if (decision.state==aim::State::NoTarget && invalid_geometry && frame.candidates.empty()) {
        feedback.state=aim::State::InvalidFrame;
        feedback.reason="Геометрия хитбоксов не подтверждена";
    }
    if (decision.target) {
        const float dx=decision.point.x-pose.eye.x,dz=decision.point.z-pose.eye.z;
        if(std::isfinite(dx)&&std::isfinite(dz)&&dx*dx+dz*dz>.00000001f) {
            feedback.target_yaw=std::atan2(dx,dz)*57.29578f;feedback.target_yaw_known=true;
        }
        esp::Vec3 screen;
        if (api_.world_to_screen(camera, decision.point, screen) && screen.z > 0) {
            feedback.point_on_screen = true;
            feedback.point = {screen.x, height-screen.y};
        }
    }
    // Nuar sub_256BD00 lines 2515857..2515879: combine Aim steering (or 80ms return_camera) with Recoil delta and commit via sub_256A920.
    bool aim_wrote_view = false;
    aim::Angles base_angles = pose.frame.current;
    if (decision.state == aim::State::Ready) {
        feedback.target_point=decision.point;
        for(const auto& player:reader.players())if(((uint64_t(player.id)<<16)|player.instance)==decision.target){feedback.target_pawn=player.pawn;break;}
        if (decision.silent) {
            for (const auto& player : reader.players()) if (((uint64_t(player.id)<<16)|player.instance) == decision.target) {
                net::NetId id;
                if (memory_.net_id(player.pawn, id)) {
                    for (const auto& source : point_sources) if (source.id==decision.target && source.point_id==decision.point_id) {
                        armed_ = decision; armed_config_ = settings->config; armed_hitbox_=source.ref;
                        armed_ms_ = now; armed_target_ = player.pawn; armed_target_id_ = id.raw;
                        break;
                    }
                }
                break;
            }
        } else {
            aim_wrote_view = true;
            base_angles = decision.angles;
        }
    } else if (decision.returning) {
        aim_wrote_view = true;
        base_angles = decision.angles;
    }
    if (aim_wrote_view || recoil_step.should_apply) {
        const aim::Angles combined{base_angles.pitch + recoil_step.delta.pitch,
                                   aim::normalize_degrees(base_angles.yaw + recoil_step.delta.yaw)};
        aim::Angles written{};
        if (set_angles(pose, combined, &written)) {
            if (recoil_wanted || recoil_step.reset_needed) {
                const aim::Angles base_no_recoil{base_angles.pitch - recoil_step.prev_applied.pitch,
                                                 aim::normalize_degrees(base_angles.yaw - recoil_step.prev_applied.yaw)};
                recoil_.commit(written, base_no_recoil, pose.frame.minimum_pitch, pose.frame.maximum_pitch);
                const aim::Angles app = recoil_.applied();
                publish_camera_recoil_offset(read_main_yio(pose.identity.self), app.pitch, app.yaw, recoil_.has_applied());
            }
        } else if (aim_wrote_view) {
            feedback.state = aim::State::InvalidFrame;
            feedback.reason = "Изменение углов не подтверждено";
        }
    }
    report(std::move(feedback));
}

bool AimRuntime::solve_silent_spread(const Pose& saved, aim::Angles initial, const esp::Vec3* target_point,
                                     uintptr_t boe, uintptr_t parameters, aim::Angles& solved) const {
    // Exact Nuar sub_2582234 / sub_25838C8 / sub_2583AE0: predict next-shot spread ray on a copied
    // WeaponContext seeded by trigger::hit_random_state(command_tick_) and solve for target_dir.
    // When target_point == nullptr (standalone no_spread, sub_257DDD4(v203, 0, 1)), compute target_dir
    // by calling ahl.hsht with AccuracyContext (+0x40, 8 bytes) zeroed (exact sub_2583AE0 a3=1).
    if (!apply_shot_ || !fill_rays_ || !command_tick_ || !boe || !parameters) {
        if (dbg_tick(5, 1000)) LOGI("dbg: solve: missing apply=%d fill=%d tick=%u boe=%p params=%p", int(bool(apply_shot_)), int(bool(fill_rays_)), unsigned(command_tick_), reinterpret_cast<void*>(boe), reinterpret_cast<void*>(parameters));
        return false;
    }
    std::string param_cls;
    if (!memory_.class_name(parameters, param_cls)
        || (param_cls != "GunParameters" && param_cls != "GunWithScopeParameters")) {
        if (dbg_tick(6, 1000)) LOGI("dbg: solve: params class '%s' not accepted", param_cls.c_str());
        return false;
    }

    alignas(8) std::array<uint8_t, build::kCtx_Size> base_ctx{};
    if (!memory_.read_bytes(boe + 48, base_ctx.data(), base_ctx.size())) return false;
    shot_probe::PredictGuard predict_guard;   // our own hsht / hotl calls are not the real shot
    // When the game runs uyb.hotl (Navigation / Accuracy / RecoilContext update) between this prediction and the shot, the
    // copy is one tick stale; in the air AccuracyAdditive lerps fast, so the predicted spread was visibly off. Advance it.
    const bool advanced = shot_probe::advance_copy(base_ctx.data(), boe + 48);
    const uint32_t seed = trigger::hit_random_state(command_tick_);
    std::memcpy(base_ctx.data() + build::kCtx_HitRandom, &seed, sizeof seed);
    apply_shot_(base_ctx.data(), true, nullptr);
    for (uint32_t i = 0; i < 8; ++i) {
        float v = 0.0f;
        std::memcpy(&v, base_ctx.data() + build::kCtx_Recoil + 4 * i, sizeof v);
        if (!std::isfinite(v)) return false;
    }
    uint32_t state = 0;
    std::memcpy(&state, base_ctx.data() + build::kCtx_HitRandom, sizeof state);
    if (!state) return false;

    struct RayData { float o[3], d[3]; };
    auto sample_ray = [&](bool zero_accuracy, esp::Vec3& ray_dir) -> bool {
        alignas(8) std::array<uint8_t, build::kCtx_Size> ctx = base_ctx;
        if (zero_accuracy) std::memset(ctx.data() + build::kCtx_AccuracyContext, 0, 8);
        RayData rays[16]{};
        RaySpan span{rays, 1};
        fill_rays_(reinterpret_cast<void*>(parameters), &span, ctx.data(), nullptr);
        if (span.ptr != rays || span.length != 1) return false;
        const auto& r = rays[0];
        for (float v : {r.o[0], r.o[1], r.o[2], r.d[0], r.d[1], r.d[2]}) if (!std::isfinite(v)) return false;
        const float len2 = r.d[0] * r.d[0] + r.d[1] * r.d[1] + r.d[2] * r.d[2];
        if (!(len2 >= 0.998f && len2 <= 1.002f)) return false;
        ray_dir = {r.d[0], r.d[1], r.d[2]};
        return true;
    };

    esp::Vec3 target_dir{};
    if (target_point) {
        target_dir = {target_point->x - saved.eye.x, target_point->y - saved.eye.y, target_point->z - saved.eye.z};
    } else if (!sample_ray(true, target_dir)) {
        target_dir = saved.frame.rows[2];
    }
    if (!aim::normalize_direction(target_dir)) return false;

    // The spread offset of ahl.hsht lives in the camera frame, but the live Transform that hsht reads is only synchronised by the game
    // later in the frame: writing candidate view angles and re-sampling returns the SAME ray for every candidate (Jacobian = 0, the solver
    // gives up and the shot stays unchanged). So the ray is sampled once at the current pose and rotated analytically to each candidate.
    esp::Vec3 ray0{};
    if (!sample_ray(false, ray0) || !aim::normalize_direction(ray0)) {
        if (dbg_tick(8, 1000)) LOGI("dbg: solve: base ray sample failed");
        return false;
    }
    const auto& rows = saved.frame.rows;   // camera right/up/forward, then parent (body without yaw) right/up/forward
    const esp::Vec3 local{aim::dot(rows[0], ray0), aim::dot(rows[1], ray0), aim::dot(rows[2], ray0)};
    auto eval = [&](aim::Angles candidate, aim::Angles& actual, esp::Vec3& ray_dir) -> bool {
        if (!std::isfinite(candidate.pitch) || !std::isfinite(candidate.yaw)) return false;
        actual.pitch = std::clamp(candidate.pitch, saved.frame.minimum_pitch, saved.frame.maximum_pitch);
        actual.yaw = aim::normalize_degrees(candidate.yaw);
        const float yaw = actual.yaw / 57.296f, pitch = actual.pitch / 57.296f;
        const esp::Vec3 pr = rows[3], pu = rows[4], pf = rows[5];
        const esp::Vec3 body_right{pr.x * std::cos(yaw) - pf.x * std::sin(yaw), pr.y * std::cos(yaw) - pf.y * std::sin(yaw), pr.z * std::cos(yaw) - pf.z * std::sin(yaw)};
        const esp::Vec3 body_fwd{pr.x * std::sin(yaw) + pf.x * std::cos(yaw), pr.y * std::sin(yaw) + pf.y * std::cos(yaw), pr.z * std::sin(yaw) + pf.z * std::cos(yaw)};
        const esp::Vec3 cam_up{pu.x * std::cos(pitch) + body_fwd.x * std::sin(pitch), pu.y * std::cos(pitch) + body_fwd.y * std::sin(pitch), pu.z * std::cos(pitch) + body_fwd.z * std::sin(pitch)};
        const esp::Vec3 cam_fwd{-pu.x * std::sin(pitch) + body_fwd.x * std::cos(pitch), -pu.y * std::sin(pitch) + body_fwd.y * std::cos(pitch), -pu.z * std::sin(pitch) + body_fwd.z * std::cos(pitch)};
        ray_dir = {body_right.x * local.x + cam_up.x * local.y + cam_fwd.x * local.z,
                   body_right.y * local.x + cam_up.y * local.y + cam_fwd.y * local.z,
                   body_right.z * local.x + cam_up.z * local.y + cam_fwd.z * local.z};
        return aim::normalize_direction(ray_dir);
    };
    if (dbg_tick(9, 1000)) {
        aim::Angles a{}; esp::Vec3 rr{};
        const bool ok = eval(saved.frame.current, a, rr);
        LOGI("dbg: solve: analytic eval at current pose ok=%d err_deg=%.4f local=(%.4f,%.4f,%.4f)", int(ok),
             std::acos(std::clamp(aim::dot(rr, ray0), -1.f, 1.f)) * 57.296f, local.x, local.y, local.z);
    }

    aim::SpreadSolution out{};
    const bool ok = aim::solve_spread(initial, target_dir, saved.frame.minimum_pitch, saved.frame.maximum_pitch, eval, out);
    if (!ok && dbg_tick(7, 1000)) LOGI("dbg: solve_spread no solution (target_dir=%.3f,%.3f,%.3f)", target_dir.x, target_dir.y, target_dir.z);
    if (!ok) return false;
    solved = out.angles;
    float predicted_acc[3]{};
    std::memcpy(predicted_acc, base_ctx.data() + build::kCtx_AccuracyContext, sizeof predicted_acc);
    shot_probe::set_expected(target_dir, predicted_acc);
    if (dbg_tick(11, 1000)) LOGI("dbg: solve: advanced=%d acc=(%.4f,%.4f,%.4f) jump=%d", int(advanced), predicted_acc[0], predicted_acc[1], predicted_acc[2], int(base_ctx[0x21]));
    return true;
}

void AimRuntime::capture(uintptr_t simulation, const std::function<void()>& original) {
    const uint64_t now = now_ms();
    // Shot probe: the client shot (ahl.hsht) happens outside this capture, after Silent restored the view. Tell the probe who
    // the local player is, whether No Spread is on and which HitTransform first person shoots from; it fixes the real ray.
    {
        uintptr_t p = 0, boe = 0, hit_now = 0;
        net::NetObject obj;
        if (identity_.self && memory_.read_ptr(identity_.self + build::kAim_SystemPawn, p) && p && memory_.net_object(p, obj))
            if (const auto* c = obj.find("ojc")) boe = c->obj;
        if (boe && memory_.read_ptr(boe + 48 + 0x18, hit_now) && hit_now && !shot_probe::third_person()) { fp_hit_boe_ = boe; fp_hit_ = hit_now; }
        const auto s = std::atomic_load(&settings_);
        const bool ns = s && s->config.no_spread && s->config.unavailable_setting.empty();
        shot_probe::set_local(identity_.raw_id, boe ? boe + 48 : 0, fp_hit_boe_ == boe ? fp_hit_ : 0, ns);
        shot_probe::begin_capture(boe ? boe + 48 : 0);
    }
    struct ProbeEnd { ~ProbeEnd() { shot_probe::end_capture(); } } probe_end;
    const auto settings = std::atomic_load(&settings_);
    uintptr_t pawn = 0, camera = 0, body = 0;
    Pose saved;
    net::NetId target;
    net::NetObject target_object;
    uint16_t target_health = 0;
    uintptr_t own_pawn = 0, current_weapon = 0, own_boe = 0, weapon_params = 0;

    auto read_local_weapon = [&](bool require_armed_weapon, bool check_scoped) -> bool {
        net::NetObject object;
        uint8_t weapon_id = 0;
        if (!memory_.read_ptr(identity_.self + build::kAim_SystemPawn, own_pawn)
            || !memory_.net_object(own_pawn, object)) return false;
        const auto* container = object.find("ojc");
        const auto* vitals = object.find("efo");
        uint16_t health = 0;
        uint8_t scoped = 0;
        if (!container || !memory_.read_ptr(container->obj + build::kBoe_CurrentWeapon, current_weapon)) return false;
        own_boe = container->obj;
        weapon_params = 0;
        memory_.read_ptr(current_weapon + 96, weapon_params);
        if (!memory_.read_u8(current_weapon + build::kLhp_WeaponId, weapon_id) || !weapon_id) return false;
        if (require_armed_weapon && weapon_id != armed_config_.weapon_id) return false;
        if (!require_armed_weapon && settings && settings->config.weapon_id && weapon_id != settings->config.weapon_id) return false;
        if (!vitals || !memory_.read_u16(vitals->obj + 0x10, health) || health == 0 || health > 10000) return false;
        if (check_scoped && settings && settings->config.scoped_only) {
            if (!memory_.read_u8(container->obj + PlayerReader::kBoeAimState, scoped) || scoped != PlayerReader::kStateInScope)
                return false;
        }
        return true;
    };

    auto make_scope_api = [&](const Pose& base_pose) -> aim::ScopeApi {
        return aim::ScopeApi{
            [&, base_pose] { return identity_current(base_pose.identity); },
            [&, base_pose](aim::Angles& value) {
                Pose current;
                if (!read_pose(base_pose.identity.self, current) || !(current.identity == base_pose.identity)) return false;
                value = current.frame.current;
                return true;
            },
            [&, base_pose](aim::Angles value) { return set_angles(base_pose, value); },
            [&, base_pose](aim::Angles value) {
                uintptr_t still_pawn = 0, rotation_state = 0;
                uint8_t bytes[32];
                if (!identity_current(base_pose.identity)
                    || !memory_.read_ptr(simulation + build::kAim_SystemPawn, still_pawn) || still_pawn != base_pose.identity.pawn
                    || !memory_.read_ptr(simulation + build::kFlt_RotationState, rotation_state)
                    || !memory_.read_bytes(rotation_state + 0x10, bytes, sizeof bytes)) return false;
                value.pitch = std::clamp(value.pitch, base_pose.frame.minimum_pitch, base_pose.frame.maximum_pitch);
                value.yaw = aim::normalize_degrees(value.yaw);
                set_simulation_(reinterpret_cast<void*>(simulation), value, nullptr);
                return true;
            },
        };
    };

    // Standalone No Spread (Nuar sub_257DDD4(v203, 0, 1)): works during real fire even when Aim is off, non-Silent, or no Silent target is armed.
    auto try_standalone_no_spread = [&]() -> bool {
        if (settings && settings->config.no_spread && dbg_tick(2, 500))
            LOGI("dbg: nospread gate inside=%d unavail='%s' fresh_cfg=%d fire_known=%d firing=%d input=%d fire_age=%lld cmd_tick=%u self=%p apply_shot=%d fill_rays=%d",
                 int(inside_capture_), settings->config.unavailable_setting.c_str(), int(now >= settings->timestamp_ms && now - settings->timestamp_ms <= 250),
                 int(fire_known_), int(firing_), int(input_allowed_), (long long)(now - fire_ms_), unsigned(command_tick_),
                 reinterpret_cast<void*>(identity_.self), int(bool(apply_shot_)), int(bool(fill_rays_)));
        if (inside_capture_ || !settings || !settings->config.no_spread || !settings->config.unavailable_setting.empty()
            || now < settings->timestamp_ms || now - settings->timestamp_ms > 250
            || !fire_known_ || !firing_ || !input_allowed_ || now < fire_ms_ || now - fire_ms_ > 150
            || !command_tick_ || !identity_.self
            || !memory_.read_ptr(simulation + build::kAim_SystemPawn, pawn) || pawn != identity_.pawn
            || !memory_.read_ptr(simulation + build::kFlt_CameraTransform, camera) || camera != identity_.camera
            || !memory_.read_ptr(simulation + build::kFlt_BodyTransform, body) || body != identity_.body
            || !read_local_weapon(false, false) || !own_boe || !weapon_params
            || !read_pose(identity_.self, saved)) {
            return false;
        }
        inside_capture_ = true;
        struct Guard { bool& active; ~Guard() { active = false; } } guard{inside_capture_};
        aim::Angles spread_angles{};
        if (!solve_silent_spread(saved, saved.frame.current, nullptr, own_boe, weapon_params, spread_angles)) {
            if (dbg_tick(3, 500)) LOGI("dbg: nospread solve FAILED");
            return false;
        }
        if (dbg_tick(4, 500)) LOGI("dbg: nospread OK cur=(%.3f,%.3f) solved=(%.3f,%.3f)", saved.frame.current.pitch, saved.frame.current.yaw, spread_angles.pitch, spread_angles.yaw);
        const aim::ScopeApi access = make_scope_api(saved);
        aim::capture_silently(access, spread_angles, original);
        return true;
    };

    // The trigger bot writes xws.Attack in this same hook (hk_aim_capture -> TriggerUnity::prepare), AFTER
    // observe_command() sampled the command. Re-read the live command so a trigger shot counts as firing;
    // otherwise Silent with "on fire" skips the trigger's shot and the bullet goes to the crosshair.
    if (command_ptr_ && fire_known_ && !firing_) {
        std::string cmd_cls;
        uint8_t attack = 0;
        if (memory_.class_name(command_ptr_, cmd_cls) && cmd_cls == "rbq"
            && memory_.read_u8(command_ptr_ + build::kXws_Attack, attack) && attack == 1) {
            firing_ = true;
        }
    }
    const auto same_weapon = [&] { return read_local_weapon(true, true); };
    if (inside_capture_ || !armed_ms_ || now < armed_ms_ || now-armed_ms_ > 100
        || !settings || !settings->config.enabled || settings->config.mode != 2
        || !aim::same_control_settings(settings->config,armed_config_)
        || !fire_known_ || !input_allowed_ || now < fire_ms_ || now-fire_ms_ > 150
        || (settings->config.on_fire && !firing_)
        || !settings->config.unavailable_setting.empty() || now < settings->timestamp_ms || now-settings->timestamp_ms > 250
        || !memory_.read_ptr(simulation + build::kAim_SystemPawn, pawn) || pawn != identity_.pawn
        || !memory_.read_ptr(simulation + build::kFlt_CameraTransform, camera) || camera != identity_.camera
        || !memory_.read_ptr(simulation + build::kFlt_BodyTransform, body) || body != identity_.body
        || !memory_.net_id(armed_target_, target) || !target.consistent() || target.raw != armed_target_id_
        || !same_weapon() || !read_pose(identity_.self, saved)) {
        if (!try_standalone_no_spread()) original();
        return;
    }
    // The target may have moved since on_local. A point on its old surface can
    // already be outside the collider, even though its identity is unchanged.
    // Refresh that collider's selected sample and solve again from the current
    // pose; apply the same area and visibility rules used by target selection.
    esp::Vec3 fresh_point;
    if (!memory_.net_object(armed_target_,target_object) || target_object.id.raw!=armed_target_id_) {
        if (!try_standalone_no_spread()) original();
        return;
    }
    bool have_point = false;
    if (armed_.backtrack_offset > 0 && settings->config.backtrack) {
        have_point = backtrack_tracker_.find_record(
            generation_, now, armed_.target, armed_.point_id, armed_.backtrack_offset,
            {true, aim::BacktrackConfig::kMaxRecords, aim::BacktrackConfig::kMaxAgeMs}, fresh_point);
    }
    if (!have_point) {
        if (!hitbox::refresh_point(memory_,target_object,hitboxes_,armed_hitbox_,armed_.point_id,
                saved.eye,saved.frame.rows[2],settings->config.hitbox_center,settings->config.multipoint_percent,fresh_point)) {
            if (!try_standalone_no_spread()) original();
            return;
        }
        // No motion filter here: refresh_point is the collider's position in this very simulation tick,
        // which is exactly where the shot is evaluated. Filtering it only adds lag on moving targets.
    }
    const auto* vitals=target_object.find("efo");
    const auto* protection=target_object.find("whi");
    uint8_t protected_flag=0;
    const bool protection_known=protection && memory_.read_u8(protection->obj+build::kUmw_Untouchable,protected_flag)
        && protected_flag<=1;
    if (!vitals || !memory_.read_u16(vitals->obj+0x10,target_health) || target_health>10000) {
        if (!try_standalone_no_spread()) original();
        return;
    }
    const auto smoke=settings->config.through_smoke ? SmokeService{} : find_smoke_service(memory_,saved.identity.pawn);
    const bool smoke_blocked=smoke.kind==SmokeService::VolumeQuery
        && smoke_linecast_(reinterpret_cast<void*>(smoke.object),saved.eye,fresh_point,nullptr);
    bool on_screen=false;
    if (settings->config.area==1) {
        esp::Vec3 projected;
        float width=0,height=0;
        void* native_camera=api_.main_camera_native();
        on_screen=native_camera && api_.screen_size(width,height) && api_.world_to_screen(native_camera,fresh_point,projected)
            && projected.z>0 && projected.x>=0 && projected.x<=width && projected.y>=0 && projected.y<=height;
    }
    const BlockedFn blocked=[&](const esp::Vec3& a,const esp::Vec3& b) { return api_.linecast_blocked(a,b); };
    const bool direct_visible=point_visible(saved.eye,fresh_point,blocked);
    bool visible=direct_visible;
    float falloff=1.0f;
    bool wall_pen_known=direct_visible;
    const bool need_ballistics=settings->config.through_walls || settings->config.min_damage>0.0f;
    const WeaponBallistics ballistics=need_ballistics
        ? read_weapon_ballistics(memory_,unity_base_,weapon_params)
        : WeaponBallistics{};
    const esp::Vec3 delta{fresh_point.x-saved.eye.x,fresh_point.y-saved.eye.y,fresh_point.z-saved.eye.z};
    const float distance=std::sqrt(aim::dot(delta,delta));
    if (!direct_visible) {
        if (!settings->config.through_walls) {
            visible=false;
        } else if (game::penetration_ready() && ballistics.valid && std::isfinite(distance) && distance>0.000001f) {
            const esp::Vec3 dir{delta.x/distance,delta.y/distance,delta.z/distance};
            pen::TraceResult pen_res{};
            if (game::trace_penetration_to_point(saved.eye,dir,distance,ballistics.range,
                    float(ballistics.dmg.penetration_power),pen_res)
                && pen_res.reached && pen_res.falloff>0.0f) {
                visible=true;
                falloff=pen_res.falloff;
                wall_pen_known=true;
            } else {
                if (!try_standalone_no_spread()) original();
                return;
            }
        } else {
            visible=true;
            wall_pen_known=false;
        }
    }
    bool damage_known=false;
    float expected_dmg=0.0f;
    if (settings->config.min_damage>0.0f && wall_pen_known) {
        uint16_t target_armor=0;
        uint8_t target_helmet=0;
        if (memory_.read_u16(vitals->obj+0x16,target_armor) && memory_.read_u8(vitals->obj+0x1C,target_helmet)) {
            damage_known=eval_weapon_damage(ballistics,unity_base_,armed_hitbox_.bone,target_armor,target_helmet!=0,
                distance,falloff,expected_dmg);
        }
    }
    aim::Frame frame;
    frame.eye=saved.eye; frame.pose=saved.frame;
    const aim::Candidate candidate{armed_.target,fresh_point,target_health,true,visible,on_screen,
        protection_known,protected_flag!=0,smoke.kind!=SmokeService::Unavailable,smoke_blocked,armed_.point_id,
        damage_known,expected_dmg,direct_visible};
    aim::TargetSolution solution;
    const auto latest=std::atomic_load(&settings_);
    const uint64_t commit=now_ms();
    if (!aim::solve_candidate(settings->config,frame,candidate,solution)
        || !latest || !aim::same_control_settings(latest->config,settings->config)
        || commit<armed_ms_ || commit-armed_ms_>100 || commit<latest->timestamp_ms || commit-latest->timestamp_ms>250
        || commit<fire_ms_ || commit-fire_ms_>150 || !identity_current(saved.identity)) {
        if (!try_standalone_no_spread()) original();
        return;
    }
    inside_capture_ = true;
    // Keep the target armed for every simulation tick until the next on_local (100 ms cap): with several
    // ticks per rendered frame the shot often lands on the 2nd tick, which previously had no Silent at all.
    // Each capture re-reads and re-validates the target point, so reusing the arm is safe.
    struct Reset {
        bool& active;
        ~Reset() { active = false; }
    } reset{inside_capture_};
    aim::Angles capture_angles = solution.angles;
    if (settings->config.no_spread && own_boe && weapon_params) {
        aim::Angles spread_angles{};
        if (solve_silent_spread(saved, solution.angles, &fresh_point, own_boe, weapon_params, spread_angles)) {
            capture_angles = spread_angles;
        }
    }
    const aim::ScopeApi access = make_scope_api(saved);
    if (!aim::capture_silently(access, capture_angles, original)) {
        const auto previous = feedback();
        AimFeedback error = previous ? *previous : AimFeedback{};
        error.timestamp_ms = now_ms(); error.state = aim::State::InvalidFrame;
        error.reason = "Ошибка применения или восстановления Silent";
        report(std::move(error));
    }
}

}  // namespace game
