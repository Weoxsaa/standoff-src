
// ================================================================================
// Verified source from @imguisource_bot
// Main chat/ch: @ImGui_Source_FIXNEY (ImGui Source)
// Reserve: @il2cpp_src (shit src 🧨)
// ================================================================================

#include "view_effects.h"

#include <atomic>

#include <shadowhook.h>

#include "../build_config.h"
#include "../core/view_effects.h"
#include "../platform/log.h"
#include "../platform/module.h"

namespace game {
namespace {

std::atomic<uint32_t> g_flags{0};   // bit0 no_flash, bit1 no_smoke (Nuar keeps the same layout in dword_441AE10)
using ViewFn = void (*)(void* self, void* arg, const void* method);
using HideFn = void (*)(void* self, const void* method);
// AAPCS64 ufb.bkaq(this, WeaponId, ValueTransform*, bool, out ParticleSystem, MethodInfo*, f32, f32, f32) -> bool (Nuar sub_262DA58).
using SmokeSpawnFn = bool (*)(void* self, uint32_t weapon_id, const void* vt, uint8_t flag,
                              void** out_ps, const void* method, float a7, float a8, float a9);
using GetGameObjectFn = void* (*)(void* component, const void* method);
using SetActiveFn = void (*)(void* go, bool active, const void* method);
using GetActiveSelfFn = bool (*)(void* go, const void* method);

ViewFn orig_blind = nullptr, orig_smoke = nullptr;
HideFn hide_blind = nullptr, hide_smoke = nullptr;
SmokeSpawnFn orig_smoke_spawn = nullptr;
GetGameObjectFn get_game_object_fn = nullptr;
SetActiveFn set_active_fn = nullptr;
GetActiveSelfFn get_active_self_fn = nullptr;
void* stub_blind = nullptr;
void* stub_smoke = nullptr;
void* stub_smoke_spawn = nullptr;

bool read_u64(uint64_t address, uint64_t& out) { return platform::read_u64(static_cast<uintptr_t>(address), out); }

struct SmokeWorldApi {
    bool alive(uint64_t o) const { return view::unity_alive(o, read_u64); }
    uint64_t get_game_object(uint64_t comp) const {
        return get_game_object_fn ? reinterpret_cast<uint64_t>(get_game_object_fn(reinterpret_cast<void*>(comp), nullptr)) : 0;
    }
    bool get_active_self(uint64_t go) const {
        return get_active_self_fn && get_active_self_fn(reinterpret_cast<void*>(go), nullptr);
    }
    void set_active(uint64_t go, bool v) const {
        if (set_active_fn) set_active_fn(reinterpret_cast<void*>(go), v, nullptr);
    }
};

view::SmokeWorldHider<SmokeWorldApi> g_smoke_world;

void hk_blind(void* self, void* list, const void* method) {
    if (hide_blind && view::should_hide(view::Effect::Blind, g_flags.load(std::memory_order_relaxed) & 1u, reinterpret_cast<uint64_t>(self), read_u64)) {
        hide_blind(self, nullptr);
        return;
    }
    orig_blind(self, list, method);
}

void hk_smoke(void* self, void* table, const void* method) {
    if (hide_smoke && view::should_hide(view::Effect::Smoke, g_flags.load(std::memory_order_relaxed) & 2u, reinterpret_cast<uint64_t>(self), read_u64)) {
        hide_smoke(self, nullptr);
        return;
    }
    orig_smoke(self, table, method);
}

bool hk_smoke_spawn(void* self, uint32_t weapon_id, const void* vt, uint8_t flag,
                    void** out_ps, const void* method, float a7, float a8, float a9) {
    const bool ok = orig_smoke_spawn(self, weapon_id, vt, flag, out_ps, method, a7, a8, a9);
    if (ok && out_ps && *out_ps) {
        const bool no_smoke = (g_flags.load(std::memory_order_relaxed) & 2u) != 0;
        SmokeWorldApi api;
        g_smoke_world.on_spawn(static_cast<uint8_t>(weapon_id & 0xFFu), reinterpret_cast<uint64_t>(*out_ps), no_smoke, api);
    }
    return ok;
}

}  // namespace

bool install_view_effects(uintptr_t unity_base) {
    if (!unity_base) return false;
    if (stub_blind || stub_smoke || stub_smoke_spawn) return true;
    hide_blind = reinterpret_cast<HideFn>(unity_base + build::kBlindHide);
    hide_smoke = reinterpret_cast<HideFn>(unity_base + build::kSmokeHide);
    get_game_object_fn = reinterpret_cast<GetGameObjectFn>(unity_base + build::kComponent_get_gameObject);
    set_active_fn = reinterpret_cast<SetActiveFn>(unity_base + build::kGameObject_SetActive);
    get_active_self_fn = reinterpret_cast<GetActiveSelfFn>(unity_base + build::kGameObject_get_activeSelf);
    stub_blind = shadowhook_hook_func_addr(reinterpret_cast<void*>(unity_base + build::kHookBlindShow), reinterpret_cast<void*>(hk_blind), reinterpret_cast<void**>(&orig_blind));
    if (!stub_blind) { LOGE("view effects: blind hook failed: %s", shadowhook_to_errmsg(shadowhook_get_errno())); return false; }
    stub_smoke = shadowhook_hook_func_addr(reinterpret_cast<void*>(unity_base + build::kHookSmokeShow), reinterpret_cast<void*>(hk_smoke), reinterpret_cast<void**>(&orig_smoke));
    if (!stub_smoke) {
        LOGE("view effects: smoke hook failed: %s", shadowhook_to_errmsg(shadowhook_get_errno()));
        shadowhook_unhook(stub_blind); stub_blind = nullptr;
        return false;
    }
    stub_smoke_spawn = shadowhook_hook_func_addr(reinterpret_cast<void*>(unity_base + build::kHookSmokeSpawn), reinterpret_cast<void*>(hk_smoke_spawn), reinterpret_cast<void**>(&orig_smoke_spawn));
    if (!stub_smoke_spawn) LOGW("view effects: ufb.bkaq world smoke hook failed: %s", shadowhook_to_errmsg(shadowhook_get_errno()));
    LOGI("view effects installed: blind=%p smoke_hud=%p smoke_world=%p", stub_blind, stub_smoke, stub_smoke_spawn);
    return true;
}

void publish_view_effects(const ViewEffectsConfig& c) {
    g_flags.store((c.no_flash ? 1u : 0u) | (c.no_smoke ? 2u : 0u), std::memory_order_relaxed);
}

void tick_view_effects() {
    if (!stub_smoke_spawn) return;
    if ((g_flags.load(std::memory_order_relaxed) & 2u) == 0 && g_smoke_world.tracked() > 0) {
        SmokeWorldApi api;
        g_smoke_world.restore_all(api);
    }
}

}  // namespace game
