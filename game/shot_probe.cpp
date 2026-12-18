
// ================================================================================
// Наш телеграм бот: t.me/imguisource_bot
// Наш канал ImGui Source: t.me/ImGui_Source_FIXNEY
// Второй канал shit src 🧨: t.me/il2cpp_src
// ================================================================================

#include "shot_probe.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>

#include <shadowhook.h>

#include "../build_config.h"
#include "../platform/log.h"
#include "../platform/module.h"

namespace game::shot_probe {
namespace {

inline constexpr uint64_t kHotl = 0xA393710;   // uyb.hotl(ref WeaponContext, cwp, float dt): Navigation, Accuracy, Recoil context per tick
inline constexpr uint8_t kHotlPrologue[16] = {0xff,0x83,0x01,0xd1,0xea,0x13,0x00,0xfd,0xe9,0x23,0x03,0x6d,0xfe,0x57,0x04,0xa9};
inline constexpr size_t kCtxSize = build::kCtx_Size;

using FillRaysFn = void (*)(void*, void*, void*, const void*);
using HotlFn = void (*)(void*, void*, float, const void*);
FillRaysFn orig_fill = nullptr;
HotlFn orig_hotl = nullptr;
void* stub_fill = nullptr;
void* stub_hotl = nullptr;

std::atomic<bool> g_third{false};
std::atomic<uintptr_t> g_local_ctx{0};
std::atomic<uint64_t> g_local_id{0};
std::atomic<uintptr_t> g_fp_hit{0};
std::atomic<bool> g_no_spread{false};
std::atomic<uint64_t> g_local_ms{0};
std::atomic<uintptr_t> g_last_cwp{0};
std::atomic<uintptr_t> g_cwp_ctx{0};
std::atomic<float> g_last_dt{0.0f};
std::atomic<uint64_t> g_hotl_seq{0};
std::atomic<int> g_between_score{0};
std::atomic<uint64_t> g_calls_local{0}, g_calls_fixed{0}, g_calls_other{0}, g_calls_predict{0};

thread_local int t_predict = 0;
thread_local bool t_capture = false;
thread_local uint64_t t_seq_at_capture = 0;
thread_local bool t_expected_valid = false;
thread_local esp::Vec3 t_expected{};
thread_local float t_pred_acc[3]{};

struct RayData { float o[3], d[3]; };
struct Span { RayData* ptr; int32_t length; };

uint64_t now_ms() {
    return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}

bool alive_transform(uintptr_t t) {
    uintptr_t klass = 0, native = 0;
    return t && !(t & 7) && platform::read_bytes(t, &klass, sizeof klass) && klass
        && platform::read_bytes(t + build::kUnityObject_CachedPtr, &native, sizeof native) && native;
}

void hk_hotl(void* ctx, void* cwp, float dt, const void* mi) {
    if (!t_predict && ctx && uintptr_t(ctx) == g_local_ctx.load(std::memory_order_relaxed)) {
        g_last_cwp.store(uintptr_t(cwp), std::memory_order_relaxed);
        g_cwp_ctx.store(uintptr_t(ctx), std::memory_order_relaxed);
        if (std::isfinite(dt) && dt > 0.0f && dt < 0.25f) g_last_dt.store(dt, std::memory_order_relaxed);
        g_hotl_seq.fetch_add(1, std::memory_order_relaxed);
    }
    orig_hotl(ctx, cwp, dt, mi);
}

void log_stats(uint64_t now) {
    static std::atomic<uint64_t> last{0};
    if (now - last.load(std::memory_order_relaxed) < 5000) return;
    last.store(now, std::memory_order_relaxed);
    LOGI("dbg: shot probe stats local=%llu fixed=%llu other=%llu predict=%llu third=%d no_spread=%d fp_hit=%p ctx=%p",
         (unsigned long long)g_calls_local.load(), (unsigned long long)g_calls_fixed.load(), (unsigned long long)g_calls_other.load(),
         (unsigned long long)g_calls_predict.load(), int(g_third.load()), int(g_no_spread.load()),
         reinterpret_cast<void*>(g_fp_hit.load()), reinterpret_cast<void*>(g_local_ctx.load()));
}

void hk_fill(void* params, void* span_ptr, void* ctx_ptr, const void* mi) {
    const uint64_t now = now_ms();
    if (t_predict || !ctx_ptr || !span_ptr) {
        g_calls_predict.fetch_add(1, std::memory_order_relaxed);
        orig_fill(params, span_ptr, ctx_ptr, mi);
        return;
    }
    auto* ctx = static_cast<uint8_t*>(ctx_ptr);
    uint64_t owner = 0, shooter = 0;
    std::memcpy(&owner, ctx + 0x0, 8);
    std::memcpy(&shooter, ctx + 0x8, 8);
    const uint64_t local_id = g_local_id.load(std::memory_order_relaxed);
    const uintptr_t local_ctx = g_local_ctx.load(std::memory_order_relaxed);
    const bool fresh = now - g_local_ms.load(std::memory_order_relaxed) < 1000;
    const bool local = fresh && ((local_ctx && uintptr_t(ctx_ptr) == local_ctx) || (local_id && (owner == local_id || shooter == local_id)));
    if (!local) {
        g_calls_other.fetch_add(1, std::memory_order_relaxed);
        orig_fill(params, span_ptr, ctx_ptr, mi);
        log_stats(now);
        return;
    }
    g_calls_local.fetch_add(1, std::memory_order_relaxed);
    const bool between = g_hotl_seq.load(std::memory_order_relaxed) != t_seq_at_capture;
    if (t_capture) {
        int score = g_between_score.load(std::memory_order_relaxed);
        score = between ? std::min(score + 1, 8) : std::max(score - 1, -8);
        g_between_score.store(score, std::memory_order_relaxed);
    }
    // The game's shot: advances HitRandom in the real context and fills the real rays.
    alignas(8) uint8_t copy[kCtxSize];
    std::memcpy(copy, ctx, kCtxSize);
    orig_fill(params, span_ptr, ctx_ptr, mi);
    Span* span = static_cast<Span*>(span_ptr);
    if (!span->ptr || span->length <= 0 || span->length > 64) { log_stats(now); return; }
    const RayData before = span->ptr[0];

    const bool third = g_third.load(std::memory_order_relaxed);
    const uintptr_t fp = g_fp_hit.load(std::memory_order_relaxed);
    const bool use_fp = third && fp && alive_transform(fp);
    const bool zero_acc = g_no_spread.load(std::memory_order_relaxed);
    // Inside our Silent capture the view already carries the compensation: zeroing the accuracy there would undo it.
    const bool silent_compensated = t_capture && t_expected_valid;
    bool fixed = false;
    if ((zero_acc && !silent_compensated) || use_fp) {
        if (zero_acc && !silent_compensated) std::memset(copy + build::kCtx_AccuracyContext, 0, 8);
        if (use_fp) std::memcpy(copy + 0x18, &fp, sizeof fp);
        const int32_t n = span->length;
        RayData rays[64]{};
        Span local_span{rays, n};
        {
            ++t_predict;
            orig_fill(params, &local_span, copy, mi);
            --t_predict;
        }
        bool ok = local_span.ptr == rays && local_span.length == n;
        for (int32_t i = 0; ok && i < n; ++i)
            for (float v : {rays[i].o[0], rays[i].o[1], rays[i].o[2], rays[i].d[0], rays[i].d[1], rays[i].d[2]})
                if (!std::isfinite(v)) { ok = false; break; }
        if (ok) {
            std::memcpy(span->ptr, rays, sizeof(RayData) * size_t(n));
            fixed = true;
            g_calls_fixed.fetch_add(1, std::memory_order_relaxed);
        }
    }

    static std::atomic<uint64_t> last_log{0};
    if (now - last_log.load(std::memory_order_relaxed) >= 300) {
        last_log.store(now, std::memory_order_relaxed);
        const auto& d0 = before.d;
        const auto& d1 = span->ptr[0].d;
        const float c = std::clamp(d0[0] * d1[0] + d0[1] * d1[1] + d0[2] * d1[2], -1.0f, 1.0f);
        float exp_err = -1.0f;
        if (t_expected_valid) exp_err = std::acos(std::clamp(d1[0] * t_expected.x + d1[1] * t_expected.y + d1[2] * t_expected.z, -1.0f, 1.0f)) * 57.296f;
        float acc[2]{};
        uint8_t jump = 0;
        std::memcpy(acc, ctx + 0x40, sizeof acc);
        std::memcpy(&jump, ctx + 0x21, 1);
        LOGI("dbg: shot real fixed=%d moved_deg=%.3f exp_err=%.3f in_capture=%d silent=%d third=%d fp=%d acc=(%.3f,%.3f) jump=%d n=%d between=%d",
             int(fixed), std::acos(c) * 57.296f, exp_err, int(t_capture), int(silent_compensated), int(third), int(use_fp),
             acc[0], acc[1], int(jump), int(span->length), int(between));
    }
    log_stats(now);
}

}  // namespace

bool install(uintptr_t base) {
    if (stub_fill || stub_hotl) return true;
    uint8_t cur[16];
    bool fill_ok = false;
    for (const auto& p : build::kPrologues)
        if (p.rva == build::kAhl_FillRays) fill_ok = platform::read_bytes(base + p.rva, cur, 16) && std::memcmp(cur, p.bytes, 16) == 0;
    const bool hotl_ok = platform::read_bytes(base + kHotl, cur, 16) && std::memcmp(cur, kHotlPrologue, 16) == 0;
    if (!fill_ok || !hotl_ok) { LOGW("shot probe: prologue mismatch fill=%d hotl=%d, not installed", int(fill_ok), int(hotl_ok)); return false; }
    stub_hotl = shadowhook_hook_func_addr(reinterpret_cast<void*>(base + kHotl), reinterpret_cast<void*>(hk_hotl), reinterpret_cast<void**>(&orig_hotl));
    if (!stub_hotl) { LOGW("shot probe: hotl hook failed: %s", shadowhook_to_errmsg(shadowhook_get_errno())); return false; }
    stub_fill = shadowhook_hook_func_addr(reinterpret_cast<void*>(base + build::kAhl_FillRays), reinterpret_cast<void*>(hk_fill), reinterpret_cast<void**>(&orig_fill));
    if (!stub_fill) {
        LOGW("shot probe: hsht hook failed: %s", shadowhook_to_errmsg(shadowhook_get_errno()));
        shadowhook_unhook(stub_hotl); stub_hotl = nullptr; orig_hotl = nullptr;
        return false;
    }
    LOGI("shot probe: installed (hsht + hotl)");
    return true;
}

bool installed() { return stub_fill && stub_hotl; }
void set_third_person(bool active) { g_third.store(active, std::memory_order_relaxed); }
bool third_person() { return g_third.load(std::memory_order_relaxed); }

PredictGuard::PredictGuard() { ++t_predict; }
PredictGuard::~PredictGuard() { --t_predict; }

void set_local(uint64_t net_id, uintptr_t ctx, uintptr_t first_person_hit, bool no_spread) {
    g_local_id.store(net_id, std::memory_order_relaxed);
    if (ctx) g_local_ctx.store(ctx, std::memory_order_relaxed);
    g_fp_hit.store(first_person_hit, std::memory_order_relaxed);
    g_no_spread.store(no_spread, std::memory_order_relaxed);
    g_local_ms.store(now_ms(), std::memory_order_relaxed);
}

void begin_capture(uintptr_t local_ctx) {
    if (local_ctx) g_local_ctx.store(local_ctx, std::memory_order_relaxed);
    t_capture = true;
    t_seq_at_capture = g_hotl_seq.load(std::memory_order_relaxed);
    t_expected_valid = false;
    std::memset(t_pred_acc, 0, sizeof t_pred_acc);
}

void end_capture() { t_capture = false; t_expected_valid = false; }

void set_expected(const esp::Vec3& dir, const float predicted_acc[3]) {
    t_expected = dir;
    t_expected_valid = true;
    std::memcpy(t_pred_acc, predicted_acc, sizeof t_pred_acc);
}

bool advance_copy(void* ctx_copy, uintptr_t local_ctx) {
    if (!installed() || !ctx_copy || local_ctx != g_local_ctx.load(std::memory_order_relaxed)) return false;
    if (g_between_score.load(std::memory_order_relaxed) <= 1) return false;
    const uintptr_t cwp = g_last_cwp.load(std::memory_order_relaxed);
    const float dt = g_last_dt.load(std::memory_order_relaxed);
    if (!cwp || !(dt > 0.0f) || g_cwp_ctx.load(std::memory_order_relaxed) != local_ctx) return false;
    uintptr_t klass = 0;
    if (!platform::read_bytes(cwp, &klass, sizeof klass) || !klass) return false;
    PredictGuard guard;
    orig_hotl(ctx_copy, reinterpret_cast<void*>(cwp), dt, nullptr);
    return true;
}

}  // namespace game::shot_probe
