
// ================================================================================
// ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
// Telegram Bot: t.me/imguisource_bot
// ImGui Source: t.me/ImGui_Source_FIXNEY
// shit src 🧨: t.me/il2cpp_src
// ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
// ================================================================================

#include "backtrack.h"

#include <algorithm>
#include <cmath>

namespace aim {

namespace {

bool finite_vec(const esp::Vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

size_t clamp_records(size_t n) {
    return std::clamp<size_t>(n, 1, BacktrackConfig::kMaxRecords);
}

uint64_t clamp_age_ms(uint64_t ms) {
    return std::clamp<uint64_t>(ms, 50, BacktrackConfig::kMaxAgeMs);
}

void prune_old(std::deque<BacktrackRecord>& q, uint64_t now_ms, uint64_t max_age_ms, size_t max_records) {
    while (!q.empty()) {
        if (now_ms < q.front().timestamp_ms || (now_ms - q.front().timestamp_ms) > max_age_ms) {
            q.pop_front();
        } else {
            break;
        }
    }
    while (q.size() > max_records) {
        q.pop_front();
    }
}

}  // namespace

void BacktrackTracker::reset() {
    tracks_.clear();
    generation_ = 0;
    last_ms_ = 0;
}

bool BacktrackTracker::valid_dt(float dt_seconds) {
    return std::isfinite(dt_seconds)
        && dt_seconds >= BacktrackConfig::kMinDtSeconds
        && dt_seconds <= BacktrackConfig::kMaxDtSeconds;
}

void BacktrackTracker::prepare_generation(uint64_t generation, uint64_t now_ms, const BacktrackConfig& cfg) {
    const uint64_t max_age = clamp_age_ms(cfg.max_age_ms);
    if (generation != generation_ || now_ms < last_ms_ || (last_ms_ != 0 && (now_ms - last_ms_) > max_age)) {
        tracks_.clear();
        generation_ = generation;
    }
    last_ms_ = now_ms;
    if (tracks_.size() > 512) tracks_.clear();
}

void BacktrackTracker::push(uint64_t generation, uint64_t now_ms, uint64_t target_id,
                            uint32_t point_id, const esp::Vec3& point, float dt_seconds,
                            const BacktrackConfig& cfg) {
    if (!cfg.enabled || !target_id || !finite_vec(point)) return;
    if (dt_seconds != 0.0f && !valid_dt(dt_seconds)) return;
    prepare_generation(generation, now_ms, cfg);

    const uint64_t max_age = clamp_age_ms(cfg.max_age_ms);
    const size_t max_rec = clamp_records(cfg.max_records);
    auto& q = tracks_[std::make_pair(target_id, point_id)];
    prune_old(q, now_ms, max_age, max_rec);

    if (!q.empty()) {
        const auto& back = q.back();
        // Skip teleport/respawn jumps (> 12 m/s equivalent or > 3 m in one tick)
        if (now_ms >= back.timestamp_ms) {
            const float dt = float(now_ms - back.timestamp_ms) * 0.001f;
            const float dx = point.x - back.point.x;
            const float dy = point.y - back.point.y;
            const float dz = point.z - back.point.z;
            const float dist2 = dx * dx + dy * dy + dz * dz;
            if (dt > 0.0f && dist2 > (12.0f * dt + 0.5f) * (12.0f * dt + 0.5f)) {
                q.clear();
            } else if ((now_ms - back.timestamp_ms) < 8 && dist2 < 1e-8f) {
                return;
            }
        }
    }

    q.push_back({now_ms, point});
    prune_old(q, now_ms, max_age, max_rec);
}

size_t BacktrackTracker::collect_history(uint64_t generation, uint64_t now_ms, uint64_t target_id,
                                         uint32_t point_id, const BacktrackConfig& cfg,
                                         esp::Vec3* out_points, uint8_t* out_offsets, size_t capacity) const {
    if (!cfg.enabled || !target_id || !out_points || !out_offsets || capacity == 0) return 0;
    if (generation != generation_ || now_ms < last_ms_) return 0;

    const auto it = tracks_.find(std::make_pair(target_id, point_id));
    if (it == tracks_.end() || it->second.size() <= 1) return 0;

    const auto& q = it->second;
    const uint64_t max_age = clamp_age_ms(cfg.max_age_ms);
    const size_t max_rec = clamp_records(cfg.max_records);
    const size_t limit = std::min({capacity, max_rec - 1, q.size() - 1});

    size_t count = 0;
    for (size_t offset = 1; offset <= limit && count < capacity; ++offset) {
        const auto& rec = q[q.size() - 1 - offset];
        if (now_ms < rec.timestamp_ms || (now_ms - rec.timestamp_ms) > max_age) break;
        out_points[count] = rec.point;
        out_offsets[count] = uint8_t(std::min<size_t>(offset, 255));
        ++count;
    }
    return count;
}

bool BacktrackTracker::find_record(uint64_t generation, uint64_t now_ms, uint64_t target_id,
                                   uint32_t point_id, uint8_t offset, const BacktrackConfig& cfg,
                                   esp::Vec3& out_point) const {
    if (!cfg.enabled || !target_id || offset == 0 || generation != generation_ || now_ms < last_ms_) return false;
    const auto it = tracks_.find(std::make_pair(target_id, point_id));
    if (it == tracks_.end()) return false;
    const auto& q = it->second;
    if (offset >= q.size()) return false;
    const auto& rec = q[q.size() - 1 - offset];
    const uint64_t max_age = clamp_age_ms(cfg.max_age_ms);
    if (now_ms < rec.timestamp_ms || (now_ms - rec.timestamp_ms) > max_age) return false;
    out_point = rec.point;
    return true;
}

}  // namespace aim
