
// ================================================================================
// Telegram Hub: @imguisource_bot / ImGui Source @ImGui_Source_FIXNEY / shit src 🧨 @il2cpp_src
// ================================================================================

// Movement helpers restored from the Nuar payload (RVA-addressed in deobf/named.c):
//   sub_25557F0  publisher: misc.movement {enabled, strength, edge_jump, auto_jump, fast_stop} -> mask qword_4147478
//   sub_2559308  air-strafe solver
//   sub_255522C  hook of bni.baqa(this, Vector3& velocity, xws command, float dt): rewrites the command's move input while airborne
//   sub_2559810  hook of bni.oaow(this, xws command, Vector3& velocity, ExecuteTime): presses jump for auto jump / edge jump
// This file is pure maths and decisions, no game memory.
#pragma once
#include <cstdint>

namespace movement {

// Layout of the mask Nuar publishes (qword_4147478): low 32 bits = strength (float bits), then one bit per feature.
inline constexpr uint64_t kBitAirStrafe = 1ull << 32, kBitEdgeJump = 1ull << 33, kBitAutoJump = 1ull << 34, kBitFastStop = 1ull << 35;

struct Settings {
    bool enabled = false;          // misc.movement.enabled (air strafe)
    float strength = 100.0f;       // misc.movement.strength, 0..100
    bool edge_jump = false, auto_jump = false, fast_stop = false;
};

// sub_25557F0: strength is clamped to [0, 100] (NaN counts as 100); air strafe is on only when enabled and strength > 0.
// The other three bits do not depend on `enabled`.
uint64_t encode(const Settings& s);
bool air_strafe_on(uint64_t mask);
float strength_of(uint64_t mask);

struct Quat { float x = 0, y = 0, z = 0, w = 1; };
// sub_255522C: the body rotation must be a pure yaw (unit length, x and z ~ 0); returns false otherwise.
bool pure_yaw(const Quat& q);
// World velocity (x, z) -> body frame: x' = x cos - z sin, z' = z cos + x sin (cos = 1 - 2 qy^2, sin = 2 qy qw).
void to_body_frame(const Quat& q, float vx, float vz, float& bx, float& bz);

// sub_2559308. In: current move input (ix, iy), velocity in the body frame (vx, vz), PlayerTranslationParameters.AirAcceleration and .AirSpeed,
// the step dt (0 < dt <= 0.25) and strength 0..100. Out: the move input to use instead. False = leave the input alone.
bool air_strafe(float ix, float iy, float vx, float vz, float air_acceleration, float air_speed, float dt, float strength, float out[2]);

// sub_2559810 gate for auto jump: on the ground, not in a jump, no jump / crouch pressed, trigger flag clear, dt in (0, 0.1], finite jump parameters.
struct JumpState {
    bool grounded = false, airborne = false;     // cwp+96, cwp+108
    bool jump_pressed = false, crouch_pressed = false;   // xws+49, xws+48
    bool trigger_flag = false;                   // bni.ivco+32
    float dt = 0, gravity = 0, jump_height = 0;
    float move_x = 0, move_y = 0;
};
bool jump_ready(const JumpState& s);
// Edge jump additionally needs a movement input (|move| >= 1e-4) and the ledge prediction.
bool has_move_input(const JumpState& s);

// Fast stop parameters (packed from cwp, PlayerTranslationParameters, and xws in sub_25559D0).
struct MoveParams {
    float stop_decel = 0.0f;      // ptp+0x20 StopDeceleration
    float counter_decel = 0.0f;   // ptp+0x24 CounterStrafeDeceleration
    float air_accel = 0.0f;       // ptp+0x5C AirAcceleration
    float move_speed = 0.0f;      // cwp+0x40 * cwp+0x48
    float walk_mult = 0.0f;       // cwp+0x4C
    float crouch_speed = 0.0f;    // ptp+0x38 CrouchTargetSpeed
    bool grounded = false;        // cwp+0x60 == 1
    bool airborne = false;        // cwp+0x6C == 1
    bool crouching = false;       // xws+48 != 0 || trigger_flag
};

// sub_25590A4: input magnitude [0, 0.99999] needed to maintain target_speed (avoids 0.4 crouch threshold).
bool clamp_move_to_speed(const MoveParams& p, float target_speed, float& out_mag);
// sub_2557ED4: limits user move input (ix, iy) so max resulting ground speed stays <= target_speed.
bool scale_move_input(const MoveParams& p, float ix, float iy, float target_speed, float out[2]);
// sub_2558944 + sub_2557CAC: counter-strafe braking in body frame (vx, vz) towards target_speed (0 for fast_stop).
bool fast_stop_solve(const MoveParams& p, float vx, float vz, float ix, float iy, float target_speed, float dt, float out[2]);

struct Vec3 { float x = 0, y = 0, z = 0; };
struct SurfaceHit { Vec3 point{}, normal{}; float distance = 0.0f; bool valid = false; };

struct CapsuleParams {
    Vec3 pos{};
    Quat rot{};
    Vec3 scale{1.f, 1.f, 1.f};
    Vec3 center{};
    float radius = 0.0f;
    float skin_width = 0.0f;
    float step_offset = 0.0f;
    float height = 0.0f;
    float slope_limit = 0.0f;
};

struct PredictStepParams {
    float base_speed = 0.0f;      // cwp+0x40
    float speed_mult = 0.0f;      // cwp+0x44
    float move_mult = 0.0f;       // cwp+0x48
    float walk_mult = 0.0f;       // cwp+0x4C
    float stop_decel = 0.0f;      // ptp+0x20
    float counter_decel = 0.0f;   // ptp+0x24
    float bunny_max_speed = 0.0f; // ptp+0x64
    // Pre-evaluated curve scale factors in [0, 1] for pass 0 (ground) and pass 1 (jump):
    // scale = (1 - land_mult * land_delay) * (1 - hit_factor * hit_delay) -> combined in each pass.
    float ground_delay_scale = 1.0f;
    float air_delay_scale = 1.0f;
};

struct PhysicsProbe {
    // All callbacks return false if internal collision count >= 64 or query invalid; true on valid non-self summary.
    using OverlapSphereFn = bool (*)(void* ctx, Vec3 center, float radius, bool& clear);
    using RaycastDownFn = bool (*)(void* ctx, Vec3 origin, float distance, SurfaceHit& hit);
    using SphereCastDownFn = bool (*)(void* ctx, Vec3 origin, float radius, float distance, SurfaceHit& hit);
    using OverlapCapsuleFn = bool (*)(void* ctx, Vec3 p0, Vec3 p1, float radius, bool& clear);
    void* ctx = nullptr;
    OverlapSphereFn overlap_sphere = nullptr;
    RaycastDownFn raycast_down = nullptr;
    SphereCastDownFn spherecast_down = nullptr; // optional: falls back to 9 ring rays when null or miss/false
    OverlapCapsuleFn overlap_capsule = nullptr;
};

bool capsule_params_valid(const CapsuleParams& c);
bool predict_horizontal_step(const CapsuleParams& c, const PredictStepParams& p, float ix, float iy,
                             float vx, float vz, float dt, bool airborne_pass, float& out_dx, float& out_dz);
bool edge_jump_should_trigger(const CapsuleParams& c, const PredictStepParams& p, const JumpState& s,
                              float vx, float vz, const PhysicsProbe& probe);

struct AutoStopConfig {
    bool enabled = false;    // auto.stop
    bool on_target = false;  // auto.stop.on_target
    int mode = 0;            // auto.stop.mode: 0 = walk (sub_2558874 * 0.34f), 1 = full stop (0.0f)
    float react_ms = 0.0f;   // auto.stop.react: 0..1000 ms
    bool on_shot = false;    // auto.stop.on_shot
    bool lead = false;       // auto.stop.lead
    bool jump = false;       // auto.stop.jump (brake even when airborne)
    bool between = false;    // auto.stop.between
    bool crouch = false;     // auto.stop.crouch
    bool operator==(const AutoStopConfig&) const = default;
};

struct AutoStopCombatState {
    uint64_t now_ms = 0;
    bool has_target = false;
    uint64_t target_since_ms = 0;
    bool weapon_ready = false;
    bool firing = false;
    uint64_t last_shot_ms = 0;
};

struct AutoStopDecision {
    bool active = false;
    bool modify_move = false;
    float move_x = 0.0f;
    float move_y = 0.0f;
    bool set_crouch = false;
    float target_speed = 0.0f;
};

// sub_2558874: walk cap for the current movement/crouch state.
bool auto_stop_walk_speed(const MoveParams& p, float& out_speed);

// Combines Nuar auto.stop (sub_25559D0) and fast_stop using fast_stop_solve.
AutoStopDecision auto_stop_solve(const AutoStopConfig& cfg, const AutoStopCombatState& combat,
                                 const MoveParams& p, float vx, float vz, float ix, float iy,
                                 float dt, bool fast_stop_enabled, float user_move_mag);

}  // namespace movement
