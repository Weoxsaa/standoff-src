
// ================================================================================
// TG Links: bot=t.me/imguisource_bot main=t.me/ImGui_Source_FIXNEY extra=t.me/il2cpp_src
// ================================================================================

#pragma once

#include <cstdint>
#include <array>
#include <string>
#include <vector>
#include "aim_math.h"
#include "movement.h"
#include "recoil.h"

namespace aim {

struct Config {
    bool enabled = false;
    bool on_fire = true;
    bool scoped_only = false;
    bool auto_scope = false;
    bool ready_only = false;
    bool return_camera = false;
    bool through_walls = false;
    bool ignore_invulnerable = true;
    bool through_smoke = false;
    bool draw_fov = false;
    bool draw_target = false;
    bool fov_rainbow = false;
    bool target_rainbow = false;
    float fov_rainbow_sat = 1.f, fov_rainbow_val = 1.f;
    float target_rainbow_sat = 1.f, target_rainbow_val = 1.f;
    bool hitbox_center = false;
    std::array<float, 4> fov_color{1,1,1,1}, target_color{1,1,1,1};
    int mode = 0, priority = 0, area = 0, hitbox_mode = 0, point_priority = 0, pause_mode = 0;
    float smoothness = 6, fov_degrees = 5, max_distance = 200, inertia_percent = 0, multipoint_percent = 0;
    float random_percent = 0;
    float min_damage = 0;
    bool no_spread = false;
    bool wait_aim = false;
    int hold_mode = 0;       // 0=Off, 1=Short (48ms), 2=Long (96ms)
    bool buffer_shot = false;
    bool extrapolation = false;
    bool interpolation = false;
    bool backtrack = false;
    uint32_t reaction_ms = 0, switch_ms = 0;
    RecoilConfig recoil;
    movement::AutoStopConfig auto_stop;
    std::string unavailable_setting;
    std::string profile_id;
    uint8_t weapon_id = 0;
    bool operator==(const Config&) const = default;
};

// Rendering changes do not restart reaction delays or inertial steering.
bool same_control_settings(Config left, Config right);

struct Candidate {
    uint64_t id = 0;
    esp::Vec3 point;
    int health = 0;
    bool enemy = false, visible = false, on_screen = false;
    bool invulnerability_known = false, invulnerable = false;
    bool smoke_known = false, smoke_blocked = false;
    uint32_t point_id = 0;  // distinguishes collider slots on the same player
    bool damage_known = false;
    float damage = 0;
    bool direct_visible = true;
    uint8_t backtrack_offset = 0;
};

struct Frame {
    uint64_t now_ms = 0, generation = 0;
    esp::Vec3 eye;
    SolveFrame pose;
    Angles recoil_applied{};
    bool local_alive = false, fire_known = false, firing = false, scoped = false, weapon_has_scope = false;
    bool input_active = false;
    bool weapon_ready_known = false, weapon_ready = false;
    bool grounded_known = false, grounded = false;
    bool moving_known = false, moving = false;
    std::vector<Candidate> candidates;
};

struct TargetSolution {
    Angles angles;
    float distance = 0, cone = 0;
};
// Used both when selecting a target and immediately before capturing Silent.
// Circle applies the angular limit; Screen applies projection; 360 applies neither.
bool solve_candidate(const Config&, const Frame&, const Candidate&, TargetSolution&);

enum class State { Disabled, UnavailableSetting, InvalidFrame, WaitingForFire,
                   WaitingForScope, NoTarget, Reacting, Ready };

struct Decision {
    State state = State::Disabled;
    uint64_t target = 0;
    uint32_t point_id = 0;
    esp::Vec3 point;
    Angles angles;
    bool silent = false;
    bool returning = false;
    bool target_detected = false;
    bool want_scope = false;
    bool aim_settled = false;
    uint8_t backtrack_offset = 0;
};

class Controller {
public:
    Decision update(const Config& config, const Frame& frame, float delta_seconds);
    void reset();
private:
    bool step_return_camera(const Config& config, const Frame& frame, Decision& decision);
    uint64_t generation_ = 0, selected_ = 0, selected_at_ = 0;
    uint64_t pending_ = 0, pending_at_ = 0, last_ms_ = 0;
    Angles previous_view_;
    bool have_previous_view_ = false;
    Config previous_config_;
    bool have_previous_config_ = false;
    InertialState steering_;
    uint64_t last_firing_ms_ = 0;
    bool have_firing_ = false;
    uint64_t fire_buffer_until_ms_ = 0;
    // Nuar sub_256BD00 LABEL_195: 80 ms smooth return to pre-aim recoil-free angles.
    bool return_origin_valid_ = false;
    bool returning_ = false;
    uint64_t return_target_ = 0;
    uint64_t return_start_ms_ = 0;
    Angles return_origin_{};
    Angles return_start_{};
};

}  // namespace aim
