
// ================================================================================
// Uploaded to @imguisource_bot
// Sub: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Sub: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

// Producer of WorldSnapshot. Runs on the game's main thread, from the hooked apr.ouni (local player, ~31 Hz measured).
#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <unordered_map>

#include "../esp/snapshot.h"
#include "../platform/module.h"
#include "net_world.h"
#include "player_reader.h"
#include "hit_feed.h"
#include "unity_api.h"
#include "visibility.h"
#include "collider_geometry.h"
#include "grenades.h"

namespace game {

struct SourceStats {
    std::atomic<uint32_t> local_calls{0}, remote_calls{0}, snapshots{0};
    std::atomic<uint32_t> tracked_remote{0}, accepted_remote{0}, rejected_remote{0}, no_camera{0}, visible_now{0}, local_scoped{0}, scan_ms{0}, scans{0};   // scan_ms/scans: duration (us) of the last structure / value refresh
};

class WorldSource {
public:
    WorldSource(UnityApi& api, esp::SnapshotBuffer& out) : api_(api), out_(out) {}
    void on_local_player(void* self);   // hooked apr.ouni
    void on_remote_player(void* self);  // (not installed any more: flt.azbg sees a single object, measured) kept for the stats counter
    const SourceStats& stats() const { return stats_; }
    const PlayerReader& live_reader() const { return reader_; }  // game thread only, immediately after on_local_player
    void enable_selftest(bool v) { selftest_ = v; }
    void enable_net_dump(bool v) { net_dump_ = v; }
    void enable_watch(bool v) { watch_ = v; }
    void set_unity_base(uintptr_t base);
    void set_skeleton_enabled(bool v) { skeleton_enabled_.store(v, std::memory_order_relaxed); }
    void set_hitboxes_enabled(bool v) { hitboxes_enabled_.store(v, std::memory_order_relaxed); }
    void set_grenades_enabled(bool helper, bool active_smoke, bool active_flame) {
        grenade_helper_.store(helper, std::memory_order_relaxed);
        grenade_smoke_.store(active_smoke, std::memory_order_relaxed);
        grenade_flame_.store(active_flame, std::memory_order_relaxed);
    }
    void set_footsteps_config(bool enabled, float duration_s, float radius_m) {
        footsteps_enabled_.store(enabled, std::memory_order_relaxed);
        footstep_duration_s_.store(duration_s, std::memory_order_relaxed);
        footstep_radius_m_.store(radius_m, std::memory_order_relaxed);
    }
    void set_visual_fx_config(bool trails, float trail_dur_s, bool jump_circles, bool jump_on_landing, float jc_dur_s,
                              float jc_rad_m, bool backtrack, float bt_dur_s, int bt_copies, bool afterimage, float after_dur_s) {
        trails_enabled_.store(trails, std::memory_order_relaxed);
        trail_duration_s_.store(trail_dur_s, std::memory_order_relaxed);
        jump_circles_enabled_.store(jump_circles, std::memory_order_relaxed);
        jump_on_landing_.store(jump_on_landing, std::memory_order_relaxed);
        jc_duration_s_.store(jc_dur_s, std::memory_order_relaxed);
        jc_radius_m_.store(jc_rad_m, std::memory_order_relaxed);
        backtrack_enabled_.store(backtrack, std::memory_order_relaxed);
        bt_duration_s_.store(bt_dur_s, std::memory_order_relaxed);
        bt_copies_.store(bt_copies, std::memory_order_relaxed);
        afterimage_enabled_.store(afterimage, std::memory_order_relaxed);
        after_duration_s_.store(after_dur_s, std::memory_order_relaxed);
    }
    void on_footstep(uintptr_t system);
    // Render-thread entry for the synthetic data: lets the overlay be checked in the menu, where the game never calls the local-player hook.
    void selftest_tick(float w, float h) { if (selftest_) produce_selftest(w, h); }
private:
    void produce(uintptr_t local_self);
    void produce_selftest(float w, float h);
    void collect_hits(esp::WorldSnapshot& snap, const esp::WorldToScreenFn& w2s, uint64_t now);
    void dump_net(uintptr_t local_self);
    void watch_states();
    net::NetReader net_{[](uintptr_t a, void* d, size_t n) { return platform::read_bytes(a, d, n); }};
    UnityApi& api_;
    esp::SnapshotBuffer& out_;
    uintptr_t unity_base_ = 0;
    bool bone_fn_ready_ = false;
    std::atomic<bool> skeleton_enabled_{false};
    std::atomic<bool> hitboxes_enabled_{false};
    std::atomic<bool> grenade_helper_{false}, grenade_smoke_{false}, grenade_flame_{false};
    std::atomic<bool> footsteps_enabled_{false};
    std::atomic<float> footstep_duration_s_{3.0f}, footstep_radius_m_{0.55f};
    std::atomic<bool> trails_enabled_{false}, jump_circles_enabled_{false}, jump_on_landing_{false};
    std::atomic<float> trail_duration_s_{1.5f}, jc_duration_s_{0.75f}, jc_radius_m_{1.2f};
    std::atomic<bool> backtrack_enabled_{false}, afterimage_enabled_{false};
    std::atomic<float> bt_duration_s_{0.75f}, after_duration_s_{1.0f};
    std::atomic<int> bt_copies_{4};
    std::unique_ptr<hitbox::ColliderGeometry> collider_geometry_;
    GrenadeCollectorState grenade_state_;
    SourceStats stats_;
    std::mutex mu_;
    std::unordered_map<uintptr_t, uint64_t> remote_seen_;  // object pointer -> last time (ms) its method ran
    PlayerReader reader_{net_};
    VisibilityCache vis_cache_;
    struct Ghost { esp::PlayerEsp last; uint64_t died_ms = 0; };
    std::unordered_map<uint64_t, esp::PlayerEsp> prev_alive_;   // players that were alive in the previous snapshot
    std::unordered_map<uint64_t, Ghost> ghosts_;                 // recently dead players, kept for the death fade (<= kGhostMs)
    uintptr_t ghost_world_ = 0;
    struct FootstepEvent { esp::Vec3 pos; uint64_t t_ms = 0; bool teammate = false; };
    std::vector<FootstepEvent> footstep_events_;
    struct TrailPt3d { esp::Vec3 pos; uint64_t t_ms = 0; };
    struct TrailTrack3d { uint8_t target_mask = 1; bool visible = true; float dist_m = 0.0f; std::vector<TrailPt3d> pts; };
    std::unordered_map<uint64_t, TrailTrack3d> trail_tracks_;
    struct JumpEvent3d { esp::Vec3 center; uint64_t t_ms = 0; };
    std::vector<JumpEvent3d> jump_events_;
    bool local_jump_init_ = false, local_airborne_ = false;
    float local_ground_y_ = 0.0f, local_prev_y_ = 0.0f;
    struct PoseEdge3d { esp::Vec3 a, b; bool head = false; };
    struct BtSample3d { uint64_t t_ms = 0; bool teammate = false; bool visible = true; std::vector<PoseEdge3d> edges; };
    std::unordered_map<uint64_t, std::vector<BtSample3d>> bt_history_;
    struct AfterEvent3d { uint64_t t_ms = 0; bool teammate = false; bool is_kill = false; std::vector<PoseEdge3d> edges; };
    std::vector<AfterEvent3d> after_events_;
    uint32_t last_after_seq_ = 0;
    static constexpr uint64_t kHitKeepMs = 6000;                 // longest hit-log duration offered by the menu is 5 s
    static constexpr uint64_t kGhostMs = 1000;                   // the longest fade the menu offers (slider max 1.0 s)
    uint64_t last_struct_ms_ = 0, last_values_ms_ = 0;
    bool selftest_ = false, net_dump_ = false, watch_ = false;
    uint64_t last_watch_ms_ = 0;
    std::unordered_map<std::string, std::vector<uint8_t>> watch_last_;
    uint64_t last_netdump_ms_ = 0;
    uint32_t netdump_runs_ = 0;
    uint64_t last_diag_ms_ = 0;
};

uint64_t now_ms();

}  // namespace game
