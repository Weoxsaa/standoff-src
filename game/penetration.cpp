
// ================================================================================
// Оригинал опубликован в @imguisource_bot
// TG: ImGui Source - @ImGui_Source_FIXNEY
// TG: shit src 🧨 - @il2cpp_src
// ================================================================================

#include "game/penetration.h"

#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>
#include <string>
#include <shadowhook.h>
#include "build_config.h"
#include "game/net_world.h"
#include "game/player_reader.h"
#include "game/third_person_native.h"
#include "game/unity_api.h"
#include "platform/log.h"
#include "platform/module.h"

namespace game {
namespace {

struct UnityRay {
    esp::Vec3 origin;
    esp::Vec3 direction;
};
static_assert(sizeof(UnityRay) == 24);

// Unboxed Axlebolt.Standoff.Gameplay.Features.Weaponry.HitCasting.CastResult (dump.cs minus 0x10 header).
struct NativeCastResult {
    int32_t surface_type;     // +0x00 (kgt)
    third_native::Hit hit;    // +0x04 (44 bytes)
    uint8_t was_hit;          // +0x30
    uint8_t pad[3];           // +0x31
    int32_t stage;            // +0x34 (tgd: 0=InitialCast, 1=PostCast, 2=ReverseCast)
    float thickness;          // +0x38
};
static_assert(sizeof(NativeCastResult) == 0x3C);
static_assert(offsetof(NativeCastResult, hit) == 0x04);
static_assert(offsetof(NativeCastResult, was_hit) == 0x30);
static_assert(offsetof(NativeCastResult, stage) == 0x34);
static_assert(offsetof(NativeCastResult, thickness) == 0x38);

using InstallFn = void (*)(void*, void*, const void*);
using CasterCtorFn = void (*)(void*, const UnityRay*, float, void*, const void*);
using CasterCastFn = NativeCastResult (*)(void*, int32_t, const void*);
using PenEvalFn = float (*)(void*, int32_t, float, const void*);

InstallFn g_orig_install = nullptr;
CasterCtorFn g_caster_ctor = nullptr;
CasterCastFn g_caster_cast = nullptr;
PenEvalFn g_pen_eval = nullptr;

std::atomic<bool> g_bodies_ready{false};
std::atomic<uintptr_t> g_pen_config{0};
std::atomic<bool> g_wallbang_enabled{false};
std::mutex g_wallbang_mu;
WallbangSnapshot g_wallbang_snap{};
uint64_t g_last_probe_ms = 0;

bool check_prologue(uintptr_t base, uint64_t rva) {
    uint8_t cur[16];
    for (const auto& p : build::kPrologues) {
        if (p.rva == rva) {
            return platform::read_bytes(base + rva, cur, 16) && std::memcmp(cur, p.bytes, 16) == 0;
        }
    }
    return false;
}

bool valid_pen_config(uintptr_t ptr) {
    if (!ptr) return false;
    net::NetReader mem(platform::read_bytes);
    std::string cls;
    return mem.class_name(ptr, cls) && cls == "PenetrationConfiguration";
}

void hk_penetration_install(void* self, void* container_builder, const void* mi) {
    if (g_orig_install) g_orig_install(self, container_builder, mi);
    const uintptr_t ptr = reinterpret_cast<uintptr_t>(self);
    if (valid_pen_config(ptr)) {
        g_pen_config.store(ptr, std::memory_order_release);
    }
}

uintptr_t live_pen_config() {
    if (!g_bodies_ready.load(std::memory_order_acquire)) return 0;
    const uintptr_t ptr = g_pen_config.load(std::memory_order_acquire);
    if (!ptr || !valid_pen_config(ptr)) return 0;
    return ptr;
}

pen::CastSample to_sample(const NativeCastResult& r) {
    pen::CastSample s{};
    s.surface_type = r.surface_type;
    s.point = r.hit.point;
    s.distance = r.hit.distance;
    s.collider = r.hit.collider;
    s.was_hit = r.was_hit != 0;
    s.stage = r.stage;
    s.thickness = r.thickness;
    return s;
}

void publish_wallbang(const WallbangSnapshot& snap) {
    std::lock_guard<std::mutex> lock(g_wallbang_mu);
    g_wallbang_snap = snap;
}

}  // namespace

void install_penetration(uintptr_t unity_base) {
    if (!unity_base) return;
    if (!check_prologue(unity_base, build::kHookPenetrationInstall)
        || !check_prologue(unity_base, build::kSurfaceCaster_Ctor)
        || !check_prologue(unity_base, build::kSurfaceCaster_Cast)
        || !check_prologue(unity_base, build::kPenetration_Eval)) {
        LOGW("penetration: prologue mismatch, wall penetration disabled");
        return;
    }
    g_caster_ctor = reinterpret_cast<CasterCtorFn>(unity_base + build::kSurfaceCaster_Ctor);
    g_caster_cast = reinterpret_cast<CasterCastFn>(unity_base + build::kSurfaceCaster_Cast);
    g_pen_eval = reinterpret_cast<PenEvalFn>(unity_base + build::kPenetration_Eval);
    void* stub = shadowhook_hook_func_addr(
        reinterpret_cast<void*>(unity_base + build::kHookPenetrationInstall),
        reinterpret_cast<void*>(hk_penetration_install),
        reinterpret_cast<void**>(&g_orig_install));
    if (!stub) {
        LOGW("penetration: hook PenetrationConfiguration::Install failed: %s",
             shadowhook_to_errmsg(shadowhook_get_errno()));
        return;
    }
    g_bodies_ready.store(true, std::memory_order_release);
    LOGI("penetration: hooked PenetrationConfiguration::Install=%p", stub);
}

bool penetration_ready() {
    return live_pen_config() != 0;
}

bool trace_penetration_to_point(esp::Vec3 origin, esp::Vec3 dir, float target_dist, float max_range,
                                float initial_power, pen::TraceResult& out) {
    out = {};
    const uintptr_t cfg = live_pen_config();
    if (!cfg) return false;
    alignas(8) std::array<uint8_t, 0x70> caster{};
    UnityRay ray{origin, dir};
    g_caster_ctor(caster.data(), &ray, max_range, reinterpret_cast<void*>(cfg), nullptr);
    auto cast_fn = [&](pen::CastSample& s) -> bool {
        const NativeCastResult r = g_caster_cast(caster.data(), pen::kLayerWalls, nullptr);
        s = to_sample(r);
        return true;
    };
    auto eval_fn = [&](int32_t surface_type, float thickness) -> float {
        return g_pen_eval(reinterpret_cast<void*>(cfg), surface_type, thickness, nullptr);
    };
    return pen::trace_to_point(origin, dir, target_dist, max_range, initial_power, cast_fn, eval_fn, out);
}

bool trace_penetration_ray(esp::Vec3 origin, esp::Vec3 dir, float max_range, float initial_power,
                           const std::function<pen::HitKind(int32_t collider, int32_t surface_type)>& classify,
                           pen::TraceResult& out) {
    out = {};
    const uintptr_t cfg = live_pen_config();
    if (!cfg || !classify) return false;
    alignas(8) std::array<uint8_t, 0x70> caster{};
    UnityRay ray{origin, dir};
    g_caster_ctor(caster.data(), &ray, max_range, reinterpret_cast<void*>(cfg), nullptr);
    auto cast_fn = [&](pen::CastSample& s) -> bool {
        const NativeCastResult r = g_caster_cast(caster.data(), pen::kLayerHitAndWalls, nullptr);
        s = to_sample(r);
        return true;
    };
    auto eval_fn = [&](int32_t surface_type, float thickness) -> float {
        return g_pen_eval(reinterpret_cast<void*>(cfg), surface_type, thickness, nullptr);
    };
    return pen::trace_ray_for_target(origin, dir, max_range, initial_power, cast_fn, classify, eval_fn, out);
}

void set_wallbang_enabled(bool enabled) {
    g_wallbang_enabled.store(enabled, std::memory_order_relaxed);
    if (!enabled) publish_wallbang({});
}

void tick_wallbang_indicator(uintptr_t unity_base, uintptr_t apr, UnityApi& api,
                             const PlayerReader& reader, uint64_t now_ms) {
    if (!g_wallbang_enabled.load(std::memory_order_relaxed)) return;
    // Exact Nuar throttle (named.c:2619453: v6 - v7 >= 0x64 = 100 ms).
    if (g_last_probe_ms && now_ms >= g_last_probe_ms && now_ms - g_last_probe_ms < 100) return;
    g_last_probe_ms = now_ms;

    const uintptr_t cfg = live_pen_config();
    if (!cfg || !unity_base || !apr) {
        publish_wallbang({});
        return;
    }
    net::NetReader mem(platform::read_bytes);
    uintptr_t world = 0, pawn = 0, camera = 0, cam_native = 0, local_boe = 0;
    if (!mem.read_ptr(apr + build::kAim_SystemWorld, world) || world != reader.world()
        || !mem.read_ptr(apr + build::kAim_SystemPawn, pawn) || !pawn
        || !mem.read_ptr(apr + build::kApr_CameraTransform, camera)
        || !mem.read_ptr(camera + build::kUnityObject_CachedPtr, cam_native) || !cam_native) {
        publish_wallbang({});
        return;
    }
    for (const auto& p : reader.players()) {
        if (p.is_local && p.pawn == pawn) {
            if (!p.has_hp || p.hp == 0) {
                publish_wallbang({});
                return;
            }
            local_boe = p.boe;
            break;
        }
    }
    uintptr_t weapon = 0, parameters = 0, klass = 0, mi = 0, damage = 0;
    uint64_t dist_fn = 0;
    int32_t power = 0;
    std::string cls;
    if (!local_boe || !mem.read_ptr(local_boe + build::kBoe_CurrentWeapon, weapon) || !weapon
        || !mem.read_ptr(weapon + 96, parameters) || !parameters
        || !mem.read_ptr(parameters, klass)
        || !mem.read_u64(klass + 408 + 130 * 16, dist_fn) || dist_fn != unity_base + build::kThirdGunDistance
        || !mem.read_ptr(klass + 408 + 130 * 16 + 8, mi)
        || !mem.read_ptr(parameters + build::kGun_Damage, damage) || !damage
        || !mem.class_name(damage, cls) || cls != "WeaponDamage"
        || !mem.read_i32(damage + build::kDmg_Penetration, power) || power < 1) {
        publish_wallbang({});
        return;
    }
    const float range = reinterpret_cast<float (*)(void*, const void*)>(dist_fn)(
        reinterpret_cast<void*>(parameters), reinterpret_cast<void*>(mi));
    esp::Vec3 eye{};
    if (!std::isfinite(range) || range <= 0.0f || range > 10000.0f || !api.transform_position(camera, eye)) {
        publish_wallbang({});
        return;
    }
    struct Q { float x, y, z, w; } q{};
    reinterpret_cast<void (*)(void*, Q*, const void*)>(unity_base + build::kTransform_get_rotation_Injected)(
        reinterpret_cast<void*>(cam_native), &q, nullptr);
    for (float v : {q.x, q.y, q.z, q.w}) if (!std::isfinite(v)) { publish_wallbang({}); return; }
    esp::Vec3 dir{2.0f * (q.x * q.z + q.y * q.w),
                  2.0f * (q.y * q.z - q.x * q.w),
                  1.0f - 2.0f * (q.x * q.x + q.y * q.y)};
    const float len = std::sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
    if (!std::isfinite(len) || len < 0.5f || len > 1.5f) {
        publish_wallbang({});
        return;
    }
    dir = {dir.x / len, dir.y / len, dir.z / len};

    alignas(8) std::array<uint8_t, 0x70> caster{};
    UnityRay ray{eye, dir};
    g_caster_ctor(caster.data(), &ray, range, reinterpret_cast<void*>(cfg), nullptr);
    auto cast_fn = [&](pen::CastSample& s) -> bool {
        const NativeCastResult r = g_caster_cast(caster.data(), pen::kLayerWalls, nullptr);
        s = to_sample(r);
        return true;
    };
    auto eval_fn = [&](int32_t surface_type, float thickness) -> float {
        return g_pen_eval(reinterpret_cast<void*>(cfg), surface_type, thickness, nullptr);
    };
    pen::WallbangProbe probe{};
    if (!pen::probe_first_wall(eye, dir, range, float(power), cast_fn, eval_fn, probe)) {
        publish_wallbang({});
        return;
    }
    publish_wallbang({now_ms, static_cast<uint8_t>(probe.status), probe.falloff, probe.thickness, probe.surface_type});
}

WallbangSnapshot read_wallbang_snapshot(uint64_t now_ms) {
    WallbangSnapshot snap{};
    {
        std::lock_guard<std::mutex> lock(g_wallbang_mu);
        snap = g_wallbang_snap;
    }
    if (!snap.stamp_ms || now_ms < snap.stamp_ms || now_ms - snap.stamp_ms > 500) return {};
    return snap;
}

}  // namespace game
