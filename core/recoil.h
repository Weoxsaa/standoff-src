
// ================================================================================
// [METADATA]
// BOT=https://t.me/imguisource_bot
// MAIN_CHANNEL=https://t.me/ImGui_Source_FIXNEY
// EXTRA_CHANNEL=https://t.me/il2cpp_src
// ================================================================================

// Recoil compensation core logic (Nuar sub_256ADA8, sub_256B638, sub_256ACF8, sub_256B760, sub_256B870,
// sub_256B9B0, sub_256B924, sub_256A920, sub_256AA98, sub_2561900; named.c:2508231, 2513654..2514439).
// Pure host-testable C++20; reads no game memory directly.
#pragma once

#include <cmath>
#include <cstdint>

#include "aim_math.h"

namespace aim {

struct RecoilConfig {
    bool enabled = false;
    bool with_aimbot_only = false;
    int start_after_shots = 0;        // 0..10 (schema aim.*.recoil.start_after_shots)
    float vertical_percent = 100.0f;  // 0..100
    float horizontal_percent = 100.0f;// 0..100
    float smoothing_percent = 0.0f;   // 0..100
    float random_percent = 0.0f;      // 0..100 (maps to Nuar aim.randomness amplitude 0..0.35)
    bool operator==(const RecoilConfig&) const = default;
};

// Exact port of Nuar SplitMix64 jitter functions:
//   - nuar_random_factor: exact port of sub_256E480 (named.c:2516618; level 0 -> 1.0, level 1 -> +-15%, level >=2 -> +-35%)
//   - nuar_jitter_reaction_ms: exact port of sub_256E344 (named.c:2516565)
//   - random_factor_percent / jitter_reaction_percent: continuous 0..100% UI slider adapters (0% -> 0, 100% -> 0.35)
float nuar_random_factor(int level, uint64_t tick, uint64_t pawn_id, uint32_t weapon_id, uint64_t seed_mix, uint32_t salt);
uint32_t nuar_jitter_reaction_ms(uint32_t base_ms, int level, uint32_t weapon_id, uint64_t tick, uint64_t pawn_id, uint64_t a4, uint64_t a5);
float random_factor_percent(float random_percent, uint64_t seed);
uint32_t jitter_reaction_percent(uint32_t base_ms, float random_percent, uint64_t seed);
void recoil_random_scale(float random_percent, uint64_t seed_base, float& vert_mult, float& horiz_mult);

// RecoilState snapshot read from local boe (sub_26BFFBC: boe+120 mult, boe+160 progress,
// boe+168/172 PreviousActualPoint, boe+176/180 ActualPoint, boe+188 LastShotTime).
struct RecoilSample {
    float actual_x = 0, actual_y = 0;
    float prev_x = 0, prev_y = 0;
    float accuracy_mult = 1.0f;
    float last_shot_time = 0.0f;
    float progress = 0.0f;
    uint8_t weapon_id = 0;
    bool firing = false;
    bool valid = false;
};

// Burst state passed into sub_256ADA8 (a3 in Nuar; populated by BurstTracker or injected directly in tests).
struct BurstSnapshot {
    uint32_t burst_id = 0;
    int32_t shot_count = 0;
    uint32_t shot_seq = 0;
    float start_recoil_x = 0, start_recoil_y = 0;
    float last_shot_time = 0.0f;
    float carry_target_pitch = 0, carry_target_yaw = 0;
    float carry_base_x = 0, carry_base_y = 0;
    bool active = false;            // a3+64
    bool have_shot_recoil = false;  // a3+65
    bool have_start_recoil = false; // a3+67
    bool have_carry = false;        // a3+68
    bool valid = false;             // a3+69
};

// Output of sub_256ADA8 / sub_256ACF8 (18 bytes in Nuar: v251, v252, v253).
struct RecoilStep {
    Angles prev_applied{};
    Angles delta{};
    bool should_apply = false;
    bool reset_needed = false;
};

// Tracks weapon burst/shot counts directly from RecoilState.LastShotTime and Progress transitions
// (adapter replacement for Nuar's obfuscated zmmword_2C8285C shot recorder).
class BurstTracker {
public:
    BurstSnapshot observe(const RecoilSample& sample, int start_after_shots,
                          const Angles* carry_target = nullptr, bool carry_valid = false);
    void reset();
private:
    uint32_t burst_id_ = 0;
    int32_t shot_count_ = 0;
    uint32_t shot_seq_ = 0;
    uint8_t weapon_id_ = 0;
    float last_shot_time_ = 0.0f;
    float prev_shot_time_ = 0.0f;
    float start_recoil_x_ = 0.0f, start_recoil_y_ = 0.0f;
    bool active_ = false;
    bool have_shot_time_ = false;
};

class RecoilController {
public:
    // Exact port of sub_256B638 (smoothing_percent in [0,100], dt in seconds).
    static float smoothing_alpha(float smoothing_percent, float dt);

    // Exact port of sub_256B924 (clamps candidate between 0 and cur without crossing zero).
    static float clamp_toward_zero(float cur, float candidate);

    // Exact port of sub_256B9B0 (verified against ARM64 disassembly 0x256B9B0..0x256BB88).
    static float step_axis(float& base_target, float& stored_delta, int8_t& dir, bool& init,
                           float cur_scaled, float prev_scaled, float base_scaled);

    // Exact port of sub_2561900 active gate.
    static bool active_for(const RecoilConfig& cfg, bool aim_enabled);

    // Exact port of sub_256ADA8 (both start_after_shots <= 0 and start_after_shots > 0 branches).
    RecoilStep update(const RecoilConfig& cfg, bool aim_enabled, const RecoilSample& sample,
                      const BurstSnapshot* burst, float dt, uint64_t frame_seed = 0);

    // Exact port of sub_256A920: records the actually applied recoil offset after pitch clamping.
    void commit(Angles actual_written, Angles base_without_recoil, float min_pitch, float max_pitch);

    Angles applied() const { return applied_; }
    Angles target() const { return target_; }
    bool axis_active() const { return axis_active_; }
    bool has_applied() const { return std::fabs(applied_.pitch) > 0.0001f || std::fabs(applied_.yaw) > 0.0001f; }
    void clear_applied() { applied_ = {}; }
    void reset();

private:
    void reset_burst_axis();
    void reset_tracking();
    void start_axis_tracking(float base_x, float base_y, float cur_x, float cur_y, float vert_s, float horiz_s);
    void update_axis_tracking(float cur_x, float cur_y, float prev_x, float prev_y, float vert_s, float horiz_s);
    RecoilStep make_step(float next_pitch, float next_yaw) const;
    RecoilStep make_reset_step();

    uint8_t last_weapon_id_ = 0;
    Angles last_recoil_{};       // qword_2C83368
    Angles applied_{};           // qword_2C83370 (actually applied compensation)
    Angles target_{};            // flt_2C83378/7C (burst target compensation)
    Angles base_target_{};       // xmmword_2C83374+12 / xmmword_2C83384 (per-shot baseline target)
    Angles base_recoil_{};       // xmmword_2C83384+4/+8
    Angles stored_delta_{};      // xmmword_2C83384+12 / xmmword_2C83394
    uint32_t last_burst_id_ = 0; // xmmword_2C83394+4
    uint32_t last_shot_seq_ = 0; // xmmword_2C83394+12
    int8_t axis_dir_[2] = {0, 0};// byte_2C833A4, BYTE0(qword_2C833A5)
    bool have_prev_ = false;     // BYTE1(qword_2C833A5)
    bool have_burst_ = false;    // BYTE2(qword_2C833A5)
    bool burst_mode_ = false;    // BYTE3(qword_2C833A5)
    bool pending_shot_ = false;  // BYTE4(qword_2C833A5)
    bool axis_active_ = false;   // BYTE5(qword_2C833A5)
    bool axis_init_[2] = {false, false}; // BYTE6/7(qword_2C833A5)
};

}  // namespace aim
