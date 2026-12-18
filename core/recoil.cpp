
// ================================================================================
// [METADATA]
// BOT=https://t.me/imguisource_bot
// MAIN_CHANNEL=https://t.me/ImGui_Source_FIXNEY
// EXTRA_CHANNEL=https://t.me/il2cpp_src
// ================================================================================

#include "recoil.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace aim {
namespace {

bool valid_sample_values(const RecoilSample& s) {
    if (!s.valid) return false;
    if (!std::isfinite(s.actual_x) || !std::isfinite(s.actual_y)
        || !std::isfinite(s.prev_x) || !std::isfinite(s.prev_y)
        || !std::isfinite(s.accuracy_mult) || !std::isfinite(s.last_shot_time)) return false;
    if (std::fabs(s.actual_x) > 90.0f || std::fabs(s.actual_y) > 90.0f
        || std::fabs(s.prev_x) > 90.0f || std::fabs(s.prev_y) > 90.0f) return false;
    if (s.accuracy_mult < 0.0f || s.accuracy_mult > 10.0f) return false;
    return true;
}

float clamp_percent_scale(float pct) {
    if (!std::isfinite(pct) || pct < 0.0f) return 0.0f;
    if (pct > 100.0f) return 1.0f;
    return pct * 0.01f;
}

float splitmix_factor(uint64_t x, float amp) {
    // Exact Nuar SplitMix64 finalize used in sub_256E480, sub_256E344, and sub_256ADA8
    // (ARM64 0x256E558 loads 0x4B7FFFFF = 16777215.0f; Hex-Rays rounded it to 16777000.0):
    //   z = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9
    //   z = (z ^ (z >> 27)) * 0x94D049BB133111EB
    //   u = float(z >> 40) / 16777215.0f
    //   return (u * 2.0f - 1.0f) * amp + 1.0f
    uint64_t z = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    const float u = float(z >> 40) / 16777215.0f;
    return ((u * 2.0f) + -1.0f) * amp + 1.0f;
}

float percent_to_amp(float random_percent) {
    if (!std::isfinite(random_percent) || random_percent <= 0.0f) return 0.0f;
    if (random_percent >= 100.0f) return 0.35f;
    return (random_percent * 0.01f) * 0.35f;
}

}  // namespace

float nuar_random_factor(int level, uint64_t tick, uint64_t pawn_id, uint32_t weapon_id, uint64_t seed_mix, uint32_t salt) {
    // Exact port of sub_256E480 (named.c:2516618; qword_2C833F8 ^ 0xE41301AA = 1, byte ^ 0xBA = 17).
    if (level < 1) return 1.0f;
    const uint64_t v7 = ((tick << 32) ^ pawn_id) ^ seed_mix ^ (uint64_t(weapon_id) << 17);
    const uint64_t x = v7 ^ (0x9E3779B97F4A7C15ULL * uint64_t(salt));
    const float amp = (level == 1) ? 0.15f : 0.35f;
    return splitmix_factor(x, amp);
}

uint32_t nuar_jitter_reaction_ms(uint32_t base_ms, int level, uint32_t weapon_id, uint64_t tick, uint64_t pawn_id, uint64_t a4, uint64_t a5) {
    // Exact port of sub_256E344 (named.c:2516565; qword_2C833F0 ^ 0x6864FB4809038210 = 0xBF58476D1CE4E5B9, byte ^ 0xB7 = 30).
    const int32_t v5 = int32_t(base_ms);
    if (v5 < 1) return 0;
    float factor = 1.0f;
    if (level >= 1) {
        const float amp = (level == 1) ? 0.15f : 0.35f;
        const uint64_t v8 = ((tick << 32) ^ pawn_id) ^ a4 ^ a5 ^ (uint64_t(weapon_id) << 17);
        factor = splitmix_factor(v8 ^ 0x9E3779B97F4A7C15ULL, amp);
    }
    int32_t out = int32_t(float(base_ms) * factor + 0.5f);
    if (out >= 1000) out = 1000;
    if (out < 0) out = 0;
    return uint32_t(out);
}

float random_factor_percent(float random_percent, uint64_t seed) {
    const float amp = percent_to_amp(random_percent);
    if (amp <= 0.0f) return 1.0f;
    return splitmix_factor(seed ^ 0x9E3779B97F4A7C15ULL, amp);
}

uint32_t jitter_reaction_percent(uint32_t base_ms, float random_percent, uint64_t seed) {
    if (base_ms == 0) return 0;
    const float factor = random_factor_percent(random_percent, seed);
    int32_t out = int32_t(float(base_ms) * factor + 0.5f);
    if (out >= 1000) out = 1000;
    if (out < 0) out = 0;
    return uint32_t(out);
}

void recoil_random_scale(float random_percent, uint64_t seed_base, float& vert_mult, float& horiz_mult) {
    // Exact Nuar sub_256ADA8 (named.c:2513941..2513972) XOR salts for vertical & horizontal jitter.
    const float amp = percent_to_amp(random_percent);
    if (amp <= 0.0f) {
        vert_mult = 1.0f;
        horiz_mult = 1.0f;
        return;
    }
    vert_mult = splitmix_factor(seed_base ^ 0x1715609F7C746C69ULL, amp);
    horiz_mult = splitmix_factor(seed_base ^ 0xB54CDA58FBBEE87EULL, amp);
}

void BurstTracker::reset() {
    shot_count_ = 0;
    shot_seq_ = 0;
    weapon_id_ = 0;
    last_shot_time_ = 0.0f;
    prev_shot_time_ = 0.0f;
    start_recoil_x_ = start_recoil_y_ = 0.0f;
    active_ = false;
    have_shot_time_ = false;
}

BurstSnapshot BurstTracker::observe(const RecoilSample& sample, int start_after_shots,
                                    const Angles* carry_target, bool carry_valid) {
    BurstSnapshot snap;
    if (!valid_sample_values(sample) || !sample.weapon_id) {
        reset();
        return snap;
    }
    if (weapon_id_ != sample.weapon_id) {
        reset();
        weapon_id_ = sample.weapon_id;
        ++burst_id_;
        if (!burst_id_) ++burst_id_;
    }
    const float cur_x = sample.actual_x * sample.accuracy_mult;
    const float cur_y = sample.actual_y * sample.accuracy_mult;
    const float prev_x = sample.prev_x * sample.accuracy_mult;
    const float prev_y = sample.prev_y * sample.accuracy_mult;
    const bool recoil_present = std::fabs(cur_x) > 0.0001f || std::fabs(cur_y) > 0.0001f || sample.progress > 0.0001f;
    const bool shot_time_changed = have_shot_time_
        && std::fabs(sample.last_shot_time - last_shot_time_) > 0.0001f;
    const bool first_shot_observed = !have_shot_time_ && sample.last_shot_time > 0.0f && (sample.firing || recoil_present);
    bool shot_fired_this_frame = false;

    if (shot_time_changed || first_shot_observed) {
        shot_fired_this_frame = true;
        prev_shot_time_ = have_shot_time_ ? last_shot_time_ : 0.0f;
        if (!active_) {
            ++burst_id_;
            if (!burst_id_) ++burst_id_;
            shot_count_ = 0;
            shot_seq_ = 0;
            active_ = true;
        }
        ++shot_count_;
        ++shot_seq_;
        // Capture the recoil baseline right before this shot takes effect (start of compensated spray).
        if (shot_count_ == start_after_shots + 1) {
            start_recoil_x_ = prev_x;
            start_recoil_y_ = prev_y;
        }
        last_shot_time_ = sample.last_shot_time;
        have_shot_time_ = true;
    } else if (!have_shot_time_ && sample.last_shot_time >= 0.0f) {
        last_shot_time_ = sample.last_shot_time;
        prev_shot_time_ = sample.last_shot_time;
        have_shot_time_ = true;
    }

    if (active_ && !sample.firing && !recoil_present) {
        active_ = false;
        shot_count_ = 0;
    }

    snap.burst_id = burst_id_;
    snap.shot_count = shot_count_;
    snap.shot_seq = shot_seq_;
    snap.start_recoil_x = start_recoil_x_;
    snap.start_recoil_y = start_recoil_y_;
    // Emit pre-shot last_shot_time on shot transition frames so RecoilController::update's
    // `fabs(sample.last_shot_time - burst->last_shot_time) > 1e-4` check triggers re-anchoring
    // on every shot > start_after_shots (matching Nuar's pre-shot recorder semantics).
    snap.last_shot_time = shot_fired_this_frame ? prev_shot_time_ : last_shot_time_;
    snap.active = active_;
    snap.have_shot_recoil = shot_count_ > 0;
    snap.have_start_recoil = shot_count_ > start_after_shots;
    // Nuar sub_2569B50 carry continuity: on subsequent compensated shots (> start_after_shots + 1),
    // carry forward the accumulated compensation target anchored at prev_x/prev_y.
    if (shot_fired_this_frame && carry_valid && carry_target && shot_count_ > start_after_shots + 1
        && std::isfinite(carry_target->pitch) && std::isfinite(carry_target->yaw)) {
        snap.have_carry = true;
        snap.carry_target_pitch = carry_target->pitch;
        snap.carry_target_yaw = carry_target->yaw;
        snap.carry_base_x = prev_x;
        snap.carry_base_y = prev_y;
    } else {
        snap.have_carry = false;
    }
    snap.valid = true;
    return snap;
}

float RecoilController::smoothing_alpha(float smoothing_percent, float dt) {
    // Exact port of sub_256B638 (named.c:2514299).
    if (!std::isfinite(smoothing_percent) || smoothing_percent <= 0.0f) return 1.0f;
    if (smoothing_percent > 100.0f) smoothing_percent = 100.0f;
    const double tau = double(smoothing_percent) * 0.002;
    const double dt_s = (std::isfinite(dt) && dt > 0.0f && dt <= 0.25f) ? double(dt) : 0.0166666675;
    const double u = dt_s / tau;
    double alpha = 0.0;
    if (u >= 0.001) alpha = 1.0 - std::exp(-u);
    else alpha = u * (1.0 - u * (0.5 - u * (0.166666667 - u / 24.0)));
    const float out = float(alpha);
    if (out < 0.0f) return 0.0f;
    if (out > 1.0f) return 1.0f;
    return out;
}

float RecoilController::clamp_toward_zero(float cur, float candidate) {
    // Exact port of sub_256B924 (named.c:2514405).
    if (!std::isfinite(cur) || !std::isfinite(candidate) || std::fabs(cur) <= 0.0001f) return 0.0f;
    if (cur > 0.0f) {
        if (candidate < 0.0f) return 0.0f;
        return candidate > cur ? cur : candidate;
    }
    if (candidate > 0.0f) return 0.0f;
    return candidate < cur ? cur : candidate;
}

float RecoilController::step_axis(float& base_target, float& stored_delta, int8_t& dir, bool& init,
                                  float cur_scaled, float prev_scaled, float base_scaled) {
    // Exact port of sub_256B9B0 (verified against ARM64 disassembly 0x256B9B0..0x256BB88).
    if (!std::isfinite(cur_scaled) || !std::isfinite(prev_scaled) || !std::isfinite(base_scaled)
        || !std::isfinite(base_target) || !std::isfinite(stored_delta)) return 0.0f;
    const float v7 = cur_scaled - base_scaled;
    if (init) {
        if (std::fabs(v7) > 0.0001f) {
            dir = v7 > 0.0f ? int8_t(1) : int8_t(-1);
            stored_delta = v7;
            init = false;
            return base_target + v7;
        }
        stored_delta = 0.0f;
        return base_target;
    }
    if (dir == 0) {
        base_target = clamp_toward_zero(base_target, (cur_scaled + base_target) - prev_scaled);
        return base_target;
    }
    if (v7 * float(dir) > 0.0001f) {
        stored_delta = v7;
        return base_target + v7;
    }
    stored_delta = 0.0f;
    dir = 0;
    if (std::fabs(v7) > 0.0001f) base_target = clamp_toward_zero(base_target, v7 + base_target);
    return base_target;
}

bool RecoilController::active_for(const RecoilConfig& cfg, bool aim_enabled) {
    if (!cfg.enabled) return false;
    return cfg.with_aimbot_only ? aim_enabled : true;
}

void RecoilController::reset_burst_axis() {
    target_ = {};
    base_target_ = {};
    base_recoil_ = {};
    stored_delta_ = {};
    axis_dir_[0] = axis_dir_[1] = 0;
    pending_shot_ = false;
    axis_active_ = false;
    axis_init_[0] = axis_init_[1] = false;
}

void RecoilController::reset_tracking() {
    last_weapon_id_ = 0;
    last_recoil_ = {};
    last_burst_id_ = 0;
    last_shot_seq_ = 0;
    have_prev_ = false;
    have_burst_ = false;
    burst_mode_ = false;
    reset_burst_axis();
}

void RecoilController::reset() {
    reset_tracking();
    applied_ = {};
}

void RecoilController::start_axis_tracking(float base_x, float base_y, float cur_x, float cur_y,
                                           float vert_s, float horiz_s) {
    // Exact port of sub_256B760 (named.c:2514345).
    base_target_ = target_;
    base_recoil_ = {base_x, base_y};
    stored_delta_ = {};
    axis_dir_[0] = axis_dir_[1] = 0;
    axis_init_[0] = axis_init_[1] = true;
    axis_active_ = true;
    target_.pitch = step_axis(base_target_.pitch, stored_delta_.pitch, axis_dir_[0], axis_init_[0],
                              cur_x * vert_s, base_x * vert_s, base_x * vert_s);
    target_.yaw = step_axis(base_target_.yaw, stored_delta_.yaw, axis_dir_[1], axis_init_[1],
                            -(cur_y * horiz_s), -(base_y * horiz_s), -(base_recoil_.yaw * horiz_s));
}

void RecoilController::update_axis_tracking(float cur_x, float cur_y, float prev_x, float prev_y,
                                            float vert_s, float horiz_s) {
    // Exact port of sub_256B870 (named.c:2514375).
    if (!axis_active_) return;
    target_.pitch = step_axis(base_target_.pitch, stored_delta_.pitch, axis_dir_[0], axis_init_[0],
                              cur_x * vert_s, prev_x * vert_s, base_recoil_.pitch * vert_s);
    target_.yaw = step_axis(base_target_.yaw, stored_delta_.yaw, axis_dir_[1], axis_init_[1],
                            -(cur_y * horiz_s), -(prev_y * horiz_s), -(base_recoil_.yaw * horiz_s));
}

RecoilStep RecoilController::make_step(float next_pitch, float next_yaw) const {
    // Exact port of sub_256ACF8 (named.c:2513801).
    RecoilStep out;
    out.prev_applied = applied_;
    const float dp = next_pitch - applied_.pitch;
    const float dy = next_yaw - applied_.yaw;
    if (std::isfinite(next_pitch) && std::isfinite(next_yaw) && std::isfinite(dp) && std::isfinite(dy)) {
        out.delta = {dp, dy};
        out.should_apply = std::fmax(std::fabs(dp), std::fabs(dy)) > 0.0001f;
    }
    return out;
}

RecoilStep RecoilController::make_reset_step() {
    reset_tracking();
    RecoilStep out;
    out.prev_applied = applied_;
    out.reset_needed = true;
    const float dp = -applied_.pitch;
    const float dy = -applied_.yaw;
    if (std::isfinite(dp) && std::isfinite(dy)) {
        out.delta = {dp, dy};
        out.should_apply = std::fmax(std::fabs(dp), std::fabs(dy)) > 0.0001f;
    }
    return out;
}

RecoilStep RecoilController::update(const RecoilConfig& cfg, bool aim_enabled, const RecoilSample& sample,
                                    const BurstSnapshot* burst, float dt, uint64_t frame_seed) {
    if (!active_for(cfg, aim_enabled) || !valid_sample_values(sample)) return make_reset_step();

    const float cur_x = sample.actual_x * sample.accuracy_mult;
    const float cur_y = sample.actual_y * sample.accuracy_mult;
    const float prev_x = sample.prev_x * sample.accuracy_mult;
    const float prev_y = sample.prev_y * sample.accuracy_mult;
    if (!std::isfinite(cur_x) || !std::isfinite(cur_y) || !std::isfinite(prev_x) || !std::isfinite(prev_y))
        return make_reset_step();

    const float d_pitch = cur_x - last_recoil_.pitch;
    const float d_yaw = cur_y - last_recoil_.yaw;
    const bool big_jump = have_prev_ && (std::fabs(d_pitch) > 20.0f || std::fabs(d_yaw) > 20.0f);
    float rand_vert = 1.0f, rand_horiz = 1.0f;
    if (cfg.random_percent > 0.0f) {
        const uint64_t burst_hi = burst ? (uint64_t(burst->burst_id) << 32) : 0ULL;
        const uint32_t shot_bits = static_cast<uint32_t>(std::lrint(sample.last_shot_time * 1000.0f));
        const uint64_t seed = (uint64_t(sample.weapon_id) << 17) ^ frame_seed ^ (burst_hi | uint64_t(shot_bits));
        recoil_random_scale(cfg.random_percent, seed, rand_vert, rand_horiz);
    }
    const float vert_s = clamp_percent_scale(cfg.vertical_percent * rand_vert);
    const float horiz_s = clamp_percent_scale(cfg.horizontal_percent * rand_horiz);
    const float alpha = smoothing_alpha(cfg.smoothing_percent, dt);

    if (cfg.start_after_shots <= 0) {
        if (last_weapon_id_ != sample.weapon_id) last_weapon_id_ = sample.weapon_id;
        have_burst_ = false;
        burst_mode_ = false;
        reset_burst_axis();
        if (big_jump) {
            last_recoil_ = {cur_x, cur_y};
            RecoilStep keep;
            keep.prev_applied = applied_;
            return keep;
        }
        const float tgt_p = cur_x * vert_s;
        const float tgt_y = -(cur_y * horiz_s);
        const float next_p = applied_.pitch + (tgt_p - applied_.pitch) * alpha;
        const float next_y = applied_.yaw + (tgt_y - applied_.yaw) * alpha;
        have_prev_ = true;
        last_recoil_ = {cur_x, cur_y};
        return make_step(next_p, next_y);
    }

    // Burst branch (start_after_shots > 0): exact port of sub_256ADA8 LABEL_26..LABEL_98.
    const uint8_t prev_weapon = last_weapon_id_;
    const bool prev_burst_mode = burst_mode_;
    last_weapon_id_ = sample.weapon_id;
    burst_mode_ = true;
    if (big_jump || prev_weapon != sample.weapon_id || !prev_burst_mode) {
        have_burst_ = false;
        reset_burst_axis();
    }

    if (burst && !big_jump && burst->valid) {
        const bool same_burst = have_burst_ && last_burst_id_ == burst->burst_id;
        const bool new_shot_seq = !same_burst || last_shot_seq_ != burst->shot_seq;
        if (!same_burst) reset_burst_axis();

        if (burst->active) {
            if (burst->shot_count <= cfg.start_after_shots || !burst->have_shot_recoil) {
                reset_burst_axis();
            } else {
                bool new_shot_time = false;
                bool carried = false;
                if (new_shot_seq) {
                    pending_shot_ = true;
                    if (burst->have_carry) {
                        target_ = {burst->carry_target_pitch, burst->carry_target_yaw};
                        start_axis_tracking(burst->carry_base_x, burst->carry_base_y, cur_x, cur_y, vert_s, horiz_s);
                        pending_shot_ = false;
                        carried = true;
                    }
                }
                if (!carried) {
                    if (new_shot_seq || pending_shot_) {
                        new_shot_time = std::fabs(sample.last_shot_time - burst->last_shot_time) > 0.0001f
                            && std::isfinite(burst->last_shot_time);
                    }
                    if (!(new_shot_seq && burst->have_carry)) {
                        if (axis_active_ && have_prev_) {
                            const float sx = new_shot_time ? prev_x : cur_x;
                            const float sy = new_shot_time ? prev_y : cur_y;
                            update_axis_tracking(sx, sy, last_recoil_.pitch, last_recoil_.yaw, vert_s, horiz_s);
                        }
                    }
                    if (!axis_active_ && !new_shot_time && burst->have_start_recoil) {
                        start_axis_tracking(burst->start_recoil_x, burst->start_recoil_y, cur_x, cur_y, vert_s, horiz_s);
                    }
                    if (new_shot_time) {
                        if (!axis_active_) {
                            if (burst->have_start_recoil) {
                                target_.pitch = (prev_x - burst->start_recoil_x) * vert_s;
                                target_.yaw = -((prev_y - burst->start_recoil_y) * horiz_s);
                            } else {
                                target_ = {};
                            }
                        }
                        start_axis_tracking(prev_x, prev_y, cur_x, cur_y, vert_s, horiz_s);
                        pending_shot_ = false;
                    }
                }
            }
        } else if (same_burst && have_prev_) {
            target_.pitch = clamp_toward_zero(target_.pitch, target_.pitch + d_pitch * vert_s);
            target_.yaw = clamp_toward_zero(target_.yaw, target_.yaw - d_yaw * horiz_s);
            base_target_ = {};
            base_recoil_ = {};
            stored_delta_ = {};
            axis_dir_[0] = axis_dir_[1] = 0;
            pending_shot_ = false;
            axis_active_ = false;
            axis_init_[0] = axis_init_[1] = false;
        }
        have_burst_ = true;
        last_burst_id_ = burst->burst_id;
        last_shot_seq_ = burst->shot_seq;
    } else {
        have_burst_ = false;
        reset_burst_axis();
    }

    const float next_p = applied_.pitch + (target_.pitch - applied_.pitch) * alpha;
    const float next_y = applied_.yaw + (target_.yaw - applied_.yaw) * alpha;
    have_prev_ = true;
    last_recoil_ = {cur_x, cur_y};
    return make_step(next_p, next_y);
}

void RecoilController::commit(Angles actual_written, Angles base_without_recoil, float min_pitch, float max_pitch) {
    // Exact port of sub_256A920 (named.c:2513654).
    if (!std::isfinite(actual_written.pitch) || !std::isfinite(actual_written.yaw)
        || !std::isfinite(base_without_recoil.pitch) || !std::isfinite(base_without_recoil.yaw)) return;
    if (!std::isfinite(min_pitch) || !std::isfinite(max_pitch) || min_pitch >= max_pitch
        || min_pitch < -180.0f || max_pitch > 180.0f) {
        min_pitch = -89.0f;
        max_pitch = 89.0f;
    }
    const float base_p = std::clamp(base_without_recoil.pitch, min_pitch, max_pitch);
    const float base_y = normalize_degrees(base_without_recoil.yaw);
    const float new_p = actual_written.pitch - base_p;
    const float new_y = normalize_degrees(actual_written.yaw - base_y);
    if (std::isfinite(new_p) && std::isfinite(new_y)) applied_ = {new_p, new_y};
}

}  // namespace aim
