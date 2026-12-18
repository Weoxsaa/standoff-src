
// ================================================================================
// TG Project: @imguisource_bot
// Main: @ImGui_Source_FIXNEY - ImGui Source
// Additional: @il2cpp_src - shit src 🧨
// ================================================================================

#pragma once
// Bullet penetration state machine mirroring Nuar sub_25FA530 / 0x25FDxxx + sub_25FA3A0.
// Pure logic (no Unity/Android calls), driven by SurfaceCaster::bfem + PenetrationConfiguration::hser
// in runtime and deterministic mocks in host tests.
#include <cmath>
#include <cstdint>
#include "core/projection.h"

namespace pen {

inline constexpr int32_t kLayerWalls = 0x4000;
inline constexpr int32_t kLayerHitAndWalls = 81936;  // 0x14010: map walls (0x4000) + player hitboxes
inline constexpr uint32_t kThinSurfaceMask = 0x200Fu;  // surface types 0, 1, 2, 3, 13 (no ReverseCast)
inline constexpr int kMaxSurfaces = 6;
inline constexpr int kMaxCasts = 24;

struct CastSample {
    int32_t surface_type = 0;  // kgt enum (0..31)
    esp::Vec3 point{};
    float distance = 0.0f;
    int32_t collider = 0;
    bool was_hit = false;
    int32_t stage = 0;  // 0=InitialCast, 1=PostCast, 2=ReverseCast
    float thickness = 0.0f;
};

enum class HitKind : uint8_t {
    Wall = 0,
    Target = 1,
    Ignore = 2,
};

struct TraceResult {
    bool reached = false;
    float remaining_power = 0.0f;
    float falloff = 0.0f;  // remaining_power / initial_power, in (0, 1]
    int walls_crossed = 0;
    int32_t hit_collider = 0;
    esp::Vec3 hit_point{};
    float hit_distance = 0.0f;
};

inline bool finite_vec3(const esp::Vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

inline float project_distance(const esp::Vec3& origin, const esp::Vec3& dir, const esp::Vec3& p) {
    return (p.x - origin.x) * dir.x + (p.y - origin.y) * dir.y + (p.z - origin.z) * dir.z;
}

inline bool is_thin_surface(int32_t surface_type) {
    return surface_type >= 0 && surface_type <= 13 && (((1u << surface_type) & kThinSurfaceMask) != 0);
}

inline bool valid_cost(float cost) {
    return std::isfinite(cost) && cost >= 0.0f && cost <= 1000000.0f;
}

// Point-to-point wall penetration (Aimbot through walls, layer mask 0x4000).
// Returns false on invalid input or malformed engine cast sequence; true with out.reached=true/false otherwise.
template <class CastFn, class EvalFn>
bool trace_to_point(esp::Vec3 origin, esp::Vec3 dir, float target_dist, float max_range,
                    float initial_power, CastFn&& cast_fn, EvalFn&& eval_fn, TraceResult& out) {
    out = {};
    if (!finite_vec3(origin) || !finite_vec3(dir) || !std::isfinite(target_dist) || !std::isfinite(max_range)
        || !std::isfinite(initial_power) || target_dist <= 0.0f || max_range <= 0.0f || initial_power <= 0.0f) {
        return false;
    }
    const float len2 = dir.x * dir.x + dir.y * dir.y + dir.z * dir.z;
    if (!std::isfinite(len2) || len2 < 0.99f || len2 > 1.01f) return false;
    if (target_dist > max_range + 0.05f) return true;  // out of weapon range -> reached=false

    float power = initial_power;
    int surfaces = 0;
    bool in_wall = false;
    bool post_seen = false;
    int32_t saved_surface = 0;
    float min_t = -0.01f;
    float entry_t = 0.0f;
    const float goal_t = target_dist + 0.05f;

    for (int cast_i = 0; cast_i < kMaxCasts; ++cast_i) {
        CastSample s{};
        if (!cast_fn(s)) return false;
        if (s.stage < 0 || s.stage > 2) return false;

        if (s.stage == 0) {
            if (in_wall) return false;
            if (!s.was_hit) {
                out.reached = power > 0.0f;
                out.remaining_power = power > 0.0f ? power : 0.0f;
                out.falloff = out.reached ? (power / initial_power) : 0.0f;
                out.walls_crossed = surfaces;
                out.hit_distance = target_dist;
                return true;
            }
            if (s.surface_type < 0 || s.surface_type > 31 || !finite_vec3(s.point)) return false;
            const float t = project_distance(origin, dir, s.point);
            if (!std::isfinite(t) || t < -0.01f || t > max_range + 0.01f || t + 0.01f < min_t) return false;
            if (t >= goal_t) {
                out.reached = power > 0.0f;
                out.remaining_power = power > 0.0f ? power : 0.0f;
                out.falloff = out.reached ? (power / initial_power) : 0.0f;
                out.walls_crossed = surfaces;
                out.hit_distance = target_dist;
                return true;
            }
            if (is_thin_surface(s.surface_type)) {
                if (surfaces >= kMaxSurfaces) return true;  // blocked
                const float cost = eval_fn(s.surface_type, 0.0f);
                if (!valid_cost(cost)) return false;
                power -= cost;
                ++surfaces;
                if (t > min_t) min_t = t;
                if (power <= 0.0f) {
                    out.reached = false;
                    out.walls_crossed = surfaces;
                    return true;
                }
            } else {
                in_wall = true;
                post_seen = false;
                saved_surface = s.surface_type;
                entry_t = t;
            }
        } else if (s.stage == 1) {
            if (!in_wall || post_seen) return false;
            post_seen = true;
        } else {
            // Stage 2: ReverseCast
            if (!in_wall || !post_seen) return false;
            if (!std::isfinite(s.thickness) || s.thickness < 0.0f || s.thickness > max_range + 0.01f) return false;
            if (surfaces >= kMaxSurfaces) return true;  // blocked
            const float cost = eval_fn(saved_surface, s.thickness);
            if (!valid_cost(cost)) return false;
            power -= cost;
            ++surfaces;
            in_wall = false;
            post_seen = false;
            if (entry_t > min_t) min_t = entry_t;
            if (power <= 0.0f) {
                out.reached = false;
                out.walls_crossed = surfaces;
                return true;
            }
        }
    }
    return false;
}

// Ray walk through walls and player hitboxes (Triggerbot with walls enabled, layer mask 81936).
// Stops at the first HitKind::Target collider with positive remaining penetration power.
template <class CastFn, class ClassifyFn, class EvalFn>
bool trace_ray_for_target(esp::Vec3 origin, esp::Vec3 dir, float max_range, float initial_power,
                          CastFn&& cast_fn, ClassifyFn&& classify_fn, EvalFn&& eval_fn, TraceResult& out) {
    out = {};
    if (!finite_vec3(origin) || !finite_vec3(dir) || !std::isfinite(max_range) || !std::isfinite(initial_power)
        || max_range <= 0.0f || initial_power <= 0.0f) {
        return false;
    }
    const float len2 = dir.x * dir.x + dir.y * dir.y + dir.z * dir.z;
    if (!std::isfinite(len2) || len2 < 0.99f || len2 > 1.01f) return false;

    float power = initial_power;
    int surfaces = 0;
    bool in_wall = false;
    bool post_seen = false;
    int32_t saved_surface = 0;
    float min_t = -0.01f;
    float entry_t = 0.0f;

    for (int cast_i = 0; cast_i < kMaxCasts; ++cast_i) {
        CastSample s{};
        if (!cast_fn(s)) return false;
        if (s.stage < 0 || s.stage > 2) return false;

        if (s.stage == 0) {
            if (in_wall) return false;
            if (!s.was_hit) {
                out.reached = false;
                out.walls_crossed = surfaces;
                return true;
            }
            if (!finite_vec3(s.point)) return false;
            const float t = project_distance(origin, dir, s.point);
            if (!std::isfinite(t) || t < -0.01f || t > max_range + 0.05f || t + 0.01f < min_t) return false;

            const HitKind kind = classify_fn(s.collider, s.surface_type);
            if (kind == HitKind::Target) {
                if (power > 0.0f) {
                    out.reached = true;
                    out.remaining_power = power;
                    out.falloff = power / initial_power;
                    out.walls_crossed = surfaces;
                    out.hit_collider = s.collider;
                    out.hit_point = s.point;
                    out.hit_distance = t > 0.0f ? t : (std::isfinite(s.distance) && s.distance > 0.0f ? s.distance : 0.001f);
                }
                return true;
            }
            if (kind == HitKind::Ignore) {
                if (t > min_t) min_t = t;
                continue;
            }
            // Wall surface
            if (s.surface_type < 0 || s.surface_type > 31) return false;
            if (is_thin_surface(s.surface_type)) {
                if (surfaces >= kMaxSurfaces) return true;  // stopped
                const float cost = eval_fn(s.surface_type, 0.0f);
                if (!valid_cost(cost)) return false;
                power -= cost;
                ++surfaces;
                if (t > min_t) min_t = t;
                if (power <= 0.0f) {
                    out.reached = false;
                    out.walls_crossed = surfaces;
                    return true;
                }
            } else {
                in_wall = true;
                post_seen = false;
                saved_surface = s.surface_type;
                entry_t = t;
            }
        } else if (s.stage == 1) {
            if (!in_wall || post_seen) return false;
            post_seen = true;
        } else {
            // Stage 2: ReverseCast
            if (!in_wall || !post_seen) return false;
            if (!std::isfinite(s.thickness) || s.thickness < 0.0f || s.thickness > max_range + 0.01f) return false;
            if (surfaces >= kMaxSurfaces) return true;  // stopped
            const float cost = eval_fn(saved_surface, s.thickness);
            if (!valid_cost(cost)) return false;
            power -= cost;
            ++surfaces;
            in_wall = false;
            post_seen = false;
            if (entry_t > min_t) min_t = entry_t;
            if (power <= 0.0f) {
                out.reached = false;
                out.walls_crossed = surfaces;
                return true;
            }
        }
    }
    return false;
}

enum class WallbangStatus : uint8_t {
    None = 0,
    Penetrable = 1,
    Blocked = 2,
};

struct WallbangProbe {
    WallbangStatus status = WallbangStatus::None;
    float falloff = 0.0f;    // remaining_power / initial_power when Penetrable
    float thickness = 0.0f;  // wall thickness in metres when ReverseCast completed
    int32_t surface_type = -1;
};

// Exact Nuar off_2A31E58 SurfaceType names (32 entries verified from libq7m4t8k2.so .rela.dyn).
inline const char* surface_name(int32_t type) {
    static constexpr const char* kNames[32] = {
        "Unknown", "Glass", "Cardboard", "Metal grate", "Wood", "Plaster", "Tile", "Metal",
        "Concrete", "Brick", "Solid metal", "Thin metal", "Thin wood", "Character", "Ground", "Surface",
        "Snow concrete", "Snow metal", "Snow ground", "Solid metal", "Gravel", "Grass", "Paper", "Water",
        "Glass", "Solid wood", "Grass", "Unknown", "Unknown", "Metal", "Glass", "Paper"
    };
    return (type >= 0 && type < 32) ? kNames[type] : nullptr;
}

// Crosshair wallbang probe (Nuar sub_25FA530 a3==0, layer mask 0x4000).
// Evaluates the first wall hit along the crosshair ray and reports whether the current weapon can penetrate it.
template <class CastFn, class EvalFn>
bool probe_first_wall(esp::Vec3 origin, esp::Vec3 dir, float max_range, float initial_power,
                      CastFn&& cast_fn, EvalFn&& eval_fn, WallbangProbe& out) {
    out = {};
    if (!finite_vec3(origin) || !finite_vec3(dir) || !std::isfinite(max_range) || !std::isfinite(initial_power)
        || max_range <= 0.0f || initial_power <= 0.0f) {
        return false;
    }
    const float len2 = dir.x * dir.x + dir.y * dir.y + dir.z * dir.z;
    if (!std::isfinite(len2) || len2 < 0.99f || len2 > 1.01f) return false;

    bool in_wall = false;
    bool post_seen = false;
    int32_t saved_surface = 0;

    for (int cast_i = 0; cast_i < kMaxCasts; ++cast_i) {
        CastSample s{};
        if (!cast_fn(s)) return false;
        if (s.stage < 0 || s.stage > 2) return false;

        if (s.stage == 0) {
            if (in_wall) return false;
            if (!s.was_hit) {
                out.status = WallbangStatus::None;
                return true;
            }
            if (s.surface_type < 0 || s.surface_type > 31 || !finite_vec3(s.point)) return false;
            const float t = project_distance(origin, dir, s.point);
            if (!std::isfinite(t) || t < -0.01f || t > max_range + 0.05f) return false;
            if (is_thin_surface(s.surface_type)) {
                const float cost = eval_fn(s.surface_type, 0.0f);
                if (!valid_cost(cost)) return false;
                const float rem = initial_power - cost;
                if (rem > 0.0f) {
                    out.status = WallbangStatus::Penetrable;
                    out.falloff = rem / initial_power;
                } else {
                    out.status = WallbangStatus::Blocked;
                }
                out.thickness = 0.0f;
                out.surface_type = s.surface_type;
                return true;
            }
            in_wall = true;
            post_seen = false;
            saved_surface = s.surface_type;
        } else if (s.stage == 1) {
            if (!in_wall || post_seen) return false;
            post_seen = true;
        } else {
            if (!in_wall || !post_seen) return false;
            if (!std::isfinite(s.thickness) || s.thickness < 0.0f || s.thickness > max_range + 0.01f) return false;
            const float cost = eval_fn(saved_surface, s.thickness);
            if (!valid_cost(cost)) return false;
            const float rem = initial_power - cost;
            if (rem > 0.0f) {
                out.status = WallbangStatus::Penetrable;
                out.falloff = rem / initial_power;
            } else {
                out.status = WallbangStatus::Blocked;
            }
            out.thickness = s.thickness;
            out.surface_type = saved_surface;
            return true;
        }
    }
    return false;
}

}  // namespace pen
