
// ================================================================================
// ##################################################
// # Bot: t.me/imguisource_bot
// # Main: t.me/ImGui_Source_FIXNEY (ImGui Source)
// # Two: t.me/il2cpp_src (shit src 🧨)
// ##################################################
// ================================================================================

#include "game/character_skin.h"
#include "game/weapon_meta.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <limits>
#include <unordered_map>
#include <vector>

namespace {

struct FakeMem {
    std::unordered_map<uintptr_t, std::vector<uint8_t>> regions;

    uintptr_t alloc(size_t size, uintptr_t addr) {
        regions[addr] = std::vector<uint8_t>(size, 0);
        return addr;
    }

    bool read(uintptr_t addr, void* out, size_t n) const {
        for (const auto& [base, buf] : regions) {
            if (addr >= base && addr + n <= base + buf.size()) {
                std::memcpy(out, buf.data() + (addr - base), n);
                return true;
            }
        }
        return false;
    }

    bool write(uintptr_t addr, const void* src, size_t n) {
        for (auto& [base, buf] : regions) {
            if (addr >= base && addr + n <= base + buf.size()) {
                std::memcpy(buf.data() + (addr - base), src, n);
                return true;
            }
        }
        return false;
    }

    template <class T>
    void put(uintptr_t addr, const T& v) {
        assert(write(addr, &v, sizeof(T)));
    }
};

void test_character_table_and_team_classification() {
    game::CharacterSkinTable table;
    assert(table.snapshot().revision == 0);
    assert(table.snapshot().loadout.empty());

    // Reject NaN pattern and out-of-range ids
    assert(!table.publish({3000, std::numeric_limits<float>::quiet_NaN(), 0, 0}));
    assert(!table.publish({0x80000000u, 0.f, 0, 0}));

    // Publish valid gloves + T/CT agents
    assert(table.publish({3017, 0.25f, 10005, 10003}));
    auto s1 = table.snapshot();
    assert(s1.revision == 1);
    assert(s1.loadout.gloves == 3017 && s1.loadout.agent_t == 10005 && s1.loadout.agent_ct == 10003);

    // Same loadout does not bump revision
    assert(table.publish({3017, 0.25f, 10005, 10003}));
    assert(table.snapshot().revision == 1);

    // Clearing loadout bumps revision (triggers live wqv.umrz revert)
    assert(table.publish({0, 0.f, 0, 0}));
    assert(table.snapshot().revision == 2);
    assert(table.snapshot().loadout.empty());

    // Team classification via aro.bkxh (+0x38 T) and aro.hxxm (+0x30 CT)
    FakeMem mem;
    const uintptr_t aro = mem.alloc(0x80, 0x200000000ULL);
    const uintptr_t ct_list = mem.alloc(0x40, 0x200001000ULL);
    const uintptr_t ct_items = mem.alloc(0x80, 0x200002000ULL);
    const uintptr_t t_list = mem.alloc(0x40, 0x200003000ULL);
    const uintptr_t t_items = mem.alloc(0x80, 0x200004000ULL);

    const uintptr_t pack_t1 = 0x200010000ULL;
    const uintptr_t pack_ct1 = 0x200020000ULL;
    const uintptr_t pack_both = 0x200030000ULL;
    const uintptr_t pack_unknown = 0x200040000ULL;

    mem.put(aro + 0x30, ct_list);
    mem.put(aro + 0x38, t_list);

    mem.put(ct_list + 0x10, ct_items);
    mem.put<int32_t>(ct_list + 0x18, 2);
    mem.put<int32_t>(ct_items + 0x18, 4);
    mem.put(ct_items + 0x20, pack_ct1);
    mem.put(ct_items + 0x28, pack_both);

    mem.put(t_list + 0x10, t_items);
    mem.put<int32_t>(t_list + 0x18, 2);
    mem.put<int32_t>(t_items + 0x18, 4);
    mem.put(t_items + 0x20, pack_t1);
    mem.put(t_items + 0x28, pack_both);

    assert(game::character_skin::classify_agent_team(mem, aro, pack_t1) == 1);
    assert(game::character_skin::classify_agent_team(mem, aro, pack_ct1) == 2);
    assert(game::character_skin::classify_agent_team(mem, aro, pack_both) == 0);
    assert(game::character_skin::classify_agent_team(mem, aro, pack_unknown) == 0);

    const game::CharacterLoadout ld{3017, 0.f, 10005, 10003};
    assert(game::character_skin::desired_agent_for_team(ld, 1) == 10005);
    assert(game::character_skin::desired_agent_for_team(ld, 2) == 10003);
    assert(game::character_skin::desired_agent_for_team(ld, 0) == 0);
}

void test_weapon_rollback_on_clear() {
    FakeMem mem;
    const uintptr_t reg_obj = mem.alloc(0x40, 0x300000000ULL);
    const uintptr_t reg_list = mem.alloc(0x40, 0x300001000ULL);
    const uintptr_t reg_items = mem.alloc(0x1000, 0x300002000ULL);
    const uintptr_t eqf = mem.alloc(0x80, 0x300010000ULL);
    const uintptr_t snap_list = mem.alloc(0x40, 0x300011000ULL);
    const uintptr_t snap_items = mem.alloc(0x200, 0x300012000ULL);

    mem.put(reg_obj + game::wm::kRegistryListField, reg_list);
    mem.put(reg_list + 0x10, reg_items);
    mem.put<int32_t>(reg_list + 0x18, 1);
    mem.put<int32_t>(reg_items + 0x18, 32);

    // Original stock WeaponMetaData at index 0 (owner=1, skin=0)
    game::wm::Meta stock{};
    stock.b[0] = 1;
    stock.set_skin(0);
    mem.write(reg_items + 0x20, stock.b, game::wm::kMetaSize);

    // Snapshot list with 1 weapon (weapon=44 AKR, meta_id=0)
    mem.put(eqf + game::wm::kSnapshotListField, snap_list);
    mem.put(snap_list + 0x10, snap_items);
    mem.put<int32_t>(snap_list + 0x18, 1);
    mem.put<int32_t>(snap_items + 0x18, 8);
    uint8_t rec[16]{};
    rec[0] = 44;
    rec[2] = 0;
    rec[3] = 0;
    mem.write(snap_items + 0x20, rec, 16);

    auto add = [&](uintptr_t, const game::wm::Meta* m) -> uint32_t {
        int32_t sz = 0;
        mem.read(reg_list + 0x18, &sz, 4);
        mem.write(reg_items + 0x20 + uintptr_t(sz) * game::wm::kMetaSize, m->b, game::wm::kMetaSize);
        int32_t next_sz = sz + 1;
        mem.write(reg_list + 0x18, &next_sz, 4);
        return uint32_t(sz);
    };

    game::wm::SkinSwapper swapper;
    swapper.set_match(game::wm::Match::CallerDecides);

    // 1. Apply skin 240100 to weapon 44
    game::SkinOverride ov;
    assert(ov.publish({{44, 240100}}));
    game::wm::Change ch[game::wm::kMaxRecords];
    size_t n = swapper.apply(mem, reg_obj, eqf, ov, 1, add, ch);
    assert(n == 1 && swapper.has_pending_rollback());
    assert(ch[0].swapped == 1);
    swapper.restore(mem, eqf, ch, n);

    // Simulate snapshot still holding our swapped meta_id=1 on next tick when user clears skin
    uint16_t swapped_id = 1;
    mem.write(snap_items + 0x20 + 2, &swapped_id, 2);
    assert(ov.publish({})); // cleared!
    n = swapper.apply(mem, reg_obj, eqf, ov, 1, add, ch);
    assert(n == 1);
    assert(!swapper.has_pending_rollback());
    assert(swapper.stats().rolled_back == 1);
    // Verify the rolled-back registry entry has original skin=0
    game::wm::Meta rb{};
    game::wm::ListView lv{};
    assert(game::wm::load_list(mem, reg_obj, game::wm::kRegistryListField, lv));
    assert(game::wm::read_meta(mem, lv, ch[0].swapped, rb));
    assert(rb == stock);
    swapper.restore(mem, eqf, ch, n);
}

}  // namespace

int main() {
    test_character_table_and_team_classification();
    test_weapon_rollback_on_clear();
    std::puts("character skin & weapon rollback tests passed");
    return 0;
}
