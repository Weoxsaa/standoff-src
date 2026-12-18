
// ================================================================================
// t.me/imguisource_bot | t.me/ImGui_Source_FIXNEY (ImGui Source) | t.me/il2cpp_src (shit src 🧨)
// ================================================================================

// Exact port of Nuar sub_2582234 (named.c:2533351..2533775): 2D finite-difference Newton-Raphson
// spread compensation solver for Silent Aim. Pure host-testable C++20; game ray evaluation is injected.
#pragma once

#include <algorithm>
#include <cmath>

#include "aim_math.h"

namespace aim {

struct SpreadSolution {
    Angles angles{};
    float residual_deg = 0.0f;
    int iterations = 0;
};

// Solves for view angles `out.angles` whose predicted shot direction `eval(candidate, actual, ray_dir)`
// aligns with `target_dir` within 0.05 deg (early exit <= 0.01 deg, finite-difference h = 0.05 deg,
// step clamp +-15 deg, determinant guard >= 1e-9, up to max_iterations).
template <class EvalFn>
bool solve_spread(Angles initial, esp::Vec3 target_dir, float min_pitch, float max_pitch,
                  EvalFn&& eval, SpreadSolution& out, int max_iterations = 6) {
    if (!normalize_direction(target_dir) || !std::isfinite(initial.pitch) || !std::isfinite(initial.yaw))
        return false;
    if (!std::isfinite(min_pitch) || !std::isfinite(max_pitch) || min_pitch >= max_pitch) {
        min_pitch = -89.0f;
        max_pitch = 89.0f;
    }

    // Build orthonormal tangent basis (u, v) perpendicular to target_dir (Nuar v102, v101).
    const esp::Vec3 ref = std::fabs(target_dir.y) < 0.9f ? esp::Vec3{0.0f, 1.0f, 0.0f} : esp::Vec3{1.0f, 0.0f, 0.0f};
    esp::Vec3 u{
        ref.y * target_dir.z - ref.z * target_dir.y,
        ref.z * target_dir.x - ref.x * target_dir.z,
        ref.x * target_dir.y - ref.y * target_dir.x
    };
    if (!normalize_direction(u)) return false;
    esp::Vec3 v{
        target_dir.y * u.z - target_dir.z * u.y,
        target_dir.z * u.x - target_dir.x * u.z,
        target_dir.x * u.y - target_dir.y * u.x
    };
    if (!normalize_direction(v)) return false;

    const auto angle_deg = [&](esp::Vec3 a, esp::Vec3 b) -> float {
        if (!normalize_direction(a)) return 180.0f;
        const float c = std::clamp(dot(a, b), -1.0f, 1.0f);
        return std::acos(c) * 57.2957795f;
    };

    Angles cur{std::clamp(initial.pitch, min_pitch, max_pitch), normalize_degrees(initial.yaw)};
    // Exact Nuar sub_2582234 (named.c:2533528..2533541): 1-step angular pre-shift before the 6-iteration Newton loop.
    {
        Angles actual_init{};
        esp::Vec3 ray_init{};
        if (!eval(cur, actual_init, ray_init) || !normalize_direction(ray_init)) return false;
        const float cur_pitch = std::atan2(-ray_init.y, std::sqrt(ray_init.x * ray_init.x + ray_init.z * ray_init.z)) * 57.296f;
        const float tgt_pitch = std::atan2(-target_dir.y, std::sqrt(target_dir.x * target_dir.x + target_dir.z * target_dir.z)) * 57.296f;
        const float cur_yaw = std::atan2(ray_init.x, ray_init.z) * 57.296f;
        const float tgt_yaw = std::atan2(target_dir.x, target_dir.z) * 57.296f;
        cur.pitch = std::clamp(actual_init.pitch + normalize_degrees(tgt_pitch - cur_pitch), min_pitch, max_pitch);
        cur.yaw = normalize_degrees(actual_init.yaw + normalize_degrees(tgt_yaw - cur_yaw));
    }
    int iters = 0;

    for (int i = 0; i < max_iterations; ++i) {
        Angles actual0{};
        esp::Vec3 ray0{};
        if (!eval(cur, actual0, ray0) || !normalize_direction(ray0)) break;
        cur = actual0;
        const float err = angle_deg(ray0, target_dir);
        if (!std::isfinite(err)) break;
        if (err <= 0.01f) break;

        constexpr float kH = 0.05f;
        const float pitch_probe = (cur.pitch + kH <= max_pitch) ? (cur.pitch + kH) : (cur.pitch - kH);
        const float yaw_probe = normalize_degrees(cur.yaw + kH);
        Angles actual_p{}, actual_y{};
        esp::Vec3 ray_p{}, ray_y{};
        if (!eval({pitch_probe, cur.yaw}, actual_p, ray_p) || !normalize_direction(ray_p)) break;
        if (!eval({cur.pitch, yaw_probe}, actual_y, ray_y) || !normalize_direction(ray_y)) break;

        const float dp = actual_p.pitch - cur.pitch;
        const float dy = normalize_degrees(actual_y.yaw - cur.yaw);
        if (std::fabs(dp) < 0.0001f || std::fabs(dy) < 0.0001f) break;

        const float f0 = dot(ray0, u) - dot(target_dir, u);
        const float g0 = dot(ray0, v) - dot(target_dir, v);
        const float j00 = (dot(ray_p, u) - dot(ray0, u)) / dp;
        const float j10 = (dot(ray_p, v) - dot(ray0, v)) / dp;
        const float j01 = (dot(ray_y, u) - dot(ray0, u)) / dy;
        const float j11 = (dot(ray_y, v) - dot(ray0, v)) / dy;

        const float det = j00 * j11 - j10 * j01;
        if (!std::isfinite(det) || std::fabs(det) < 1e-9f) break;

        const float step_p = (g0 * j01 - f0 * j11) / det;
        const float step_y = (j10 * f0 - g0 * j00) / det;
        if (!std::isfinite(step_p) || !std::isfinite(step_y)) break;

        cur.pitch = std::clamp(cur.pitch + std::clamp(step_p, -15.0f, 15.0f), min_pitch, max_pitch);
        cur.yaw = normalize_degrees(cur.yaw + std::clamp(step_y, -15.0f, 15.0f));
        ++iters;
    }

    // Final verification pass (Nuar LABEL_62: accept iff residual <= 0.05 deg).
    Angles final_actual{};
    esp::Vec3 final_ray{};
    if (!eval(cur, final_actual, final_ray) || !normalize_direction(final_ray)) return false;
    const float final_err = angle_deg(final_ray, target_dir);
    if (!std::isfinite(final_err) || final_err > 0.05f) return false;

    out.angles = final_actual;
    out.residual_deg = final_err;
    out.iterations = iters;
    return true;
}

}  // namespace aim
