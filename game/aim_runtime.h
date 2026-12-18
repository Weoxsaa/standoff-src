
// ================================================================================
// Проверенные сурсы в боте @imguisource_bot
// Официальный канал: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Второй канал: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include "core/aim_control.h"
#include "core/aim_motion.h"
#include "core/auto_scope.h"
#include "core/backtrack.h"
#include "net_world.h"
#include "player_reader.h"
#include "hitbox_reader.h"
#include "collider_geometry.h"
#include "unity_api.h"

namespace game {

struct AimFeedback {
    uint64_t timestamp_ms = 0;
    uintptr_t target_pawn=0;
    esp::Vec3 target_point{};
    uint8_t weapon_id = 0;
    bool weapon_known = false;
    bool has_settings = false;
    aim::Config config;
    aim::State state = aim::State::Disabled;
    std::string reason;
    bool point_on_screen = false;
    bool target_yaw_known = false;
    float target_yaw = 0;
    bool aim_settled = false;
    esp::Vec2 point, viewport;
    std::vector<esp::Vec2> fov_contour;
};

// All game-object access and scoped writes are owned by the game thread.
// The render thread only publishes settings and consumes immutable feedback.
class AimRuntime {
public:
    AimRuntime(const platform::Module& module, UnityApi& api);
    void publish(const aim::Config& config, uint64_t timestamp_ms);
    void on_local(uintptr_t self, float delta_seconds, const PlayerReader& reader);
    uintptr_t selected_target() const;
    void observe_command(uintptr_t input_system, uintptr_t command);
    void capture(uintptr_t simulation, const std::function<void()>& original);
    std::shared_ptr<const AimFeedback> feedback() const { return std::atomic_load(&feedback_); }
private:
    struct Quaternion { float x, y, z, w; };
    struct Identity {
        uintptr_t self = 0, world = 0, pawn = 0, camera = 0, body = 0;
        uint32_t raw_id = 0;
        bool operator==(const Identity&) const = default;
    };
    struct Pose { Identity identity; esp::Vec3 eye; aim::SolveFrame frame; };
    struct Settings { aim::Config config; uint64_t timestamp_ms; };
    using Rotation = void (*)(void*, Quaternion*, const void*);
    using SetAngles = void (*)(void*, aim::Angles, const void*);
    using SmokeLinecast = bool (*)(void*, esp::Vec3, esp::Vec3, const void*);
    using ApplyShot = void (*)(void*, bool, const void*);
    struct RaySpan { void* ptr; int32_t length; };
    using FillRays = void (*)(void*, RaySpan*, void*, const void*);
    bool read_pose(uintptr_t self, Pose& pose) const;
    bool read_recoil(uintptr_t boe, uint8_t weapon_id, bool firing, aim::RecoilSample& out) const;
    uintptr_t read_main_yio(uintptr_t self) const;
    bool identity_current(const Identity& identity) const;
    bool weapon_can_attack(uintptr_t pawn, uintptr_t world, uintptr_t boe) const;
    bool set_angles(const Pose& pose, aim::Angles angles, aim::Angles* written = nullptr) const;
    void apply_recoil_only(const Pose& pose, const aim::RecoilStep& step);
    void unwind_recoil(uintptr_t self);
    bool solve_silent_spread(const Pose& saved, aim::Angles initial, const esp::Vec3* target_point,
                             uintptr_t boe, uintptr_t parameters, aim::Angles& solved) const;
    bool rotation(uintptr_t transform, Rotation getter, Quaternion& value) const;
    void report(AimFeedback value);
    UnityApi& api_;
    uintptr_t unity_base_ = 0;
    bool can_attack_ready_ = false;
    Rotation get_rotation_ = nullptr, get_local_rotation_ = nullptr;
    SetAngles set_view_ = nullptr, set_simulation_ = nullptr;
    SmokeLinecast smoke_linecast_ = nullptr;
    ApplyShot apply_shot_ = nullptr;
    FillRays fill_rays_ = nullptr;
    uintptr_t fp_hit_boe_ = 0, fp_hit_ = 0;   // first-person WeaponContext.HitTransform of the local boe
    hitbox::Api hitboxes_;
    hitbox::ColliderGeometry collider_geometry_;
    net::NetReader memory_{[](uintptr_t address, void* data, size_t count) {
        return platform::read_bytes(address, data, count);
    }};
    std::shared_ptr<const Settings> settings_;
    std::shared_ptr<const AimFeedback> feedback_;
    aim::Controller controller_;
    aim::TargetMotionTracker motion_tracker_;
    aim::BacktrackTracker backtrack_tracker_;
    aim::RecoilController recoil_;
    aim::BurstTracker recoil_burst_;
    Identity identity_;
    uint64_t generation_ = 0, armed_ms_ = 0;
    aim::Decision armed_;
    aim::Config armed_config_;
    uintptr_t armed_target_ = 0;
    uint32_t armed_target_id_ = 0;
    hitbox::Reference armed_hitbox_;
    bool inside_capture_ = false, fire_known_ = false, firing_ = false;
    bool input_allowed_ = false;
    bool moving_known_ = false, moving_ = false;
    uint32_t command_tick_ = 0;
    uintptr_t command_ptr_ = 0;   // last xws command seen by kjn.bvdw; its tick is only filled in later in the frame
    uint64_t fire_ms_ = 0;
    auto_scope::Controller auto_scope_;
    std::atomic<bool> aim_auto_scope_{false};
    std::atomic<bool> aim_has_target_{false};
    std::atomic<bool> aim_want_scope_{false};
    std::atomic<bool> aim_weapon_ready_{false};
    std::atomic<bool> aim_weapon_has_scope_{false};
    std::atomic<bool> aim_local_alive_{false};
    std::atomic<bool> aim_local_scoped_{false};
    std::atomic<uint8_t> aim_weapon_id_{0};
    std::atomic<uint64_t> aim_state_ms_{0};
};

}  // namespace game
