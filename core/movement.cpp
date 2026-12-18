
// ================================================================================
// Telegram bot: t.me/imguisource_bot
// Telegram channel (ImGui Source): t.me/ImGui_Source_FIXNEY
// Telegram channel (shit src 🧨): t.me/il2cpp_src
// ================================================================================

#include "movement.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace movement {

namespace {
bool fin(float v) { return std::isfinite(v); }
// Nuar's "valid non-negative finite float" test (sign bit clear or tiny, exponent < 0xFF).
bool nonneg_finite(float v) { return fin(v) && v >= 0.0f; }
}  // namespace

uint64_t encode(const Settings& s) {
    float strength = s.strength;
    strength = !std::isfinite(strength) ? 100.0f : std::clamp(strength, 0.0f, 100.0f);
    uint64_t mask = 0;
    if (s.enabled && strength > 0.0f) {
        uint32_t bits;
        std::memcpy(&bits, &strength, sizeof bits);
        mask |= kBitAirStrafe | bits;
    }
    if (s.edge_jump) mask |= kBitEdgeJump;
    if (s.auto_jump) mask |= kBitAutoJump;
    if (s.fast_stop) mask |= kBitFastStop;
    return mask;
}

bool air_strafe_on(uint64_t mask) { return (mask & kBitAirStrafe) != 0; }

float strength_of(uint64_t mask) {
    const uint32_t bits = uint32_t(mask & 0xFFFFFFFFull);
    float f;
    std::memcpy(&f, &bits, sizeof f);
    return f;
}

bool pure_yaw(const Quat& q) {
    if (!fin(q.x) || !fin(q.y) || !fin(q.z) || !fin(q.w)) return false;
    return std::fabs(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w - 1.0f) <= 0.002f && std::fabs(q.x) <= 0.0001f && std::fabs(q.z) <= 0.0001f;
}

void to_body_frame(const Quat& q, float vx, float vz, float& bx, float& bz) {
    const float c = 1.0f - (q.y + q.y) * q.y, s = (q.y + q.y) * q.w;
    bx = c * vx - vz * s;
    bz = c * vz + s * vx;
}

bool air_strafe(float a2, float a3, float a4, float a5, float a6, float a7, float a8, float a9, float out[2]) {
    if (!out || !fin(a2) || !fin(a3) || !fin(a4) || !fin(a5)) return false;
    if (!(a9 >= 0.0f) || !fin(a9) || !nonneg_finite(a6) || !nonneg_finite(a7)) return false;   // strength, acceleration, speed cap
    if (!fin(a8) || !(a8 > 0.0f) || a8 > 0.25f) return false;
    const double in_len = std::hypot(double(a2), double(a3)), vel_len = std::hypot(double(a4), double(a5));
    if (in_len < 0.0001 || vel_len < 0.0001) return false;
    const double accel_dt = double(a6) * double(a8), cap = a7;
    const double mag = std::min(in_len, 1.0);
    // the speed projection that gains the most: the speed itself, but at most cap - accel * dt
    const double room = cap - accel_dt;
    double best = room >= 0.0 ? std::min(vel_len, room) : 0.0;
    const double blend = std::min(double(a9) * 0.01, 1.0);
    // current projection of the velocity on the player's own wish direction
    double current = (double(a3) * a5 + double(a4) * a2) / in_len;
    current = std::clamp(current, -vel_len, vel_len);
    if (blend < 1.0) {
        auto gain = [&](double p) {   // |v + g*dir|^2 - |v|^2 with g = clamp(cap - p, 0, accel*dt)
            double g = std::min(cap - p, accel_dt);
            return g > 0.0 ? g * g + 2.0 * p * g : 0.0;
        };
        const double target = gain(current) + (gain(best) - gain(current)) * (blend * blend * (3.0 - 2.0 * blend));
        double lo = current, hi = best;   // 32 bisection steps (the loop bound is an obfuscated constant)
        for (int i = 0; i < 32; ++i) {
            const double mid = (hi + lo) * 0.5;
            if (gain(mid) < target) lo = mid; else hi = mid;
        }
        best = hi;
    }
    const double c = best / vel_len, s = std::sqrt(std::max(1.0 - c * c, 0.0));
    const double ux = a4 / vel_len, uy = a5 / vel_len;
    // the two unit directions at +-theta from the velocity; the one that keeps the resulting velocity closer to the player's input wins
    const double dir[2][2] = {{ux * c - uy * s, ux * s + uy * c}, {ux * c + uy * s, uy * c - ux * s}};
    double cos_to_input[2];
    for (int k = 0; k < 2; ++k) {
        double g = std::min(cap - (a5 * dir[k][1] + a4 * dir[k][0]), accel_dt);   // room along the candidate direction, capped by accel * dt
        g = std::max(g, 0.0);
        const double nx = a4 + dir[k][0] * g, nz = a5 + dir[k][1] * g, n = std::hypot(nx, nz);
        cos_to_input[k] = n > 0.0 ? (nz * a3 + nx * a2) / n : 0.0;
    }
    cos_to_input[0] += 0.0000001;   // Nuar adds 1e-7 to the first candidate only, so a tie goes to it
    const int k = cos_to_input[1] > cos_to_input[0] ? 1 : 0;
    float ox = float(mag * dir[k][0]), oy = float(mag * dir[k][1]);
    const float len = std::hypot(ox, oy);
    if (len > 1.0f) { ox /= len; oy /= len; }
    if (!fin(ox) || !fin(oy)) return false;
    out[0] = ox; out[1] = oy;
    return true;
}

bool jump_ready(const JumpState& s) {
    if (!s.grounded || s.airborne || s.jump_pressed || s.crouch_pressed || s.trigger_flag) return false;
    if (!fin(s.dt) || !(s.dt > 0.0f) || s.dt > 0.1f) return false;
    if (!nonneg_finite(s.gravity) || !nonneg_finite(s.jump_height) || !fin((s.gravity + s.gravity) * s.jump_height)) return false;
    return fin(s.move_x) && fin(s.move_y);
}

bool has_move_input(const JumpState& s) { return std::hypot(s.move_x, s.move_y) >= 0.0001f; }

namespace {

bool max_move_cap(const MoveParams& p, float& out_cap) {
    const float walk_f = p.crouching ? 1.0f : p.walk_mult;
    if (!fin(p.move_speed) || !(p.move_speed > 0.0f) || !fin(walk_f) || !(walk_f > 0.0f)) return false;
    float cap = walk_f * p.move_speed;
    if (!fin(cap)) return false;
    if (p.crouching) {
        if (!nonneg_finite(p.crouch_speed)) return false;
        if (p.crouch_speed < cap) cap = p.crouch_speed;
    }
    out_cap = cap;
    return fin(out_cap) && out_cap > 0.0f;
}

bool approach_velocity_2d(float vx, float vz, float tx, float tz, float accel, float dt, float out[2]) {
    if (!out || !fin(vx) || !fin(vz) || !fin(tx) || !fin(tz) || !nonneg_finite(accel) || !fin(dt) || !(dt > 0.0f) || dt > 0.1f)
        return false;
    const float dx = tx - vx, dz = tz - vz;
    const float delta = accel * dt;
    const float dist = std::sqrt(dx * dx + dz * dz);
    if (!fin(delta) || !fin(dist)) return false;
    if (dist <= delta) {
        out[0] = tx; out[1] = tz;
        return true;
    }
    if (dist <= 0.00001f) {
        out[0] = vx; out[1] = vz;
        return true;
    }
    out[0] = vx + delta * (dx / dist);
    out[1] = vz + delta * (dz / dist);
    return fin(out[0]) && fin(out[1]);
}

bool speed_bracket_ground_ok(const MoveParams& p, float target_speed, bool& out_active) {
    out_active = false;
    if (!nonneg_finite(target_speed) || (!p.grounded && p.airborne)) return false;
    if (target_speed <= 0.0f) {
        out_active = false;
        return true;
    }
    float cap = 0.0f;
    if (!max_move_cap(p, cap)) return false;
    float mag = std::fmin(target_speed / cap, 0.99999f);
    if (!p.crouching && std::fabs(mag - 0.4f) < 0.002f) mag = 0.397f;
    const float mult = (!p.crouching && std::fabs(mag - 0.4f) >= 0.001f) ? p.walk_mult : 1.0f;
    if (!nonneg_finite(mult) || !(mult > 0.0f)) return false;
    out_active = (mag * p.move_speed * mult) > 0.0f;
    return true;
}

enum class SupportStatus { Aborted = 0, Supported = 1, Airborne = 2 };

struct ProbeCfg {
    float x = 0, base_y = 0, z = 0;
    float radius = 0, skin = 0, step = 0, height = 0, min_ny = 0;
};

bool hit_in_support_range(const SurfaceHit& rh, const ProbeCfg& g) {
    return rh.valid && (rh.normal.y + 0.001f) >= g.min_ny
        && rh.point.y >= (g.base_y - g.step - g.skin)
        && rh.point.y <= (g.base_y + g.radius + g.skin);
}

SupportStatus probe_support_at(const ProbeCfg& g, float px, float pz, const PhysicsProbe& probe, Vec3& out_normal) {
    if (!probe.overlap_sphere || !probe.raycast_down) return SupportStatus::Aborted;
    const float r_eff = g.radius - g.skin;
    const float s12 = g.radius + g.step + 2.0f * g.skin;
    const float y_start = g.base_y + s12;
    const float ray_dist = g.step + s12 + g.skin;

    bool overlap_clear = false;
    if (!probe.overlap_sphere(probe.ctx, {px, y_start, pz}, r_eff, overlap_clear)) return SupportStatus::Aborted;

    if (overlap_clear && probe.spherecast_down) {
        SurfaceHit sh{};
        if (probe.spherecast_down(probe.ctx, {px, y_start + 2.0f * g.skin, pz}, r_eff, s12, sh)
            && sh.valid && sh.distance > 0.0001f && sh.normal.y > 0.0001f) {
            SurfaceHit rh{};
            if (!probe.raycast_down(probe.ctx, {sh.point.x, sh.point.y + 2.0f * g.skin, sh.point.z}, 4.0f * g.skin, rh))
                return SupportStatus::Aborted;
            if (hit_in_support_range(rh, g)) {
                out_normal = rh.normal;
                return SupportStatus::Supported;
            }
        }
    }

    static constexpr float kRing[9][2] = {
        {0.0f, 0.0f},
        {1.0f, 0.0f}, {-1.0f, 0.0f}, {0.0f, 1.0f}, {0.0f, -1.0f},
        {0.70710677f, 0.70710677f}, {-0.70710677f, 0.70710677f},
        {0.70710677f, -0.70710677f}, {-0.70710677f, -0.70710677f},
    };
    bool saw_blocker = false;
    for (const auto& pt : kRing) {
        SurfaceHit rh{};
        if (!probe.raycast_down(probe.ctx, {px + r_eff * pt[0], y_start, pz + r_eff * pt[1]}, ray_dist, rh))
            return SupportStatus::Aborted;
        if (!rh.valid) continue;
        if (hit_in_support_range(rh, g)) {
            out_normal = rh.normal;
            return SupportStatus::Supported;
        }
        saw_blocker = true;
    }
    return saw_blocker ? SupportStatus::Aborted : SupportStatus::Airborne;
}

SupportStatus ground_check_step(const ProbeCfg& g, float dx, float dz, const PhysicsProbe& probe, Vec3& out_normal) {
    if (!probe.raycast_down) return SupportStatus::Aborted;
    const float capsule_top_y = g.height + 2.0f * g.skin;
    const float max_d = g.radius + capsule_top_y + g.step;
    SurfaceHit pre{};
    if (!probe.raycast_down(probe.ctx, {g.x + dx, g.base_y + capsule_top_y, g.z + dz}, max_d, pre))
        return SupportStatus::Aborted;
    if (!pre.valid) return SupportStatus::Airborne;
    if ((pre.distance + 0.001f) < g.skin) return SupportStatus::Aborted;
    if (pre.point.y < (g.base_y - g.step - g.skin) || pre.point.y > (g.base_y + g.height + g.radius))
        return SupportStatus::Aborted;
    return probe_support_at(g, g.x + dx, g.z + dz, probe, out_normal);
}

bool capsule_sweep_clear(Vec3 p0, Vec3 p1, float dx, float dy, float dz, float radius, float skin, const PhysicsProbe& probe) {
    if (!probe.overlap_capsule || !fin(dx) || !fin(dy) || !fin(dz) || !(skin > 0.0f)) return false;
    const float dist = std::hypot(std::hypot(dx, dz), dy);
    if (!fin(dist)) return false;
    const float n_f = std::fmax(std::ceil(dist / (skin * 0.5f)), 1.0f);
    if (n_f > 96.0f) return false;
    const int steps = int(n_f);
    const float cap_r = (radius - skin) + dist / (n_f * 2.0f);
    if (!fin(cap_r) || cap_r <= 0.0f) return false;
    for (int i = 0; i < steps; ++i) {
        const float t = (float(i) + 0.5f) / n_f;
        Vec3 a{p0.x + dx * t, p0.y + dy * t, p0.z + dz * t};
        Vec3 b{p1.x + dx * t, p1.y + dy * t, p1.z + dz * t};
        bool clear = false;
        if (!probe.overlap_capsule(probe.ctx, a, b, cap_r, clear) || !clear) return false;
    }
    return true;
}

}  // namespace

bool clamp_move_to_speed(const MoveParams& p, float target_speed, float& out_mag) {
    if (!nonneg_finite(target_speed)) return false;
    float cap = 0.0f;
    if (!max_move_cap(p, cap)) return false;
    const float walk_f = p.crouching ? 1.0f : p.walk_mult;
    const float denom = walk_f * p.move_speed;
    if (!fin(denom) || !(denom > 0.0f)) return false;
    float mag = std::fmin(target_speed / denom, 0.99999f);
    if (!p.crouching && std::fabs(mag - 0.4f) < 0.002f) mag = 0.397f;
    out_mag = mag;
    return fin(out_mag);
}

bool scale_move_input(const MoveParams& p, float ix, float iy, float target_speed, float out[2]) {
    if (!out || !fin(ix) || !fin(iy) || !nonneg_finite(target_speed)) return false;
    if (!p.grounded && p.airborne) return false;
    float clamped = 0.0f;
    if (target_speed > 0.0f) {
        float cap = 0.0f;
        if (!max_move_cap(p, cap)) return false;
        clamped = std::fmin(target_speed / cap, 0.99999f);
        if (!p.crouching && std::fabs(clamped - 0.4f) < 0.002f) clamped = 0.397f;
    }
    const float len = std::hypot(ix, iy);
    if (!fin(len)) return false;
    float goal = std::min(clamped, len);
    if (!p.crouching && std::fabs(goal - 0.4f) < 0.002f) goal = 0.397f;
    if (len <= goal) return false;
    const float k = goal / len;
    const float ox = ix * k, oy = iy * k;
    if (!fin(ox) || !fin(oy)) return false;
    out[0] = ox; out[1] = oy;
    return true;
}

bool fast_stop_solve(const MoveParams& p, float vx, float vz, float ix, float iy, float target_speed, float dt, float out[2]) {
    if (!out || !fin(vx) || !fin(vz) || !fin(ix) || !fin(iy) || !nonneg_finite(target_speed)) return false;
    if (!fin(dt) || !(dt > 0.0f) || dt > 0.25f) return false;

    const float v_len = std::hypot(vx, vz);
    if (fin(v_len) && v_len > 0.001f) {
        if (!p.grounded && p.airborne) {
            if (nonneg_finite(p.air_accel) && v_len > target_speed + (p.air_accel * 0.5f) * dt) {
                const float ox = (-vx / v_len) * 0.99999f;
                const float oy = (-vz / v_len) * 0.99999f;
                if (fin(ox) && fin(oy)) { out[0] = ox; out[1] = oy; return true; }
            }
            return false;
        }
        if (v_len > target_speed + 0.001f) {
            if (!nonneg_finite(p.stop_decel) || !nonneg_finite(p.counter_decel)) return false;
            const float stop_step = dt * p.stop_decel;
            if (target_speed <= 0.0f || (v_len - stop_step) > target_speed) {
                const float mag = (p.counter_decel > p.stop_decel && v_len > stop_step) ? 0.002f : 0.0f;
                const float ox = (-vx / v_len) * mag;
                const float oy = (-vz / v_len) * mag;
                if (fin(ox) && fin(oy)) { out[0] = ox; out[1] = oy; return true; }
                return false;
            }
            float mag = 0.0f;
            if (clamp_move_to_speed(p, target_speed, mag)) {
                const float ox = (vx / v_len) * mag;
                const float oy = (vz / v_len) * mag;
                if (fin(ox) && fin(oy)) { out[0] = ox; out[1] = oy; return true; }
            }
            return false;
        }
    }

    if (!fin(v_len) || v_len > target_speed + 0.001f) return false;
    // sub_2557CAC tail: when speed is already within cap, clamp input magnitude so speed does not exceed target_speed.
    bool unused_ok = false;
    (void)unused_ok;
    if (target_speed <= 0.0f) return scale_move_input(p, ix, iy, target_speed, out);
    return speed_bracket_ground_ok(p, target_speed, unused_ok) && scale_move_input(p, ix, iy, target_speed, out);
}

bool capsule_params_valid(const CapsuleParams& c) {
    if (!fin(c.pos.x) || !fin(c.pos.y) || !fin(c.pos.z) || !pure_yaw(c.rot)) return false;
    if (!fin(c.scale.x) || !fin(c.scale.y) || !fin(c.scale.z)) return false;
    if (std::fabs(c.scale.x - 1.0f) > 0.001f || std::fabs(c.scale.y - 1.0f) > 0.001f || std::fabs(c.scale.z - 1.0f) > 0.001f)
        return false;
    if (!fin(c.center.x) || !fin(c.center.y) || !fin(c.center.z)) return false;
    if (std::fabs(c.center.x) > 0.001f || std::fabs(c.center.z) > 0.001f) return false;
    if (!nonneg_finite(c.slope_limit) || c.slope_limit > 90.0f) return false;
    if (!fin(c.radius) || c.radius < 0.02f || c.radius > 2.0f) return false;
    if (!fin(c.skin_width) || c.skin_width <= 0.0f || c.skin_width >= c.radius * 0.5f) return false;
    if (!nonneg_finite(c.step_offset) || !fin(c.height)) return false;
    if (c.height > 5.0f || c.height < 2.0f * c.radius || c.step_offset > c.height * 0.5f) return false;
    return true;
}

bool predict_horizontal_step(const CapsuleParams& c, const PredictStepParams& p, float ix, float iy,
                             float vx, float vz, float dt, bool airborne_pass, float& out_dx, float& out_dz) {
    if (!fin(vx) || !fin(vz) || !fin(ix) || !fin(iy) || !fin(dt) || !(dt > 0.0f) || dt > 0.1f) return false;
    if (!nonneg_finite(p.base_speed) || !nonneg_finite(p.speed_mult) || !nonneg_finite(p.move_mult) || !nonneg_finite(p.walk_mult))
        return false;
    if (!nonneg_finite(p.stop_decel) || !nonneg_finite(p.counter_decel) || !nonneg_finite(p.bunny_max_speed)) return false;
    if (!pure_yaw(c.rot)) return false;

    const float scale = airborne_pass ? p.air_delay_scale : p.ground_delay_scale;
    if (!nonneg_finite(scale)) return false;
    if (airborne_pass && p.bunny_max_speed > 0.0f) {
        const float v2 = vx * vx + vz * vz;
        if (!fin(v2)) return false;
        if (v2 > p.bunny_max_speed * p.bunny_max_speed) {
            const float k = p.bunny_max_speed / std::sqrt(v2);
            vx *= k; vz *= k;
        }
    }

    float nx = ix, ny = iy;
    float in_len = std::sqrt(nx * nx + ny * ny);
    if (in_len > 1.0f) {
        nx /= in_len; ny /= in_len;
        in_len = std::sqrt(nx * nx + ny * ny);
    }
    const float walk_f = (std::fabs(in_len - 0.4f) < 0.001f) ? 1.0f : p.walk_mult;
    const float wish_speed = walk_f * (in_len * (p.base_speed * p.move_mult));
    const float lx = (in_len > 0.00001f) ? (nx / in_len) * wish_speed : 0.0f;
    const float lz = (in_len > 0.00001f) ? (ny / in_len) * wish_speed : 0.0f;

    const float cy = 1.0f - 2.0f * c.rot.y * c.rot.y;
    const float sy = 2.0f * c.rot.y * c.rot.w;
    const float wx = cy * lx + sy * lz;
    const float wz = cy * lz - sy * lx;
    const float w2 = wx * wx + wz * wz;

    float accel = p.stop_decel;
    if (w2 > 1e-12f) {
        if (vz * wz + vx * wx < 0.0f) accel = p.counter_decel;
        else if (w2 >= vx * vx + vz * vz) accel = p.base_speed * p.speed_mult;
    }

    float next_v[2]{};
    if (!approach_velocity_2d(vx, vz, scale * wx, scale * wz, accel, dt, next_v)) return false;
    out_dx = dt * next_v[0];
    out_dz = dt * next_v[1];
    return fin(out_dx) && fin(out_dz);
}

bool edge_jump_should_trigger(const CapsuleParams& c, const PredictStepParams& p, const JumpState& s,
                              float vx, float vz, const PhysicsProbe& probe) {
    if (!jump_ready(s) || !has_move_input(s) || !capsule_params_valid(c)) return false;
    if (!probe.overlap_sphere || !probe.raycast_down || !probe.overlap_capsule) return false;

    float s1x = 0.0f, s1z = 0.0f;
    if (!predict_horizontal_step(c, p, s.move_x, s.move_y, vx, vz, s.dt, false, s1x, s1z)) return false;
    const float d1 = std::hypot(s1x, s1z);
    if (d1 < 0.0001f || d1 > 2.0f * c.radius) return false;

    const float cos_slope = std::cos(c.slope_limit * 0.0174532925f);
    ProbeCfg g{};
    g.x = c.pos.x;
    g.base_y = (c.pos.y + c.center.y) - 0.5f * c.height;
    g.z = c.pos.z;
    g.radius = c.radius;
    g.skin = c.skin_width;
    g.step = c.step_offset;
    g.height = c.height;
    g.min_ny = std::fmax(cos_slope, 0.0001f);

    Vec3 ground_normal{};
    if (ground_check_step(g, 0.0f, 0.0f, probe, ground_normal) != SupportStatus::Supported) return false;

    bool found_ledge = false;
    for (float frac : {0.25f, 0.5f, 0.75f, 1.0f}) {
        Vec3 unused{};
        const SupportStatus st = ground_check_step(g, s1x * frac, s1z * frac, probe, unused);
        if (st == SupportStatus::Aborted) return false;
        if (st == SupportStatus::Airborne) { found_ledge = true; break; }
    }
    if (!found_ledge) return false;

    float s2x = 0.0f, s2z = 0.0f;
    if (!predict_horizontal_step(c, p, s.move_x, s.move_y, vx, vz, s.dt, true, s2x, s2z)) return false;
    if (std::hypot(s2x, s2z) > 2.0f * c.radius) return false;

    const float apex_dy = s.dt * (std::sqrt(2.0f * s.gravity * s.jump_height) - s.gravity * s.dt);
    if (!nonneg_finite(apex_dy)) return false;

    const float slope_dy = (std::fabs(ground_normal.y) > 0.0001f)
                               ? -(ground_normal.z * s1z + ground_normal.x * s1x) / ground_normal.y
                               : 0.0f;
    const Vec3 p0{c.pos.x, g.base_y + c.radius, c.pos.z};
    const Vec3 p1{c.pos.x, g.base_y + c.height - c.radius, c.pos.z};
    return capsule_sweep_clear(p0, p1, s1x, slope_dy, s1z, c.radius, c.skin_width, probe)
        && capsule_sweep_clear(p0, p1, s2x, apex_dy, s2z, c.radius, c.skin_width, probe);
}

bool auto_stop_walk_speed(const MoveParams& p, float& out_speed) {
    return max_move_cap(p, out_speed);
}

AutoStopDecision auto_stop_solve(const AutoStopConfig& cfg, const AutoStopCombatState& combat,
                                 const MoveParams& p, float vx, float vz, float ix, float iy,
                                 float dt, bool fast_stop_enabled, float user_move_mag) {
    AutoStopDecision dec;
    const bool airborne = !p.grounded && p.airborne;
    const bool ground_ok = p.grounded && !p.airborne;
    if (!ground_ok && !airborne) return dec;

    const bool react_valid = std::isfinite(cfg.react_ms) && cfg.react_ms >= 0.0f;
    const uint64_t react_ms = react_valid
        ? static_cast<uint64_t>(std::min(cfg.react_ms, 1000.0f) + 0.5f)
        : 0ull;
    const bool want_on_target = cfg.enabled && cfg.on_target && react_valid && combat.has_target
        && combat.now_ms >= combat.target_since_ms
        && (combat.now_ms - combat.target_since_ms) >= react_ms;

    constexpr uint64_t kBetweenShotsWindowMs = 220;
    const bool between_active = cfg.enabled && cfg.on_shot && cfg.between
        && combat.last_shot_ms != 0 && combat.now_ms >= combat.last_shot_ms
        && (combat.now_ms - combat.last_shot_ms) <= kBetweenShotsWindowMs;
    const bool lead_active = cfg.enabled && cfg.on_shot && cfg.lead
        && combat.has_target && combat.weapon_ready;
    const bool want_on_shot = cfg.enabled && cfg.on_shot
        && (combat.firing || between_active || lead_active);

    const bool auto_trigger = (want_on_target || want_on_shot) && (ground_ok || (airborne && cfg.jump));
    const bool want_fast_stop = fast_stop_enabled && fin(user_move_mag) && user_move_mag < 0.05f;
    if (!auto_trigger && !want_fast_stop) return dec;

    float target_speed = 0.0f;
    bool have_target = false;
    if (auto_trigger) {
        if (cfg.mode == 1) {
            target_speed = 0.0f;
            have_target = true;
        } else if (cfg.mode == 0) {
            float cap = 0.0f;
            if (auto_stop_walk_speed(p, cap)) {
                target_speed = cap * 0.34f;
                have_target = fin(target_speed) && target_speed >= 0.0f;
            }
        }
    }
    if (want_fast_stop) {
        target_speed = have_target ? std::fmin(target_speed, 0.0f) : 0.0f;
        have_target = true;
    }
    if (!have_target) return dec;

    dec.active = true;
    dec.target_speed = target_speed;
    dec.set_crouch = auto_trigger && want_on_shot && cfg.crouch && ground_ok && !p.crouching;

    MoveParams solve_params = p;
    if (dec.set_crouch) solve_params.crouching = true;
    float out[2]{};
    if (fast_stop_solve(solve_params, vx, vz, ix, iy, target_speed, dt, out)) {
        dec.modify_move = true;
        dec.move_x = out[0];
        dec.move_y = out[1];
    }
    return dec;
}

}  // namespace movement
