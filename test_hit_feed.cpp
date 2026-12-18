
// ================================================================================
// -----------------[ TELEGRAM SOURCE ]-----------------
// * BOT:     t.me/imguisource_bot
// * CHANNEL: t.me/ImGui_Source_FIXNEY (ImGui Source)
// * CH 2:    t.me/il2cpp_src (shit src 🧨)
// -----------------------------------------------------
// ================================================================================

#include "core/hit_feed.h"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace hitfeed;

static void put(uint8_t* b, size_t off, const void* v, size_t n) { std::memcpy(b + off, v, n); }

static void make(uint8_t* b, int32_t dmg, uint8_t owner, uint8_t weapon, int32_t bone, float x, float y, float z, float time) {
    std::memset(b, 0, kDamageBytes);
    put(b, 0, &dmg, 4); b[12] = owner; b[16] = weapon; put(b, 20, &bone, 4);
    put(b, 24, &x, 4); put(b, 28, &y, 4); put(b, 32, &z, 4);
    put(b, 36, &x, 4); put(b, 40, &y, 4); put(b, 44, &z, 4);
    put(b, 56, &time, 4);
}

int main() {
    uint8_t b[kDamageBytes];
    Damage d;
    make(b, 27, 5, 44, 10, 1.0f, 1.5f, 2.0f, 12.5f);
    assert(parse_damage(b, sizeof b, d) && d.damage == 27 && d.producer_owner == 5 && d.weapon == 44 && d.bone == 10 && d.hit_point.y == 1.5f && d.time == 12.5f);
    assert(!parse_damage(b, kDamageBytes - 1, d) && !parse_damage(nullptr, kDamageBytes, d));
    make(b, 0, 5, 44, 10, 1, 1, 1, 1);        assert(!parse_damage(b, sizeof b, d));     // no damage
    make(b, -3, 5, 44, 10, 1, 1, 1, 1);       assert(!parse_damage(b, sizeof b, d));
    make(b, kMaxDamage + 1, 5, 44, 10, 1, 1, 1, 1); assert(!parse_damage(b, sizeof b, d));
    make(b, 10, 5, 44, 10, NAN, 1, 1, 1);     assert(!parse_damage(b, sizeof b, d));    // HitPoint not finite
    make(b, 10, 5, 44, 10, 1, 1, 1, INFINITY); assert(!parse_damage(b, sizeof b, d));   // Time not finite
    make(b, 10, 5, 44, 10, 1e7f, 1, 1, 1);    assert(!parse_damage(b, sizeof b, d));    // absurd position

    assert(!std::strcmp(group_name(1), "Head") && !std::strcmp(group_name(2), "Torso") && !std::strcmp(group_name(4), "Arms") && !std::strcmp(group_name(8), "Legs") && !std::strcmp(group_name(0), "Body"));

    // store: duplicates inside 250 ms are dropped, later ones are not; ring is bounded; recent() filters by age
    Store st;
    make(b, 30, 5, 44, 10, 1, 2, 3, 7.0f); assert(parse_damage(b, sizeof b, d));
    assert(st.push(d, 1, 1000) && !st.push(d, 1, 1100) && st.push(d, 1, 1400) && st.size() == 2);
    Damage e = d; e.damage = 31;
    assert(st.push(e, 2, 1405));
    assert(st.recent(1500, 6000).size() == 3 && st.recent(9000, 6000).size() == 0 && st.recent(1405 + 100, 50).size() == 0);
    for (uint32_t i = 0; i < 100; ++i) { Damage x = d; x.damage = 1 + int(i); x.time = float(i) + 100; st.push(x, 1, 5000 + i * 1000); }
    assert(st.size() == Store::kCapacity);
    auto ev = st.recent(5000 + 99 * 1000, 2500);
    assert(ev.size() == 3 && ev.back().d.damage == 100 && ev.front().t_ms < ev.back().t_ms);
    st.resolve(ev.back().seq, 9, "Bob", true);
    ev = st.recent(5000 + 99 * 1000, 2500);
    assert(ev.back().resolved && ev.back().victim == 9 && ev.back().victim_name == "Bob" && ev.back().victim_team && !ev.front().resolved);
    st.clear(); assert(st.size() == 0);

    // victim: nearest capsule within 1.1 m, nobody otherwise
    std::vector<Candidate> c = {{1, {0, 0, 0}, {0, 1.7f, 0}}, {2, {5, 0, 0}, {5, 1.7f, 0}}};
    assert(pick_victim({0.2f, 1.0f, 0.1f}, c) == 1);
    assert(pick_victim({5.3f, 1.8f, 0.0f}, c) == 2);          // above the head: still within the extended capsule
    assert(pick_victim({2.5f, 1.0f, 0.0f}, c) == 0);          // between them
    assert(pick_victim({0.0f, 1.0f, 0.0f}, {}) == 0);
    std::vector<Candidate> close = {{3, {0, 0, 0}, {0, 1.7f, 0}}, {4, {0.6f, 0, 0}, {0.6f, 1.7f, 0}}};
    assert(pick_victim({0.5f, 1.0f, 0.0f}, close) == 4);

    std::puts("hit feed: ok");
}
