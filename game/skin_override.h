
// ================================================================================
// Bot: @imguisource_bot | TG: @ImGui_Source_FIXNEY & @il2cpp_src
// ================================================================================

// Table WeaponId.Raw (one byte) -> SkinDefinition id wanted for that weapon. Pure logic, no game or Android dependencies
// (host-tested in tests/test_skin_override.cpp). The game-side swap is in weapon_meta.h / skin_hook.cpp.
#pragma once
#include <array>
#include <atomic>
#include <memory>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace game {

struct SkinAssignment { uint8_t weapon; uint32_t definition; };

// Nuar's own table (payload RVA 0x866E04, 1333 entries) turns three normal skins into their StatTrak definitions; all other entries map to themselves.
// Verified by reading that table (docs/NUAR_SKINCHANGER.md): {240329 -> 1240329 (weapon 15), 240330 -> 1240330 (43), 240406 -> 1240406 (11)}.
inline uint32_t remap_definition(uint32_t id, uint8_t weapon) {
    if (id == 240329 && weapon == 15) return 1240329;
    if (id == 240330 && weapon == 43) return 1240330;
    if (id == 240406 && weapon == 11) return 1240406;
    return id;
}

// Knives: the catalog gives the id of a concrete knife (72 = karambit ...) but the local player holds the default knife (70). Nuar's setter (sub_275F364) handles the knife
// group by wanting the chosen skin for EVERY knife weapon id, so whichever knife is in the snapshot gets it. Same ids (read from that function).
inline constexpr uint8_t kKnifeIds[] = {70, 71, 72, 73, 75, 77, 78, 79, 80, 81, 82, 83, 85, 86, 88, 123};
inline bool is_knife_id(uint8_t w) { for (uint8_t k : kKnifeIds) if (k == w) return true; return false; }

class SkinOverride {
public:
    static constexpr size_t kSlots = 256;
    struct Snapshot {
        std::array<uint32_t,kSlots> values{};
        size_t count=0;
        uint32_t desired(uint8_t weapon) const {return values[weapon];}
        size_t size() const {return count;}
    };
    // Hold one immutable generation for the entire game callback.
    std::shared_ptr<const Snapshot> snapshot() const {return std::atomic_load(&current_);}
    uint32_t desired(uint8_t weapon) const {return snapshot()->desired(weapon);}
    bool publish(const std::vector<SkinAssignment>& list) {
        auto next=std::make_shared<Snapshot>();
        for(const auto& a:list) {
            if(a.weapon==0||a.definition==0||a.definition>0x7fffffffu||next->values[a.weapon])return false;
            next->values[a.weapon]=remap_definition(a.definition,a.weapon);
        }
        uint32_t knife=0;
        for(const auto& a:list)if(is_knife_id(a.weapon)){knife=next->values[a.weapon];break;}
        if(knife)for(uint8_t k:kKnifeIds)if(!next->values[k])next->values[k]=knife;
        for(auto value:next->values)if(value)++next->count;
        std::atomic_store(&current_,std::shared_ptr<const Snapshot>(std::move(next)));
        return true;
    }
    size_t size() const {return snapshot()->size();}
private:
    std::shared_ptr<const Snapshot> current_=std::make_shared<const Snapshot>();
};

}  // namespace game
