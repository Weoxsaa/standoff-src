
// ================================================================================
// Источник: @imguisource_bot | ImGui Source: @ImGui_Source_FIXNEY | shit src 🧨: @il2cpp_src
// ================================================================================

// Pure host-testable target motion smoothing and velocity lead for aim.interpolation & aim.extrapolation.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <utility>

#include "projection.h"

namespace aim {

struct MotionConfig {
    bool interpolation = false;
    bool extrapolation = false;
    float lead_seconds = 0.02f;   // 1..2 tick velocity lead (~16..20 ms)
    float max_speed_mps = 12.0f;  // Ignore respawn/teleport position jumps above 12 m/s
};

// Tracks per-(target, point) world positions across ticks to filter jitter or lead moving targets.
class TargetMotionTracker {
public:
    void reset() {
        tracks_.clear();
        generation_ = 0;
        last_ms_ = 0;
    }

    esp::Vec3 filter(uint64_t generation, uint64_t now_ms, uint64_t target_id,
                     uint32_t point_id, const esp::Vec3& raw, const MotionConfig& cfg) {
        auto finite_vec = [](const esp::Vec3& v) {
            return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
        };
        if (!finite_vec(raw) || (!cfg.interpolation && !cfg.extrapolation) || !target_id) return raw;
        if (generation != generation_ || now_ms < last_ms_ || (last_ms_ && now_ms - last_ms_ > 250)) {
            tracks_.clear();
            generation_ = generation;
        }
        last_ms_ = now_ms;
        if (tracks_.size() > 512) tracks_.clear();

        const auto key = std::make_pair(target_id, point_id);
        auto& entry = tracks_[key];
        esp::Vec3 out = raw;
        if (entry.valid && now_ms > entry.last_ms && (now_ms - entry.last_ms) <= 200) {
            const float dt_s = float(now_ms - entry.last_ms) * 0.001f;
            if (dt_s >= 0.004f) {
                const esp::Vec3 delta{raw.x - entry.last_pos.x, raw.y - entry.last_pos.y, raw.z - entry.last_pos.z};
                const float dist = std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
                const float speed = dist / dt_s;
                if (!std::isfinite(speed) || speed > cfg.max_speed_mps) {
                    entry = {raw, now_ms, true};
                    return raw;
                }
                const esp::Vec3 vel{delta.x / dt_s, delta.y / dt_s, delta.z / dt_s};
                if (cfg.interpolation) {
                    out = {
                        entry.last_pos.x + (raw.x - entry.last_pos.x) * 0.65f,
                        entry.last_pos.y + (raw.y - entry.last_pos.y) * 0.65f,
                        entry.last_pos.z + (raw.z - entry.last_pos.z) * 0.65f,
                    };
                }
                if (cfg.extrapolation) {
                    const float lead = std::clamp(cfg.lead_seconds, 0.0f, 0.05f);
                    out.x += vel.x * lead;
                    out.y += vel.y * lead;
                    out.z += vel.z * lead;
                }
            }
        }
        entry = {raw, now_ms, true};
        return finite_vec(out) ? out : raw;
    }

private:
    struct Sample {
        esp::Vec3 last_pos{};
        uint64_t last_ms = 0;
        bool valid = false;
    };
    uint64_t generation_ = 0;
    uint64_t last_ms_ = 0;
    std::map<std::pair<uint64_t, uint32_t>, Sample> tracks_;
};

}  // namespace aim
