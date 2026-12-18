
// ================================================================================
// Get latest sources from @imguisource_bot
// Join ImGui Source: t.me/ImGui_Source_FIXNEY
// Join shit src 🧨: t.me/il2cpp_src
// ================================================================================

// Runs the registry swap on a fake heap that has exactly the layout read from the game (see weapon_meta.h).
#include "game/weapon_meta.h"
#include <cassert>
#include <cstdio>
#include <map>
#include <vector>
using namespace game; using namespace game::wm;

struct FakeMem {
    std::map<uintptr_t, std::vector<uint8_t>> regions;
    bool fail_writes = false;
    std::vector<uint8_t>* find(uintptr_t a, size_t n, size_t& off) {
        auto it = regions.upper_bound(a); if (it == regions.begin()) return nullptr; --it;
        if (a < it->first || a + n > it->first + it->second.size()) return nullptr;
        off = a - it->first; return &it->second;
    }
    bool read(uintptr_t a, void* out, size_t n) { size_t o; auto* r = find(a, n, o); if (!r) return false; std::memcpy(out, r->data() + o, n); return true; }
    bool write(uintptr_t a, const void* s, size_t n) { size_t o; auto* r = find(a, n, o); if (!r || fail_writes) return false; std::memcpy(r->data() + o, s, n); return true; }
    template <class T> void put(uintptr_t a, T v) { bool ok = write(a, &v, sizeof v); assert(ok); (void)ok; }
    template <class T> T get(uintptr_t a) { T v{}; bool ok = read(a, &v, sizeof v); assert(ok); (void)ok; return v; }
};

// A registry (weu) at kReg with a List<WeaponMetaData> and a player component (eqf) at kEqf with a List<WeaponSnapshot>.
constexpr uintptr_t kReg = 0x200000000, kRegList = 0x200001000, kRegItems = 0x200002000, kEqf = 0x300000000, kEqfList = 0x300001000, kEqfItems = 0x300002000;
struct World {
    FakeMem m;
    World() {
        m.regions[kReg].assign(0x40, 0); m.regions[kRegList].assign(0x40, 0); m.regions[kRegItems].assign(0x20 + kMetaSize * 400, 0);
        m.regions[kEqf].assign(0x80, 0); m.regions[kEqfList].assign(0x40, 0); m.regions[kEqfItems].assign(0x20 + 16 * 16, 0);
        m.put<uint64_t>(kReg + 0x10, kRegList); m.put<uint64_t>(kRegList + 0x10, kRegItems); m.put<int32_t>(kRegList + 0x18, 0); m.put<int32_t>(kRegItems + 0x18, 400);
        m.put<uint64_t>(kEqf + 0x58, kEqfList); m.put<uint64_t>(kEqfList + 0x10, kEqfItems); m.put<int32_t>(kEqfList + 0x18, 0); m.put<int32_t>(kEqfItems + 0x18, 16);
    }
    uint16_t add_meta(uint8_t owner, int32_t skin, uint8_t tag = 0) {   // what weu.ukxb does
        int32_t n = m.get<int32_t>(kRegList + 0x18); Meta x; x.b[0] = owner; x.set_skin(skin); x.b[20] = tag;
        m.write(kRegItems + 0x20 + kMetaSize * n, x.b, kMetaSize); m.put<int32_t>(kRegList + 0x18, n + 1); return uint16_t(n);
    }
    void add_snapshot(uint8_t weapon, uint16_t meta) {
        int32_t n = m.get<int32_t>(kEqfList + 0x18); uint8_t r[16] = {}; r[0] = weapon; r[2] = meta & 255; r[3] = meta >> 8; r[13] = 7;
        m.write(kEqfItems + 0x20 + 16 * n, r, 16); m.put<int32_t>(kEqfList + 0x18, n + 1);
    }
    uint16_t snap_meta(int k) { return m.get<uint16_t>(kEqfItems + 0x20 + 16 * k + 2); }
    int32_t reg_size() { return m.get<int32_t>(kRegList + 0x18); }
    Meta reg(int i) { Meta x; m.read(kRegItems + 0x20 + kMetaSize * i, x.b, kMetaSize); return x; }
};

int main() {
    { // A menu publish inside Add cannot split one swap across two generations.
        World w; const auto id=w.add_meta(3,111);w.add_snapshot(45,id);w.add_snapshot(12,id);
        SkinOverride t;assert(t.publish({{45,100},{12,100}}));SkinSwapper swap;Change changes[kMaxRecords];
        auto add=[&](uintptr_t,const Meta* meta)->uint32_t {
            assert(t.publish({{45,200},{12,200}}));
            const auto n=w.reg_size();w.m.write(kRegItems+0x20+kMetaSize*n,meta->b,kMetaSize);w.m.put<int32_t>(kRegList+0x18,n+1);return n;
        };
        assert(swap.apply(w.m,kReg,kEqf,t,3,add,changes)==2);
        assert(w.reg(w.snap_meta(0)).skin()==100 && w.reg(w.snap_meta(1)).skin()==100);
    }

    SkinOverride table; assert(table.publish({{45, 134500}}));
    auto run = [&](World& w, SkinSwapper& s, int owner, int* adds = nullptr) {
        auto add = [&](uintptr_t reg, const Meta* meta) -> uint32_t {   // what weu.ukxb does: append, return the old size
            assert(reg == kReg); if (adds) ++*adds;
            const bool f = w.m.fail_writes; w.m.fail_writes = false;   // the game itself can always write its own list
            int32_t n = w.m.get<int32_t>(kRegList + 0x18); w.m.write(kRegItems + 0x20 + kMetaSize * n, meta->b, kMetaSize); w.m.put<int32_t>(kRegList + 0x18, n + 1);
            w.m.fail_writes = f; return uint32_t(n);
        };
        Change ch[kMaxRecords];
        const size_t n = s.apply(w.m, kReg, kEqf, table, owner, add, ch);
        return std::vector<Change>(ch, ch + n);
    };

    {   // swap: own AKR12 (weapon 45) gets a new registry entry with SkinId replaced; the rest of the kMetaSize bytes is kept; restore puts the id back
        World w; const uint16_t mine = w.add_meta(3, 111, 0xAB), other = w.add_meta(9, 222), knife = w.add_meta(3, 5);
        w.add_snapshot(45, mine); w.add_snapshot(45, other); w.add_snapshot(2, knife);
        SkinSwapper s; int adds = 0; auto ch = run(w, s, 3, &adds);
        assert(ch.size() == 1 && adds == 1 && w.reg_size() == 4);
        assert(w.snap_meta(0) == 3 && ch[0].original == mine && ch[0].swapped == 3);
        const Meta nm = w.reg(3); assert(nm.owner() == 3 && nm.skin() == 134500 && nm.b[20] == 0xAB);
        assert(w.reg(mine).skin() == 111);                              // the original entry is untouched
        assert(w.snap_meta(1) == other && w.snap_meta(2) == knife);     // another owner's weapon and a weapon without an override are untouched
        s.restore(w.m, kEqf, ch.data(), ch.size()); assert(w.snap_meta(0) == mine);
        // same call again: cached, the registry does not grow
        ch = run(w, s, 3, &adds); assert(ch.size() == 1 && adds == 1 && w.reg_size() == 4 && w.snap_meta(0) == 3);
        s.restore(w.m, kEqf, ch.data(), ch.size()); assert(w.snap_meta(0) == mine && s.stats().reused == 1 && s.stats().appended == 1);
    }
    {   // unknown owner / wrong owner: nothing changes, nothing is appended
        World w; const uint16_t mine = w.add_meta(3, 111); w.add_snapshot(45, mine);
        SkinSwapper s; assert(run(w, s, -1).empty() && run(w, s, 256).empty() && run(w, s, 4).empty());
        assert(w.reg_size() == 1 && w.snap_meta(0) == mine);
    }
    {   // measured on the phone: the local player's default weapon points at registry entry 0 (OwnerId 0, SkinId 0) while the local player's id is 1.
        // RegistryOwner never swaps it; CallerDecides (the caller already knows the system is the local player's) does, and keeps everything but SkinId.
        World w; const uint16_t def = w.add_meta(0, 0, 0xCD); w.add_snapshot(45, def);
        SkinSwapper s; assert(run(w, s, 1).empty() && w.reg_size() == 1);
        s.set_match(Match::CallerDecides);
        auto ch = run(w, s, 1); assert(ch.size() == 1 && w.reg_size() == 2 && w.snap_meta(0) == 1);
        const Meta nm = w.reg(1); assert(nm.owner() == 0 && nm.skin() == 134500 && nm.b[20] == 0xCD && w.reg(def).skin() == 0);   // only SkinId differs (real Nuar's entries keep owner 0 too: measured)
        s.restore(w.m, kEqf, ch.data(), ch.size()); assert(w.snap_meta(0) == def);
        assert(run(w, s, -1).empty());                                                                   // an invalid owner number is still refused
    }
    {   // measured on the phone: after a swap the snapshot record keeps the id we appended (5 here), the rebuilt registry has only entry 0, and the weapon object's
        // jadi equals that id. Without the weapon object nothing can be swapped; with it the base data is the object's metadata copy (not the registry).
        constexpr uintptr_t kLhp = 0x500000000;
        World w; w.add_meta(0, 0, 0xCD); w.add_snapshot(45, 5);
        w.m.regions[kLhp].assign(0x100, 0);
        Meta prev; prev.set_skin(555); prev.b[20] = 0xEE; w.m.write(kLhp + 0x18, prev.b, kMetaSize); w.m.put<uint16_t>(kLhp + 0xD0, 5);
        SkinSwapper s; s.set_match(Match::CallerDecides);
        assert(run(w, s, 1).empty() && s.stats().skip_no_entry == 1 && w.reg_size() == 1);                 // no lookup: nothing to base the swap on
        uintptr_t addr = kLhp;
        s.set_lookup([](void* c, uint8_t weapon) -> uintptr_t { return weapon == 45 ? *static_cast<uintptr_t*>(c) : 0; }, &addr);
        auto ch = run(w, s, 1);
        assert(ch.size() == 1 && ch[0].original == 5 && ch[0].swapped == 1 && w.snap_meta(0) == 1 && w.reg_size() == 2 && s.stats().from_lhp == 1);
        const Meta nm = w.reg(1); assert(nm.skin() == 134500 && nm.b[20] == 0xEE);                          // data of the weapon object, SkinId replaced
        s.restore(w.m, kEqf, ch.data(), ch.size()); assert(w.snap_meta(0) == 5);
        w.m.put<uint16_t>(kLhp + 0xD0, 7); w.m.put<int32_t>(kRegList + 0x18, 1);                         // the object belongs to another id: not used
        assert(run(w, s, 1).empty());
    }
    {   // already the wanted skin: nothing to do
        World w; const uint16_t mine = w.add_meta(3, 134500); w.add_snapshot(45, mine);
        SkinSwapper s; assert(run(w, s, 3).empty() && w.reg_size() == 1);
    }
    {   // the entry we wrote was overwritten by the game: the cache entry is dropped and a fresh one appended
        World w; const uint16_t mine = w.add_meta(3, 111); w.add_snapshot(45, mine);
        SkinSwapper s; auto ch = run(w, s, 3); s.restore(w.m, kEqf, ch.data(), ch.size());
        Meta x = w.reg(1); x.set_skin(7); w.m.write(kRegItems + 0x20 + kMetaSize, x.b, kMetaSize);
        ch = run(w, s, 3); assert(ch.size() == 1 && w.reg_size() == 3 && ch[0].swapped == 2 && w.reg(2).skin() == 134500);
    }
    {   // restore leaves a record alone when the game changed it in the meantime, and writes nothing when the list shrank
        World w; const uint16_t mine = w.add_meta(3, 111); w.add_snapshot(45, mine);
        SkinSwapper s; auto ch = run(w, s, 3);
        w.m.put<uint16_t>(kEqfItems + 0x20 + 2, 0); s.restore(w.m, kEqf, ch.data(), ch.size()); assert(w.snap_meta(0) == 0);
        ch = run(w, s, 3); assert(ch.size() == 1 && w.snap_meta(0) != 0 && w.snap_meta(0) != mine);
        w.m.put<int32_t>(kEqfList + 0x18, 0); s.restore(w.m, kEqf, ch.data(), ch.size());
        assert(w.m.get<uint16_t>(kEqfItems + 0x20 + 2) == ch[0].swapped);   // list is empty now: the stale record address is not written
    }
    {   // the registry does not behave as measured (Add returns a wrong index): no swap, and the swapper stops touching this registry
        World w; const uint16_t mine = w.add_meta(3, 111); w.add_snapshot(45, mine);
        SkinSwapper s; Change ch[kMaxRecords];
        auto bad_add = [&](uintptr_t, const Meta*) -> uint32_t { return 99; };
        assert(s.apply(w.m, kReg, kEqf, table, 3, bad_add, ch) == 0 && s.stats().add_rejected == 1 && s.stats().disabled);
        assert(run(w, s, 3).empty() && w.snap_meta(0) == mine);
    }
    {   // growth limit: a registry that really keeps growing (it grows by 2 per round here: the game's entry and ours) stops the swapper
        World w; SkinSwapper s; size_t total = 0;
        for (int i = 0; i < 80; ++i) {
            assert(table.publish({{45, uint32_t(1000 + i)}}));
            w.m.put<int32_t>(kEqfList + 0x18, 0); w.add_snapshot(45, w.add_meta(3, 5 + i));
            total += run(w, s, 3).size();
        }
        assert(total > 0 && total <= size_t(SkinSwapper::kMaxGrowth) && s.stats().disabled);
        assert(table.publish({{45, 134500}}));
    }
    {   // measured on the phone: the game rebuilds the registry between calls, so our entry is gone and is appended again every time.
        // That is not growth: hundreds of rounds must keep swapping and never switch the swapper off.
        World w; SkinSwapper s;
        for (int i = 0; i < 300; ++i) {
            w.m.put<int32_t>(kRegList + 0x18, 0); w.add_meta(3, 111);                   // rebuilt registry: just the game's entry 0
            w.m.put<int32_t>(kEqfList + 0x18, 0); w.add_snapshot(45, 0);
            auto ch = run(w, s, 3); assert(ch.size() == 1 && w.snap_meta(0) == 1 && w.reg(1).skin() == 134500);
            s.restore(w.m, kEqf, ch.data(), ch.size()); assert(w.snap_meta(0) == 0);
        }
        assert(!s.stats().disabled && s.stats().swapped == 300 && s.stats().appended == 300 && s.stats().stale == 299 && s.stats().reg_base == 1);
    }
    {   // damaged or implausible structures are rejected without touching anything
        World w; w.add_snapshot(45, w.add_meta(3, 111));
        SkinSwapper s;
        w.m.put<uint64_t>(kEqf + 0x58, 0x1234); assert(run(w, s, 3).empty());                                                // list pointer out of range
        w.m.put<uint64_t>(kEqf + 0x58, kEqfList); w.m.put<int32_t>(kEqfList + 0x18, 1000); assert(run(w, s, 3).empty());      // absurd record count
        w.m.put<int32_t>(kEqfList + 0x18, 1); w.m.put<uint64_t>(kReg + 0x10, kRegList + 4); assert(run(w, s, 3).empty());    // unaligned registry list
        assert(w.reg_size() == 1);
        World w2; w2.add_snapshot(45, 40); SkinSwapper s2; assert(run(w2, s2, 3).empty());                                    // MetaId outside the registry
        World w3; w3.add_snapshot(45, w3.add_meta(3, 1)); w3.m.fail_writes = true; SkinSwapper s3; assert(run(w3, s3, 3).empty());   // write refused
    }
    {   // A recycled record at the same address must not receive the old MetaId.
        World w;w.add_snapshot(45,w.add_meta(3,111));SkinSwapper swapper;auto changes=run(w,swapper,3);
        assert(changes.size()==1);const auto chosen=w.snap_meta(0);
        w.m.put<uint8_t>(kEqfItems+0x20,43);swapper.restore(w.m,kEqf,changes.data(),changes.size());assert(w.snap_meta(0)==chosen);
        w.m.put<uint8_t>(kEqfItems+0x20,45);
        constexpr uintptr_t replacement_list=0x300003000;
        w.m.regions[replacement_list]=w.m.regions[kEqfList];w.m.put<uint64_t>(kEqf+0x58,replacement_list);
        swapper.restore(w.m,kEqf,changes.data(),changes.size());assert(w.snap_meta(0)==chosen);
    }
    {   // local owner from the player object: apr+0x18 -> NetObject, packed id at +0x10 must agree with the separate bytes at +0x14..+0x17
        constexpr uintptr_t kApr = 0x400000000, kNet = 0x400001000;
        auto world = [&](uint8_t owner, uint8_t type, uint16_t inst, uint32_t packed_override = 0, bool use_override = false) {
            FakeMem m; m.regions[kApr].assign(0x68, 0); m.regions[kNet].assign(0x58, 0);
            m.put<uint64_t>(kApr + 0x18, kNet);
            m.put<uint32_t>(kNet + 0x10, use_override ? packed_override : ((uint32_t(owner) << 24) | (uint32_t(type) << 16) | inst));
            m.put<uint8_t>(kNet + 0x14, owner); m.put<uint8_t>(kNet + 0x15, type); m.put<uint16_t>(kNet + 0x16, inst);
            return m;
        };
        FakeMem a = world(5, 3, 0x1234); assert(local_owner(a, kApr) == 5);
        FakeMem z = world(0, 3, 9); assert(local_owner(z, kApr) == 0);                                // owner 0 is a valid owner when the id is not empty
        FakeMem e = world(0, 0, 0); assert(local_owner(e, kApr) == -1);                               // empty id
        FakeMem d = world(5, 3, 0x1234, 0x06031234, true); assert(local_owner(d, kApr) == -1);        // packed id disagrees with the bytes
        FakeMem n = world(5, 3, 7); n.put<uint64_t>(kApr + 0x18, 0x1234); assert(local_owner(n, kApr) == -1);   // bad NetObject reference
        FakeMem u = world(5, 3, 7); assert(local_owner(u, 0) == -1 && local_owner(u, kApr + 4) == -1);          // bad / unaligned player object
    }
    {   // In-place registry rollback via weu.nxww restores original kMetaSize bytes when skin is disabled and does not append a new entry.
        World w;
        const uint16_t orig_id = w.add_meta(3, 111);
        w.add_snapshot(45, orig_id);
        SkinSwapper swapper;
        int nxww_calls = 0;
        auto write = [&](uintptr_t, uint16_t id, const Meta* m) {
            ++nxww_calls;
            w.m.write(kRegItems + 0x20 + uintptr_t(id) * kMetaSize, m->b, kMetaSize);
        };
        Change ch[kMaxRecords];
        auto add = [&](uintptr_t, const Meta* m) -> uint32_t {
            const uint32_t idx = uint32_t(w.reg_size());
            w.m.write(kRegItems + 0x20 + uintptr_t(idx) * kMetaSize, m->b, kMetaSize);
            w.m.put<int32_t>(kRegList + 0x18, int32_t(idx + 1));
            return idx;
        };
        int exists_calls = 0;
        auto exists = [&](uintptr_t, uint16_t id) -> bool {
            ++exists_calls;
            return id < uint32_t(w.reg_size());
        };
        const size_t n1 = swapper.apply(w.m, kReg, kEqf, table, 3, add, ch, NoObserver{}, write, exists);
        assert(n1 == 1 && w.reg_size() == 2);
        const uint16_t swapped_id = ch[0].swapped;
        assert(w.reg(swapped_id).skin() == 134500);
        assert(nxww_calls == 1 && exists_calls >= 1);
        swapper.restore(w.m, kEqf, ch, n1);
        // Disable skin for weapon 45 -> must restore swapped_id in-place via nxww without growing registry further.
        game::SkinOverride empty;
        const size_t n2 = swapper.apply(w.m, kReg, kEqf, empty, 3, add, ch, NoObserver{}, write, exists);
        assert(n2 == 0);
        assert(nxww_calls == 2);
        assert(w.reg_size() == 2);
        assert(w.reg(swapped_id).skin() == 111);
        assert(swapper.stats().nxww_restored == 1);
    }
    std::puts("weapon meta tests passed");
}
