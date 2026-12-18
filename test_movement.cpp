
// ================================================================================
// Bot: @imguisource_bot | TG: @ImGui_Source_FIXNEY & @il2cpp_src
// ================================================================================

#include "core/movement.h"
#include <algorithm>
#include <cassert>
#include <initializer_list>
#include <cmath>
#include <cstdio>
using namespace movement;

static bool near(float a, float b, float e = 1e-4f) { return std::fabs(a - b) <= e; }

int main() {
    // mask: strength clamp, enabled gating, independent bits
    {
        Settings s; s.enabled = true; s.strength = 55.f;
        uint64_t m = encode(s);
        assert(air_strafe_on(m) && near(strength_of(m), 55.f) && !(m & (kBitEdgeJump | kBitAutoJump | kBitFastStop)));
        s.strength = 250.f; assert(near(strength_of(encode(s)), 100.f));
        s.strength = NAN; assert(near(strength_of(encode(s)), 100.f));
        s.strength = -3.f; assert(!air_strafe_on(encode(s)));          // clamps to 0: off
        s.strength = 0.f;  assert(!air_strafe_on(encode(s)));
        s.strength = 80.f; s.enabled = false; assert(!air_strafe_on(encode(s)));
        s.auto_jump = s.edge_jump = s.fast_stop = true;                // these do not depend on `enabled`
        m = encode(s); assert((m & kBitAutoJump) && (m & kBitEdgeJump) && (m & kBitFastStop) && !air_strafe_on(m));
    }
    // body frame: yaw 90 deg turns world +x velocity into body -z..+z accordingly
    {
        const float h = std::sqrt(0.5f);
        Quat q{0, h, 0, h};               // yaw +90
        assert(pure_yaw(q));
        float bx, bz;
        to_body_frame(q, 1.f, 0.f, bx, bz);      // world +x is now the forward axis rotated: body z = +1? (x' = cos*x - sin*z = 0, z' = sin*x = 1)
        assert(near(bx, 0.f) && near(bz, 1.f));
        to_body_frame({0, 0, 0, 1}, 3.f, 4.f, bx, bz); assert(near(bx, 3.f) && near(bz, 4.f));
        assert(!pure_yaw({0.1f, 0.7f, 0, 0.7f}) && !pure_yaw({0, 0.5f, 0, 0.5f}) && !pure_yaw({0, NAN, 0, 1}) && !pure_yaw({0, 0.7f, 0.01f, 0.7f}));
    }
    // air strafe: the output is a unit-magnitude-bounded rotation of the velocity direction, on the side of the player's input
    const float accel = 100.f, cap = 0.8f, dt = 0.02f;
    float out[2];
    {
        // moving forward at speed 5, player holds "right": result keeps turning right (positive x), never beyond |1|
        assert(air_strafe(1.f, 0.f, 0.f, 5.f, accel, cap, dt, 100.f, out));
        assert(std::hypot(out[0], out[1]) <= 1.0001f && out[0] > 0.f);
        // holding left turns the other way
        float left[2];
        assert(air_strafe(-1.f, 0.f, 0.f, 5.f, accel, cap, dt, 100.f, left));
        assert(left[0] < 0.f && near(left[0], -out[0]) && near(left[1], out[1]));
        // the chosen direction is at +-theta from the velocity with cos(theta) = min(speed, cap - accel*dt)/speed
        const double want = std::min(5.0, double(cap) - accel * dt) / 5.0;     // cap - accel*dt = -1.2 <0 -> room < 0 -> best = 0 -> perpendicular
        assert(want <= 0.0);
        assert(near(out[1], 0.f, 1e-3f) && near(out[0], 1.f, 1e-3f));          // perpendicular to the velocity, full magnitude
    }
    {
        // small acceleration: cap - accel*dt > 0 changes the angle: slow velocity 0.3, cap 30, accel 10 -> room 29.8, best = min(0.3, 29.8) = 0.3 = speed -> c = 1 -> straight ahead
        assert(air_strafe(1.f, 0.f, 0.f, 0.3f, 10.f, 30.f, 0.02f, 100.f, out));
        assert(near(out[0], 0.f, 1e-3f) && near(out[1], 1.f, 1e-3f));
        // input magnitude below 1 is kept
        assert(air_strafe(0.5f, 0.f, 0.f, 0.3f, 10.f, 30.f, 0.02f, 100.f, out));
        assert(near(std::hypot(out[0], out[1]), 0.5f, 1e-3f));
    }
    {
        // strength < 100 blends towards the current projection: strength 0 reproduces the player's own projection
        float full[2], half[2], none[2];
        assert(air_strafe(1.f, 0.f, 0.f, 5.f, 10.f, 3.f, 0.02f, 100.f, full));
        assert(air_strafe(1.f, 0.f, 0.f, 5.f, 10.f, 3.f, 0.02f, 50.f, half));
        assert(air_strafe(1.f, 0.f, 0.f, 5.f, 10.f, 3.f, 0.02f, 0.f, none));
        // current projection of velocity (0,5) on input (1,0) is 0 (perpendicular); full strength wants projection min(5, 3-0.2)=2.8
        assert(std::fabs(full[1]) > std::fabs(half[1]) && std::fabs(half[1]) > std::fabs(none[1]) - 1e-4f);
        assert(near(none[1], 0.f, 1e-3f));   // nothing to gain over what the player already does
    }
    {
        // rejected inputs
        assert(!air_strafe(0.f, 0.f, 0.f, 5.f, 10.f, 3.f, 0.02f, 100.f, out));          // no input
        assert(!air_strafe(1.f, 0.f, 0.f, 0.f, 10.f, 3.f, 0.02f, 100.f, out));          // no velocity
        assert(!air_strafe(1.f, 0.f, 0.f, 5.f, 10.f, 3.f, 0.5f, 100.f, out));           // dt > 0.25
        assert(!air_strafe(1.f, 0.f, 0.f, 5.f, 10.f, 3.f, 0.f, 100.f, out));
        assert(!air_strafe(NAN, 0.f, 0.f, 5.f, 10.f, 3.f, 0.02f, 100.f, out));
        assert(!air_strafe(1.f, 0.f, 0.f, 5.f, -1.f, 3.f, 0.02f, 100.f, out));          // negative acceleration
        assert(!air_strafe(1.f, 0.f, 0.f, 5.f, 10.f, 3.f, 0.02f, -1.f, out));
        assert(!air_strafe(1.f, 0.f, 0.f, 5.f, 10.f, 3.f, 0.02f, 100.f, nullptr));
    }
    {
        // sweep: every finite configuration yields finite output within the unit disc
        for (float ix : {-1.f, -0.4f, 0.f, 0.7f, 1.f}) for (float iy : {-1.f, 0.f, 0.3f, 1.f})
            for (float vx : {-8.f, -0.2f, 0.f, 3.f}) for (float vz : {-5.f, 0.f, 0.1f, 9.f})
                for (float st : {0.f, 30.f, 100.f}) {
                    if (air_strafe(ix, iy, vx, vz, 25.f, 3.f, 0.0167f, st, out)) assert(std::isfinite(out[0]) && std::isfinite(out[1]) && std::hypot(out[0], out[1]) <= 1.0001f);
                }
    }
    {
        // auto jump gate
        JumpState s; s.grounded = true; s.dt = 0.02f; s.gravity = 20.f; s.jump_height = 1.f;
        assert(jump_ready(s));
        JumpState t = s; t.airborne = true; assert(!jump_ready(t));
        t = s; t.grounded = false; assert(!jump_ready(t));
        t = s; t.jump_pressed = true; assert(!jump_ready(t));
        t = s; t.crouch_pressed = true; assert(!jump_ready(t));
        t = s; t.trigger_flag = true; assert(!jump_ready(t));
        t = s; t.dt = 0.11f; assert(!jump_ready(t));
        t = s; t.dt = 0.f; assert(!jump_ready(t));
        t = s; t.gravity = -1.f; assert(!jump_ready(t));
        t = s; t.jump_height = NAN; assert(!jump_ready(t));
        t = s; t.gravity = INFINITY; assert(!jump_ready(t));
        assert(!has_move_input(s)); s.move_y = 1.f; assert(has_move_input(s));
    }
    // fast_stop: counter-strafe on ground, full oppose in air, 0.4 crouch-threshold avoidance
    {
        MoveParams mp;
        mp.stop_decel = 20.f; mp.counter_decel = 40.f; mp.air_accel = 10.f;
        mp.move_speed = 6.f; mp.walk_mult = 0.5f; mp.crouch_speed = 2.5f;
        mp.grounded = true; mp.airborne = false; mp.crouching = false;

        // Grounded fast_stop (target_speed = 0): emits opposing 0.002-mag input when counter_decel > stop_decel
        assert(fast_stop_solve(mp, 0.f, 4.f, 0.f, 0.f, 0.f, 0.02f, out));
        assert(near(out[0], 0.f) && near(out[1], -0.002f));

        // When stop_decel >= counter_decel, zero braking input is emitted
        MoveParams mp_eq = mp; mp_eq.counter_decel = 20.f;
        assert(fast_stop_solve(mp_eq, 3.f, 0.f, 0.f, 0.f, 0.f, 0.02f, out));
        assert(near(out[0], 0.f) && near(out[1], 0.f));

        // Nearly stopped -> returns false (no override)
        assert(!fast_stop_solve(mp, 0.0005f, 0.0005f, 0.f, 0.f, 0.f, 0.02f, out));

        // Airborne fast_stop emits full opposite input
        MoveParams mp_air = mp; mp_air.grounded = false; mp_air.airborne = true;
        assert(fast_stop_solve(mp_air, 4.f, 0.f, 0.f, 0.f, 0.f, 0.02f, out));
        assert(near(out[0], -0.99999f, 1e-4f) && near(out[1], 0.f));

        // Speed cap near 0.4 triggers 0.397 avoidance when uncrouched (target 1.2 / (6*0.5=3.0) = 0.4)
        float mag = 0.f;
        assert(clamp_move_to_speed(mp, 1.2f, mag));
        assert(near(mag, 0.397f, 1e-4f));
        assert(scale_move_input(mp, 0.f, 1.f, 1.2f, out));
        assert(near(out[1], 0.397f, 1e-4f));
    }
    // edge_jump: capsule checks, step prediction, ledge detection, ceiling clearance
    {
        CapsuleParams c;
        c.pos = {0.f, 1.f, 0.f}; c.rot = {0.f, 0.f, 0.f, 1.f}; c.scale = {1.f, 1.f, 1.f};
        c.center = {0.f, 0.f, 0.f}; c.radius = 0.4f; c.skin_width = 0.05f;
        c.step_offset = 0.3f; c.height = 1.8f; c.slope_limit = 45.f;
        assert(capsule_params_valid(c));
        { CapsuleParams bad = c; bad.radius = 0.01f; assert(!capsule_params_valid(bad)); }
        { CapsuleParams bad = c; bad.scale.x = 1.1f; assert(!capsule_params_valid(bad)); }
        { CapsuleParams bad = c; bad.skin_width = 0.25f; assert(!capsule_params_valid(bad)); }

        PredictStepParams pp;
        pp.base_speed = 6.f; pp.speed_mult = 5.f; pp.move_mult = 1.f; pp.walk_mult = 0.6f;
        pp.stop_decel = 20.f; pp.counter_decel = 40.f; pp.bunny_max_speed = 6.f;

        JumpState js;
        js.grounded = true; js.dt = 0.02f; js.gravity = 20.f; js.jump_height = 1.2f;
        js.move_x = 0.f; js.move_y = 1.f;

        float dx = 0.f, dz = 0.f;
        assert(predict_horizontal_step(c, pp, 0.f, 1.f, 0.f, 5.f, 0.02f, false, dx, dz));
        assert(dz > 0.05f && std::fabs(dx) < 1e-4f);

        // Mock terrain: floor exists for z <= 0.02f, drops off for z > 0.02f
        struct MockWorld { float cliff_z = 0.02f; bool ceiling_block = false; };
        auto ov_sph = [](void*, Vec3, float, bool& clr) -> bool { clr = true; return true; };
        auto ov_cap = [](void* ctx, Vec3 p0, Vec3 p1, float, bool& clr) -> bool {
            auto* w = static_cast<MockWorld*>(ctx);
            (void)p0;
            clr = !(w->ceiling_block && p1.y > 1.55f);
            return true;
        };
        auto ray_dn = [](void* ctx, Vec3 orig, float dist, SurfaceHit& hit) -> bool {
            auto* w = static_cast<MockWorld*>(ctx);
            if (orig.z <= w->cliff_z && dist >= (orig.y - 0.1f)) {
                hit.valid = true;
                hit.point = {orig.x, 0.1f, orig.z};
                hit.normal = {0.f, 1.f, 0.f};
                hit.distance = orig.y - 0.1f;
            } else {
                hit.valid = false;
            }
            return true;
        };

        MockWorld world{0.02f, false};
        PhysicsProbe probe{&world, ov_sph, ray_dn, nullptr, ov_cap};

        // At ledge (cliff_z = 0.02, step dz ~ 0.10): triggers edge_jump!
        assert(edge_jump_should_trigger(c, pp, js, 0.f, 5.f, probe));

        // Flat floor extending far past step -> does NOT trigger edge_jump
        world.cliff_z = 5.0f;
        assert(!edge_jump_should_trigger(c, pp, js, 0.f, 5.f, probe));

        // At ledge, but ceiling/wall blocks jump capsule sweep -> does NOT trigger edge_jump
        world.cliff_z = 0.02f; world.ceiling_block = true;
        assert(!edge_jump_should_trigger(c, pp, js, 0.f, 5.f, probe));
    }

    {
        // auto.stop (sub_25559D0): on_target react delay, walk (0.34 * walk_cap) vs full stop, lead, between, jump, crouch.
        MoveParams mp;
        mp.stop_decel = 30.f; mp.counter_decel = 60.f; mp.air_accel = 10.f;
        mp.move_speed = 6.0f; mp.walk_mult = 0.52f; mp.crouch_speed = 2.0f;
        mp.grounded = true; mp.airborne = false; mp.crouching = false;

        float walk_cap = 0.f;
        assert(auto_stop_walk_speed(mp, walk_cap) && std::fabs(walk_cap - 6.0f * 0.52f) < 1e-4f);

        AutoStopConfig cfg;
        cfg.enabled = true; cfg.on_target = true; cfg.mode = 1; cfg.react_ms = 120.f;
        AutoStopCombatState combat;
        combat.now_ms = 1050; combat.has_target = true; combat.target_since_ms = 1000;
        // Reaction delay 120 ms not elapsed yet -> inactive.
        auto d0 = auto_stop_solve(cfg, combat, mp, 4.f, 0.f, 1.f, 0.f, 0.016f, false, 1.0f);
        assert(!d0.active);
        // After 120 ms -> stops even while user holds full forward movement input.
        combat.now_ms = 1120;
        auto d1 = auto_stop_solve(cfg, combat, mp, 4.f, 0.f, 1.f, 0.f, 0.016f, false, 1.0f);
        assert(d1.active && d1.modify_move && std::fabs(d1.target_speed) < 1e-5f && d1.move_x < 0.f && !d1.set_crouch);

        // Walk mode (0): clamps speed down toward walk_cap * 0.34 when already slower.
        cfg.mode = 0;
        auto d_walk = auto_stop_solve(cfg, combat, mp, 0.3f, 0.f, 1.f, 0.f, 0.016f, false, 1.0f);
        assert(d_walk.active && d_walk.modify_move && std::fabs(d_walk.target_speed - walk_cap * 0.34f) < 1e-4f);
        assert(d_walk.move_x > 0.f && d_walk.move_x < 0.4f);

        // Airborne without jump flag -> disabled; with jump flag -> air brake active.
        MoveParams air = mp; air.grounded = false; air.airborne = true;
        assert(!auto_stop_solve(cfg, combat, air, 4.f, 0.f, 1.f, 0.f, 0.016f, false, 1.0f).active);
        cfg.jump = true;
        auto d_air = auto_stop_solve(cfg, combat, air, 4.f, 0.f, 1.f, 0.f, 0.016f, false, 1.0f);
        assert(d_air.active && d_air.modify_move && d_air.move_x < -0.9f);

        // on_shot + crouch + between window: crouches & stops on firing and within 220ms post-shot window.
        AutoStopConfig shot_cfg;
        shot_cfg.enabled = true; shot_cfg.on_shot = true; shot_cfg.mode = 1;
        shot_cfg.between = true; shot_cfg.crouch = true; shot_cfg.lead = true;
        AutoStopCombatState sc; sc.now_ms = 2000; sc.firing = true; sc.last_shot_ms = 2000;
        auto ds = auto_stop_solve(shot_cfg, sc, mp, 3.f, 0.f, 1.f, 0.f, 0.016f, false, 1.0f);
        assert(ds.active && ds.set_crouch && ds.modify_move);
        sc.firing = false; sc.now_ms = 2150;
        assert(auto_stop_solve(shot_cfg, sc, mp, 3.f, 0.f, 1.f, 0.f, 0.016f, false, 1.0f).active);
        sc.now_ms = 2300;
        assert(!auto_stop_solve(shot_cfg, sc, mp, 3.f, 0.f, 1.f, 0.f, 0.016f, false, 1.0f).active);
        // Lead stops before firing when weapon ready and target exists.
        sc.has_target = true; sc.weapon_ready = true;
        assert(auto_stop_solve(shot_cfg, sc, mp, 3.f, 0.f, 1.f, 0.f, 0.016f, false, 1.0f).active);
    }
    std::puts("movement: ok");
}
