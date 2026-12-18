
// ================================================================================
// /// ========================================= ///
// /// Bot: @imguisource_bot
// /// ImGui Source: @ImGui_Source_FIXNEY
// /// shit src 🧨: @il2cpp_src
// /// ========================================= ///
// ================================================================================

#include "grenades.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>

#include "build_config.h"
#include "platform/log.h"
#include "platform/module.h"
#include "shadowhook.h"

namespace game {

namespace {

struct BallisticsDataNative {
    esp::Vec3 position;
    esp::Vec3 velocity;
};
static_assert(sizeof(BallisticsDataNative) == 24);

using MrhLateTickFn = void (*)(void* self, const void* method);
using MrhUuslFn = void (*)(void* self, uint32_t weapon_id, bool b1, bool b2,
                           esp::Vec3 pos, esp::Vec3 vel, bool* ref_ok, const void* method);
using TracerDrawArcFn = void (*)(void* comp, const BallisticsDataNative* data, const void* method);
using OnFullPathDrawedFn = void (*)(void* ctrl, void* list_pts, esp::Vec3 end_pos, const void* method);
using CalcStartSetupFn = void (*)(void* ctrl, const BallisticsDataNative* data, const void* method);
using DefaultCalcFn = void (*)(void* ctrl, int ticks, const void* method);
using RendererSetEnabledFn = void (*)(void* renderer, bool enabled, const void* method);
using WorldCurrentTimeFn = float (*)(void* erh_world, const void* method);

std::atomic<uintptr_t> g_unity_base{0};
std::atomic<bool> g_helper_enabled{false};
std::atomic<bool> g_hooks_ready{false};
std::atomic<uintptr_t> g_last_ctrl{0};

void* g_stub_latetick = nullptr;
void* g_stub_uusl = nullptr;
void* g_stub_draw_arc = nullptr;
void* g_stub_full_path = nullptr;

MrhLateTickFn orig_latetick = nullptr;
MrhUuslFn orig_uusl = nullptr;
TracerDrawArcFn orig_draw_arc = nullptr;
OnFullPathDrawedFn orig_full_path = nullptr;

CalcStartSetupFn fn_calc_setup = nullptr;
DefaultCalcFn fn_default_calc = nullptr;
RendererSetEnabledFn fn_renderer_set_enabled = nullptr;
WorldCurrentTimeFn fn_world_time = nullptr;

thread_local bool tl_in_uusl = false;
thread_local uint8_t tl_uusl_weapon = 0;
thread_local esp::Vec3 tl_uusl_pos{};
thread_local bool tl_in_internal_trace = false;

struct PreviewState {
    std::mutex mu;
    uint64_t updated_ms = 0;
    uint8_t weapon_id = 0;
    esp::Vec3 start_pos{};
    std::vector<esp::Vec3> points;
    bool has_endpoint = false;
    esp::Vec3 endpoint{};
};
PreviewState g_preview;

uint64_t mono_ms_now() {
    struct timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return uint64_t(ts.tv_sec) * 1000ull + uint64_t(ts.tv_nsec) / 1000000ull;
}

bool rd_ptr(uintptr_t addr, uintptr_t& out) {
    uint64_t v = 0;
    if (!platform::read_bytes(addr, &v, 8) || !UnityApi::plausible_pointer(v)) return false;
    out = uintptr_t(v);
    return true;
}

template <typename T>
bool rd_val(uintptr_t addr, T& out) {
    return platform::read_bytes(addr, &out, sizeof(T));
}

bool check_prologue(uintptr_t base, uint64_t rva) {
    uint8_t cur[16];
    for (const auto& p : build::kPrologues) {
        if (p.rva == rva) {
            return platform::read_bytes(base + p.rva, cur, 16) && std::memcmp(cur, p.bytes, 16) == 0;
        }
    }
    return false;
}

bool read_list_vec3(uintptr_t list_obj, std::vector<esp::Vec3>& out) {
    out.clear();
    if (!list_obj) return false;
    const net::Layout lay{};
    uintptr_t items = 0;
    int32_t size = 0;
    if (!rd_ptr(list_obj + lay.list_items, items) || !items) return false;
    if (!rd_val(list_obj + lay.list_size, size) || size <= 0 || size > 4096) return false;
    uint64_t arr_len = 0;
    if (!rd_val(items + lay.array_length, arr_len) || uint64_t(size) > arr_len) return false;
    const size_t n = std::min<size_t>(size_t(size), 512);
    out.resize(n);
    if (!platform::read_bytes(items + lay.array_data, out.data(), n * sizeof(esp::Vec3))) {
        out.clear();
        return false;
    }
    for (const auto& v : out) {
        if (!esp::finite_f(v.x) || !esp::finite_f(v.y) || !esp::finite_f(v.z)) {
            out.clear();
            return false;
        }
    }
    return true;
}

void suppress_ctrl_renderers(uintptr_t ctrl) {
    if (!ctrl || !fn_renderer_set_enabled) return;
    uintptr_t r1 = 0, r2 = 0;
    if (rd_ptr(ctrl + build::kTracer_LineRenderer, r1) && r1) {
        fn_renderer_set_enabled(reinterpret_cast<void*>(r1), false, nullptr);
    }
    if (rd_ptr(ctrl + build::kTracer_FinalRenderer, r2) && r2) {
        fn_renderer_set_enabled(reinterpret_cast<void*>(r2), false, nullptr);
    }
}

void publish_preview(uint8_t weapon_id, const esp::Vec3& start_pos, std::vector<esp::Vec3> pts,
                     bool has_end, const esp::Vec3& end_pos) {
    std::lock_guard<std::mutex> lk(g_preview.mu);
    g_preview.updated_ms = mono_ms_now();
    g_preview.weapon_id = weapon_id;
    g_preview.start_pos = start_pos;
    g_preview.points = std::move(pts);
    g_preview.has_endpoint = has_end;
    g_preview.endpoint = end_pos;
}

void hk_mrh_latetick(void* self, const void* method) {
    if (!self || !orig_latetick) return;
    const bool enabled = g_helper_enabled.load(std::memory_order_relaxed);
    if (!enabled) {
        orig_latetick(self, method);
        return;
    }
    auto* p = reinterpret_cast<uint8_t*>(self);
    uint8_t old_ppjz = 0, old_cpjp = 0;
    const bool r1 = platform::read_bytes(uintptr_t(p + build::kMrh_Ppjz), &old_ppjz, 1);
    const bool r2 = platform::read_bytes(uintptr_t(p + build::kMrh_Cpjp), &old_cpjp, 1);
    if (r1 && r2) {
        p[build::kMrh_Ppjz] = 1;
        p[build::kMrh_Cpjp] = 1;
    }
    orig_latetick(self, method);
    if (r1 && r2) {
        p[build::kMrh_Ppjz] = old_ppjz;
        p[build::kMrh_Cpjp] = old_cpjp;
    }
    uintptr_t comp = 0, ctrl = 0;
    if (rd_ptr(uintptr_t(p + build::kMrh_Jcju), comp) && comp) {
        if (rd_ptr(comp + build::kTracerComp_Ctrl, ctrl) && ctrl) {
            g_last_ctrl.store(ctrl, std::memory_order_relaxed);
        }
    }
}

void hk_mrh_uusl(void* self, uint32_t weapon_id, bool b1, bool b2,
                 esp::Vec3 pos, esp::Vec3 vel, bool* ref_ok, const void* method) {
    if (!orig_uusl) return;
    const bool prev_in = tl_in_uusl;
    const uint8_t prev_wp = tl_uusl_weapon;
    const esp::Vec3 prev_pos = tl_uusl_pos;
    tl_in_uusl = true;
    tl_uusl_weapon = uint8_t(weapon_id & 0xFFu);
    tl_uusl_pos = pos;
    orig_uusl(self, weapon_id, b1, b2, pos, vel, ref_ok, method);
    tl_in_uusl = prev_in;
    tl_uusl_weapon = prev_wp;
    tl_uusl_pos = prev_pos;
}

void hk_tracer_draw_arc(void* comp, const BallisticsDataNative* data, const void* method) {
    uintptr_t ctrl = 0;
    if (comp) {
        rd_ptr(uintptr_t(comp) + build::kTracerComp_Ctrl, ctrl);
        if (ctrl) g_last_ctrl.store(ctrl, std::memory_order_relaxed);
    }
    if (orig_draw_arc) orig_draw_arc(comp, data, method);
    if (!g_helper_enabled.load(std::memory_order_relaxed) || !ctrl || !data || tl_in_internal_trace) return;

    suppress_ctrl_renderers(ctrl);
    if (!fn_calc_setup || !fn_default_calc) return;

    uintptr_t list_obj = 0;
    rd_ptr(ctrl + build::kTracer_DrawPositions, list_obj);
    int32_t final_ticks = 0;
    rd_val(ctrl + build::kTracer_FinalTickCount, final_ticks);
    const int calc_ticks = std::clamp(final_ticks > 0 ? final_ticks : 128, 16, 256);

    BallisticsDataNative bd = *data;
    if (tl_in_uusl) {
        fn_calc_setup(reinterpret_cast<void*>(ctrl), &bd, nullptr);
        fn_default_calc(reinterpret_cast<void*>(ctrl), calc_ticks, nullptr);
        suppress_ctrl_renderers(ctrl);
        std::vector<esp::Vec3> pts;
        if (read_list_vec3(list_obj, pts) && !pts.empty()) {
            const esp::Vec3 end_p = pts.back();
            publish_preview(tl_uusl_weapon, tl_uusl_pos, std::move(pts), true, end_p);
        }
    }
}

void hk_on_full_path_drawed(void* ctrl, void* list_pts, esp::Vec3 end_pos, const void* method) {
    if (orig_full_path) orig_full_path(ctrl, list_pts, end_pos, method);
    if (!g_helper_enabled.load(std::memory_order_relaxed) || tl_in_internal_trace || !tl_in_uusl) return;
    std::vector<esp::Vec3> pts;
    if (read_list_vec3(uintptr_t(list_pts), pts) && !pts.empty()) {
        const bool end_ok = esp::finite_f(end_pos.x) && esp::finite_f(end_pos.y) && esp::finite_f(end_pos.z);
        publish_preview(tl_uusl_weapon, tl_uusl_pos, std::move(pts), end_ok, end_pos);
    }
}

bool trace_flight_arc(const esp::Vec3& pos, const esp::Vec3& vel,
                      std::vector<esp::Vec3>& out_pts, bool& out_has_end, esp::Vec3& out_end) {
    out_pts.clear();
    out_has_end = false;
    const uintptr_t ctrl = g_last_ctrl.load(std::memory_order_relaxed);
    if (!ctrl || !fn_calc_setup || !fn_default_calc) return false;
    uintptr_t state = 0;
    if (!rd_ptr(ctrl + 0xE8, state) || !state) return false;  // _ballisticsState must be bound
    uintptr_t list_obj = 0;
    if (!rd_ptr(ctrl + build::kTracer_DrawPositions, list_obj) || !list_obj) return false;

    int32_t final_ticks = 0;
    rd_val(ctrl + build::kTracer_FinalTickCount, final_ticks);
    const int calc_ticks = std::clamp(final_ticks > 0 ? final_ticks : 128, 16, 256);

    // Save controller's live BallisticsData fields so local preview state is preserved across external traces.
    uint8_t saved_tail[0x60]{};
    const bool have_saved = platform::read_bytes(ctrl + 0x140, saved_tail, sizeof(saved_tail));

    tl_in_internal_trace = true;
    const BallisticsDataNative bd{pos, vel};
    fn_calc_setup(reinterpret_cast<void*>(ctrl), &bd, nullptr);
    fn_default_calc(reinterpret_cast<void*>(ctrl), calc_ticks, nullptr);
    suppress_ctrl_renderers(ctrl);
    const bool got = read_list_vec3(list_obj, out_pts) && !out_pts.empty();
    if (got) {
        out_has_end = true;
        out_end = out_pts.back();
    }
    if (have_saved) {
        std::memcpy(reinterpret_cast<void*>(ctrl + 0x140), saved_tail, sizeof(saved_tail));
    }
    tl_in_internal_trace = false;
    return got;
}

uint8_t classify_owner(uint8_t owner_id, const PlayerReader& reader) {
    uint8_t local_id = 0, local_team = 0;
    bool found_local = false;
    uint8_t owner_team = 0;
    bool found_owner = false;
    for (const TrackedPlayer& p : reader.players()) {
        if (p.is_local) {
            local_id = p.id;
            local_team = p.team;
            found_local = true;
        }
        if (p.id == owner_id) {
            owner_team = p.team;
            found_owner = true;
        }
    }
    if (found_local && owner_id == local_id) return 0;  // self
    if (found_local && found_owner && local_team != 0 && owner_team == local_team) return 1;  // ally
    return 2;  // enemy / unknown
}

}  // namespace

bool install_grenade_hooks(uintptr_t unity_base) {
    if (!unity_base) return false;
    if (g_hooks_ready.load(std::memory_order_acquire)) return true;
    g_unity_base.store(unity_base, std::memory_order_release);

    const bool ok =
        check_prologue(unity_base, build::kHookMrhLateTick) &&
        check_prologue(unity_base, build::kHookMrhUusl) &&
        check_prologue(unity_base, build::kHookTracerDrawArc) &&
        check_prologue(unity_base, build::kTracer_CalculationStartSetup) &&
        check_prologue(unity_base, build::kTracer_DefaultCalculation) &&
        check_prologue(unity_base, build::kHookOnFullPathDrawed) &&
        check_prologue(unity_base, build::kRenderer_SetEnabled) &&
        check_prologue(unity_base, build::kErh_CurrentTime);
    if (!ok) {
        LOGI("grenades: prologue check failed, hooks not installed");
        return false;
    }

    fn_calc_setup = reinterpret_cast<CalcStartSetupFn>(unity_base + build::kTracer_CalculationStartSetup);
    fn_default_calc = reinterpret_cast<DefaultCalcFn>(unity_base + build::kTracer_DefaultCalculation);
    fn_renderer_set_enabled = reinterpret_cast<RendererSetEnabledFn>(unity_base + build::kRenderer_SetEnabled);
    fn_world_time = reinterpret_cast<WorldCurrentTimeFn>(unity_base + build::kErh_CurrentTime);

    g_stub_latetick = shadowhook_hook_func_addr(
        reinterpret_cast<void*>(unity_base + build::kHookMrhLateTick),
        reinterpret_cast<void*>(hk_mrh_latetick),
        reinterpret_cast<void**>(&orig_latetick));
    g_stub_uusl = shadowhook_hook_func_addr(
        reinterpret_cast<void*>(unity_base + build::kHookMrhUusl),
        reinterpret_cast<void*>(hk_mrh_uusl),
        reinterpret_cast<void**>(&orig_uusl));
    g_stub_draw_arc = shadowhook_hook_func_addr(
        reinterpret_cast<void*>(unity_base + build::kHookTracerDrawArc),
        reinterpret_cast<void*>(hk_tracer_draw_arc),
        reinterpret_cast<void**>(&orig_draw_arc));
    g_stub_full_path = shadowhook_hook_func_addr(
        reinterpret_cast<void*>(unity_base + build::kHookOnFullPathDrawed),
        reinterpret_cast<void*>(hk_on_full_path_drawed),
        reinterpret_cast<void**>(&orig_full_path));

    const bool all_hooked = g_stub_latetick && g_stub_uusl && g_stub_draw_arc && g_stub_full_path;
    if (!all_hooked) {
        remove_grenade_hooks();
        LOGI("grenades: shadowhook install incomplete");
        return false;
    }
    g_hooks_ready.store(true, std::memory_order_release);
    LOGI("grenades: hooks installed");
    return true;
}

void remove_grenade_hooks() {
    g_hooks_ready.store(false, std::memory_order_release);
    for (void** s : {&g_stub_latetick, &g_stub_uusl, &g_stub_draw_arc, &g_stub_full_path}) {
        if (*s) {
            shadowhook_unhook(*s);
            *s = nullptr;
        }
    }
    orig_latetick = nullptr;
    orig_uusl = nullptr;
    orig_draw_arc = nullptr;
    orig_full_path = nullptr;
}

void set_grenade_helper_enabled(bool enabled) {
    g_helper_enabled.store(enabled, std::memory_order_relaxed);
}

void collect_world_grenades(const net::NetReader& net, UnityApi& api, uintptr_t unity_base,
                            uintptr_t world, const std::vector<uintptr_t>& net_objs,
                            const PlayerReader& reader, bool want_helper, bool want_active_smoke,
                            bool want_active_flame, uint64_t now_ms,
                            GrenadeCollectorState& state,
                            std::vector<nade::WorldTrajectory>& out_trajs,
                            std::vector<nade::WorldZone>& out_zones) {
    (void)unity_base;
    out_trajs.clear();
    out_zones.clear();
    if (!want_helper && !want_active_smoke && !want_active_flame) return;

    if (world != state.world_seen) {
        state.flights.clear();
        state.zones_clock.clear();
        state.world_seen = world;
    }

    // 1. Local held-grenade trajectory preview from mrh.uusl / DrawArc hooks.
    if (want_helper) {
        uint64_t age = 9999;
        esp::Vec3 start_p{};
        uint8_t wp = 0;
        std::vector<esp::Vec3> pts;
        bool has_end = false;
        esp::Vec3 end_p{};
        {
            std::lock_guard<std::mutex> lk(g_preview.mu);
            const uint64_t t_cur = mono_ms_now();
            if (t_cur >= g_preview.updated_ms) age = t_cur - g_preview.updated_ms;
            wp = g_preview.weapon_id;
            start_p = g_preview.start_pos;
            pts = g_preview.points;
            has_end = g_preview.has_endpoint;
            end_p = g_preview.endpoint;
        }
        bool holding_nade = false;
        for (const TrackedPlayer& p : reader.players()) {
            if (p.is_local) {
                holding_nade = nade::is_grenade_weapon(p.weapon_id);
                if (!wp && holding_nade) wp = p.weapon_id;
                break;
            }
        }
        if (holding_nade && age <= 250 && nade::is_grenade_weapon(wp) && !pts.empty()) {
            nade::WorldTrajectory tr;
            tr.weapon_id = wp;
            tr.owner_rel = 0;
            tr.is_preview = true;
            tr.remaining_s = -1.0f;
            tr.current_pos = start_p;
            tr.points = std::move(pts);
            tr.has_endpoint = has_end;
            tr.endpoint = end_p;
            out_trajs.push_back(std::move(tr));
            if (has_end) {
                const float r = nade::default_zone_radius(wp);
                if (r > 0.0f) {
                    nade::WorldZone z;
                    z.kind = nade::zone_kind_for_weapon(wp);
                    z.owner_rel = 0;
                    z.is_active = false;
                    z.remaining_s = -1.0f;
                    z.radius = r;
                    z.centers.push_back(end_p);
                    out_zones.push_back(std::move(z));
                }
            }
        }
    }

    const float world_time = (world && fn_world_time && g_hooks_ready.load(std::memory_order_relaxed))
        ? fn_world_time(reinterpret_cast<void*>(world), nullptr) : -1.0f;

    std::unordered_map<uint64_t, bool> alive_flights;
    std::unordered_map<uint64_t, bool> alive_zones;

    // 2. Scan NetWorld objects for in-flight grenades and active smoke/flame areas.
    for (uintptr_t obj : net_objs) {
        net::NetObject no;
        if (!net.net_object(obj, no)) continue;
        const uint64_t key = (uint64_t(no.id.owner) << 24) | (uint64_t(no.id.type) << 16) | no.id.instance;

        const auto* c_qcv = no.find("qcv");
        const auto* c_ojq = no.find("ojq");
        const auto* c_aru = no.find("aru");
        const auto* c_fcr = no.find("fcr");
        const auto* c_lsj = no.find("lsj");

        // In-flight grenade (qcv + ojq)
        if (want_helper && c_qcv && c_ojq && !c_fcr && !c_lsj) {
            uint16_t raw_wp = 0;
            uint8_t qcv_owner_b[8]{};
            float start_time = 0.0f;
            if (!rd_val(c_qcv->obj + build::kQcv_WeaponId, raw_wp) ||
                !platform::read_bytes(c_qcv->obj + build::kQcv_OwnerId, qcv_owner_b, 8) ||
                !rd_val(c_qcv->obj + build::kQcv_StartTime, start_time)) {
                continue;
            }
            const uint8_t wp = uint8_t(raw_wp & 0xFFu);
            if (!nade::is_grenade_weapon(wp)) continue;
            esp::Vec3 pos{}, vel{};
            if (!platform::read_bytes(c_ojq->obj + build::kOjq_Pos, &pos, sizeof(pos)) ||
                !platform::read_bytes(c_ojq->obj + build::kOjq_Vel, &vel, sizeof(vel))) {
                continue;
            }
            if (!esp::finite_f(pos.x) || !esp::finite_f(pos.y) || !esp::finite_f(pos.z) ||
                !esp::finite_f(vel.x) || !esp::finite_f(vel.y) || !esp::finite_f(vel.z)) {
                continue;
            }

            alive_flights[key] = true;
            const uint8_t owner_id = qcv_owner_b[4] ? qcv_owner_b[4] : no.id.owner;
            const uint8_t rel = classify_owner(owner_id, reader);

            float rem_s = -1.0f;
            if (c_aru && esp::finite_f(world_time) && world_time > 0.0f) {
                float fuse = 0.0f;
                if (rd_val(c_aru->obj + build::kAru_Fuse, fuse) && esp::finite_f(fuse) && fuse > 0.0f) {
                    rem_s = std::max(0.0f, (start_time + fuse) - world_time);
                }
            }

            const float vmag = std::sqrt(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z);
            const esp::Vec3 vnorm = vmag > 1e-3f ? esp::Vec3{vel.x / vmag, vel.y / vmag, vel.z / vmag} : esp::Vec3{};
            auto& fc = state.flights[key];
            const bool need_retrace = fc.points.empty() || fc.weapon_id != wp ||
                std::abs(fc.start_time - start_time) > 1e-2f ||
                (vmag > 0.25f && (fc.vel_norm.x * vnorm.x + fc.vel_norm.y * vnorm.y + fc.vel_norm.z * vnorm.z) < 0.88f);
            if (need_retrace && vmag > 0.2f && g_hooks_ready.load(std::memory_order_relaxed)) {
                std::vector<esp::Vec3> traced;
                bool has_e = false;
                esp::Vec3 end_p{};
                if (trace_flight_arc(pos, vel, traced, has_e, end_p)) {
                    fc.points = std::move(traced);
                    fc.has_endpoint = has_e;
                    fc.endpoint = end_p;
                    fc.progress_idx = 0;
                    fc.vel_norm = vnorm;
                    fc.weapon_id = wp;
                    fc.start_time = start_time;
                }
            }

            nade::WorldTrajectory tr;
            tr.weapon_id = wp;
            tr.owner_rel = rel;
            tr.is_preview = false;
            tr.remaining_s = rem_s;
            tr.current_pos = pos;
            if (!fc.points.empty()) {
                fc.progress_idx = nade::nearest_point_progress(fc.points.data(), fc.points.size(), pos, fc.progress_idx);
                tr.points.push_back(pos);
                for (size_t i = fc.progress_idx + 1; i < fc.points.size(); ++i) tr.points.push_back(fc.points[i]);
                tr.has_endpoint = fc.has_endpoint;
                tr.endpoint = fc.endpoint;
            } else {
                tr.has_endpoint = true;
                tr.endpoint = pos;
            }
            out_trajs.push_back(std::move(tr));

            if (tr.has_endpoint) {
                const float r = nade::default_zone_radius(wp);
                if (r > 0.0f) {
                    nade::WorldZone z;
                    z.kind = nade::zone_kind_for_weapon(wp);
                    z.owner_rel = rel;
                    z.is_active = false;
                    z.remaining_s = rem_s;
                    z.radius = r;
                    z.centers.push_back(tr.endpoint);
                    out_zones.push_back(std::move(z));
                }
            }
            continue;
        }

        // Active smoke (fcr)
        if (want_active_smoke && c_fcr) {
            uintptr_t cel = 0, tf = 0, qcv = 0, sparams = 0;
            esp::Vec3 pos{};
            if (net.read_ptr(c_fcr->obj + build::kFcr_Cel, cel) && cel) {
                if (net.read_ptr(cel + build::kXed_Transform, tf) && api.transform_position(tf, pos)) {
                } else if (net.read_ptr(cel + build::kOjq_Transform, tf) && api.transform_position(tf, pos)) {
                } else if (platform::read_bytes(cel + build::kOjq_Pos, &pos, sizeof(pos))) {
                }
            }
            if (!esp::finite_f(pos.x) || !esp::finite_f(pos.y) || !esp::finite_f(pos.z) ||
                (pos.x == 0.f && pos.y == 0.f && pos.z == 0.f)) {
                continue;
            }
            float radius = nade::default_zone_radius(92);
            if (net.read_ptr(c_fcr->obj + build::kFcr_SmokeParams, sparams) && sparams) {
                float br = 0.0f;
                if (rd_val(sparams + build::kSmokeParams_BlindRadius, br) && esp::finite_f(br) && br > 0.5f && br < 20.0f) {
                    radius = br;
                }
            }
            uint8_t rel = 2;
            if (net.read_ptr(c_fcr->obj + build::kFcr_Qcv, qcv) && qcv) {
                uint8_t ob[8]{};
                if (platform::read_bytes(qcv + build::kQcv_OwnerId, ob, 8)) {
                    rel = classify_owner(ob[4] ? ob[4] : no.id.owner, reader);
                }
            }
            alive_zones[key] = true;
            auto& clk = state.zones_clock[key];
            if (!clk.first_seen_ms) clk.first_seen_ms = now_ms;
            const float elapsed = float(now_ms >= clk.first_seen_ms ? now_ms - clk.first_seen_ms : 0) / 1000.0f;

            nade::WorldZone z;
            z.kind = nade::ZoneKind::Smoke;
            z.owner_rel = rel;
            z.is_active = true;
            z.remaining_s = std::max(0.0f, 18.0f - elapsed);
            z.radius = radius;
            z.centers.push_back(pos);
            out_zones.push_back(std::move(z));
        }

        // Active flame / molotov (lsj)
        if (want_active_flame && c_lsj) {
            uintptr_t ies = 0, list = 0, items = 0, qcv = 0;
            uint8_t active = 0;
            if (!net.read_ptr(c_lsj->obj + build::kLsj_Ies, ies) || !ies) continue;
            if (!platform::read_bytes(ies + build::kIes_Active, &active, 1) || !active) continue;
            if (!net.read_ptr(ies + build::kIes_FlamesList, list) || !list) continue;
            int32_t size = 0;
            uint64_t arr_len = 0;
            if (!net.read_ptr(list + net.layout().list_items, items) || !items) continue;
            if (!rd_val(list + net.layout().list_size, size) || size <= 0 || size > 64) continue;
            if (!rd_val(items + net.layout().array_length, arr_len) || uint64_t(size) > arr_len) continue;

            struct FlamePosRaw { esp::Vec3 pos; esp::Vec3 normal; };
            std::vector<FlamePosRaw> raw(static_cast<size_t>(size));
            if (!platform::read_bytes(items + net.layout().array_data, raw.data(), size_t(size) * sizeof(FlamePosRaw))) continue;

            uint8_t rel = 2;
            if (net.read_ptr(c_lsj->obj + build::kLsj_Qcv, qcv) && qcv) {
                uint8_t ob[8]{};
                if (platform::read_bytes(qcv + build::kQcv_OwnerId, ob, 8)) {
                    rel = classify_owner(ob[4] ? ob[4] : no.id.owner, reader);
                }
            }
            alive_zones[key] = true;
            auto& clk = state.zones_clock[key];
            if (!clk.first_seen_ms) clk.first_seen_ms = now_ms;
            const float elapsed = float(now_ms >= clk.first_seen_ms ? now_ms - clk.first_seen_ms : 0) / 1000.0f;

            nade::WorldZone z;
            z.kind = nade::ZoneKind::Flame;
            z.owner_rel = rel;
            z.is_active = true;
            z.remaining_s = std::max(0.0f, 7.0f - elapsed);
            z.radius = 1.6f;
            for (const auto& f : raw) {
                if (esp::finite_f(f.pos.x) && esp::finite_f(f.pos.y) && esp::finite_f(f.pos.z)) {
                    z.centers.push_back(f.pos);
                }
            }
            if (!z.centers.empty()) out_zones.push_back(std::move(z));
        }
    }

    for (auto it = state.flights.begin(); it != state.flights.end();) {
        if (!alive_flights.count(it->first)) it = state.flights.erase(it);
        else ++it;
    }
    for (auto it = state.zones_clock.begin(); it != state.zones_clock.end();) {
        if (!alive_zones.count(it->first)) it = state.zones_clock.erase(it);
        else ++it;
    }
}

}  // namespace game
