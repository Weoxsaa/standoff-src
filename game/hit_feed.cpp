
// ================================================================================
// Do not re-upload without credits:
// Bot: @imguisource_bot
// ImGui Source: @ImGui_Source_FIXNEY
// shit src 🧨: @il2cpp_src
// ================================================================================

#include "hit_feed.h"

#include <atomic>

#include <shadowhook.h>

#include "../build_config.h"
#include "../platform/log.h"
#include "../platform/module.h"
#include "hitbox_reader.h"
#include "hit_sound.h"
#include "world_source.h"

namespace game {
namespace {

using DamageFn = void (*)(void* self, const void* damage, const void* method);
DamageFn orig_damage = nullptr;
void* stub_damage = nullptr;
std::atomic<uint8_t> g_local_owner{0};
std::atomic<uint32_t> g_seen{0}, g_kept{0};

void hk_damage(void* self, const void* damage, const void* method) {
    uint8_t buf[hitfeed::kDamageBytes];
    hitfeed::Damage d;
    const uint8_t local = g_local_owner.load(std::memory_order_relaxed);
    if (damage && local != 0 && platform::read_bytes(reinterpret_cast<uintptr_t>(damage), buf, sizeof buf) && hitfeed::parse_damage(buf, sizeof buf, d)) {
        g_seen.fetch_add(1, std::memory_order_relaxed);
        if (d.producer_owner == local && hit_store().push(d, hitbox::bone_group(d.bone), now_ms())) {
            trigger_hit_sound();
            const uint32_t n = g_kept.fetch_add(1, std::memory_order_relaxed) + 1;
            if (n <= 8) LOGI("hit feed: #%u damage=%d bone=%d weapon=%u", n, d.damage, d.bone, unsigned(d.weapon));
        }
    }
    orig_damage(self, damage, method);
}

}  // namespace

hitfeed::Store& hit_store() { static hitfeed::Store s; return s; }

void set_hit_local_owner(uint8_t owner) { g_local_owner.store(owner, std::memory_order_relaxed); }

bool install_hit_feed(uintptr_t unity_base) {
    if (!unity_base) return false;
    if (stub_damage) return true;
    stub_damage = shadowhook_hook_func_addr(reinterpret_cast<void*>(unity_base + build::kHookDamageApply), reinterpret_cast<void*>(hk_damage), reinterpret_cast<void**>(&orig_damage));
    if (!stub_damage) { LOGE("hit feed: hook failed: %s", shadowhook_to_errmsg(shadowhook_get_errno())); return false; }
    LOGI("hit feed installed: byn.hnav=%p", stub_damage);
    return true;
}

}  // namespace game
