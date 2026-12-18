
// ================================================================================
// -----------------[ TELEGRAM SOURCE ]-----------------
// * BOT:     t.me/imguisource_bot
// * CHANNEL: t.me/ImGui_Source_FIXNEY (ImGui Source)
// * CH 2:    t.me/il2cpp_src (shit src 🧨)
// -----------------------------------------------------
// ================================================================================

#include "movement.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <ctime>

#include <shadowhook.h>

#include "../build_config.h"
#include "../platform/log.h"
#include "../platform/module.h"

namespace game {
namespace {

using AirFn = void (*)(void* self, float* velocity, void* command, const void* method, float dt);
using JumpFn = void (*)(void* self, void* command, float* velocity, const void* method, float exec0, float dt);
using GetTransform = void* (*)(void*, const void*);
using GetRotation = void (*)(void*, movement::Quat*, const void*);
using ManagedTransformFn = void* (*)(void*, const void*);
using GetParentCompFn = void* (*)(void*, void*, uint8_t, const void*);
using GetPosManagedFn = movement::Vec3 (*)(void*, const void*);
using GetRotManagedFn = movement::Quat (*)(void*, const void*);
using GetScaleManagedFn = movement::Vec3 (*)(void*, const void*);
using IsChildOfFn = uint8_t (*)(void*, void*, const void*);
using CCGetFloatFn = float (*)(void*, const void*);
using CCGetVec3Fn = movement::Vec3 (*)(void*, const void*);
using CurveEvalFn = float (*)(void*, float, const void*);
using FastAllocStrFn = void* (*)(int32_t, const void*);
using TypeGetTypeFn = void* (*)(void*, uint8_t, uint8_t, const void*);
using ArrayCreateFn = void* (*)(void*, int32_t, const void*);
using ArrayClearFn = void (*)(void*, int32_t, int32_t, const void*);
using GCHandleAllocFn = uintptr_t (*)(void*, const void*);
using FindByIdFn = void* (*)(int32_t, const void*);
using RaycastNonAllocFn = int32_t (*)(movement::Vec3, movement::Vec3, void*, float, int32_t, int32_t, const void*);
using OverlapSphereNonAllocFn = int32_t (*)(movement::Vec3, float, void*, int32_t, int32_t, const void*);
using OverlapCapsuleNonAllocFn = int32_t (*)(movement::Vec3, movement::Vec3, float, void*, int32_t, int32_t, const void*);

struct ManagedHit {
    movement::Vec3 point{}, normal{};
    uint32_t face = 0;
    float distance = 0.0f;
    float uv[2]{};
    int32_t collider_id = 0;
};
static_assert(sizeof(ManagedHit) == 44 && offsetof(ManagedHit, collider_id) == 40);

AirFn orig_air = nullptr;
JumpFn orig_jump = nullptr;
void* stub_air = nullptr;
void* stub_jump = nullptr;
GetTransform get_transform = nullptr;
GetRotation get_rotation = nullptr;

struct EdgePhysicsApi {
    bool ready = false;
    bool cache_attempted = false;
    uintptr_t base = 0;
    ManagedTransformFn comp_transform = nullptr;
    GetParentCompFn comp_in_parent = nullptr;
    GetPosManagedFn tr_pos = nullptr;
    GetRotManagedFn tr_rot = nullptr;
    GetScaleManagedFn tr_scale = nullptr;
    IsChildOfFn tr_is_child = nullptr;
    CCGetFloatFn cc_radius = nullptr, cc_height = nullptr, cc_step = nullptr, cc_skin = nullptr, cc_slope = nullptr;
    CCGetVec3Fn cc_center = nullptr;
    CurveEvalFn curve_eval = nullptr;
    FastAllocStrFn str_alloc = nullptr;
    TypeGetTypeFn type_get = nullptr;
    ArrayCreateFn arr_create = nullptr;
    ArrayClearFn arr_clear = nullptr;
    GCHandleAllocFn gc_alloc = nullptr;
    FindByIdFn find_by_id = nullptr;
    RaycastNonAllocFn raycast_na = nullptr;
    OverlapSphereNonAllocFn overlap_sphere_na = nullptr;
    OverlapCapsuleNonAllocFn overlap_capsule_na = nullptr;

    void* bindings_type = nullptr;
    void* hit_array = nullptr;
    void* col_array = nullptr;
    uintptr_t h_type = 0, h_hits = 0, h_cols = 0;
} g_edge_api;

std::atomic<uint64_t> g_mask{0};
std::atomic<uint64_t> g_auto_stop_bits{0};
std::atomic<uintptr_t> g_command{0};
std::atomic<uint32_t> g_tick{0};
std::atomic<int32_t> g_prediction_depth{0};
std::atomic<float> g_user_move_x{0.0f}, g_user_move_y{0.0f};
std::atomic<bool> g_user_move_valid{false};
std::atomic<bool> g_user_attack{false};
std::atomic<uint32_t> g_last_fast_stop_tick{0xFFFFFFFFu};
std::atomic<uint32_t> g_air_calls{0}, g_air_applied{0}, g_jump_calls{0}, g_jump_applied{0};
std::atomic<uint32_t> g_edge_applied{0}, g_fast_stop_applied{0}, g_auto_stop_applied{0};
std::atomic<bool> g_air_diag_logged{false};

std::atomic<uint64_t> g_aim_report_ms{0}, g_trig_report_ms{0};
std::atomic<bool> g_aim_has_target{false}, g_aim_firing{false}, g_aim_ready{false};
std::atomic<bool> g_trig_has_target{false}, g_trig_firing{false}, g_trig_ready{false};
uint64_t g_combat_target_since_ms = 0, g_combat_last_shot_ms = 0;
bool g_combat_prev_target = false;

uint64_t now_ms_mono() {
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return uint64_t(ts.tv_sec) * 1000ull + uint64_t(ts.tv_nsec) / 1000000ull;
}

uint64_t pack_auto_stop(const movement::AutoStopConfig& c) {
    uint64_t bits = 0;
    if (c.enabled) bits |= 1ull << 0;
    if (c.on_target) bits |= 1ull << 1;
    bits |= uint64_t(std::clamp(c.mode, 0, 1)) << 2;
    if (c.on_shot) bits |= 1ull << 4;
    if (c.lead) bits |= 1ull << 5;
    if (c.jump) bits |= 1ull << 6;
    if (c.between) bits |= 1ull << 7;
    if (c.crouch) bits |= 1ull << 8;
    const float r = std::isfinite(c.react_ms) ? std::clamp(c.react_ms, 0.0f, 1000.0f) : 0.0f;
    bits |= uint64_t(uint32_t(std::round(r))) << 16;
    return bits;
}

movement::AutoStopConfig unpack_auto_stop(uint64_t bits) {
    movement::AutoStopConfig c;
    c.enabled = (bits & (1ull << 0)) != 0;
    c.on_target = (bits & (1ull << 1)) != 0;
    c.mode = int((bits >> 2) & 3ull);
    c.on_shot = (bits & (1ull << 4)) != 0;
    c.lead = (bits & (1ull << 5)) != 0;
    c.jump = (bits & (1ull << 6)) != 0;
    c.between = (bits & (1ull << 7)) != 0;
    c.crouch = (bits & (1ull << 8)) != 0;
    c.react_ms = float(uint32_t((bits >> 16) & 0xFFFFull));
    return c;
}

bool plausible(uint64_t p) { return p >= 0x100000000ull && (p & 7) == 0 && p < 0x0000800000000000ull; }
template <class T> bool rd(uintptr_t a, T& v) { return platform::read_bytes(a, &v, sizeof v); }
bool ptr_at(uintptr_t a, uintptr_t& out) { uint64_t v = 0; if (!platform::read_u64(a, v) || !plausible(v)) return false; out = uintptr_t(v); return true; }

bool check_prologue(uintptr_t base, uint64_t rva) {
    uint8_t cur[16];
    for (const auto& p : build::kPrologues) {
        if (p.rva == rva) return platform::read_bytes(base + rva, cur, 16) && std::memcmp(cur, p.bytes, 16) == 0;
    }
    return false;
}

bool is_local_command(uintptr_t command) {
    if (g_prediction_depth.load(std::memory_order_relaxed) > 0) return false;
    if (!command || command != g_command.load(std::memory_order_relaxed)) return false;
    uint32_t tick = 0;
    if (!rd(command + build::kXws_Tick, tick)) return false;
    // Pooled xws commands observed in kjn.bvdw may still hold 0 or an older tick from prior pool
    // reuse before NetCode stamps the executing tick; command pointer match + non-decreasing tick
    // + prediction-depth guard ensures every live local tick is accepted immediately without lag.
    const uint32_t observed = g_tick.load(std::memory_order_relaxed);
    return observed == 0 || int32_t(tick - observed) >= 0;
}

struct Bni {
    uintptr_t self = 0, state = 0, params = 0, trigger = 0, controller = 0;
    uint8_t grounded = 0, airborne = 0, trigger_flag = 0;
    float gravity = 0, jump_height = 0, air_acceleration = 0, air_speed = 0;
};

bool read_bni(uintptr_t self, Bni& b, bool need_air_params) {
    b.self = self;
    if (!ptr_at(self + build::kBni_State, b.state) || !ptr_at(self + build::kBni_Params, b.params)) return false;
    if (!rd(b.state + build::kBniState_Grounded, b.grounded) || !rd(b.state + build::kBniState_Airborne, b.airborne)) return false;
    if (b.grounded > 1 || b.airborne > 1) return false;
    if (need_air_params) {
        return ptr_at(self + build::kBni_Controller, b.controller) && rd(b.params + build::kPtp_AirAcceleration, b.air_acceleration) && rd(b.params + build::kPtp_AirSpeed, b.air_speed);
    }
    if (!ptr_at(self + build::kBni_Trigger, b.trigger) || !rd(b.trigger + build::kBniTrigger_Flag, b.trigger_flag)) return false;
    return ptr_at(self + build::kBni_Controller, b.controller) && rd(b.params + build::kPtp_G, b.gravity) && rd(b.params + build::kPtp_JumpHeight, b.jump_height);
}

bool body_rotation(uintptr_t controller, movement::Quat& q) {
    if (!get_transform || !get_rotation || !plausible(controller)) return false;
    uintptr_t ctrl_native = 0;
    if (!ptr_at(controller + build::kUnityObject_CachedPtr, ctrl_native)) return false;
    void* managed_transform = get_transform(reinterpret_cast<void*>(controller), nullptr);
    const uintptr_t tr_addr = reinterpret_cast<uintptr_t>(managed_transform);
    if (!plausible(tr_addr)) return false;
    uintptr_t tr_native = 0;
    if (!ptr_at(tr_addr + build::kUnityObject_CachedPtr, tr_native)) return false;
    q = {};
    get_rotation(reinterpret_cast<void*>(tr_native), &q, nullptr);
    return movement::pure_yaw(q);
}

bool eval_curve(uintptr_t curve_ptr, float t, float& out) {
    if (!g_edge_api.curve_eval || !plausible(curve_ptr) || !std::isfinite(t)) return false;
    uintptr_t native = 0;
    if (!ptr_at(curve_ptr + build::kUnityObject_CachedPtr, native)) return false;
    out = g_edge_api.curve_eval(reinterpret_cast<void*>(curve_ptr), t, nullptr);
    return std::isfinite(out);
}

void* make_il2cpp_string(const char* ascii) {
    if (!g_edge_api.str_alloc || !ascii) return nullptr;
    const size_t n = std::strlen(ascii);
    void* str = g_edge_api.str_alloc(int32_t(n), nullptr);
    if (!plausible(reinterpret_cast<uintptr_t>(str))) return nullptr;
    auto* chars = reinterpret_cast<uint16_t*>(reinterpret_cast<uintptr_t>(str) + 20);
    for (size_t i = 0; i < n; ++i) chars[i] = static_cast<uint8_t>(ascii[i]);
    return str;
}

bool ensure_edge_cache() {
    if (!g_edge_api.ready) return false;
    if (g_edge_api.hit_array && g_edge_api.col_array && g_edge_api.bindings_type) return true;
    if (g_edge_api.cache_attempted) return false;
    g_edge_api.cache_attempted = true;

    static constexpr const char* kHitType = "UnityEngine.RaycastHit, UnityEngine.PhysicsModule";
    static constexpr const char* kColType = "UnityEngine.Collider, UnityEngine.PhysicsModule";
    static constexpr const char* kBindType = "Axlebolt.Standoff.Gameplay.Player.PlayerBindings, Axlebolt.Standoff.Gameplay.Player";

    void* s_bind = make_il2cpp_string(kBindType);
    void* s_hit = make_il2cpp_string(kHitType);
    void* s_col = make_il2cpp_string(kColType);
    if (!s_bind || !s_hit || !s_col) return false;

    void* t_bind = g_edge_api.type_get(s_bind, 0, 0, nullptr);
    void* t_hit = g_edge_api.type_get(s_hit, 0, 0, nullptr);
    void* t_col = g_edge_api.type_get(s_col, 0, 0, nullptr);
    if (!plausible(reinterpret_cast<uintptr_t>(t_bind)) || !plausible(reinterpret_cast<uintptr_t>(t_hit)) || !plausible(reinterpret_cast<uintptr_t>(t_col)))
        return false;

    void* a_hit = g_edge_api.arr_create(t_hit, 64, nullptr);
    void* a_col = g_edge_api.arr_create(t_col, 64, nullptr);
    if (!plausible(reinterpret_cast<uintptr_t>(a_hit)) || !plausible(reinterpret_cast<uintptr_t>(a_col))) return false;

    g_edge_api.h_type = g_edge_api.gc_alloc(t_bind, nullptr);
    g_edge_api.h_hits = g_edge_api.gc_alloc(a_hit, nullptr);
    g_edge_api.h_cols = g_edge_api.gc_alloc(a_col, nullptr);
    if (!g_edge_api.h_type || !g_edge_api.h_hits || !g_edge_api.h_cols) return false;

    g_edge_api.bindings_type = t_bind;
    g_edge_api.hit_array = a_hit;
    g_edge_api.col_array = a_col;
    return true;
}

bool same_or_child_transform(void* hit_col_or_tr, void* root_tr, bool already_transform) {
    if (!hit_col_or_tr || !plausible(reinterpret_cast<uintptr_t>(hit_col_or_tr))) return false;
    uintptr_t native = 0;
    if (!ptr_at(reinterpret_cast<uintptr_t>(hit_col_or_tr) + build::kUnityObject_CachedPtr, native)) return false;
    void* tr = already_transform ? hit_col_or_tr : g_edge_api.comp_transform(hit_col_or_tr, nullptr);
    if (!plausible(reinterpret_cast<uintptr_t>(tr))) return false;
    uintptr_t tr_nat = 0;
    if (!ptr_at(reinterpret_cast<uintptr_t>(tr) + build::kUnityObject_CachedPtr, tr_nat)) return false;
    return tr == root_tr || g_edge_api.tr_is_child(tr, root_tr, nullptr) != 0;
}

struct ProbeCtx {
    void* root_tr = nullptr;
};

bool probe_overlap_sphere(void* vctx, movement::Vec3 center, float radius, bool& clear) {
    clear = false;
    auto* ctx = static_cast<ProbeCtx*>(vctx);
    const int32_t mask = static_cast<int32_t>(build::kThirdCollisionMask);
    const int32_t n = g_edge_api.overlap_sphere_na(center, radius, g_edge_api.col_array, mask, build::kQueryTriggersIgnore, nullptr);
    if (n < 0 || n >= 64) {
        g_edge_api.arr_clear(g_edge_api.col_array, 0, 64, nullptr);
        return false;
    }
    bool all_self = true;
    auto** cols = reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(g_edge_api.col_array) + 0x20);
    for (int32_t i = 0; i < n; ++i) {
        if (!cols[i] || !same_or_child_transform(cols[i], ctx->root_tr, false)) {
            all_self = false;
            if (!cols[i]) { g_edge_api.arr_clear(g_edge_api.col_array, 0, 64, nullptr); return false; }
        }
    }
    g_edge_api.arr_clear(g_edge_api.col_array, 0, 64, nullptr);
    clear = all_self;
    return true;
}

bool probe_overlap_capsule(void* vctx, movement::Vec3 p0, movement::Vec3 p1, float radius, bool& clear) {
    clear = false;
    auto* ctx = static_cast<ProbeCtx*>(vctx);
    const int32_t mask = static_cast<int32_t>(build::kThirdCollisionMask);
    const int32_t n = g_edge_api.overlap_capsule_na(p0, p1, radius, g_edge_api.col_array, mask, build::kQueryTriggersIgnore, nullptr);
    if (n < 0 || n >= 64) {
        g_edge_api.arr_clear(g_edge_api.col_array, 0, 64, nullptr);
        return false;
    }
    bool all_self = true;
    auto** cols = reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(g_edge_api.col_array) + 0x20);
    for (int32_t i = 0; i < n; ++i) {
        if (!cols[i] || !same_or_child_transform(cols[i], ctx->root_tr, false)) {
            all_self = false;
            if (!cols[i]) { g_edge_api.arr_clear(g_edge_api.col_array, 0, 64, nullptr); return false; }
        }
    }
    g_edge_api.arr_clear(g_edge_api.col_array, 0, 64, nullptr);
    clear = all_self;
    return true;
}

bool probe_raycast_down(void* vctx, movement::Vec3 origin, float distance, movement::SurfaceHit& out) {
    out = {};
    auto* ctx = static_cast<ProbeCtx*>(vctx);
    const int32_t mask = static_cast<int32_t>(build::kThirdCollisionMask);
    const int32_t n = g_edge_api.raycast_na(origin, {0.0f, -1.0f, 0.0f}, g_edge_api.hit_array, distance, mask, build::kQueryTriggersIgnore, nullptr);
    if (n < 0 || n >= 64) return false;
    auto* hits = reinterpret_cast<ManagedHit*>(reinterpret_cast<uintptr_t>(g_edge_api.hit_array) + 0x20);
    float best_d = distance + 0.01f;
    for (int32_t i = 0; i < n; ++i) {
        const ManagedHit& h = hits[i];
        if (!h.collider_id) return false;
        void* col = g_edge_api.find_by_id(h.collider_id, nullptr);
        if (!plausible(reinterpret_cast<uintptr_t>(col))) return false;
        if (same_or_child_transform(col, ctx->root_tr, false)) continue;
        if (!std::isfinite(h.distance) || h.distance < 0.0f || h.distance > distance + 0.01f) return false;
        if (!std::isfinite(h.point.x) || !std::isfinite(h.point.y) || !std::isfinite(h.point.z)) return false;
        if (!std::isfinite(h.normal.x) || !std::isfinite(h.normal.y) || !std::isfinite(h.normal.z)) return false;
        if (h.distance < best_d) {
            best_d = h.distance;
            out.point = h.point;
            out.normal = h.normal;
            out.distance = h.distance;
            out.valid = true;
        }
    }
    return true;
}

bool read_move_params(const Bni& b, uintptr_t cmd, movement::MoveParams& mp, bool& crouching) {
    uint8_t crouch_byte = 0;
    if (!rd(cmd + build::kXws_Crouch, crouch_byte)) return false;
    crouching = (crouch_byte != 0) || (b.trigger_flag != 0);
    float base_spd = 0.0f, move_mult = 0.0f, walk_mult = 0.0f;
    if (!rd(b.state + build::kBniState_BaseSpeed, base_spd) || !rd(b.state + build::kBniState_MoveMult, move_mult)
        || !rd(b.state + build::kBniState_WalkMult, walk_mult)) return false;
    if (!rd(b.params + build::kPtp_StopDecel, mp.stop_decel) || !rd(b.params + build::kPtp_CounterDecel, mp.counter_decel)
        || !rd(b.params + build::kPtp_AirAcceleration, mp.air_accel) || !rd(b.params + build::kPtp_CrouchSpeed, mp.crouch_speed))
        return false;
    mp.move_speed = base_spd * move_mult;
    mp.walk_mult = walk_mult;
    mp.grounded = (b.grounded == 1);
    mp.airborne = (b.airborne == 1);
    mp.crouching = crouching;
    return true;
}

bool try_edge_jump(const Bni& b, const movement::JumpState& s, const float* velocity) {
    if (!velocity || !ensure_edge_cache() || !movement::has_move_input(s)) return false;
    if (!std::isfinite(velocity[0]) || !std::isfinite(velocity[1]) || !std::isfinite(velocity[2])) return false;

    void* cc = reinterpret_cast<void*>(b.controller);
    uintptr_t cc_nat = 0;
    if (!ptr_at(b.controller + build::kUnityObject_CachedPtr, cc_nat)) return false;

    void* tr = g_edge_api.comp_transform(cc, nullptr);
    void* bindings = g_edge_api.comp_in_parent(cc, g_edge_api.bindings_type, 0, nullptr);
    if (!plausible(reinterpret_cast<uintptr_t>(tr)) || !plausible(reinterpret_cast<uintptr_t>(bindings))) return false;
    uintptr_t bind_nat = 0;
    if (!ptr_at(reinterpret_cast<uintptr_t>(bindings) + build::kUnityObject_CachedPtr, bind_nat)) return false;
    void* root_tr = g_edge_api.comp_transform(bindings, nullptr);
    if (!plausible(reinterpret_cast<uintptr_t>(root_tr)) || (tr != root_tr && g_edge_api.tr_is_child(tr, root_tr, nullptr) == 0))
        return false;

    movement::CapsuleParams c{};
    c.rot = g_edge_api.tr_rot(tr, nullptr);
    c.scale = g_edge_api.tr_scale(tr, nullptr);
    c.pos = g_edge_api.tr_pos(tr, nullptr);
    c.center = g_edge_api.cc_center(cc, nullptr);
    c.radius = g_edge_api.cc_radius(cc, nullptr);
    c.skin_width = g_edge_api.cc_skin(cc, nullptr);
    c.step_offset = g_edge_api.cc_step(cc, nullptr);
    c.height = g_edge_api.cc_height(cc, nullptr);
    c.slope_limit = g_edge_api.cc_slope(cc, nullptr);
    if (!movement::capsule_params_valid(c)) return false;

    movement::PredictStepParams p{};
    float hit_start = 0, hit_end = 0, hit_dur = 0, hit_factor = 0, land_param = 0, land_timer = 0;
    if (!rd(b.state + build::kBniState_BaseSpeed, p.base_speed)
        || !rd(b.state + build::kBniState_SpeedMult, p.speed_mult)
        || !rd(b.state + build::kBniState_MoveMult, p.move_mult)
        || !rd(b.state + build::kBniState_WalkMult, p.walk_mult)
        || !rd(b.state + build::kBniState_HitStart, hit_start)
        || !rd(b.state + build::kBniState_HitEnd, hit_end)
        || !rd(b.state + build::kBniState_HitDur, hit_dur)
        || !rd(b.state + build::kBniState_HitFactor, hit_factor)
        || !rd(b.state + build::kBniState_LandParam, land_param)
        || !rd(b.state + build::kBniState_LandTimer, land_timer)
        || !rd(b.params + build::kPtp_StopDecel, p.stop_decel)
        || !rd(b.params + build::kPtp_CounterDecel, p.counter_decel)
        || !rd(b.params + build::kPtp_BunnyMaxSpeed, p.bunny_max_speed))
        return false;

    uintptr_t c_land = 0, c_land_dur = 0, c_land_mult = 0, c_hit = 0;
    if (!ptr_at(b.params + build::kPtp_LandDelay, c_land)
        || !ptr_at(b.params + build::kPtp_LandDelayDur, c_land_dur)
        || !ptr_at(b.params + build::kPtp_LandDelayMult, c_land_mult)
        || !ptr_at(b.params + build::kPtp_HitDelay, c_hit))
        return false;

    float hit_scale = 1.0f;
    const float hit_el = std::fmax(hit_end - hit_start, 0.0f);
    if (hit_dur > 0.0f && hit_el < hit_dur) {
        float hv = 0.0f;
        if (!eval_curve(c_hit, hit_el / hit_dur, hv)) return false;
        hit_scale = 1.0f - (hit_factor * hv);
    }
    auto eval_land = [&](float param_t, float timer_t, float& out_scale) -> bool {
        float l_mult = 0, l_dur = 0;
        if (!eval_curve(c_land_mult, param_t, l_mult) || !eval_curve(c_land_dur, param_t, l_dur)) return false;
        float l_scale = 1.0f;
        if (timer_t < l_dur) {
            if (l_dur <= 0.0f) return false;
            float lv = 0.0f;
            if (!eval_curve(c_land, timer_t / l_dur, lv)) return false;
            l_scale = 1.0f - (l_mult * lv);
        }
        if (!std::isfinite(l_scale) || l_scale < 0.0f || hit_scale < 0.0f) return false;
        out_scale = std::min(l_scale, hit_scale);
        return std::isfinite(out_scale);
    };
    if (!eval_land(land_param, land_timer + s.dt, p.ground_delay_scale)) return false;
    if (!eval_land(s.dt, land_timer, p.air_delay_scale)) return false;

    ProbeCtx ctx{root_tr};
    movement::PhysicsProbe probe{};
    probe.ctx = &ctx;
    probe.overlap_sphere = probe_overlap_sphere;
    probe.raycast_down = probe_raycast_down;
    probe.overlap_capsule = probe_overlap_capsule;
    return movement::edge_jump_should_trigger(c, p, s, velocity[0], velocity[2], probe);
}

std::atomic<void (*)(uintptr_t)> g_command_edit_cb{nullptr};
void notify_command_edit(uintptr_t command) {
    if (auto cb = g_command_edit_cb.load(std::memory_order_relaxed)) cb(command);
}

void hk_air(void* self, float* velocity, void* command, const void* method, float dt) {
    const uint64_t mask = g_mask.load(std::memory_order_relaxed);
    if (movement::air_strafe_on(mask) && is_local_command(uintptr_t(command))) {
        g_air_calls.fetch_add(1, std::memory_order_relaxed);
        const uintptr_t cmd = uintptr_t(command);
        Bni b;
        float move[2], vel[3];
        const bool bni_ok = read_bni(uintptr_t(self), b, true);
        if (bni_ok && b.grounded == 0 && velocity
            && rd(cmd + build::kXws_Move, move)
            && platform::read_bytes(uintptr_t(velocity), vel, sizeof vel)
            && std::isfinite(vel[0]) && std::isfinite(vel[1]) && std::isfinite(vel[2])) {
            const float in_len = std::hypot(move[0], move[1]);
            movement::Quat q;
            float out[2];
            if (in_len >= 0.0001f && body_rotation(b.controller, q)) {
                // Full unit wish direction immediately on any stick deflection; only modify command->Move
                // (never direct velocity) so NetCode/server prediction stays 100% in sync with zero rubberband.
                const float nx = move[0] / in_len;
                const float ny = move[1] / in_len;
                float bx = 0, bz = 0;
                movement::to_body_frame(q, vel[0], vel[2], bx, bz);
                if (movement::air_strafe(nx, ny, bx, bz, b.air_acceleration, b.air_speed, dt, movement::strength_of(mask), out)) {
                    std::memcpy(reinterpret_cast<void*>(cmd + build::kXws_Move), out, sizeof out);
                    if (g_air_applied.fetch_add(1, std::memory_order_relaxed) == 0) {
                        LOGI("movement: air strafe first applied: input (%.2f, %.2f) -> (%.2f, %.2f), speed=%.2f cap=%.2f accel=%.1f",
                             move[0], move[1], out[0], out[1], std::hypot(vel[0], vel[2]), b.air_speed, b.air_acceleration);
                    }
                }
            } else if (in_len >= 0.0001f && !g_air_diag_logged.exchange(true, std::memory_order_relaxed)) {
                LOGW("movement: air strafe skipped: body_rotation failed (controller=0x%llx q=%.3f,%.3f,%.3f,%.3f)",
                     static_cast<unsigned long long>(b.controller), q.x, q.y, q.z, q.w);
            }
        } else if (!bni_ok && !g_air_diag_logged.exchange(true, std::memory_order_relaxed)) {
            LOGW("movement: air strafe skipped: read_bni failed (self=%p)", self);
        }
    }
    if (is_local_command(uintptr_t(command))) notify_command_edit(uintptr_t(command));
    orig_air(self, velocity, command, method, dt);
}

void hk_jump(void* self, void* command, float* velocity, const void* method, float exec0, float dt) {
    const uint64_t mask = g_mask.load(std::memory_order_relaxed);
    if ((mask & (movement::kBitAutoJump | movement::kBitEdgeJump)) && is_local_command(uintptr_t(command))) {
        g_jump_calls.fetch_add(1, std::memory_order_relaxed);
        const uintptr_t cmd = uintptr_t(command);
        Bni b;
        movement::JumpState s;
        uint8_t crouch = 0, jump = 0;
        float move[2];
        if (read_bni(uintptr_t(self), b, false) && rd(cmd + build::kXws_Crouch, crouch) && rd(cmd + build::kXws_Jump, jump) && rd(cmd + build::kXws_Move, move)) {
            s.grounded = b.grounded == 1; s.airborne = b.airborne == 1;
            s.jump_pressed = jump != 0; s.crouch_pressed = crouch != 0; s.trigger_flag = b.trigger_flag != 0;
            s.dt = dt; s.gravity = b.gravity; s.jump_height = b.jump_height; s.move_x = move[0]; s.move_y = move[1];
            if (movement::jump_ready(s)) {
                if (mask & movement::kBitAutoJump) {
                    const uint8_t press = 1;
                    std::memcpy(reinterpret_cast<void*>(cmd + build::kXws_Jump), &press, 1);
                    if (g_jump_applied.fetch_add(1, std::memory_order_relaxed) == 0) LOGI("movement: auto jump first applied");
                } else if ((mask & movement::kBitEdgeJump) && try_edge_jump(b, s, velocity)) {
                    const uint8_t press = 1;
                    std::memcpy(reinterpret_cast<void*>(cmd + build::kXws_Jump), &press, 1);
                    if (g_edge_applied.fetch_add(1, std::memory_order_relaxed) == 0) LOGI("movement: edge jump first applied");
                }
            }
        }
    }
    orig_jump(self, command, velocity, method, exec0, dt);

    const uint64_t stop_bits = g_auto_stop_bits.load(std::memory_order_relaxed);
    const movement::AutoStopConfig stop_cfg = unpack_auto_stop(stop_bits);
    if (((mask & movement::kBitFastStop) || stop_cfg.enabled) && is_local_command(uintptr_t(command))
        && g_user_move_valid.load(std::memory_order_relaxed)) {
        const float uix = g_user_move_x.load(std::memory_order_relaxed);
        const float uiy = g_user_move_y.load(std::memory_order_relaxed);
        const float user_mag = std::hypot(uix, uiy);
        uint32_t tick = 0;
        const uintptr_t cmd = uintptr_t(command);
        if (rd(cmd + build::kXws_Tick, tick) && g_last_fast_stop_tick.load(std::memory_order_relaxed) != tick && velocity) {
            const uint64_t now = now_ms_mono();
            const uint64_t aim_ms = g_aim_report_ms.load(std::memory_order_relaxed);
            const uint64_t trig_ms = g_trig_report_ms.load(std::memory_order_relaxed);
            const bool aim_fresh = aim_ms != 0 && now >= aim_ms && (now - aim_ms) <= 250;
            const bool trig_fresh = trig_ms != 0 && now >= trig_ms && (now - trig_ms) <= 250;

            movement::AutoStopCombatState combat{};
            combat.now_ms = now;
            combat.has_target = (aim_fresh && g_aim_has_target.load(std::memory_order_relaxed))
                             || (trig_fresh && g_trig_has_target.load(std::memory_order_relaxed));
            if (combat.has_target) {
                if (!g_combat_prev_target) g_combat_target_since_ms = now;
            } else {
                g_combat_target_since_ms = 0;
            }
            g_combat_prev_target = combat.has_target;
            combat.target_since_ms = g_combat_target_since_ms;
            combat.firing = g_user_attack.load(std::memory_order_relaxed)
                         || (aim_fresh && g_aim_firing.load(std::memory_order_relaxed))
                         || (trig_fresh && g_trig_firing.load(std::memory_order_relaxed));
            combat.weapon_ready = (aim_fresh && g_aim_ready.load(std::memory_order_relaxed))
                               || (trig_fresh && g_trig_ready.load(std::memory_order_relaxed));
            if (combat.firing) g_combat_last_shot_ms = now;
            combat.last_shot_ms = g_combat_last_shot_ms;

            Bni b;
            float move[2], vel[3];
            movement::MoveParams mp{};
            bool crouching = false;
            movement::Quat q;
            if (read_bni(uintptr_t(self), b, false) && read_move_params(b, cmd, mp, crouching)
                && rd(cmd + build::kXws_Move, move)
                && platform::read_bytes(uintptr_t(velocity), vel, sizeof vel)
                && std::isfinite(vel[0]) && std::isfinite(vel[1]) && std::isfinite(vel[2])
                && body_rotation(b.controller, q)) {
                float bx = 0.0f, bz = 0.0f;
                movement::to_body_frame(q, vel[0], vel[2], bx, bz);
                const movement::AutoStopDecision dec = movement::auto_stop_solve(
                    stop_cfg, combat, mp, bx, bz, move[0], move[1], dt,
                    (mask & movement::kBitFastStop) != 0, user_mag);
                if (dec.active) {
                    if (dec.set_crouch) {
                        const uint8_t crouch_one = 1;
                        std::memcpy(reinterpret_cast<void*>(cmd + build::kXws_Crouch), &crouch_one, 1);
                    }
                    if (dec.modify_move) {
                        const float out[2]{dec.move_x, dec.move_y};
                        std::memcpy(reinterpret_cast<void*>(cmd + build::kXws_Move), out, sizeof out);
                    }
                    if (dec.modify_move || dec.set_crouch) {
                        g_last_fast_stop_tick.store(tick, std::memory_order_relaxed);
                        if (stop_cfg.enabled && dec.active) {
                            if (g_auto_stop_applied.fetch_add(1, std::memory_order_relaxed) == 0) {
                                LOGI("movement: auto stop first applied: vel (%.2f, %.2f) -> target %.2f crouch=%d",
                                     bx, bz, dec.target_speed, dec.set_crouch ? 1 : 0);
                            }
                        } else if (g_fast_stop_applied.fetch_add(1, std::memory_order_relaxed) == 0) {
                            LOGI("movement: fast stop first applied: vel (%.2f, %.2f) -> move (%.3f, %.3f)",
                                 bx, bz, dec.move_x, dec.move_y);
                        }
                    }
                }
            }
        }
    }
    if (is_local_command(uintptr_t(command))) notify_command_edit(uintptr_t(command));
}

void init_edge_api(uintptr_t base) {
    g_edge_api = {};
    g_edge_api.base = base;
    const uint64_t rvas[] = {
        build::kUnity_Component_GetTransform, build::kUnity_Component_GetComponentInParent,
        build::kUnity_Transform_GetPosition, build::kUnity_Transform_GetRotation,
        build::kUnity_Transform_GetLossyScale, build::kUnity_Transform_IsChildOf,
        build::kUnity_Type_GetType, build::kUnity_Array_CreateInstance, build::kUnity_Array_Clear,
        build::kString_FastAllocate, build::kAntiHandleAlloc, build::kUnity_Object_FindById,
        build::kAnimationCurve_Evaluate,
        build::kUnity_CC_GetRadius, build::kUnity_CC_GetHeight, build::kUnity_CC_GetCenter,
        build::kUnity_CC_GetStepOffset, build::kUnity_CC_GetSkinWidth, build::kUnity_CC_GetSlopeLimit,
        build::kUnity_Physics_RaycastNonAlloc, build::kUnity_Physics_OverlapSphereNonAlloc, build::kUnity_Physics_OverlapCapsuleNonAlloc,
    };
    for (uint64_t r : rvas) {
        if (!check_prologue(base, r)) {
            LOGW("movement: edge_jump/fast_stop prologue check failed at RVA 0x%llx; edge_jump disabled", static_cast<unsigned long long>(r));
            return;
        }
    }
    g_edge_api.comp_transform = reinterpret_cast<ManagedTransformFn>(base + build::kUnity_Component_GetTransform);
    g_edge_api.comp_in_parent = reinterpret_cast<GetParentCompFn>(base + build::kUnity_Component_GetComponentInParent);
    g_edge_api.tr_pos = reinterpret_cast<GetPosManagedFn>(base + build::kUnity_Transform_GetPosition);
    g_edge_api.tr_rot = reinterpret_cast<GetRotManagedFn>(base + build::kUnity_Transform_GetRotation);
    g_edge_api.tr_scale = reinterpret_cast<GetScaleManagedFn>(base + build::kUnity_Transform_GetLossyScale);
    g_edge_api.tr_is_child = reinterpret_cast<IsChildOfFn>(base + build::kUnity_Transform_IsChildOf);
    g_edge_api.type_get = reinterpret_cast<TypeGetTypeFn>(base + build::kUnity_Type_GetType);
    g_edge_api.arr_create = reinterpret_cast<ArrayCreateFn>(base + build::kUnity_Array_CreateInstance);
    g_edge_api.arr_clear = reinterpret_cast<ArrayClearFn>(base + build::kUnity_Array_Clear);
    g_edge_api.str_alloc = reinterpret_cast<FastAllocStrFn>(base + build::kString_FastAllocate);
    g_edge_api.gc_alloc = reinterpret_cast<GCHandleAllocFn>(base + build::kAntiHandleAlloc);
    g_edge_api.find_by_id = reinterpret_cast<FindByIdFn>(base + build::kUnity_Object_FindById);
    g_edge_api.curve_eval = reinterpret_cast<CurveEvalFn>(base + build::kAnimationCurve_Evaluate);
    g_edge_api.cc_radius = reinterpret_cast<CCGetFloatFn>(base + build::kUnity_CC_GetRadius);
    g_edge_api.cc_height = reinterpret_cast<CCGetFloatFn>(base + build::kUnity_CC_GetHeight);
    g_edge_api.cc_center = reinterpret_cast<CCGetVec3Fn>(base + build::kUnity_CC_GetCenter);
    g_edge_api.cc_step = reinterpret_cast<CCGetFloatFn>(base + build::kUnity_CC_GetStepOffset);
    g_edge_api.cc_skin = reinterpret_cast<CCGetFloatFn>(base + build::kUnity_CC_GetSkinWidth);
    g_edge_api.cc_slope = reinterpret_cast<CCGetFloatFn>(base + build::kUnity_CC_GetSlopeLimit);
    g_edge_api.raycast_na = reinterpret_cast<RaycastNonAllocFn>(base + build::kUnity_Physics_RaycastNonAlloc);
    g_edge_api.overlap_sphere_na = reinterpret_cast<OverlapSphereNonAllocFn>(base + build::kUnity_Physics_OverlapSphereNonAlloc);
    g_edge_api.overlap_capsule_na = reinterpret_cast<OverlapCapsuleNonAllocFn>(base + build::kUnity_Physics_OverlapCapsuleNonAlloc);
    g_edge_api.ready = true;
}

}  // namespace

bool install_movement(uintptr_t base) {
    if (!base) return false;
    if (stub_air || stub_jump) return true;
    get_transform = reinterpret_cast<GetTransform>(base + build::kUnity_Component_GetTransform);
    get_rotation = reinterpret_cast<GetRotation>(base + build::kTransform_get_rotation_Injected);
    init_edge_api(base);
    stub_air = shadowhook_hook_func_addr(reinterpret_cast<void*>(base + build::kHookMoveAir), reinterpret_cast<void*>(hk_air), reinterpret_cast<void**>(&orig_air));
    if (!stub_air) { LOGE("movement: bni.baqa hook failed: %s", shadowhook_to_errmsg(shadowhook_get_errno())); return false; }
    stub_jump = shadowhook_hook_func_addr(reinterpret_cast<void*>(base + build::kHookMoveJump), reinterpret_cast<void*>(hk_jump), reinterpret_cast<void**>(&orig_jump));
    if (!stub_jump) {
        LOGE("movement: bni.oaow hook failed: %s", shadowhook_to_errmsg(shadowhook_get_errno()));
        shadowhook_unhook(stub_air); stub_air = nullptr;
        return false;
    }
    LOGI("movement installed: bni.baqa=%p bni.oaow=%p edge_api=%d", stub_air, stub_jump, g_edge_api.ready ? 1 : 0);
    return true;
}

void set_command_edit_callback(void (*cb)(uintptr_t command)) { g_command_edit_cb.store(cb, std::memory_order_relaxed); }
void publish_movement(const movement::Settings& s) { g_mask.store(movement::encode(s), std::memory_order_relaxed); }

void publish_auto_stop(const movement::AutoStopConfig& c) {
    g_auto_stop_bits.store(pack_auto_stop(c), std::memory_order_relaxed);
}

void movement_report_aim(uint64_t now_ms, bool has_target, bool firing, bool weapon_ready) {
    g_aim_has_target.store(has_target, std::memory_order_relaxed);
    g_aim_firing.store(firing, std::memory_order_relaxed);
    g_aim_ready.store(weapon_ready, std::memory_order_relaxed);
    g_aim_report_ms.store(now_ms, std::memory_order_relaxed);
}

void movement_report_trigger(uint64_t now_ms, bool has_target, bool shot_fired, bool weapon_ready) {
    g_trig_has_target.store(has_target, std::memory_order_relaxed);
    g_trig_firing.store(shot_fired, std::memory_order_relaxed);
    g_trig_ready.store(weapon_ready, std::memory_order_relaxed);
    g_trig_report_ms.store(now_ms, std::memory_order_relaxed);
}

void movement_enter_prediction() { g_prediction_depth.fetch_add(1, std::memory_order_relaxed); }
void movement_leave_prediction() { g_prediction_depth.fetch_sub(1, std::memory_order_relaxed); }

void movement_observe_command(uintptr_t command) {
    uint32_t tick = 0;
    if (!plausible(command) || !rd(command + build::kXws_Tick, tick)) {
        g_command.store(0, std::memory_order_relaxed);
        g_user_move_valid.store(false, std::memory_order_relaxed);
        g_user_attack.store(false, std::memory_order_relaxed);
        return;
    }
    float move[2]{};
    const bool mv_ok = rd(command + build::kXws_Move, move) && std::isfinite(move[0]) && std::isfinite(move[1]);
    uint8_t atk = 0;
    const bool atk_ok = rd(command + build::kXws_Attack, atk) && atk <= 1;
    g_user_move_x.store(mv_ok ? move[0] : 0.0f, std::memory_order_relaxed);
    g_user_move_y.store(mv_ok ? move[1] : 0.0f, std::memory_order_relaxed);
    g_user_move_valid.store(mv_ok, std::memory_order_relaxed);
    g_user_attack.store(atk_ok && atk != 0, std::memory_order_relaxed);
    if (g_tick.load(std::memory_order_relaxed) != tick) {
        g_last_fast_stop_tick.store(0xFFFFFFFFu, std::memory_order_relaxed);
    }
    g_tick.store(tick, std::memory_order_relaxed);
    g_command.store(command, std::memory_order_relaxed);
}

MovementStats movement_stats() {
    return {
        g_air_calls.load(std::memory_order_relaxed),
        g_air_applied.load(std::memory_order_relaxed),
        g_jump_calls.load(std::memory_order_relaxed),
        g_jump_applied.load(std::memory_order_relaxed),
        g_edge_applied.load(std::memory_order_relaxed),
        g_fast_stop_applied.load(std::memory_order_relaxed),
        g_auto_stop_applied.load(std::memory_order_relaxed),
    };
}

}  // namespace game
