
// ================================================================================
// TG Project: @imguisource_bot
// Main: @ImGui_Source_FIXNEY - ImGui Source
// Additional: @il2cpp_src - shit src 🧨
// ================================================================================

// Line-of-sight test between the local eye and a player: pure logic, the ray itself is injected (Physics.Linecast in the game, a fake in tests).
// A target counts as visible when at least one of three body points (head, chest, pelvis) can be reached by a segment that is NOT blocked.
// The segment stops `kBackoff` metres in front of the point so that the target's own hit boxes (radius ~0.3-0.4 m) do not count as a wall.
#pragma once
#include <cmath>
#include <functional>
#include <unordered_map>

#include "../core/projection.h"

namespace game {

using BlockedFn = std::function<bool(const esp::Vec3& from, const esp::Vec3& to)>;
inline constexpr float kBackoff = 0.45f;

inline bool point_visible(const esp::Vec3& eye, const esp::Vec3& p, const BlockedFn& blocked) {
    const float dx = p.x - eye.x, dy = p.y - eye.y, dz = p.z - eye.z;
    const float len = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (!(len > 0.0f) || !std::isfinite(len)) return false;
    if (len <= kBackoff + 0.1f) return true;                 // standing next to the eye: nothing can be in between
    const float k = (len - kBackoff) / len;
    return !blocked(eye, {eye.x + dx * k, eye.y + dy * k, eye.z + dz * k});
}

inline bool target_visible(const esp::Vec3& eye, const esp::Vec3& feet, const esp::Vec3& head, const BlockedFn& blocked) {
    for (float t : {1.0f, 0.62f, 0.28f}) {                   // head, chest, pelvis along feet -> head
        const esp::Vec3 p{feet.x + (head.x - feet.x) * t, feet.y + (head.y - feet.y) * t, feet.z + (head.z - feet.z) * t};
        if (point_visible(eye, p, blocked)) return true;
    }
    return false;
}

// Per-player cache: the ray is cast at most every `period_ms`; a "visible" result is held for `hold_ms` after the last positive sample (no flicker on corners).
struct VisibilityCache {
    struct Entry { bool visible = false; uint64_t tested_ms = 0, seen_ms = 0; bool known = false; };
    std::unordered_map<uint64_t, Entry> entries;
    uint64_t period_ms = 50, hold_ms = 150;
    bool query(uint64_t id, uint64_t now_ms, const esp::Vec3& eye, const esp::Vec3& feet, const esp::Vec3& head, const BlockedFn& blocked) {
        Entry& e = entries[id];
        if (!e.known || now_ms - e.tested_ms >= period_ms) {
            const bool v = target_visible(eye, feet, head, blocked);
            e.tested_ms = now_ms; e.known = true;
            if (v) e.seen_ms = now_ms;
            e.visible = v;
        }
        return e.visible || (e.seen_ms != 0 && now_ms - e.seen_ms < hold_ms);
    }
    void retain_only(const std::unordered_map<uint64_t, bool>& alive_ids) {
        for (auto it = entries.begin(); it != entries.end();) it = alive_ids.count(it->first) ? std::next(it) : entries.erase(it);
    }
};

}  // namespace game
