
// ================================================================================
// Бот с сурсами: @imguisource_bot
// Основной канал (ImGui Source): @ImGui_Source_FIXNEY
// Дополнительный канал (shit src 🧨): @il2cpp_src
// ================================================================================

// World snapshot handed from the game-thread producer to the render-thread drawer.
// Protocol restored from Nuar's dispatcher (payload RVA 0x263A9C0): the drawer accepts a snapshot only if it is fresh
// (age <= 500 ms, 0x1F4 in the payload), and its recorded screen size is positive; all positions in it are already in
// screen space, so the render thread never calls into Unity.
#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "../core/projection.h"

namespace esp {

inline constexpr uint64_t kSnapshotMaxAgeMs = 500;

// Optional segments supplied by an autonomous scene; no automatic pose inference.
struct PreviewPoseSegment { Vec2 a,b; bool head_part = false; };
struct PlayerEsp {
    uint64_t id = 0;
    bool is_local = false, teammate = false, visible = true, alive = true;
    Vec3 feet, head;               // world space (metres)
    float distance_m = -1;         // negative or nonfinite = unavailable
    PlayerScreen screen;           // filled by build_player_screen_record
    // Optional data. Nuar fills these from game state; espFULL's producer cannot (see docs/MISSING.md), the drawer handles absence.
    bool has_vitals = false;
    int hp = -1, armor = -1, money = -1, ping_ms = -1; // negative = unavailable
    bool has_weapon = false;
    int ammo = -1, ammo_max = -1;
    std::string name, weapon;
    // State flags and inventory (game/player_reader.h; blind and spawn protection are not read from the game yet and stay false)
    bool helmet = false, scoped = false, reloading = false, has_bomb = false, blind = false, spawn_protect = false;
    std::vector<uint8_t> items;    // WeaponId.Raw of everything in the inventory (loadout)
    float death_age_s = -1.0f;     // >= 0: the player died that many seconds ago (kept for the death fade); negative: alive
    std::vector<PreviewPoseSegment> preview_pose;
    struct HitboxBox3d {
        uint8_t group = 0;         // 0=head, 1=chest/body, 2=arms/legs
        std::array<Vec2, 8> p{};
    };
    std::vector<HitboxBox3d> hitboxes;
};

struct TracerEntry {            // 24 bytes in Nuar: 4 floats of the segment (snapshot pixels), age factor, kind
    Vec2 a, b;
    float alpha = 1;
    uint32_t kind = 1;          // bit mask, tested against hit_tracer_targets; colour: 4 -> ally, 2 -> enemy, else default [code 0x267EE38]
};

struct DroppedWeapon { Vec2 screen; bool on_screen = false; float distance_m = 0; int ammo = -1, ammo_max = -1, category = 0; std::string name; };

struct BombInfo {
    enum State : uint8_t { None = 0, Planted = 1, Planting = 2, Defusing = 3 } state = None;
    bool on_screen = false;
    Vec2 screen;
    float seconds_left = 0, defuse_left = -1, defuse_total = 10;
    float damage_hp = -1;       // < 0: unknown
    bool lethal = false;
};

// One of the local player's hits (game/hit_feed.cpp). Positions are snapshot pixels; the drawer derives the age from t_ms.
struct HitEntry {
    uint64_t t_ms = 0;
    Vec2 screen;                // projected hit point
    bool on_screen = false;
    int damage = 0;
    int hp_after = -1;          // remaining victim HP (-1 = unknown)
    bool head = false;
    std::string part, name, weapon;   // "Head", victim name (empty = unknown), weapon name (may be empty)
};

struct GrenadeProj {
    uint8_t weapon_id = 0;      // 91 HE, 92 Smoke, 93 Flash, 94 Molotov, 95 Thermite
    uint8_t owner_rel = 0;      // 0 = self, 1 = ally, 2 = enemy
    bool is_preview = false;
    float remaining_s = -1.0f;  // < 0: unknown / unpinned
    float distance_m = 0.0f;
    bool current_ok = false;
    Vec2 current_screen{};
    bool has_endpoint = false;
    bool endpoint_ok = false;
    Vec2 endpoint{};
    bool offscreen = false;
    Vec2 offscreen_pos{};
    float offscreen_angle = 0.0f;
    std::vector<Vec2> path;
    std::vector<uint8_t> path_ok;
};

struct GrenadeZoneProj {
    uint8_t kind = 0;           // 0 = Explosion, 1 = Smoke, 2 = Flame
    uint8_t owner_rel = 0;      // 0 = self, 1 = ally, 2 = enemy
    bool is_active = false;     // true = active map smoke/fire, false = predicted zone at endpoint
    float remaining_s = -1.0f;
    bool center_ok = false;
    Vec2 center{};
    std::vector<Vec2> ring;
    std::vector<uint8_t> ring_ok;
};

struct FootstepEntry {
    uint64_t t_ms = 0;
    bool teammate = false;
    float distance_m = 0.0f;
    Vec2 center{};
    bool center_ok = false;
    std::array<Vec2, 16> ring{};
    std::array<uint8_t, 16> ring_ok{};
};

struct TrailPointProj {
    Vec2 screen{};
    bool ok = false;
    float alpha = 1.0f;
};

struct TrailProj {
    uint8_t target_mask = 1;   // 1 = self, 2 = enemy, 4 = ally
    bool visible = true;
    float distance_m = 0.0f;
    std::vector<TrailPointProj> pts;
};

struct JumpCircleProj {
    uint64_t t_ms = 0;
    bool ok = false;
    float alpha = 1.0f;
    std::array<Vec2, 24> ring{};
    std::array<uint8_t, 24> ring_ok{};
};

struct GhostSkeleton {
    uint64_t t_ms = 0;
    float duration_s = 1.0f;
    uint8_t kind = 0;          // 0 = backtrack history, 1 = afterimage hit/kill ghost
    bool teammate = false;
    bool visible = true;
    bool is_kill = false;
    std::vector<PreviewPoseSegment> segs;
};

struct WorldSnapshot {
    uint64_t timestamp_ms = 0;
    uint32_t frame_id = 0;
    Vec2 screen;                // size the screen coordinates were computed for
    bool local_pose_valid = false;
    Vec3 local_pos{};           // local camera position (metres, for 2D radar)
    float local_yaw_rad = 0.0f; // atan2(forward.x, forward.z) in radians
    std::vector<PlayerEsp> players;
    std::vector<TracerEntry> tracers;
    std::vector<DroppedWeapon> dropped;
    std::vector<HitEntry> hits;     // oldest first
    std::vector<GrenadeProj> grenades;
    std::vector<GrenadeZoneProj> grenade_zones;
    std::vector<FootstepEntry> footsteps;
    std::vector<TrailProj> trails;
    std::vector<JumpCircleProj> jump_circles;
    std::vector<GhostSkeleton> ghosts;
    BombInfo bomb;
};

// Single-producer / single-consumer hand-off. publish() swaps a shared_ptr atomically, so the reader never sees a half-written snapshot.
class SnapshotBuffer {
public:
    void publish(std::shared_ptr<const WorldSnapshot> s) { std::atomic_store(&cur_, std::move(s)); }
    std::shared_ptr<const WorldSnapshot> latest() const { return std::atomic_load(&cur_); }
private:
    std::shared_ptr<const WorldSnapshot> cur_;
};

// Freshness gate used by the drawer (and unit-tested).
inline bool snapshot_usable(const WorldSnapshot& s, uint64_t now_ms) {
    if (!finite_f(s.screen.x) || !finite_f(s.screen.y) || !(s.screen.x > 0.0f) || !(s.screen.y > 0.0f)) return false;
    return now_ms >= s.timestamp_ms && now_ms - s.timestamp_ms <= kSnapshotMaxAgeMs;
}

}  // namespace esp
