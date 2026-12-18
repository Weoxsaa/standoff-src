
// ================================================================================
// Эксклюзив от @imguisource_bot
// Канал: @ImGui_Source_FIXNEY (ImGui Source)
// Резерв: @il2cpp_src (shit src 🧨)
// ================================================================================

// Hit feedback core: parsing of Axlebolt.Standoff.Gameplay.Features.Damage.DamageData, the event store, and victim attribution.
// Pure code (no Unity, no game memory): the hook in game/hit_feed.cpp feeds it, the producer in game/world_source.cpp reads it.
//
// Source of the layout: il2cpp dump (value type, offsets without the 16-byte object header) and Nuar's handler sub_25E3938 (payload),
// which copies 60 bytes of the struct, requires Damage >= 1, finite HitPoint / ShotPoint / Time, and Producer == the local player.
//   +0 i32 Damage  +4 f32 ArmorPen  +8 NetObjectId Producer {u32 _id @8, u8 OwnerId @12, u8 TypeId @13, u16 InstanceId @14}
//   +16 u8 WeaponId  +18 u16 WeaponMetaId  +20 i32 Bone  +24 Vec3 HitPoint  +36 Vec3 ShotPoint  +48 bool Penetrated  +52 f32 Impulse  +56 f32 Time
#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "projection.h"

namespace hitfeed {

inline constexpr size_t kDamageBytes = 60;
inline constexpr int kMaxDamage = 1000;

struct Damage {
    int32_t damage = 0;
    uint8_t producer_owner = 0;
    uint8_t weapon = 0;
    int32_t bone = -1;
    esp::Vec3 hit_point, shot_point;
    float time = 0;
    bool penetrated = false;
};

namespace detail {
inline bool finite3(const esp::Vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z) && std::fabs(v.x) < 1e5f && std::fabs(v.y) < 1e5f && std::fabs(v.z) < 1e5f; }
template <class T> T take(const uint8_t* b, size_t off) { T v; std::memcpy(&v, b + off, sizeof v); return v; }
}  // namespace detail

// Accepts only what Nuar's handler accepts (plus an upper bound on the damage); false = ignore the event.
inline bool parse_damage(const uint8_t* b, size_t n, Damage& out) {
    if (!b || n < kDamageBytes) return false;
    Damage d;
    d.damage = detail::take<int32_t>(b, 0);
    d.producer_owner = b[12];
    d.weapon = b[16];
    d.bone = detail::take<int32_t>(b, 20);
    d.hit_point = {detail::take<float>(b, 24), detail::take<float>(b, 28), detail::take<float>(b, 32)};
    d.shot_point = {detail::take<float>(b, 36), detail::take<float>(b, 40), detail::take<float>(b, 44)};
    d.penetrated = b[48] != 0;
    d.time = detail::take<float>(b, 56);
    if (d.damage < 1 || d.damage > kMaxDamage) return false;
    if (!detail::finite3(d.hit_point) || !detail::finite3(d.shot_point) || !std::isfinite(d.time)) return false;
    out = d;
    return true;
}

// Hit groups share the numbering of game/hitbox_reader.h (Head=1, Torso=2, Arms=4, Legs=8; 0 = unknown).
inline const char* group_name(uint8_t group) {
    switch (group) { case 1: return "Head"; case 2: return "Torso"; case 4: return "Arms"; case 8: return "Legs"; default: return "Body"; }
}

struct Event {
    uint32_t seq = 0;
    uint64_t t_ms = 0;
    Damage d;
    uint8_t group = 0;            // bone group at the time of the hit
    bool resolved = false;        // victim lookup done (even when nobody matched)
    uint64_t victim = 0;          // actor id of the victim, 0 = unknown
    std::string victim_name;
    bool victim_team = false;
    int victim_hp_after = -1;     // < 0: unknown
};

// Thread-safe ring: the hook (game thread) pushes, the producer (also the game thread today, but not assumed) reads and resolves.
class Store {
public:
    static constexpr size_t kCapacity = 32;
    static constexpr uint64_t kDuplicateWindowMs = 250;

    // Returns false when the event is a duplicate of a recent one (the damage pipeline can report the same hit twice).
    bool push(const Damage& d, uint8_t group, uint64_t now_ms) {
        std::lock_guard<std::mutex> lock(mu_);
        for (const Event& e : ev_) {
            if (now_ms - e.t_ms > kDuplicateWindowMs) continue;
            if (e.d.damage == d.damage && e.d.bone == d.bone && e.d.time == d.time && e.d.hit_point.x == d.hit_point.x && e.d.hit_point.y == d.hit_point.y && e.d.hit_point.z == d.hit_point.z) return false;
        }
        Event e;
        e.seq = ++seq_;
        e.t_ms = now_ms; e.d = d; e.group = group;
        if (ev_.size() >= kCapacity) ev_.erase(ev_.begin());
        ev_.push_back(std::move(e));
        return true;
    }

    // Events younger than max_age_ms, oldest first.
    std::vector<Event> recent(uint64_t now_ms, uint64_t max_age_ms) const {
        std::lock_guard<std::mutex> lock(mu_);
        std::vector<Event> out;
        for (const Event& e : ev_) if (now_ms >= e.t_ms && now_ms - e.t_ms <= max_age_ms) out.push_back(e);
        return out;
    }

    void resolve(uint32_t seq, uint64_t victim, const std::string& name, bool team, int hp_after = -1) {
        std::lock_guard<std::mutex> lock(mu_);
        for (Event& e : ev_) if (e.seq == seq) { e.resolved = true; e.victim = victim; e.victim_name = name; e.victim_team = team; e.victim_hp_after = hp_after; return; }
    }

    void clear() { std::lock_guard<std::mutex> lock(mu_); ev_.clear(); }
    size_t size() const { std::lock_guard<std::mutex> lock(mu_); return ev_.size(); }

private:
    mutable std::mutex mu_;
    std::vector<Event> ev_;
    uint32_t seq_ = 0;
};

struct Candidate { uint64_t id = 0; esp::Vec3 feet, head; };

// Closest candidate whose feet-head segment passes within `radius` metres of the hit point (head is extended by 0.25 m for the hat / neck).
inline uint64_t pick_victim(const esp::Vec3& p, const std::vector<Candidate>& list, float radius = 1.1f) {
    uint64_t best = 0;
    float best_d2 = radius * radius;
    for (const Candidate& c : list) {
        const esp::Vec3 a = c.feet, b{c.head.x, c.head.y + 0.25f, c.head.z};
        const float abx = b.x - a.x, aby = b.y - a.y, abz = b.z - a.z;
        const float len2 = abx * abx + aby * aby + abz * abz;
        float t = len2 > 1e-6f ? ((p.x - a.x) * abx + (p.y - a.y) * aby + (p.z - a.z) * abz) / len2 : 0.0f;
        t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
        const float dx = a.x + abx * t - p.x, dy = a.y + aby * t - p.y, dz = a.z + abz * t - p.z;
        const float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 < best_d2) { best_d2 = d2; best = c.id; }
    }
    return best;
}

}  // namespace hitfeed
