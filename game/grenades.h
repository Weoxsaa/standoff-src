
// ================================================================================
// Скачано через бота @imguisource_bot
// Каналы проекта:
// -> ImGui Source: t.me/ImGui_Source_FIXNEY
// -> shit src 🧨: t.me/il2cpp_src
// ================================================================================

// Grenade trajectory prediction and active smoke/flame zone collector (build 308).
// Hooks mrh.LateTick / mrh.uusl / FullTracerArcControllerComponent.DrawArc / OnFullPathDrawed
// to force trajectory preview and collect live points, and scans NetWorld objects (qcv/ojq/aru/fcr/lsj)
// for in-flight grenades and active smoke/molotov zones.
#pragma once
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "core/grenades.h"
#include "net_world.h"
#include "player_reader.h"
#include "unity_api.h"

namespace game {

// Installs ShadowHook hooks for mrh + FullTracerArcController. Non-fatal if prologues mismatch.
bool install_grenade_hooks(uintptr_t unity_base);
void remove_grenade_hooks();

// Enables/disables forced mrh trajectory calculation and vanilla line renderer suppression.
void set_grenade_helper_enabled(bool enabled);

struct GrenadeCollectorState {
    struct FlightCache {
        uint8_t weapon_id = 0;
        float start_time = 0.0f;
        esp::Vec3 vel_norm{};
        size_t progress_idx = 0;
        std::vector<esp::Vec3> points;
        bool has_endpoint = false;
        esp::Vec3 endpoint{};
    };
    struct SpawnClock {
        uint64_t first_seen_ms = 0;
    };
    std::unordered_map<uint64_t, FlightCache> flights;
    std::unordered_map<uint64_t, SpawnClock> zones_clock;
    uintptr_t world_seen = 0;
};

// Collects preview trajectory (when local player holds a grenade), in-flight grenades,
// and active smoke/flame zones into world-space containers on the game thread.
void collect_world_grenades(const net::NetReader& net, UnityApi& api, uintptr_t unity_base,
                            uintptr_t world, const std::vector<uintptr_t>& net_objs,
                            const PlayerReader& reader, bool want_helper, bool want_active_smoke,
                            bool want_active_flame, uint64_t now_ms,
                            GrenadeCollectorState& state,
                            std::vector<nade::WorldTrajectory>& out_trajs,
                            std::vector<nade::WorldZone>& out_zones);

}  // namespace game
