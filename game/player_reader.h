
// ================================================================================
// Exclusive release:
// TG Bot: t.me/imguisource_bot
// TG 1: t.me/ImGui_Source_FIXNEY (ImGui Source)
// TG 2: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

// Players of the running match read straight from the game's network world (replaces the heap scan for `apr` objects).
// Every offset and the evidence behind it: docs/NUAR_ESP_DATA.md. Three refresh rates keep the cost low:
//   refresh_structure()  ~2 Hz   world -> registry -> pawns (net objects of type 1) and the objects their data lives in
//   refresh_values()     ~10 Hz  hp / armor / weapon / ammo of every pawn, name / team / money / ping of every actor (newest snapshot)
//   positions are read by the caller on every frame from `feet_tf` / `head_tf` (Unity Transforms, need the engine)
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "net_world.h"

namespace game {

struct TrackedPlayer {
    uint8_t id = 0;                    // actor id == OwnerId of the pawn's NetObjectId
    uint16_t instance = 0;
    bool is_local = false;
    uintptr_t pawn = 0;                // afd (network object) of the pawn
    uintptr_t nlo = 0, boe = 0;        // health state / weapons components
    uintptr_t umw = 0, animator = 0;   // untouchable component / CharacterBindings Animator (ziy+0x30 -> +0x30)
    uintptr_t feet_tf = 0, head_tf = 0;  // gkg+0x28 / gkg+0x30: managed UnityEngine.Transform objects
    // values (refresh_values)
    bool has_hp = false;
    uint16_t hp = 0, armor = 0;
    bool helmet = false;
    bool has_weapon = false;
    uint8_t weapon_id = 0, clip = 0;
    uint16_t reserve = 0;
    bool scoped = false, reloading = false, has_bomb = false, spawn_protect = false;
    std::vector<uint8_t> items;        // WeaponId.Raw of every item in the inventory
    bool has_actor = false;
    uint8_t team = 0;
    std::string name;
    uint16_t money = 0;
    bool has_ping = false;
    uint32_t ping = 0;
};

class PlayerReader {
public:
    explicit PlayerReader(const net::NetReader& nr) : nr_(nr) {}
    // `world` = *(local apr + 0x20); `local_pawn` = *(local apr + 0x18) (the local player's network object, gives the local actor id).
    bool refresh_structure(uintptr_t world, uintptr_t local_pawn, std::string* why = nullptr);
    void refresh_values();
    const std::vector<TrackedPlayer>& players() const { return players_; }
    uint8_t local_id() const { return local_id_; }
    uint8_t local_team() const { return local_team_; }
    uintptr_t world() const { return world_; }
    // boe (weapon container) layout: dump + Nuar code (sub_2697928 / sub_269782C / sub_261D050), measured where noted
    static constexpr uint32_t kBoeInventory = 0x20;     // six: zit<lhp> @+0x10 (array +0x10, count +0x18)   [dump: boe.six; read as list]
    static constexpr uint32_t kBoeWeaponState = 0x88;   // WeaponContext.WeaponState.Value._raw (WeaponContext @boe+0x30, field +0x68-0x10)  [dump]; Reload = 2 (enum bpw)
    static constexpr uint32_t kBoeAimState = 0x94;      // WeaponContext.AimState.Value (asq): InScope = 1   [dump + Nuar sub_269782C: byte @+148 == 1]
    static constexpr uint8_t kStateReload = 2, kStateInScope = 1;
    static constexpr uint8_t kWeaponIdBomb = 100;       // Nuar: weapon id 100 in the inventory sets the "has bomb" flag (sub_2697928)
    static constexpr uint32_t kMaxPing = 9999;   // larger values are rejected (Nuar rejects values above its own limit, constant not recovered)
private:
    const net::NetReader& nr_;
    std::vector<TrackedPlayer> players_;
    uintptr_t world_ = 0;
    uint8_t local_id_ = 0, local_team_ = 0;
};

}  // namespace game
