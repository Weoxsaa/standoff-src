
// ================================================================================
// Telegram: @imguisource_bot | Join ImGui Source (t.me/ImGui_Source_FIXNEY) & shit src 🧨 (t.me/il2cpp_src)
// ================================================================================

// Pure host-testable historical target pose ring buffer for aim.backtrack.
// Mirrors Nuar deobf/named.c sub_252162C / sub_252BC00 / sub_252CDEC / sub_252DE2C:
// - max 50 records per (target_id, point_id), max age 500 ms
// - dt validated in [0.0041667, 0.1] s (10..240 Hz)
// - up to 6 historical offsets searched in Silent mode within a 3 ms / 256-eval budget
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <utility>

#include "projection.h"

namespace aim {

struct BacktrackConfig {
    static constexpr size_t kMaxRecords = 50;
    static constexpr uint64_t kMaxAgeMs = 500;
    static constexpr size_t kSilentSearchRecords = 6;
    static constexpr float kMinDtSeconds = 0.0041667f;
    static constexpr float kMaxDtSeconds = 0.1f;
    static constexpr size_t kBudgetMaxEvals = 256;
    static constexpr uint64_t kBudgetMaxNs = 3000000ULL;

    bool enabled = false;
    size_t max_records = kMaxRecords;
    uint64_t max_age_ms = kMaxAgeMs;
};

struct BacktrackRecord {
    uint64_t timestamp_ms = 0;
    esp::Vec3 point{};
};

class BacktrackTracker {
public:
    void reset();

    static bool valid_dt(float dt_seconds);

    void push(uint64_t generation, uint64_t now_ms, uint64_t target_id,
              uint32_t point_id, const esp::Vec3& point, float dt_seconds,
              const BacktrackConfig& cfg = {});

    // Returns up to capacity historical points ordered newest-to-oldest (excluding live point at index 0).
    // Offset i (1..returned) corresponds to history index (size - 1 - i) if live was just pushed.
    size_t collect_history(uint64_t generation, uint64_t now_ms, uint64_t target_id,
                           uint32_t point_id, const BacktrackConfig& cfg,
                           esp::Vec3* out_points, uint8_t* out_offsets, size_t capacity) const;

    bool find_record(uint64_t generation, uint64_t now_ms, uint64_t target_id,
                     uint32_t point_id, uint8_t offset, const BacktrackConfig& cfg,
                     esp::Vec3& out_point) const;

    size_t track_count() const { return tracks_.size(); }

private:
    void prepare_generation(uint64_t generation, uint64_t now_ms, const BacktrackConfig& cfg);

    uint64_t generation_ = 0;
    uint64_t last_ms_ = 0;
    std::map<std::pair<uint64_t, uint32_t>, std::deque<BacktrackRecord>> tracks_;
};

}  // namespace aim
