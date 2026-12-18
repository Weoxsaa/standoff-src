
// ================================================================================
// Shared via @imguisource_bot
// Follow ImGui Source: https://t.me/ImGui_Source_FIXNEY
// Follow shit src 🧨: https://t.me/il2cpp_src
// ================================================================================

#include "skin_hook.h"

#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/uio.h>
#include <unistd.h>

#include "build_config.h"
#include "platform/log.h"
#include "platform/module.h"
#include "shadowhook.h"
#include "weapon_meta.h"
#include "skin_scope.h"

namespace game {
namespace {

struct ProcMem {   // reads never fault (process_vm_readv on ourselves); writes only into memory that is readable right now
    bool read(uintptr_t a, void* out, size_t n) { return platform::read_bytes(a, out, n); }
    bool write(uintptr_t a, const void* src, size_t n) {
        iovec local{const_cast<void*>(src),n},remote{reinterpret_cast<void*>(a),n};
        return process_vm_writev(getpid(),&local,1,&remote,1,0)==static_cast<ssize_t>(n);
    }
};

struct LogObserver {
    static constexpr bool enabled = true;
    struct Seen { uint8_t owner, weapon; uint16_t meta; int32_t skin; };
    inline static Seen seen[64];
    inline static uint32_t n = 0;
    inline static uint32_t bad_seen[16];
    inline static uint32_t bad_n = 0;
    void operator()(uint8_t weapon, uint16_t meta, const wm::Meta* m) {
        if (!m) {   // the record points outside the registry
            const uint32_t key = (uint32_t(weapon) << 16) | meta;
            for (uint32_t i = 0; i < bad_n; ++i) if (bad_seen[i] == key) return;
            if (bad_n < 16) { bad_seen[bad_n++] = key; LOGI("skin record: weapon=%u meta_id=%u is NOT in the registry", unsigned(weapon), unsigned(meta)); }
            return;
        }
        const Seen s{m->owner(), weapon, meta, m->skin()};
        for (uint32_t i = 0; i < n; ++i)
            if (seen[i].owner == s.owner && seen[i].weapon == s.weapon && seen[i].meta == s.meta && seen[i].skin == s.skin) return;
        if (n >= sizeof seen / sizeof seen[0]) return;
        seen[n++] = s;
        LOGI("skin record: owner=%u weapon=%u meta_id=%u skin=%d", unsigned(s.owner), unsigned(s.weapon), unsigned(s.meta), s.skin);
    }
};

// Which snapshot lists are swapped (control file espfull.skinmode, one digit):
//   0 (default)  only when this ubg system belongs to the local player (NetObjectId.OwnerId of this+0x18 == local owner); every record with a wanted skin
//   1            only records whose registry entry has OwnerId == local owner (the first version; misses default weapons, see weapon_meta.h Match)
//   2            every system and record with a wanted skin - diagnostics only: enemies' weapons change on the local screen too
int g_mode = 0;
struct SysSeen { uintptr_t self; int owner; };
SysSeen g_sys_seen[16];
uint32_t g_sys_n = 0;                         // touched only under g_busy
void note_system(void* self, int sys_owner, int local_owner) {
    for (uint32_t i = 0; i < g_sys_n; ++i) if (g_sys_seen[i].self == reinterpret_cast<uintptr_t>(self)) return;
    if (g_sys_n >= sizeof g_sys_seen / sizeof g_sys_seen[0]) return;
    g_sys_seen[g_sys_n++] = {reinterpret_cast<uintptr_t>(self), sys_owner};
    LOGI("skin sys: self=%p system_owner=%d local_owner=%d (distinct systems so far: %u)", self, sys_owner, local_owner, g_sys_n);
}

// Diagnostics (espfull.skindebug): what the game's own weapon object (lhp) holds right after the original call, found with the game's own lookup.
using LookupFn = bool (*)(void* boe, uint8_t weapon, void** out, const void* method_info);
LookupFn g_lookup = nullptr;
uint32_t g_state_tick = 0;   // touched only under g_busy

// Animation data of the local player: the game keeps rewriting PlayerAnimationData.WeaponSkinId with the real skin (measured: the swap through the registry is
// seen for a moment and then gone), so the wanted skin is written again right after the game's own writes.
struct ScopeExit {std::function<void()> callback;~ScopeExit(){callback();}};

uintptr_t g_unity_base = 0;
// Diagnostics: who rewrites a weapon object's metadata copy (lhp.pndn setter), per distinct caller (RVA in libunity.so).
struct MetaCaller { uintptr_t rva; uint32_t n; uint32_t last_skin; uint8_t weapon; };
MetaCaller g_meta_callers[24];
std::atomic<uint32_t> g_meta_callers_n{0};
std::atomic<uint32_t> g_meta_calls{0};
std::atomic<uint32_t> g_busy_skips{0}, g_not_allowed{0};
bool g_meta_log = false;
void (*orig_set_meta)(void*, const void*, const void*) = nullptr;
void hk_set_meta(void* self, const void* p, const void* mi) {
    if (g_meta_log && self && p) {
        const uint8_t weapon = *reinterpret_cast<const uint8_t*>(reinterpret_cast<uintptr_t>(self) + 0x10);
        const int32_t skin = *reinterpret_cast<const int32_t*>(reinterpret_cast<uintptr_t>(p) + 4);
        const uintptr_t rva = reinterpret_cast<uintptr_t>(__builtin_return_address(0)) - g_unity_base;
        const uint32_t calls = ++g_meta_calls;
        uint32_t n = g_meta_callers_n.load();
        bool known = false;
        for (uint32_t i = 0; i < n && i < 24; ++i)
            if (g_meta_callers[i].rva == rva && g_meta_callers[i].weapon == weapon) { ++g_meta_callers[i].n; g_meta_callers[i].last_skin = uint32_t(skin); known = true; break; }
        if (!known && n < 24) {
            g_meta_callers[n] = {rva, 1, uint32_t(skin), weapon};
            g_meta_callers_n.store(n + 1);
            LOGI("skin meta setter: new caller rva=0x%llx weapon=%u SkinId=%d (lhp=%p)", static_cast<unsigned long long>(rva), unsigned(weapon), skin, self);
        }
        if ((calls % 3000) == 0) {
            n = g_meta_callers_n.load();
            for (uint32_t i = 0; i < n && i < 24; ++i)
                LOGI("skin meta setter: caller rva=0x%llx weapon=%u calls=%u last SkinId=%d", static_cast<unsigned long long>(g_meta_callers[i].rva), unsigned(g_meta_callers[i].weapon), g_meta_callers[i].n, int32_t(g_meta_callers[i].last_skin));
        }
    }
    orig_set_meta(self, p, mi);
}

bool g_observe = false;
uint32_t g_obs_tick = 0;     // under g_busy
std::atomic<uint32_t> g_obs_anim_tick{0};

SkinOverride* g_table = nullptr;
std::atomic<int> g_owner{-1};                 // forced by the user (espfull.owner), -1 = derive
std::atomic<uintptr_t> g_local_apr{0};
int g_derived = -1;                           // touched only under g_busy
uintptr_t g_derived_for = 0;
bool g_debug = false;
uint16_t (*g_add)(void*, const void*, const void*) = nullptr;
void (*g_write)(void*, uint16_t, const void*, const void*) = nullptr;
bool (*g_exists)(void*, uint16_t, const void*) = nullptr;
void (*orig_vhzb)(void*, void*, const void*) = nullptr;
wm::SkinSwapper g_swapper;
std::atomic_flag g_busy = ATOMIC_FLAG_INIT;   // the swapper keeps state; a concurrent or re-entrant call just skips the swap

void log_weapon_state(ProcMem& mem, void* self, const wm::Change* ch, size_t n) {
    if (!g_lookup || (++g_state_tick % 120) != 1) return;
    uint64_t boe = 0;
    if (!mem.read(reinterpret_cast<uintptr_t>(self) + 0x58, &boe, 8) || !wm::plausible_ref(boe)) return;
    for (size_t i = 0; i < n; ++i) {
        uint8_t weapon = 0;
        if (!mem.read(ch[i].record - 2, &weapon, 1)) continue;
        void* obj = nullptr;
        const bool found = g_lookup(reinterpret_cast<void*>(boe), weapon, &obj, nullptr);
        uint8_t wid = 0; int32_t skin = 0; uint16_t meta = 0;
        if (found && obj && wm::plausible_ref(reinterpret_cast<uintptr_t>(obj))) {
            const uintptr_t o = reinterpret_cast<uintptr_t>(obj);
            mem.read(o + 0x10, &wid, 1); mem.read(o + 0x1C, &skin, 4); mem.read(o + 0xD0, &meta, 2);
        }
        LOGI("skin state: weapon=%u found=%d obj=%p obj.weapon=%u obj.skin=%d obj.meta_id=%u (snapshot id was %u, swapped to %u)",
             unsigned(weapon), int(found), obj, unsigned(wid), skin, unsigned(meta), unsigned(ch[i].original), unsigned(ch[i].swapped));
    }
}

// The weapon metadata source is scoped around hmij; no permanent SkinId-only
// write that leaves a real MetaId paired with an unrelated selected skin.
// Observe mode: the state of the game's weapon object (found with the game's own lookup), the registry and the animation data, once in a while.
std::string hex_of(ProcMem& mem, uintptr_t a, size_t n) {
    std::string out;
    uint8_t b[64];
    if (n > sizeof b || !mem.read(a, b, n)) return "?";
    char t[4];
    for (size_t i = 0; i < n; ++i) { std::snprintf(t, sizeof t, "%02x", b[i]); out += t; }
    return out;
}
void observe_ubg(ProcMem& mem, void* self) {
    if ((++g_obs_tick % 240) != 1 || !g_lookup) return;
    const uintptr_t sys = reinterpret_cast<uintptr_t>(self);
    uint64_t boe = 0, reg = 0;
    mem.read(sys + 0x58, &boe, 8);
    mem.read(sys + wm::kSystemRegistryField, &reg, 8);
    wm::ListView rl;
    if (wm::plausible_ref(reg) && wm::load_list(mem, static_cast<uintptr_t>(reg), wm::kRegistryListField, rl)) {
        std::string ents;
        for (int32_t i = 0; i < rl.size && i < 6; ++i) { wm::Meta m; if (wm::read_meta(mem, rl, uint32_t(i), m)) ents += " [" + std::to_string(i) + ": owner=" + std::to_string(m.owner()) + " skin=" + std::to_string(m.skin()) + "]"; }
        LOGI("observe: registry list=%p size=%d cap=%d%s", reinterpret_cast<void*>(rl.list), rl.size, rl.capacity, ents.c_str());
    }
    if (!wm::plausible_ref(boe)) return;
    for (uint8_t weapon : {uint8_t(43), uint8_t(70)}) {
        void* obj = nullptr;
        const bool found = g_lookup(reinterpret_cast<void*>(boe), weapon, &obj, nullptr);
        if (!found || !obj) { LOGI("observe: weapon=%u lookup found=%d", unsigned(weapon), int(found)); continue; }
        const uintptr_t o = reinterpret_cast<uintptr_t>(obj);
        uint16_t meta = 0;
        mem.read(o + 0xD0, &meta, 2);
        LOGI("observe: weapon=%u lhp=%p meta_id=%u copy(+0x18..+0xcf)=%s tail(+0xd0..+0xef)=%s", unsigned(weapon), obj, unsigned(meta), hex_of(mem, o + 0x18, 64).c_str(), hex_of(mem, o + 0xD0, 32).c_str());
    }
}
void observe_anim(ProcMem& mem, void* self) {
    if ((++g_obs_anim_tick % 480) != 1) return;
    uint64_t anim = 0, boe = 0, lhp = 0;
    mem.read(reinterpret_cast<uintptr_t>(self) + build::kLqg_AnimationData, &anim, 8);
    mem.read(reinterpret_cast<uintptr_t>(self) + build::kLqg_WeaponContainer, &boe, 8);
    if (wm::plausible_ref(boe)) mem.read(boe + build::kBoe_CurrentWeapon, &lhp, 8);
    uint8_t aw = 0; int32_t as = 0, ls = 0; uint16_t lm = 0; uint8_t lw = 0;
    if (wm::plausible_ref(anim)) { mem.read(anim + build::kAnim_WeaponId, &aw, 1); mem.read(anim + build::kAnim_WeaponSkinId, &as, 4); }
    if (wm::plausible_ref(lhp)) { mem.read(lhp + build::kLhp_WeaponId, &lw, 1); mem.read(lhp + build::kLhp_SkinId, &ls, 4); mem.read(lhp + 0xD0, &lm, 2); }
    LOGI("observe: hmij lqg=%p animData=%p weapon=%u WeaponSkinId=%d | current lhp=%p weapon=%u skin=%d meta_id=%u", self, reinterpret_cast<void*>(anim), unsigned(aw), as, reinterpret_cast<void*>(lhp), unsigned(lw), ls, unsigned(lm));
}

void animate_skin(void* self,const std::function<void()>& original) {
    // Matches Nuar: weapon skins flow strictly through ubg.vhzb without mutating lhp+0x1C inside lqg.hmij.
    original();
    if(g_observe&&self){
        ProcMem mem;wm::LocalIdentity identity;
        if(identity.capture(mem,g_local_apr.load(std::memory_order_relaxed))&&identity.matches(mem,reinterpret_cast<uintptr_t>(self)))
            observe_anim(mem,self);
    }
}

void hk_vhzb(void* self, void* eqf, const void* mi) {
    if(g_observe){
        orig_vhzb(self,eqf,mi);
        if(self&&!g_busy.test_and_set(std::memory_order_acquire)){
            ScopeExit unlock{[]{g_busy.clear(std::memory_order_release);}};
            ProcMem mem;observe_ubg(mem,self);
        }
        return;
    }
    wm::Change changes[wm::kMaxRecords];
    size_t n = 0;
    const auto selected=g_table?g_table->snapshot():nullptr;
    const bool active = selected && self && eqf && (selected->size() > 0 || g_swapper.has_pending_rollback() || g_debug);
    if (active && !g_busy.test_and_set(std::memory_order_acquire)) {
        ProcMem mem;
        ScopeExit restore{[&]{
            if(n)g_swapper.restore(mem,reinterpret_cast<uintptr_t>(eqf),changes,n);
            g_busy.clear(std::memory_order_release);
        }};
        // Forced owner wins; otherwise read it from the exact current local object.
        int owner = g_owner.load(std::memory_order_relaxed);
        if (owner < 0) {
            const uintptr_t apr = g_local_apr.load(std::memory_order_relaxed);
            const int now = wm::local_owner(mem,apr);
            if(g_debug&&(now!=g_derived||apr!=g_derived_for))LOGI("skin: local owner derived from apr=%p -> %d",reinterpret_cast<void*>(apr),now);
            g_derived=now;g_derived_for=apr;
            owner = g_derived;
        }
        wm::Match match = wm::Match::RegistryOwner;
        bool allowed = true;
        if (g_mode != 1) {
            match = wm::Match::CallerDecides;
            const int sys = wm::local_owner(mem, reinterpret_cast<uintptr_t>(self));   // ubg is an afo: net object at +0x18 (see wm::local_owner)
            if (g_debug) note_system(self, sys, owner);
            if (g_mode == 0) allowed = sys >= 0 && owner >= 0 && sys == owner;
            if (!allowed) ++g_not_allowed;
            else if (owner < 0) owner = 0;   // mode 2: no owner needed, apply() only wants a valid number
        }
        g_swapper.set_match(match);
        struct LookupCtx { ProcMem* mem; uintptr_t sys; } lctx{&mem, reinterpret_cast<uintptr_t>(self)};
        g_swapper.set_lookup([](void* c, uint8_t weapon) -> uintptr_t {   // the game's own lookup of the weapon object
            auto* x = static_cast<LookupCtx*>(c);
            uint64_t boe = 0;
            if (!g_lookup || !x->mem->read(x->sys + 0x58, &boe, 8) || !wm::plausible_ref(boe)) return 0;
            void* obj = nullptr;
            if (!g_lookup(reinterpret_cast<void*>(boe), weapon, &obj, nullptr) || !wm::plausible_ref(reinterpret_cast<uintptr_t>(obj))) return 0;
            return reinterpret_cast<uintptr_t>(obj);
        }, &lctx);
        wm::LocalIdentity identity;
        // Match the exact current pawn/world/instance, as original 2677B10 does.
        allowed=allowed&&identity.capture(mem,g_local_apr.load(std::memory_order_relaxed))
            &&identity.matches(mem,reinterpret_cast<uintptr_t>(self));
        uint64_t registry = 0;
        if (allowed && mem.read(reinterpret_cast<uintptr_t>(self) + wm::kSystemRegistryField, &registry, 8) && wm::plausible_ref(registry)) {
            auto add = [](uintptr_t reg, const wm::Meta* meta) -> uint32_t { return g_add(reinterpret_cast<void*>(reg), meta->b, nullptr); };
            auto write = [](uintptr_t reg, uint16_t id, const wm::Meta* meta) {
                if (g_write) g_write(reinterpret_cast<void*>(reg), id, meta->b, nullptr);
            };
            auto exists = [](uintptr_t reg, uint16_t id) -> bool {
                return g_exists ? g_exists(reinterpret_cast<void*>(reg), id, nullptr) : true;
            };
            if (g_debug) n = g_swapper.apply(mem, registry, reinterpret_cast<uintptr_t>(eqf), *selected, owner, add, changes, LogObserver{}, write, exists);
            else n = g_swapper.apply(mem, registry, reinterpret_cast<uintptr_t>(eqf), *selected, owner, add, changes, wm::NoObserver{}, write, exists);
        }
        orig_vhzb(self, eqf, mi);
        if (g_debug && n) log_weapon_state(mem, self, changes, n);
        if (g_observe) observe_ubg(mem, self);
        if (g_debug) {
            const auto& st = g_swapper.stats();
            if (st.calls % 600 == 1)
                LOGI("skin stats: calls=%u swapped=%u appended=%u reused=%u stale=%u bad_lists=%u add_rejected=%u disabled=%d registry=%d (smallest seen %d) wanted_seen=%u no_entry=%u same=%u from_lhp=%u busy_skips=%u not_allowed=%u", st.calls, st.swapped, st.appended, st.reused, st.stale, st.bad_lists, st.add_rejected, int(st.disabled), int(st.reg_now), int(st.reg_base), st.wanted_seen, st.skip_no_entry, st.skip_same, st.from_lhp, g_busy_skips.load(), g_not_allowed.load());
        }
        return;
    }
    if (active) ++g_busy_skips;
    orig_vhzb(self, eqf, mi);
}

}  // namespace

void set_skin_local_player(uintptr_t apr) { g_local_apr.store(apr, std::memory_order_relaxed); }
void set_skin_observe(bool on) { g_observe = on; }
void skin_animation(void* self,const std::function<void()>& original) { animate_skin(self,original); }

bool install_skin_hook(uintptr_t unity_base, SkinOverride* table, int owner, bool debug, int mode) {
    if (!unity_base || !table) return false;
    g_table = table;
    g_debug = debug;
    g_mode = (mode >= 0 && mode <= 2) ? mode : 0;
    g_owner.store(owner >= 0 && owner <= 255 ? owner : -1);
    g_add = reinterpret_cast<uint16_t (*)(void*, const void*, const void*)>(unity_base + build::kRegistryAdd);
    g_write = reinterpret_cast<void (*)(void*, uint16_t, const void*, const void*)>(unity_base + build::kRegistryWrite);
    g_exists = reinterpret_cast<bool (*)(void*, uint16_t, const void*)>(unity_base + build::kRegistryExists);
    g_lookup = reinterpret_cast<LookupFn>(unity_base + build::kWeaponLookup);
    g_unity_base = unity_base;
    g_meta_log = debug;
    void* stub = shadowhook_hook_func_addr(reinterpret_cast<void*>(unity_base + build::kHookWeaponSystem), reinterpret_cast<void*>(hk_vhzb),
                                           reinterpret_cast<void**>(&orig_vhzb));
    if (!stub) {
        LOGE("skin hook (ubg.vhzb) failed: %s", shadowhook_to_errmsg(shadowhook_get_errno()));
        g_table = nullptr;
        return false;
    }
    LOGI("skin hook installed: ubg.vhzb=%p owner=%d debug=%d mode=%d", stub, g_owner.load(), int(debug), g_mode);
    if (debug) {   // diagnostics only
        const uintptr_t target = unity_base + build::kHookWeaponMetaSet;
        void* stub_meta = shadowhook_hook_func_addr(reinterpret_cast<void*>(target), reinterpret_cast<void*>(hk_set_meta), reinterpret_cast<void**>(&orig_set_meta));
        if (!stub_meta) LOGW("skin meta setter hook failed: %s", shadowhook_to_errmsg(shadowhook_get_errno()));
        else if (std::memcmp(reinterpret_cast<const void*>(target + 4), build::kWeaponMetaSetTail, sizeof build::kWeaponMetaSetTail) != 0) {
            LOGE("skin meta setter hook: bytes after the first instruction changed, undoing");
            shadowhook_unhook(stub_meta);
            orig_set_meta = nullptr;
        } else LOGI("skin meta setter hook installed: lhp.pndn setter=%p (4-byte branch, neighbours intact)", stub_meta);
    }
    // main.cpp owns lqg.hmij for both skin updates and scoped Third Person poses.
    return true;
}

}  // namespace game
