
// ================================================================================
// Protected source: @imguisource_bot
// Official channels: t.me/ImGui_Source_FIXNEY & t.me/il2cpp_src
// ================================================================================

#pragma once
#include <cstdint>
#include <functional>
#include "core/penetration.h"
#include "core/projection.h"

namespace game {

class PlayerReader;
class UnityApi;

// Hooks PenetrationConfiguration::Install (0x965DD50) and verifies SurfaceCaster / PenetrationConfiguration::hser
// prologues. Non-fatal if unavailable; penetration_ready() stays false until a valid configuration is captured.
void install_penetration(uintptr_t unity_base);
bool penetration_ready();

// Point-to-point wall penetration trace (layer mask 0x4000, used by Aimbot).
bool trace_penetration_to_point(esp::Vec3 origin, esp::Vec3 dir, float target_dist, float max_range,
                                float initial_power, pen::TraceResult& out);

// Combined wall + player-hitbox ray trace (layer mask 81936, used by Triggerbot with walls enabled).
bool trace_penetration_ray(esp::Vec3 origin, esp::Vec3 dir, float max_range, float initial_power,
                           const std::function<pen::HitKind(int32_t collider, int32_t surface_type)>& classify,
                           pen::TraceResult& out);

// Crosshair wallbang indicator (Nuar sub_25FA530, 100 ms throttled probe on game thread -> render thread snapshot).
struct WallbangSnapshot {
    uint64_t stamp_ms = 0;
    uint8_t status = 0;     // pen::WallbangStatus
    float falloff = 0.0f;
    float thickness = 0.0f;
    int32_t surface_type = -1;
};
void set_wallbang_enabled(bool enabled);
void tick_wallbang_indicator(uintptr_t unity_base, uintptr_t apr, UnityApi& api,
                             const PlayerReader& reader, uint64_t now_ms);
WallbangSnapshot read_wallbang_snapshot(uint64_t now_ms);

}  // namespace game
