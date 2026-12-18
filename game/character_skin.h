
// ================================================================================
// ##################################################
// # Bot: t.me/imguisource_bot
// # Main: t.me/ImGui_Source_FIXNEY (ImGui Source)
// # Two: t.me/il2cpp_src (shit src 🧨)
// ##################################################
// ================================================================================

// Character skinchanger (gloves + T/CT agents) ported from Nuar sub_271A928 / sub_271ABDC / sub_271B13C.
//
// Mechanism:
//   - wqv.azts() updates a player's character appearance; we identify the local player's wqv via LocalIdentity (afo).
//   - Inside local wqv.azts(), hfu.nzne(baseAgent, overrideAgent, gloves, glovesPattern, videoSettings, lifetime)
//     is called. We classify the local team by checking whether baseAgent is in aro.bkxh (+0x38, T) or aro.hxxm (+0x30, CT),
//     then look up the chosen Agent pack via aro.gmzx(defId) and Gloves pack via aro.zzzs(defId).
//   - When the user changes gloves/agents in the menu, tick_character_skins() (on the game thread from apr.ouni)
//     calls wqv.umrz(local_wqv, 0, nullptr) to immediately rebuild the character visuals (or revert to stock when 0).
//   - wqv.OnTermination clears the tracked local_wqv pointer so match/round transitions never dereference stale objects.
#pragma once
#include <cmath>
#include <cstdint>
#include <mutex>

#include "weapon_meta.h"

namespace game {

struct CharacterLoadout {
    uint32_t gloves = 0;
    float gloves_pattern = 0.f;
    uint32_t agent_t = 0;
    uint32_t agent_ct = 0;

    bool empty() const { return gloves == 0 && agent_t == 0 && agent_ct == 0; }
    bool operator==(const CharacterLoadout& o) const {
        return gloves == o.gloves && gloves_pattern == o.gloves_pattern &&
               agent_t == o.agent_t && agent_ct == o.agent_ct;
    }
};

class CharacterSkinTable {
public:
    struct Snapshot {
        CharacterLoadout loadout;
        uint64_t revision = 0;
    };

    bool publish(const CharacterLoadout& next) {
        if (!std::isfinite(next.gloves_pattern) || next.gloves > 0x7fffffffu ||
            next.agent_t > 0x7fffffffu || next.agent_ct > 0x7fffffffu)
            return false;
        std::lock_guard<std::mutex> lock(mu_);
        if (loadout_ == next) return true;
        loadout_ = next;
        ++revision_;
        return true;
    }

    Snapshot snapshot() const {
        std::lock_guard<std::mutex> lock(mu_);
        return {loadout_, revision_};
    }

private:
    mutable std::mutex mu_;
    CharacterLoadout loadout_{};
    uint64_t revision_ = 0;
};

namespace character_skin {

inline constexpr uint32_t kAroCtList = 0x30; // aro.hxxm: List<IContentPack<sig>>
inline constexpr uint32_t kAroTList = 0x38;  // aro.bkxh: List<IContentPack<sig>>
inline constexpr int32_t kMaxTeamList = 64;

template <class Mem>
bool list_contains_ref(Mem& mem, uintptr_t aro, uint32_t list_field, uintptr_t needle) {
    if (!wm::plausible_ref(aro) || !wm::plausible_ref(needle)) return false;
    wm::ListView lv;
    if (!wm::load_list(mem, aro, list_field, lv) || lv.size <= 0 || lv.size > kMaxTeamList) return false;
    uint64_t ptrs[kMaxTeamList]{};
    if (!mem.read(lv.data(), ptrs, size_t(lv.size) * sizeof(uint64_t))) return false;
    for (int32_t i = 0; i < lv.size; ++i)
        if (ptrs[i] == needle) return true;
    return false;
}

// Mirrors Nuar sub_271C16C: returns 1 for T (aro.bkxh), 2 for CT (aro.hxxm), 0 if neither or ambiguous.
template <class Mem>
int classify_agent_team(Mem& mem, uintptr_t aro, uintptr_t base_agent) {
    const bool in_t = list_contains_ref(mem, aro, kAroTList, base_agent);
    const bool in_ct = list_contains_ref(mem, aro, kAroCtList, base_agent);
    if (in_t == in_ct) return 0;
    return in_t ? 1 : 2;
}

inline uint32_t desired_agent_for_team(const CharacterLoadout& loadout, int team) {
    if (team == 1) return loadout.agent_t;
    if (team == 2) return loadout.agent_ct;
    return 0;
}

}  // namespace character_skin

bool install_character_skin_hooks(uintptr_t unity_base, CharacterSkinTable* table, bool debug);
void set_character_skin_local_player(uintptr_t apr);
// Called on the game thread (from apr.ouni) to trigger live wqv.umrz refresh when loadout revision changes.
void tick_character_skins();

}  // namespace game
