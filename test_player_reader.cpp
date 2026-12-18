
// ================================================================================
// Telegram community:
// Bot: @imguisource_bot
// ImGui Source: @ImGui_Source_FIXNEY
// shit src 🧨: @il2cpp_src
// ================================================================================

// Host test of PlayerReader on a fake world (layout of docs/NUAR_ESP_DATA.md).
#include "game/player_reader.h"
#include "game/weapon_names.h"
#include "fake_mem.h"
#include <cassert>
#include <cstdio>
using namespace game;

struct World {
    Fake f;
    uintptr_t rxc = 0, gkb = 0, cwk = 0, ring_w = 0, zit = 0;
    uintptr_t k_afd, k_gkg, k_nlo, k_boe, k_other, k_kvu, k_lcn, k_xpo, k_wst, pk;
    std::vector<uintptr_t> objs, actors;
    World() {
        k_afd = f.klass("ynh"); k_gkg = f.klass("mdu"); k_nlo = f.klass("efo"); k_boe = f.klass("ojc"); k_other = f.klass("dcx");
        k_kvu = f.klass("kvu"); k_lcn = f.klass("lcn"); k_xpo = f.klass("xpo"); k_wst = f.klass("wst"); pk = f.klass("Plain");
        rxc = f.object(f.klass("rxc"), 0xD0);
    }
    // a pawn: type 1 by default; weapon 0 = no current weapon
    uintptr_t pawn(uint8_t owner, uint16_t inst, uint16_t hp, uint16_t armor, bool helmet, uint8_t weapon, uint8_t clip, uint16_t reserve, uint8_t type = 1,
                   std::vector<uint8_t> inv = {}, uint8_t ws = 0, uint8_t aim = 0) {
        uintptr_t gkg = f.object(k_gkg, 0x60), tf_feet = f.object(pk, 0x20), tf_head = f.object(pk, 0x20);
        f.put<uint64_t>(gkg + 0x28, tf_feet); f.put<uint64_t>(gkg + 0x30, tf_head);
        uintptr_t nlo = f.object(k_nlo, 0x30);
        f.put<uint16_t>(nlo + 0x10, hp); f.put<uint16_t>(nlo + 0x16, armor); f.put<uint8_t>(nlo + 0x1C, helmet);
        uintptr_t boe = f.object(k_boe, 0xF0);
        {   // inventory: six -> zit<lhp>; one lhp per entry of `inv`
            std::vector<uintptr_t> el;
            for (uint8_t id : inv) { uintptr_t l = f.object(pk, 0x60); f.put<uint8_t>(l + 0x10, id); el.push_back(l); }
            uintptr_t six = f.object(pk, 0x30), zit = f.object(pk, 0x30);
            f.put<uint64_t>(zit + 0x10, f.array_of(el)); f.put<int32_t>(zit + 0x18, int32_t(el.size()));
            f.put<uint64_t>(six + 0x10, zit); f.put<uint64_t>(boe + 0x20, six);
            f.put<uint8_t>(boe + 0x88, ws); f.put<uint8_t>(boe + 0x94, aim);
        }
        if (weapon) {
            uintptr_t lhp = f.object(pk, 0x60);
            f.put<uint8_t>(lhp + 0x10, weapon); f.put<uint8_t>(lhp + 0x52, clip); f.put<uint16_t>(lhp + 0x54, reserve);
            f.put<uint64_t>(boe + 0x80, lhp);
        }
        uintptr_t other = f.object(k_other, 0x40);
        uintptr_t o = f.net_object(k_afd, owner, type, inst, {other, gkg, nlo, boe});
        objs.push_back(o);
        return o;
    }
    uintptr_t actor(uint8_t id, uint8_t team, const char16_t* name, size_t n, uint16_t money, int ping /* <0: no xpo */) {
        uintptr_t kvu = f.object(k_kvu, 0x40);
        f.put<uint8_t>(kvu + 0x13, id);
        uintptr_t lcn = f.object(k_lcn, 0x50);
        f.put<uint8_t>(lcn + 0x10, team); f.put<uint64_t>(lcn + 0x18, f.string(name, n)); f.put<uint16_t>(lcn + 0x28, money);
        std::vector<uintptr_t> props;
        if (ping >= 0) { uintptr_t x = f.object(k_xpo, 0x20); f.put<uint32_t>(x + 0x10, uint32_t(ping)); props.push_back(x); }
        props.push_back(lcn);
        uintptr_t list = f.object(pk, 0x30);
        f.put<uint64_t>(list + 0x10, f.array_of(props)); f.put<int32_t>(list + 0x18, int32_t(props.size()));
        f.put<uint64_t>(kvu + 0x28, list);
        actors.push_back(kvu);
        return kvu;
    }
    void finish() {
        uintptr_t pgg = f.object(pk, 0x40), ymu = f.object(pk, 0x60);
        gkb = f.object(pk, 0x30);
        f.put<uint64_t>(gkb + 0x10, f.array_of(objs)); f.put<int32_t>(gkb + 0x18, int32_t(objs.size()));
        f.put<uint64_t>(pgg + 0x18, gkb); f.put<uint64_t>(ymu + 0x30, pgg); f.put<uint64_t>(rxc + 0x40, ymu);
        zit = f.object(pk, 0x30);
        f.put<uint64_t>(zit + 0x10, f.array_of(actors)); f.put<int32_t>(zit + 0x18, int32_t(actors.size()));
        ring_w = f.object(k_wst, 0x60); f.put<uint32_t>(ring_w + 0x18, 100); f.put<uint64_t>(ring_w + 0x28, zit);
        cwk = f.object(pk, 0x40); uintptr_t foc = f.object(pk, 0x20);
        f.put<uint64_t>(cwk + 0x18, f.array_of({ring_w})); f.put<uint64_t>(foc + 0x10, cwk); f.put<uint64_t>(rxc + 0x30, foc);
    }
};

int main() {
    // weapon names: ids confirmed on the phone (35 P90, 44 AKR, 46 M4, 70 knife), unknown ids give nullptr
    assert(std::string(weapon_name(35)) == "P90" && std::string(weapon_name(46)) == "M4" && std::string(weapon_name(70)) == "Knife" && std::string(weapon_name(72)) == "Karambit");
    assert(weapon_name(0) == nullptr && weapon_name(14) == nullptr && weapon_name(255) == nullptr);

    World w;
    uintptr_t me = w.pawn(5, 7, 100, 100, true, 46, 30, 90, 1, {46, 70, 100, 92}, 2, 1);   // local: reloading (WeaponState 2), scoped (AimState 1), carries the bomb (id 100)
    w.pawn(1, 3, 38, 46, false, 35, 50, 100);                          // enemy, wounded
    w.pawn(2, 4, 100, 100, true, 0, 0, 0);                             // no current weapon
    w.pawn(3, 9, 0, 0, false, 70, 0, 0);                               // dead (hp 0): still tracked, alive decided by the caller
    w.pawn(0, 1, 100, 100, true, 44, 30, 90);                          // pool object, owner 0 -> ignored
    w.pawn(4, 5, 100, 100, true, 44, 30, 90, /*type*/ 2);              // other net object type -> ignored
    w.pawn(1, 6, 100, 100, true, 15, 7, 35);                           // respawn of owner 1: newer instance (6 > 3) wins
    w.actor(5, 1, u"VK_7754", 7, 800, 44);
    w.actor(1, 2, u"крутоже", 7, 4300, 18);   // Cyrillic nickname
    w.actor(2, 2, u"ayukashka08", 11, 0, 20000);                        // ping above the limit -> rejected
    w.actor(3, 1, u"x", 1, 150, -1);                                    // no xpo prop -> no ping
    w.finish();

    net::NetReader nr([&](uintptr_t a, void* d, size_t n) { return w.f.rd(a, d, n); });
    PlayerReader pr(nr);
    std::string why;
    assert(pr.refresh_structure(w.rxc, me, &why));
    const auto& ps = pr.players();
    assert(ps.size() == 4);                                            // owners 5, 1, 2, 3
    auto by = [&](uint8_t id) -> const TrackedPlayer* { for (auto& p : ps) if (p.id == id) return &p; return nullptr; };
    assert(pr.local_id() == 5 && pr.local_team() == 1);
    const auto *l = by(5), *e = by(1), *n2 = by(2), *d3 = by(3);
    assert(l && e && n2 && d3);
    assert(l->is_local && !e->is_local);
    assert(l->has_hp && l->hp == 100 && l->armor == 100 && l->helmet && l->has_weapon && l->weapon_id == 46 && l->clip == 30 && l->reserve == 90);
    assert(l->has_actor && l->name == "VK_7754" && l->team == 1 && l->money == 800 && l->has_ping && l->ping == 44);
    assert(e->instance == 6 && e->hp == 100 && e->weapon_id == 15 && e->clip == 7 && e->reserve == 35);   // the newest pawn of owner 1
    assert(e->name == "\xD0\xBA\xD1\x80\xD1\x83\xD1\x82\xD0\xBE\xD0\xB6\xD0\xB5" && e->team == 2 && e->money == 4300 && e->ping == 18);
    assert(n2->has_hp && !n2->has_weapon && n2->has_actor && !n2->has_ping);                          // ping 20000 rejected, no weapon
    assert(d3->hp == 0 && d3->has_hp && d3->weapon_id == 70 && d3->has_actor && !d3->has_ping);       // dead player keeps hp 0
    assert(by(0) == nullptr && by(4) == nullptr);

    assert(l->reloading && l->scoped && l->has_bomb && l->items == std::vector<uint8_t>({46, 70, 100, 92}));
    assert(!e->reloading && !e->scoped && !e->has_bomb && e->items.empty());   // no inventory object -> empty, never invented
    // values refresh follows memory changes without touching the structure
    w.f.put<uint16_t>(l->nlo + 0x10, 55); w.f.put<uint16_t>(l->nlo + 0x16, 12);
    pr.refresh_values();
    assert(by(5)->hp == 55 && by(5)->armor == 12);

    // a world that cannot be read: structure refresh fails, nothing half-filled is reported
    { PlayerReader bad(nr); std::string w2; assert(!bad.refresh_structure(0x1000, 0, &w2) && bad.players().empty() && w2 == "registry unreadable"); }
    // nlo with an absurd hp (> 10000) is not trusted
    w.f.put<uint16_t>(l->nlo + 0x10, 20000); pr.refresh_values(); assert(!by(5)->has_hp);
    std::puts("player_reader tests passed");
}
