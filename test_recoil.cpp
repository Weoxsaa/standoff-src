
// ================================================================================
// Telegram bot: t.me/imguisource_bot
// Telegram channel (ImGui Source): t.me/ImGui_Source_FIXNEY
// Telegram channel (shit src 🧨): t.me/il2cpp_src
// ================================================================================

#include "core/recoil.h"
#include "core/spread_solve.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace aim;

namespace {
bool near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) <= eps; }
}

int main() {
    // 1. smoothing_alpha (sub_256B638)
    assert(near(RecoilController::smoothing_alpha(0.0f, 0.016f), 1.0f));
    assert(near(RecoilController::smoothing_alpha(-5.0f, 0.016f), 1.0f));
    assert(near(RecoilController::smoothing_alpha(NAN, 0.016f), 1.0f));
    {
        // smoothing=50 -> tau = 0.1s; dt=0.02 -> u = 0.2 -> 1 - exp(-0.2)
        const float expected = float(1.0 - std::exp(-0.2));
        assert(near(RecoilController::smoothing_alpha(50.0f, 0.02f), expected));
        // Invalid/large dt falls back to 1/60s (0.0166666675)
        const float expected_fb = float(1.0 - std::exp(-0.0166666675 / 0.1));
        assert(near(RecoilController::smoothing_alpha(50.0f, 0.5f), expected_fb));
        assert(near(RecoilController::smoothing_alpha(50.0f, 0.0f), expected_fb));
        // Small u (< 0.001) uses Taylor branch
        const float small = RecoilController::smoothing_alpha(100.0f, 0.0001f); // tau=0.2, u=0.0005
        assert(near(small, float(1.0 - std::exp(-0.0005)), 1e-6f));
    }

    // 2. clamp_toward_zero (sub_256B924)
    assert(near(RecoilController::clamp_toward_zero(0.0f, 5.0f), 0.0f));
    assert(near(RecoilController::clamp_toward_zero(0.00005f, 5.0f), 0.0f));
    assert(near(RecoilController::clamp_toward_zero(3.0f, 2.0f), 2.0f));
    assert(near(RecoilController::clamp_toward_zero(3.0f, 4.0f), 3.0f));
    assert(near(RecoilController::clamp_toward_zero(3.0f, -1.0f), 0.0f));
    assert(near(RecoilController::clamp_toward_zero(-3.0f, -2.0f), -2.0f));
    assert(near(RecoilController::clamp_toward_zero(-3.0f, -4.0f), -3.0f));
    assert(near(RecoilController::clamp_toward_zero(-3.0f, 1.0f), 0.0f));
    assert(near(RecoilController::clamp_toward_zero(NAN, 1.0f), 0.0f));

    // 3. step_axis (sub_256B9B0, verified against ARM64 disassembly 0x256B9B0..0x256BB88)
    {
        float base_target = 1.0f, stored = 0.0f;
        int8_t dir = 0;
        bool init = true;
        // First movement above 1e-4 establishes direction and returns base_target + (cur - base)
        float out = RecoilController::step_axis(base_target, stored, dir, init, 2.5f, 1.0f, 1.0f);
        assert(!init && dir == 1 && near(stored, 1.5f) && near(out, 2.5f) && near(base_target, 1.0f));
        // Continued movement in same direction tracks delta relative to base_scaled
        out = RecoilController::step_axis(base_target, stored, dir, init, 3.0f, 2.5f, 1.0f);
        assert(dir == 1 && near(stored, 2.0f) && near(out, 3.0f));
        // Reversal past base drops dir to 0 and clamps base_target toward zero
        out = RecoilController::step_axis(base_target, stored, dir, init, 0.6f, 3.0f, 1.0f);
        assert(dir == 0 && near(stored, 0.0f) && near(base_target, 0.6f) && near(out, 0.6f));
        // Subsequent decay with dir==0 reduces base_target toward 0 without crossing
        out = RecoilController::step_axis(base_target, stored, dir, init, 0.0f, 0.6f, 1.0f);
        assert(near(base_target, 0.0f) && near(out, 0.0f));
        // Invalid input returns 0 without mutating state
        assert(near(RecoilController::step_axis(base_target, stored, dir, init, NAN, 0.0f, 0.0f), 0.0f));
    }

    // 4. active_for (sub_2561900)
    {
        RecoilConfig cfg;
        assert(!RecoilController::active_for(cfg, true));
        cfg.enabled = true;
        assert(RecoilController::active_for(cfg, false));
        cfg.with_aimbot_only = true;
        assert(!RecoilController::active_for(cfg, false));
        assert(RecoilController::active_for(cfg, true));
    }

    // 5. No-burst branch (start_after_shots == 0): direct tracking, smoothing, big-jump guard, commit clamp, disable unwind
    {
        RecoilController rc;
        RecoilConfig cfg;
        cfg.enabled = true;
        cfg.vertical_percent = 80.0f;
        cfg.horizontal_percent = 50.0f;
        cfg.smoothing_percent = 0.0f;
        cfg.start_after_shots = 0;

        RecoilSample s;
        s.valid = true;
        s.weapon_id = 44;
        s.accuracy_mult = 2.0f;
        s.actual_x = 3.0f;  // scaled = 6.0 -> target pitch = 6.0 * 0.8 = 4.8
        s.actual_y = 2.0f;  // scaled = 4.0 -> target yaw = -(4.0 * 0.5) = -2.0
        s.last_shot_time = 1.0f;

        auto step = rc.update(cfg, false, s, nullptr, 0.016f);
        assert(step.should_apply && !step.reset_needed);
        assert(near(step.prev_applied.pitch, 0.0f) && near(step.prev_applied.yaw, 0.0f));
        assert(near(step.delta.pitch, 4.8f) && near(step.delta.yaw, -2.0f));
        rc.commit({14.8f, 18.0f}, {10.0f, 20.0f}, -89.0f, 89.0f);
        assert(near(rc.applied().pitch, 4.8f) && near(rc.applied().yaw, -2.0f));

        // Big jump (> 20 deg delta) holds current applied without snapping
        s.actual_x = 20.0f; // scaled = 40.0, delta = 34 > 20
        step = rc.update(cfg, false, s, nullptr, 0.016f);
        assert(!step.should_apply && near(step.prev_applied.pitch, 4.8f));

        // Pitch clamp saturation in commit records ONLY actually applied offset
        rc.commit({89.0f, 18.0f}, {87.0f, 20.0f}, -89.0f, 89.0f);
        assert(near(rc.applied().pitch, 2.0f) && near(rc.applied().yaw, -2.0f));

        // Disabling requests unwind of remaining applied offset
        cfg.enabled = false;
        step = rc.update(cfg, false, s, nullptr, 0.016f);
        assert(step.reset_needed && step.should_apply);
        assert(near(step.delta.pitch, -2.0f) && near(step.delta.yaw, 2.0f));
    }

    // 6. Burst branch (start_after_shots > 0) with BurstTracker + direct BurstSnapshot carry/decay
    {
        RecoilController rc;
        BurstTracker tracker;
        RecoilConfig cfg;
        cfg.enabled = true;
        cfg.vertical_percent = 100.0f;
        cfg.horizontal_percent = 100.0f;
        cfg.smoothing_percent = 0.0f;
        cfg.start_after_shots = 2;

        // Shot 1 and Shot 2: shot_count <= 2 -> no compensation applied
        RecoilSample s;
        s.valid = true; s.weapon_id = 44; s.accuracy_mult = 1.0f; s.firing = true; s.progress = 0.2f;
        s.prev_x = 0.0f; s.actual_x = 1.5f; s.actual_y = 0.3f; s.last_shot_time = 10.0f;
        auto b1 = tracker.observe(s, cfg.start_after_shots);
        assert(b1.valid && b1.active && b1.shot_count == 1);
        auto st1 = rc.update(cfg, true, s, &b1, 0.016f);
        assert(!st1.should_apply);

        s.prev_x = 1.5f; s.actual_x = 3.0f; s.prev_y = 0.3f; s.actual_y = 0.6f; s.last_shot_time = 10.1f;
        auto b2 = tracker.observe(s, cfg.start_after_shots);
        assert(b2.shot_count == 2);
        auto st2 = rc.update(cfg, true, s, &b2, 0.016f);
        assert(!st2.should_apply);

        // Shot 3: shot_count == 3 > start_after_shots -> compensates ONLY recoil above shot-3 baseline (3.0, 0.6)
        s.prev_x = 3.0f; s.actual_x = 5.0f; s.prev_y = 0.6f; s.actual_y = 1.0f; s.last_shot_time = 10.2f;
        auto b3 = tracker.observe(s, cfg.start_after_shots);
        assert(b3.shot_count == 3 && b3.have_start_recoil && near(b3.start_recoil_x, 3.0f));
        auto st3 = rc.update(cfg, true, s, &b3, 0.016f);
        assert(st3.should_apply && near(st3.delta.pitch, 2.0f) && near(st3.delta.yaw, -0.4f));
        rc.commit({2.0f, -0.4f}, {0.0f, 0.0f}, -89.0f, 89.0f);

        // Spray continues on shot 3
        s.actual_x = 6.0f; s.actual_y = 1.2f;
        auto b3b = tracker.observe(s, cfg.start_after_shots);
        auto st3b = rc.update(cfg, true, s, &b3b, 0.016f);
        assert(st3b.should_apply && near(st3b.delta.pitch, 1.0f) && near(st3b.delta.yaw, -0.2f));
        rc.commit({3.0f, -0.6f}, {0.0f, 0.0f}, -89.0f, 89.0f);

        // Shot 4 with carry target passed from RecoilController (Nuar sub_2569B50 carry continuity)
        const Angles cur_tgt = rc.target();
        s.prev_x = 6.0f; s.actual_x = 6.8f; s.prev_y = 1.2f; s.actual_y = 1.3f; s.last_shot_time = 10.3f;
        auto b4 = tracker.observe(s, cfg.start_after_shots, &cur_tgt, rc.axis_active());
        assert(b4.shot_count == 4 && b4.have_carry && near(b4.carry_target_pitch, cur_tgt.pitch)
            && near(b4.carry_base_x, 6.0f) && std::fabs(s.last_shot_time - b4.last_shot_time) > 0.0001f);
        auto st4 = rc.update(cfg, true, s, &b4, 0.016f);
        assert(st4.should_apply && near(st4.delta.pitch, 0.8f) && near(st4.delta.yaw, -0.1f));
        rc.commit({3.8f, -0.7f}, {0.0f, 0.0f}, -89.0f, 89.0f);

        // Explicit carry branch override (a3+68 == 1) and burst-end decay branch (a3+64 == 0)
        BurstSnapshot carry = b4;
        carry.shot_seq += 1;
        carry.have_carry = true;
        carry.carry_target_pitch = 3.5f;
        carry.carry_target_yaw = -0.5f;
        carry.carry_base_x = 6.0f;
        carry.carry_base_y = 1.2f;
        s.actual_x = 7.0f; s.actual_y = 1.4f;
        auto st_carry = rc.update(cfg, true, s, &carry, 0.016f);
        // target = carry_target + (cur - carry_base) = (3.5 + 1.0, -0.5 - 0.2) = (4.5, -0.7), applied was (3.8, -0.7)
        assert(st_carry.should_apply && near(st_carry.delta.pitch, 0.7f) && near(st_carry.delta.yaw, 0.0f));
        rc.commit({4.5f, -0.7f}, {0.0f, 0.0f}, -89.0f, 89.0f);

        // Burst ends (active = false): recoil recovers by -2.0 pitch, +0.3 yaw -> target decays toward zero without crossing
        BurstSnapshot end = carry;
        end.active = false;
        end.have_carry = false;
        s.actual_x = 5.0f; s.actual_y = 1.1f;
        auto st_end = rc.update(cfg, true, s, &end, 0.016f);
        assert(st_end.should_apply && near(st_end.delta.pitch, -2.0f) && near(st_end.delta.yaw, 0.3f));
    }

    // 7. SplitMix64 randomness helpers (Nuar sub_256E480, sub_256E344, sub_256ADA8)
    {
        assert(near(nuar_random_factor(0, 10, 20, 3, 40, 2), 1.0f));
        const float f1 = nuar_random_factor(1, 100, 0x12345678ULL, 7, 0x9999ULL, 2);
        const float f2 = nuar_random_factor(2, 100, 0x12345678ULL, 7, 0x9999ULL, 2);
        assert(f1 >= 0.849f && f1 <= 1.151f);
        assert(f2 >= 0.649f && f2 <= 1.351f);
        assert(nuar_jitter_reaction_ms(0, 2, 7, 10, 20, 30, 40) == 0);
        const uint32_t r1 = nuar_jitter_reaction_ms(200, 1, 7, 10, 20, 30, 40);
        assert(r1 >= 170 && r1 <= 230);
        float vm = 0, hm = 0;
        recoil_random_scale(0.0f, 12345ULL, vm, hm);
        assert(near(vm, 1.0f) && near(hm, 1.0f));
        recoil_random_scale(100.0f, 12345ULL, vm, hm);
        assert(vm >= 0.649f && vm <= 1.351f && hm >= 0.649f && hm <= 1.351f && std::fabs(vm - hm) > 1e-4f);
    }

    // 8. 2D Newton-Raphson spread solver with Nuar 1-step pre-shift (sub_2582234)
    {
        auto dir_from_angles = [](Angles a) -> esp::Vec3 {
            const float pr = a.pitch * 3.14159265f / 180.0f;
            const float yr = a.yaw * 3.14159265f / 180.0f;
            const float cp = std::cos(pr);
            return {cp * std::sin(yr), -std::sin(pr), cp * std::cos(yr)};
        };
        const Angles desired{5.0f, 30.0f};
        const esp::Vec3 target_dir = dir_from_angles(desired);
        // Synthetic gun spread offsets every shot by (+8.2 deg pitch, -6.4 deg yaw) plus cross-coupling
        auto eval = [&](Angles cand, Angles& actual, esp::Vec3& ray) -> bool {
            actual = {std::clamp(cand.pitch, -89.0f, 89.0f), normalize_degrees(cand.yaw)};
            Angles spread_ang{actual.pitch + 8.2f + 0.05f * actual.yaw,
                              normalize_degrees(actual.yaw - 6.4f - 0.04f * actual.pitch)};
            ray = dir_from_angles(spread_ang);
            return true;
        };
        SpreadSolution sol{};
        assert(solve_spread(desired, target_dir, -89.0f, 89.0f, eval, sol));
        assert(sol.residual_deg <= 0.01f && sol.iterations <= 6);
        Angles check_a{}; esp::Vec3 check_r{};
        assert(eval(sol.angles, check_a, check_r));
        assert(dot(check_r, target_dir) > 0.999999f);
    }

    std::puts("recoil tests passed (smoothing, clamp_toward_zero, step_axis, no-burst, multi-shot burst+carry, decay, commit, randomness, spread_solve)");
}
