
// ================================================================================
// Telegram community:
// Bot: @imguisource_bot
// ImGui Source: @ImGui_Source_FIXNEY
// shit src 🧨: @il2cpp_src
// ================================================================================

// Pure host-testable grenade trajectory & zone math (mirrors Nuar sub_25D1E70, sub_25DB368, sub_25D6A24).
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "projection.h"

namespace nade {

enum class ZoneKind : uint8_t { Explosion = 0, Smoke = 1, Flame = 2 };

struct WorldTrajectory {
    uint8_t weapon_id = 0;      // 91 HE, 92 Smoke, 93 Flash, 94/95 Molotov/Thermite
    uint8_t owner_rel = 0;      // 0 = local/self, 1 = ally, 2 = enemy
    bool is_preview = false;    // true when held by local player before throw
    float remaining_s = -1.0f;  // < 0 when unknown or unpinned preview
    esp::Vec3 current_pos{};
    std::vector<esp::Vec3> points;
    bool has_endpoint = false;
    esp::Vec3 endpoint{};
};

struct WorldZone {
    ZoneKind kind = ZoneKind::Explosion;
    uint8_t owner_rel = 0;      // 0 = local/self, 1 = ally, 2 = enemy
    bool is_active = false;     // true = active smoke/flame on map, false = predicted zone at endpoint
    float remaining_s = -1.0f;
    float radius = 0.0f;
    std::vector<esp::Vec3> centers;
};

inline bool is_grenade_weapon(uint8_t id) {
    return id >= 91 && id <= 99;
}

inline ZoneKind zone_kind_for_weapon(uint8_t id) {
    if (id == 92) return ZoneKind::Smoke;
    if (id == 94 || id == 95) return ZoneKind::Flame;
    return ZoneKind::Explosion;
}

inline float default_zone_radius(uint8_t id) {
    switch (id) {
        case 91: return 4.5f;   // HE blast radius estimate when parameters unavailable
        case 92: return 3.6f;   // Smoke default radius fallback (overridden by GrenadeSmokeParameters.BlindRadius)
        case 94:
        case 95: return 3.0f;   // Molotov/Flame default radius fallback (overridden by GrenadeFlameParameters.Radius)
        default: return 0.0f;   // Flash/others do not render ground AoE zone
    }
}

// owner_rel: 0 = self (bit 1), 1 = ally (bit 2), 2 = enemy (bit 4). targets_mask == 0 defaults to all (7).
inline bool target_allowed(uint32_t targets_mask, uint8_t owner_rel) {
    const uint32_t m = targets_mask == 0 ? 7u : targets_mask;
    const uint32_t bit = owner_rel == 0 ? 1u : (owner_rel == 1 ? 2u : 4u);
    return (m & bit) != 0;
}

// Finds nearest segment index [0..n-2] and fractional progress [0, 1] along a predicted trajectory
// starting from hint_idx (mirrors sub_25D1E70 monotonic forward cursor).
size_t nearest_point_progress(const esp::Vec3* pts, size_t n, const esp::Vec3& pos, size_t hint_idx,
                              float* out_t = nullptr);

// Generates a horizontal 3D polygon ring (segments vertices) at center.y (mirrors sub_25DB368).
void build_circle_polygon(const esp::Vec3& center, float radius, int segments, std::vector<esp::Vec3>& out);

// Computes clamped off-screen indicator position and arrow rotation angle (radians) from projected Unity screen coords.
bool compute_offscreen_marker(const esp::Vec3& projected_top_left, const esp::Vec2& screen_size,
                              float margin, esp::Vec2& out_pos, float& out_angle);

}  // namespace nade
