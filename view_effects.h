
// ================================================================================
// Скачано через бота @imguisource_bot
// Каналы проекта:
// -> ImGui Source: t.me/ImGui_Source_FIXNEY
// -> shit src 🧨: t.me/il2cpp_src
// ================================================================================

// No-flash / no-smoke decision logic (Nuar publisher sub_262AA64, hooks sub_262D5FC / sub_262D774, named.c:2647925, 2649568, 2649618).
// Pure functions: the memory reader is injected so the checks run on the host. Nuar's own checks are mirrored exactly:
//   sub_2678BD0(p)  p > 0x100000000 and 8-byte aligned                    -> managed_pointer
//   sub_2678D08(o)  managed_pointer(o) and *(o+16) != 0 (native handle)   -> unity_alive
//   blind handler   enabled && alive(this) && managed_pointer(*(this+144)) -> hide via gsbl instead of the original
//   smoke handler   enabled && alive(this) && managed_pointer(*(this+128)) -> hide via tsed instead of the original
#pragma once
#include <cstdint>

namespace view {

inline constexpr uint64_t kBlindPoolOffset = 144;   // GrenadeBlindEffectView.opcx  Dictionary<byte,kmg>
inline constexpr uint64_t kSmokePoolOffset = 128;   // GrenadeSmokeEffectView.vcfk  jrz<SmokeEffectView>
inline constexpr uint64_t kNativeHandleOffset = 16; // UnityEngine.Object.m_CachedPtr

enum class Effect { Blind, Smoke };

inline bool managed_pointer(uint64_t p) { return p > 0x100000000ull && (p & 7) == 0; }

template <class ReadU64>
bool unity_alive(uint64_t object, ReadU64&& read_u64) {
    if (!managed_pointer(object)) return false;
    uint64_t native = 0;
    return read_u64(object + kNativeHandleOffset, native) && native != 0;
}

// true: skip the original and call the matching "hide" method instead.
template <class ReadU64>
bool should_hide(Effect effect, bool enabled, uint64_t self, ReadU64&& read_u64) {
    if (!enabled || !unity_alive(self, read_u64)) return false;
    uint64_t pool = 0;
    const uint64_t offset = effect == Effect::Blind ? kBlindPoolOffset : kSmokePoolOffset;
    return read_u64(self + offset, pool) && managed_pointer(pool);
}

// World smoke particle hider (Nuar sub_262DA58 -> sub_262CED0, hook ufb.bkaq, WeaponId == 92).
// Tracks active smoke visual GameObjects, hides them when no_smoke is enabled, and restores activeSelf when disabled.
template <class Api>
class SmokeWorldHider {
public:
    static constexpr uint8_t kSmokeWeaponId = 92;
    static constexpr int kMaxTracked = 64;

    bool on_spawn(uint8_t weapon_id, uint64_t particle_system, bool no_smoke_enabled, Api& api) {
        if (weapon_id != kSmokeWeaponId || !api.alive(particle_system)) return false;
        const uint64_t go = api.get_game_object(particle_system);
        if (!api.alive(go)) return false;
        if (!no_smoke_enabled) return false;

        // Deduplicate and prune dead entries.
        int free_slot = -1;
        for (int i = 0; i < kMaxTracked; ++i) {
            if (slots_[i].go == go) {
                api.set_active(go, false);
                return true;
            }
            if (slots_[i].go != 0 && !api.alive(slots_[i].go)) slots_[i] = {};
            if (free_slot < 0 && slots_[i].go == 0) free_slot = i;
        }
        const bool was_active = api.get_active_self(go);
        api.set_active(go, false);
        if (free_slot >= 0) {
            slots_[free_slot] = {go, was_active};
            ++count_;
        }
        return true;
    }

    // Restores all hidden live smoke GameObjects when no_smoke is turned off.
    int restore_all(Api& api) {
        int restored = 0;
        for (int i = 0; i < kMaxTracked; ++i) {
            if (slots_[i].go == 0) continue;
            if (api.alive(slots_[i].go) && slots_[i].was_active && !api.get_active_self(slots_[i].go)) {
                api.set_active(slots_[i].go, true);
                ++restored;
            }
            slots_[i] = {};
        }
        count_ = 0;
        return restored;
    }

    int tracked() const {
        int n = 0;
        for (int i = 0; i < kMaxTracked; ++i) if (slots_[i].go != 0) ++n;
        return n;
    }

private:
    struct Slot { uint64_t go = 0; bool was_active = false; };
    Slot slots_[kMaxTracked]{};
    int count_ = 0;
};

}  // namespace view
