
// ================================================================================
// Bot: @imguisource_bot
// Channel #1: @ImGui_Source_FIXNEY | ImGui Source
// Channel #2: @il2cpp_src | shit src 🧨
// ================================================================================

#include "character_skin.h"

#include <atomic>
#include <mutex>

#include "build_config.h"
#include "platform/log.h"
#include "platform/module.h"
#include "shadowhook.h"
#include "skin_scope.h"

namespace game {
namespace {

struct ProcMem {
    bool read(uintptr_t a, void* out, size_t n) { return platform::read_bytes(a, out, n); }
};

using AztsFn = void (*)(void* self, const void* mi);
using UmrzFn = void (*)(void* self, uint64_t lifetime, const void* mi);
using OnTermFn = void (*)(void* self, uint64_t lifetime, const void* mi);
// AAPCS64: x0=self, x1=base_agent, x2=override_agent, x3=gloves, x4=video_settings, x5=lifetime, x6=mi, s0=gloves_pattern
using NzneFn = void (*)(void* self, void* base_agent, void* override_agent, void* gloves,
                        float gloves_pattern, void* video_settings, uint64_t lifetime, const void* mi);
using LookupPackFn = void* (*)(void* aro, int32_t def_id, const void* mi);
using HandleAllocFn = uintptr_t (*)(void* obj, const void* mi);
using HandleFreeFn = void (*)(uintptr_t* handle, const void* mi);

CharacterSkinTable* g_table = nullptr;
bool g_debug = false;
std::atomic<bool> g_installed{false};
std::atomic<uintptr_t> g_local_apr{0};
std::atomic<bool> g_refreshing{false};

AztsFn orig_azts = nullptr;
NzneFn orig_nzne = nullptr;
OnTermFn orig_term = nullptr;
UmrzFn fn_umrz = nullptr;
LookupPackFn fn_get_agent = nullptr;
LookupPackFn fn_get_gloves = nullptr;
HandleAllocFn fn_handle_alloc = nullptr;
HandleFreeFn fn_handle_free = nullptr;

uintptr_t retain_obj(uintptr_t obj) {
    return (obj && fn_handle_alloc) ? fn_handle_alloc(reinterpret_cast<void*>(obj), nullptr) : 0;
}
void release_handle(uintptr_t& handle) {
    if (handle && fn_handle_free) fn_handle_free(&handle, nullptr);
    handle = 0;
}

std::mutex g_state_mu;
uintptr_t g_local_wqv = 0;
uintptr_t g_local_wqv_handle = 0;
wm::LocalIdentity g_local_wqv_id{};
uint64_t g_applied_rev = 0;
bool g_has_applied = false;
constexpr size_t kMaxPendingWqv = 64;
uintptr_t g_pending_wqv[kMaxPendingWqv]{};
uintptr_t g_pending_handles[kMaxPendingWqv]{};

void note_pending_wqv_locked(uintptr_t wqv) {
    if (!wm::plausible_ref(wqv) || g_local_wqv != 0) return;
    size_t free_slot = kMaxPendingWqv;
    for (size_t i = 0; i < kMaxPendingWqv; ++i) {
        if (g_pending_wqv[i] == wqv) return;
        if (g_pending_wqv[i] == 0 && free_slot == kMaxPendingWqv) free_slot = i;
    }
    if (free_slot < kMaxPendingWqv) {
        const uintptr_t h = retain_obj(wqv);
        if (h || !fn_handle_alloc) {
            g_pending_wqv[free_slot] = wqv;
            g_pending_handles[free_slot] = h;
        }
    }
}

void clear_pending_wqv_locked() {
    for (size_t i = 0; i < kMaxPendingWqv; ++i) {
        g_pending_wqv[i] = 0;
        release_handle(g_pending_handles[i]);
    }
}

thread_local uintptr_t tls_active_wqv = 0;
thread_local bool tls_nzne_seen = false;

bool is_local_wqv(ProcMem& mem, uintptr_t wqv, wm::LocalIdentity& out_id) {
    if (!wm::plausible_ref(wqv)) return false;
    const uintptr_t apr = g_local_apr.load(std::memory_order_relaxed);
    if (!out_id.capture(mem, apr)) return false;
    return out_id.matches(mem, wqv);
}

void hk_azts(void* self, const void* mi) {
    if (!g_installed.load(std::memory_order_acquire) || !orig_azts) {
        if (orig_azts) orig_azts(self, mi);
        return;
    }
    ProcMem mem;
    const uintptr_t wqv = reinterpret_cast<uintptr_t>(self);
    wm::LocalIdentity id;
    const bool local = is_local_wqv(mem, wqv, id);

    const uintptr_t prev_wqv = tls_active_wqv;
    const bool prev_seen = tls_nzne_seen;

    if (!local) {
        if (wm::plausible_ref(wqv)) {
            std::lock_guard<std::mutex> lock(g_state_mu);
            note_pending_wqv_locked(wqv);
        }
        tls_active_wqv = 0;
        tls_nzne_seen = false;
        orig_azts(self, mi);
        tls_active_wqv = prev_wqv;
        tls_nzne_seen = prev_seen;
        return;
    }

    const uint64_t rev_before = g_table ? g_table->snapshot().revision : 0;
    {
        std::lock_guard<std::mutex> lock(g_state_mu);
        if (g_local_wqv != wqv || g_local_wqv_id.world != id.world || g_local_wqv_id.id != id.id) {
            release_handle(g_local_wqv_handle);
            g_local_wqv = wqv;
            g_local_wqv_handle = retain_obj(wqv);
            g_local_wqv_id = id;
            g_has_applied = false;
            clear_pending_wqv_locked();
            if (g_debug) LOGI("char_skin: tracked local wqv=%p world=%p", self, reinterpret_cast<void*>(id.world));
        }
    }

    tls_active_wqv = wqv;
    tls_nzne_seen = false;
    orig_azts(self, mi);

    if (tls_nzne_seen) {
        std::lock_guard<std::mutex> lock(g_state_mu);
        if (g_local_wqv == wqv) {
            g_applied_rev = rev_before;
            g_has_applied = true;
        }
    }

    tls_active_wqv = prev_wqv;
    tls_nzne_seen = prev_seen;
}

void hk_nzne(void* self, void* base_agent, void* override_agent, void* gloves,
             float gloves_pattern, void* video_settings, uint64_t lifetime, const void* mi) {
    if (!orig_nzne) return;
    const uintptr_t wqv = tls_active_wqv;
    if (!g_installed.load(std::memory_order_acquire) || !wqv || !g_table) {
        orig_nzne(self, base_agent, override_agent, gloves, gloves_pattern, video_settings, lifetime, mi);
        return;
    }

    ProcMem mem;
    wm::LocalIdentity id;
    if (!is_local_wqv(mem, wqv, id)) {
        orig_nzne(self, base_agent, override_agent, gloves, gloves_pattern, video_settings, lifetime, mi);
        return;
    }

    const auto snap = g_table->snapshot();
    if (!snap.loadout.empty()) {
        uint64_t hsw = 0, aro = 0;
        if (mem.read(wqv + build::kWqv_ContentHolder, &hsw, 8) && wm::plausible_ref(hsw) &&
            mem.read(static_cast<uintptr_t>(hsw) + build::kHsw_Repository, &aro, 8) && wm::plausible_ref(aro)) {
            const int team = character_skin::classify_agent_team(
                mem, static_cast<uintptr_t>(aro), reinterpret_cast<uintptr_t>(base_agent));
            const uint32_t want_agent = character_skin::desired_agent_for_team(snap.loadout, team);
            if (want_agent > 0 && fn_get_agent) {
                void* pack = fn_get_agent(reinterpret_cast<void*>(aro), int32_t(want_agent), nullptr);
                if (wm::plausible_ref(reinterpret_cast<uintptr_t>(pack))) {
                    override_agent = pack;
                    if (g_debug) LOGI("char_skin: applied agent def=%u (team=%d) pack=%p", want_agent, team, pack);
                } else if (g_debug) {
                    LOGW("char_skin: aro.gmzx(%u) returned null/invalid (%p)", want_agent, pack);
                }
            }
            if (snap.loadout.gloves > 0 && fn_get_gloves) {
                void* pack = fn_get_gloves(reinterpret_cast<void*>(aro), int32_t(snap.loadout.gloves), nullptr);
                if (wm::plausible_ref(reinterpret_cast<uintptr_t>(pack))) {
                    gloves = pack;
                    gloves_pattern = snap.loadout.gloves_pattern;
                    if (g_debug) LOGI("char_skin: applied gloves def=%u pattern=%.2f pack=%p", snap.loadout.gloves, gloves_pattern, pack);
                } else if (g_debug) {
                    LOGW("char_skin: aro.zzzs(%u) returned null/invalid (%p)", snap.loadout.gloves, pack);
                }
            }
        }
    }

    orig_nzne(self, base_agent, override_agent, gloves, gloves_pattern, video_settings, lifetime, mi);
    tls_nzne_seen = true;
}

void hk_term(void* self, uint64_t lifetime, const void* mi) {
    const uintptr_t wqv = reinterpret_cast<uintptr_t>(self);
    {
        std::lock_guard<std::mutex> lock(g_state_mu);
        if (g_local_wqv == wqv) {
            g_local_wqv = 0;
            release_handle(g_local_wqv_handle);
            g_local_wqv_id = {};
            g_has_applied = false;
            if (g_debug) LOGI("char_skin: cleared local wqv=%p on OnTermination", self);
        }
        for (size_t i = 0; i < kMaxPendingWqv; ++i) {
            if (g_pending_wqv[i] == wqv) {
                g_pending_wqv[i] = 0;
                release_handle(g_pending_handles[i]);
            }
        }
    }
    if (tls_active_wqv == wqv) {
        tls_active_wqv = 0;
        tls_nzne_seen = false;
    }
    if (orig_term) orig_term(self, lifetime, mi);
}

}  // namespace

void set_character_skin_local_player(uintptr_t apr) {
    g_local_apr.store(apr, std::memory_order_relaxed);
}

void tick_character_skins() {
    if (!g_installed.load(std::memory_order_acquire) || !g_table || !fn_umrz) return;
    if (g_refreshing.exchange(true, std::memory_order_acq_rel)) return;

    const auto snap = g_table->snapshot();
    uintptr_t wqv = 0;
    {
        std::lock_guard<std::mutex> lock(g_state_mu);
        if (g_local_wqv == 0) {
            ProcMem mem;
            wm::LocalIdentity id;
            for (size_t i = 0; i < kMaxPendingWqv; ++i) {
                if (g_pending_wqv[i] && is_local_wqv(mem, g_pending_wqv[i], id)) {
                    release_handle(g_local_wqv_handle);
                    g_local_wqv = g_pending_wqv[i];
                    g_local_wqv_handle = g_pending_handles[i];
                    g_pending_wqv[i] = 0;
                    g_pending_handles[i] = 0;
                    g_local_wqv_id = id;
                    g_has_applied = snap.loadout.empty();
                    if (g_has_applied) g_applied_rev = snap.revision;
                    clear_pending_wqv_locked();
                    if (g_debug) LOGI("char_skin: promoted pending local wqv=%p", reinterpret_cast<void*>(g_local_wqv));
                    break;
                }
            }
        }
        if (g_local_wqv != 0 && (!g_has_applied || g_applied_rev != snap.revision)) {
            wqv = g_local_wqv;
        }
    }

    if (wqv) {
        ProcMem mem;
        wm::LocalIdentity id;
        if (is_local_wqv(mem, wqv, id)) {
            if (g_debug) LOGI("char_skin: live refresh wqv=%p rev=%llu (gloves=%u agentT=%u agentCT=%u)",
                              reinterpret_cast<void*>(wqv), static_cast<unsigned long long>(snap.revision),
                              snap.loadout.gloves, snap.loadout.agent_t, snap.loadout.agent_ct);
            fn_umrz(reinterpret_cast<void*>(wqv), 0, nullptr);
        } else {
            std::lock_guard<std::mutex> lock(g_state_mu);
            if (g_local_wqv == wqv) {
                g_local_wqv = 0;
                release_handle(g_local_wqv_handle);
                g_local_wqv_id = {};
                g_has_applied = false;
            }
        }
    }

    g_refreshing.store(false, std::memory_order_release);
}

bool install_character_skin_hooks(uintptr_t unity_base, CharacterSkinTable* table, bool debug) {
    if (!unity_base || !table) return false;
    if (g_installed.load(std::memory_order_acquire)) return true;

    g_table = table;
    g_debug = debug;
    fn_umrz = reinterpret_cast<UmrzFn>(unity_base + build::kCharacterRefresh);
    fn_get_agent = reinterpret_cast<LookupPackFn>(unity_base + build::kContentGetAgent);
    fn_get_gloves = reinterpret_cast<LookupPackFn>(unity_base + build::kContentGetGloves);
    fn_handle_alloc = reinterpret_cast<HandleAllocFn>(unity_base + build::kAntiHandleAlloc);
    fn_handle_free = reinterpret_cast<HandleFreeFn>(unity_base + build::kAntiHandleFree);

    void* s_azts = shadowhook_hook_func_addr(reinterpret_cast<void*>(unity_base + build::kHookCharacterUpdate),
                                             reinterpret_cast<void*>(hk_azts), reinterpret_cast<void**>(&orig_azts));
    if (!s_azts) {
        LOGE("char_skin hook (wqv.azts) failed: %s", shadowhook_to_errmsg(shadowhook_get_errno()));
        return false;
    }
    void* s_nzne = shadowhook_hook_func_addr(reinterpret_cast<void*>(unity_base + build::kHookCharacterApply),
                                             reinterpret_cast<void*>(hk_nzne), reinterpret_cast<void**>(&orig_nzne));
    if (!s_nzne) {
        LOGE("char_skin hook (hfu.nzne) failed: %s", shadowhook_to_errmsg(shadowhook_get_errno()));
        shadowhook_unhook(s_azts);
        orig_azts = nullptr;
        return false;
    }
    void* s_term = shadowhook_hook_func_addr(reinterpret_cast<void*>(unity_base + build::kHookCharacterTerm),
                                             reinterpret_cast<void*>(hk_term), reinterpret_cast<void**>(&orig_term));
    if (!s_term) {
        LOGE("char_skin hook (wqv.OnTermination) failed: %s", shadowhook_to_errmsg(shadowhook_get_errno()));
        shadowhook_unhook(s_nzne);
        shadowhook_unhook(s_azts);
        orig_nzne = nullptr;
        orig_azts = nullptr;
        return false;
    }

    g_installed.store(true, std::memory_order_release);
    LOGI("char_skin hooks installed: wqv.azts=%p hfu.nzne=%p wqv.OnTermination=%p", s_azts, s_nzne, s_term);
    return true;
}

}  // namespace game
