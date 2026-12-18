
// ================================================================================
// @project     ImGui Source
// @bot         t.me/imguisource_bot
// @channel_1   t.me/ImGui_Source_FIXNEY (ImGui Source)
// @channel_2   t.me/il2cpp_src (shit src 🧨)
// ================================================================================

// Host test of the network-world reader on a fake memory image laid out exactly like the IL2CPP objects (offsets of game/net_world.h).
#include "game/net_world.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>
using namespace game::net;

#include "fake_mem.h"

int main() {
    Fake f;
    NetReader nr([&](uintptr_t a, void* d, size_t n) { return f.rd(a, d, n); });

    // utf-16 -> utf-8: ascii, cyrillic, a surrogate pair, an unpaired surrogate
    { const uint16_t a[] = {'A', 0x0416, 0xD83D, 0xDE00, 0xD800};
      assert(utf16_to_utf8(a, 5) == std::string("A\xD0\x96\xF0\x9F\x98\x80?")); }
    { uintptr_t s = f.string(u"PlayerЖ", 7); std::string o; assert(nr.read_string(s, o) && o == "Player\xD0\x96");
      std::string o2; assert(nr.read_string(s, o2, 3) && o2 == "Pla");               // truncated to max_chars
      uintptr_t bad = f.alloc(0x20); f.put<int32_t>(bad + 0x10, -5); assert(!nr.read_string(bad, o)); }
    // class names: plain ascii only, unterminated -> rejected
    { uintptr_t o = f.object(f.klass("lcn"), 0x20); std::string n; assert(nr.class_name(o, n) && n == "lcn");
      uintptr_t k = f.alloc(0x40), nm = f.alloc(64); std::memset(f.seg[nm].data(), 'x', 64); f.put<uint64_t>(k + 0x28, nm);
      uintptr_t o2 = f.object(k, 0x20); assert(!nr.class_name(o2, n)); }

    // a world with three network objects: two players (info = lcn, pawn = nlo+pos) and one without components
    uintptr_t kafd = f.klass("ynh"), klcn = f.klass("lcn"), knlo = f.klass("efo"), kpos = f.klass("xyz");
    uintptr_t lcn1 = f.object(klcn, 0x40), nlo1 = f.object(knlo, 0x30), pos1 = f.object(kpos, 0x30);
    uintptr_t o_info = f.net_object(kafd, 3, 7, 1, {lcn1});
    uintptr_t o_pawn = f.net_object(kafd, 3, 9, 2, {nlo1, pos1});
    uintptr_t o_none = f.net_object(kafd, 4, 1, 3, {});
    uintptr_t arr = f.array_of({o_info, o_pawn, o_none, 0});
    uintptr_t pk = f.klass("Plain");
    uintptr_t gkb = f.object(pk, 0x30), pgg = f.object(pk, 0x40), ymu = f.object(pk, 0x60), rxc = f.object(f.klass("rxc"), 0xD0);
    f.put<uint64_t>(gkb + 0x10, arr); f.put<int32_t>(gkb + 0x18, 4);
    f.put<uint64_t>(pgg + 0x18, gkb); f.put<uint64_t>(ymu + 0x30, pgg); f.put<uint64_t>(rxc + 0x40, ymu);

    std::vector<uintptr_t> objs; std::string why;
    assert(nr.all_objects(rxc, objs, &why));
    assert(objs.size() == 3);                       // the null entry is skipped
    assert(objs[0] == o_info && objs[1] == o_pawn && objs[2] == o_none);
    NetObject no;
    assert(nr.net_object(o_info, no) && no.id.owner == 3 && no.id.type == 7 && no.id.instance == 1 && no.id.raw == 0xA1B2C3D4);
    assert(no.comps.size() == 1 && no.find("lcn") && no.find("lcn")->obj == lcn1 && !no.find("efo"));
    assert(nr.net_object(o_pawn, no) && no.comps.size() == 2 && no.find("efo")->obj == nlo1 && no.find("xyz")->obj == pos1);
    assert(nr.net_object(o_none, no) && no.comps.empty());

    // server-side world uses the other manager offset
    { uintptr_t zvf = f.object(f.klass("zvf"), 0xD0); f.put<uint64_t>(zvf + 0x50, ymu);
      std::vector<uintptr_t> o2; assert(nr.all_objects(zvf, o2) && o2.size() == 3); }

    // failure paths name the failing step and leave nothing half-filled
    { std::vector<uintptr_t> o; std::string w; assert(!nr.all_objects(0x1230, o, &w) && w == "world class name unreadable" && o.empty()); }
    { f.put<int32_t>(gkb + 0x18, 99999); std::vector<uintptr_t> o; std::string w;
      assert(!nr.all_objects(rxc, o, &w) && w == "gkb count implausible" && o.empty());
      f.put<int32_t>(gkb + 0x18, 5); assert(!nr.all_objects(rxc, o, &w) && w == "gkb count implausible");   // count above the array length (4)
      f.put<int32_t>(gkb + 0x18, 4); }
    { f.put<uint64_t>(ymu + 0x30, 0); std::vector<uintptr_t> o; std::string w; assert(!nr.all_objects(rxc, o, &w) && w == "ymu->registry (pgg)"); f.put<uint64_t>(ymu + 0x30, pgg); }
    // a component list that is too large / a broken store is rejected as a whole
    { uintptr_t kuc = 0, list = 0; uint64_t t = 0; f.rd(o_pawn + 0x28, &t, 8); kuc = t; f.rd(kuc + 0x10, &t, 8); list = t;
      f.put<int32_t>(list + 0x18, 1000); NetObject bad; assert(!nr.net_object(o_pawn, bad)); f.put<int32_t>(list + 0x18, 2); }
    // find_class: the world reaches the component of the first net object through ymu > pgg > gkb > array > afd > kuc > List > array > nlo
    { auto h = nr.find_class(rxc, "efo", 12, 5000, 8);
      assert(!h.empty());
      bool found = false;
      for (auto& x : h) if (x.obj == nlo1) { found = true; assert(x.offs.size() >= 4 && x.offs.front() == 0x40); }
      assert(found);
      assert(nr.find_class(rxc, "nonexistent", 12, 5000, 8).empty());
      assert(nr.find_class(rxc, "efo", 12, 3, 8).empty());       // node budget respected
      assert(nr.find_class(rxc, "efo", 12, 5000, 1).size() == 1); }  // hit budget respected
    // actors: ring of three snapshots (ticks 7, 12, 9 -> 12 wins, also across wrap-around of the u32 tick), kvu with a prop list [other, lcn]
    {
        uintptr_t kkvu = f.klass("kvu"), klcn2 = f.klass("lcn"), kother = f.klass("kun_other"), kwst = f.klass("wst");
        auto make_kvu = [&](uint8_t id) {
            uintptr_t k = f.object(kkvu, 0x40);
            f.put<uint8_t>(k + 0x13, id);
            uintptr_t lcn = f.object(klcn2, 0x50), other = f.object(kother, 0x20);
            uintptr_t list = f.object(pk, 0x30);
            f.put<uint64_t>(list + 0x10, f.array_of({other, lcn})); f.put<int32_t>(list + 0x18, 2);
            f.put<uint64_t>(k + 0x28, list);
            return std::pair<uintptr_t, uintptr_t>{k, lcn};
        };
        auto make_wst = [&](uint32_t tick, const std::vector<uintptr_t>& actors) {
            uintptr_t w = f.object(kwst, 0x60), zit = f.object(pk, 0x30);
            f.put<uint32_t>(w + 0x18, tick);
            f.put<uint64_t>(zit + 0x10, f.array_of(actors)); f.put<int32_t>(zit + 0x18, int32_t(actors.size()));
            f.put<uint64_t>(w + 0x28, zit);
            return w;
        };
        auto [ka, la] = make_kvu(4); auto [kb, lb] = make_kvu(5);
        uintptr_t w1 = make_wst(7, {ka}), w2 = make_wst(12, {ka, kb}), w3 = make_wst(9, {kb});
        uintptr_t cwk = f.object(pk, 0x40), foc = f.object(pk, 0x20);
        f.put<uint64_t>(cwk + 0x18, f.array_of({w1, w2, 0, w3})); f.put<uint64_t>(foc + 0x10, cwk); f.put<uint64_t>(rxc + 0x30, foc);
        std::vector<uintptr_t> ks; uint32_t tick = 0; std::string w;
        assert(nr.latest_actors(rxc, ks, &tick, &w) && tick == 12 && ks.size() == 2 && ks[0] == ka && ks[1] == kb);
        assert(nr.actor_prop(ka, "lcn") == la && nr.actor_prop(kb, "lcn") == lb && nr.actor_prop(ka, "efo") == 0);
        uint8_t id = 0; assert(nr.read_u8(ks[1] + 0x13, id) && id == 5);
        // tick wrap-around: 0xFFFFFFFE (older) vs 1 (newer)
        f.put<uint32_t>(w1 + 0x18, 0xFFFFFFFEu); f.put<uint32_t>(w2 + 0x18, 1); f.put<uint32_t>(w3 + 0x18, 0xFFFFFFF0u);
        assert(nr.latest_actors(rxc, ks, &tick) && tick == 1 && ks.size() == 2);
        // broken pieces are reported, nothing half-filled
        std::vector<uintptr_t> kz; f.put<uint64_t>(rxc + 0x30, 0);
        assert(!nr.latest_actors(rxc, kz, nullptr, &w) && w == "world->history->ring" && kz.empty());
        f.put<uint64_t>(rxc + 0x30, foc);
        f.put<uint64_t>(cwk + 0x18, f.array_of({0, 0}));
        assert(!nr.latest_actors(rxc, kz, nullptr, &w) && w == "no snapshot in the ring");
    }
    std::puts("net_world tests passed");
}
