
// ================================================================================
// Телеграм экосистема:
// - Бот: t.me/imguisource_bot
// - Канал 1: t.me/ImGui_Source_FIXNEY (ImGui Source)
// - Канал 2: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#include "aim_control.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace aim {

bool same_control_settings(Config left, Config right) {
    left.draw_fov = right.draw_fov = false;
    left.draw_target = right.draw_target = false;
    left.fov_rainbow = right.fov_rainbow = false;
    left.target_rainbow = right.target_rainbow = false;
    left.fov_rainbow_sat = right.fov_rainbow_sat = 1.f;
    left.fov_rainbow_val = right.fov_rainbow_val = 1.f;
    left.target_rainbow_sat = right.target_rainbow_sat = 1.f;
    left.target_rainbow_val = right.target_rainbow_val = 1.f;
    left.fov_color = right.fov_color = {};
    left.target_color = right.target_color = {};
    return left == right;
}

bool solve_candidate(const Config& config, const Frame& frame, const Candidate& candidate,
                     TargetSolution& output) {
    if (config.area < 0 || config.area > 2 || !std::isfinite(config.max_distance)
        || config.max_distance < 0 || !std::isfinite(config.min_damage) || config.min_damage < 0 || config.min_damage > 200
        || (config.area == 0 && (!std::isfinite(config.fov_degrees)
            || config.fov_degrees <= 0 || config.fov_degrees > 180))
        || !candidate.id || !candidate.enemy || candidate.health <= 0
        || (config.ignore_invulnerable && (!candidate.invulnerability_known || candidate.invulnerable))
        || (!config.through_smoke && (!candidate.smoke_known || candidate.smoke_blocked))
        || (!config.through_walls && !candidate.visible)
        || (config.min_damage > 0 && (!candidate.damage_known || !std::isfinite(candidate.damage) || candidate.damage < config.min_damage))
        || (config.area == 1 && !candidate.on_screen)) return false;
    esp::Vec3 direction{candidate.point.x-frame.eye.x, candidate.point.y-frame.eye.y,
                        candidate.point.z-frame.eye.z};
    TargetSolution next;
    next.distance = std::sqrt(dot(direction, direction));
    if (!std::isfinite(next.distance) || (config.max_distance > 0 && config.max_distance < 200
        && next.distance > config.max_distance) || !normalize_direction(direction)) return false;
    next.cone = std::acos(std::clamp(dot(frame.pose.rows[2], direction), -1.0f, 1.0f)) * 57.296f;
    if (!std::isfinite(next.cone) || (config.area == 0 && next.cone > config.fov_degrees)) return false;
    SolveFrame solve = frame.pose;
    solve.reference_direction = direction;
    if (solve_angles(solve, frame.pose.rows[2], next.angles) != SolveResult::Solved) return false;
    output = next;
    return true;
}

void Controller::reset() {
    generation_ = selected_ = selected_at_ = pending_ = pending_at_ = last_ms_ = 0;
    have_previous_view_ = false;
    have_previous_config_ = false;
    previous_config_ = {};
    steering_ = {};
    last_firing_ms_ = 0;
    have_firing_ = false;
    fire_buffer_until_ms_ = 0;
    return_origin_valid_ = false;
    returning_ = false;
    return_target_ = 0;
    return_start_ms_ = 0;
    return_origin_ = {};
    return_start_ = {};
}

bool Controller::step_return_camera(const Config& config, const Frame& frame, Decision& decision) {
    if (!config.return_camera || config.mode == 2 || !return_origin_valid_) {
        returning_ = false;
        return_origin_valid_ = false;
        return_target_ = 0;
        return false;
    }
    if (!returning_) {
        returning_ = true;
        return_start_ms_ = frame.now_ms;
        return_start_ = {frame.pose.current.pitch - frame.recoil_applied.pitch,
                         normalize_degrees(frame.pose.current.yaw - frame.recoil_applied.yaw)};
    }
    float t = 1.0f;
    if (frame.now_ms >= return_start_ms_) {
        t = float(frame.now_ms - return_start_ms_) / 80.0f;
        if (t > 1.0f) t = 1.0f;
    }
    const float base_pitch = return_start_.pitch + (return_origin_.pitch - return_start_.pitch) * t;
    const float base_yaw = normalize_degrees(
        return_start_.yaw + normalize_degrees(return_origin_.yaw - return_start_.yaw) * t);
    decision.angles = {std::clamp(base_pitch + frame.recoil_applied.pitch,
                                  frame.pose.minimum_pitch, frame.pose.maximum_pitch),
                       normalize_degrees(base_yaw + frame.recoil_applied.yaw)};
    decision.returning = true;
    previous_view_ = {decision.angles.pitch - frame.recoil_applied.pitch,
                      normalize_degrees(decision.angles.yaw - frame.recoil_applied.yaw)};
    if (t >= 1.0f) {
        returning_ = false;
        return_origin_valid_ = false;
        return_target_ = 0;
    }
    return true;
}

Decision Controller::update(const Config& config, const Frame& frame, float dt) {
    Decision decision;
    if (!config.enabled) { reset(); return decision; }
    if (!config.unavailable_setting.empty()) {
        reset(); decision.state = State::UnavailableSetting; return decision;
    }
    if (!frame.local_alive || !frame.input_active || !frame.generation || !std::isfinite(config.fov_degrees)
        || !std::isfinite(config.max_distance) || !std::isfinite(config.smoothness)
        || !std::isfinite(config.inertia_percent) || config.inertia_percent < 0 || config.inertia_percent > 100
        || !std::isfinite(config.multipoint_percent) || config.multipoint_percent<0 || config.multipoint_percent>100
        || !std::isfinite(config.random_percent) || config.random_percent < 0 || config.random_percent > 100
        || !std::isfinite(config.min_damage) || config.min_damage < 0 || config.min_damage > 200
        || (config.area == 0 && (config.fov_degrees <= 0 || config.fov_degrees > 180)) || config.max_distance < 0
        || config.mode < 0 || config.mode > 2 || config.priority < 0 || config.priority > 2
        || config.area < 0 || config.area > 2 || config.hitbox_mode < 0 || config.hitbox_mode > 3
        || config.point_priority < 0 || config.point_priority > 1
        || config.pause_mode < 0 || config.pause_mode > 2
        || config.hold_mode < 0 || config.hold_mode > 2
        || config.auto_stop.mode < 0 || config.auto_stop.mode > 1
        || !std::isfinite(config.auto_stop.react_ms)
        || config.auto_stop.react_ms < 0 || config.auto_stop.react_ms > 1000) {
        reset(); decision.state = State::InvalidFrame; return decision;
    }
    if (generation_ != frame.generation || frame.now_ms < last_ms_
        || (last_ms_ && frame.now_ms - last_ms_ > 250)
        || !have_previous_config_ || !same_control_settings(previous_config_, config)) reset();
    generation_ = frame.generation;
    last_ms_ = frame.now_ms;
    previous_config_ = config;
    have_previous_config_ = true;
    const Angles manual = have_previous_view_
        ? Angles{normalize_degrees(frame.pose.current.pitch - previous_view_.pitch - frame.recoil_applied.pitch),
                 normalize_degrees(frame.pose.current.yaw - previous_view_.yaw - frame.recoil_applied.yaw)} : Angles{};
    previous_view_ = {frame.pose.current.pitch - frame.recoil_applied.pitch,
                      normalize_degrees(frame.pose.current.yaw - frame.recoil_applied.yaw)};
    have_previous_view_ = true;
    if (frame.fire_known && frame.firing) {
        have_firing_ = true;
        last_firing_ms_ = frame.now_ms;
        if (config.buffer_shot) fire_buffer_until_ms_ = frame.now_ms + 96u;
    }
    // Silent never moves the visible view, so it keeps a target armed at all times: fire / readiness /
    // movement / reaction gates are applied at shot time (AimRuntime::capture), not here. Otherwise the
    // trigger "by aim" never sees a target and Silent depends on own speed (pause) and timers.
    const bool silent = config.mode == 2;
    const uint64_t hold_window_ms = config.hold_mode == 1 ? 48u : (config.hold_mode == 2 ? 96u : 0u);
    const bool held_fire = frame.fire_known && hold_window_ms > 0 && have_firing_ && selected_ != 0
        && frame.now_ms >= last_firing_ms_ && (frame.now_ms - last_firing_ms_) <= hold_window_ms;
    if (!silent && config.on_fire && (!frame.fire_known || (!frame.firing && !held_fire))) {
        selected_ = pending_ = 0; steering_ = {};
        step_return_camera(config, frame, decision);
        decision.state = State::WaitingForFire; return decision;
    }
    if (!silent && config.ready_only && (!frame.weapon_ready_known || !frame.weapon_ready)) {
        const bool keep_buffer = config.buffer_shot && frame.weapon_ready_known
            && frame.now_ms <= fire_buffer_until_ms_ && selected_ != 0;
        if (!keep_buffer) {
            selected_ = pending_ = 0; steering_ = {};
            step_return_camera(config, frame, decision);
            decision.state = State::WaitingForFire; return decision;
        }
    }
    if (config.scoped_only && !frame.scoped) {
        if (config.auto_scope && frame.weapon_has_scope) {
            TargetSolution solved;
            for (const Candidate& candidate : frame.candidates) {
                if (solve_candidate(config, frame, candidate, solved)) {
                    decision.target_detected = true;
                    decision.want_scope = true;
                    break;
                }
            }
        }
        selected_ = pending_ = 0; steering_ = {};
        step_return_camera(config, frame, decision);
        decision.state = State::WaitingForScope; return decision;
    }
    if (!silent && ((config.pause_mode == 1 && (!frame.grounded_known || !frame.grounded))
        || (config.pause_mode == 2 && (!frame.moving_known || frame.moving)))) {
        selected_ = pending_ = 0; steering_ = {};
        step_return_camera(config, frame, decision);
        decision.state = State::NoTarget; return decision;
    }

    struct Selection { const Candidate* candidate = nullptr; Angles angles; float score=0, cone=0; } best, current;
    std::vector<Selection> players;
    auto better_point = [&](const Selection& a, const Selection& b) -> bool {
        if (config.point_priority == 1) {
            if (a.candidate->direct_visible != b.candidate->direct_visible)
                return a.candidate->direct_visible;
        } else if (a.candidate->damage_known && b.candidate->damage_known
                   && std::isfinite(a.candidate->damage) && std::isfinite(b.candidate->damage)
                   && a.candidate->damage != b.candidate->damage) {
            return a.candidate->damage > b.candidate->damage;
        }
        return a.cone < b.cone
            || (a.cone == b.cone && (a.candidate->backtrack_offset < b.candidate->backtrack_offset
                || (a.candidate->backtrack_offset == b.candidate->backtrack_offset
                    && a.candidate->point_id < b.candidate->point_id)));
    };
    for (const Candidate& candidate : frame.candidates) {
        TargetSolution solved;
        if (!solve_candidate(config,frame,candidate,solved)) continue;
        const float score = config.priority == 1 ? solved.distance
                          : config.priority == 2 ? float(candidate.health) : solved.cone;
        Selection selection{&candidate, solved.angles, score,solved.cone};
        const auto player=std::find_if(players.begin(),players.end(),[&](const Selection& item) { return item.candidate->id==candidate.id; });
        // Choose a point within each player first. Multiple colliders must not
        // create target switches, restart reactions or make array order matter.
        if (player==players.end()) players.push_back(selection);
        else if (better_point(selection, *player)) *player=selection;
    }
    for (const auto& selection : players) {
        const auto& candidate=*selection.candidate;
        if (!best.candidate || selection.score<best.score
            || (selection.score==best.score && (selection.cone<best.cone
                || (selection.cone==best.cone && candidate.id<best.candidate->id)))) best=selection;
        if (candidate.id==selected_) current=selection;
    }
    if (!best.candidate) {
        selected_ = pending_ = 0; steering_ = {};
        step_return_camera(config, frame, decision);
        decision.state = State::NoTarget; return decision;
    }
    if (!silent && current.candidate && current.candidate->id != best.candidate->id) {
        if (pending_ != best.candidate->id) { pending_ = best.candidate->id; pending_at_ = frame.now_ms; }
        if (frame.now_ms - pending_at_ < config.switch_ms) best = current;
    } else {
        pending_ = 0;
    }
    if (selected_ != best.candidate->id) {
        selected_ = best.candidate->id;
        selected_at_ = frame.now_ms;
        pending_ = 0;
    }
    decision.target_detected = true;
    decision.want_scope = config.auto_scope && frame.weapon_has_scope && !frame.scoped;
    decision.target = selected_;
    decision.point_id = best.candidate->point_id;
    decision.point = best.candidate->point;
    decision.backtrack_offset = best.candidate->backtrack_offset;
    const uint64_t reaction_seed = (frame.generation << 32) ^ selected_ ^ (uint64_t(config.weapon_id) << 17) ^ selected_at_;
    const uint32_t effective_reaction_ms = config.random_percent > 0.0f
        ? jitter_reaction_percent(config.reaction_ms, config.random_percent, reaction_seed)
        : config.reaction_ms;
    if (!silent && frame.now_ms - selected_at_ < effective_reaction_ms) {
        decision.state = State::Reacting; return decision;
    }
    Angles delta{normalize_degrees(best.angles.pitch - frame.pose.current.pitch),
                 normalize_degrees(best.angles.yaw - frame.pose.current.yaw)};
    float effective_smoothness = config.smoothness;
    if (config.mode != 2 && config.random_percent > 0.0f) {
        // Mirrors Nuar sub_256E480 at sub_256BD00:2515958 (smoothness jitter clamped to [1, 20]).
        const uint64_t smooth_seed = (frame.generation << 32) ^ selected_ ^ (uint64_t(config.weapon_id) << 17) ^ (frame.now_ms / 16u);
        effective_smoothness = std::clamp(config.smoothness * random_factor_percent(config.random_percent, smooth_seed ^ 2ULL), 1.0f, 20.0f);
    }
    const float gain = config.mode == 2 ? 1.0f : smoothing_gain(effective_smoothness, dt);
    if (!std::isfinite(gain)) { decision.state = State::InvalidFrame; return decision; }
    if (config.mode == 1) {
        Angles assisted;
        if (!assisted_manual_delta(manual, delta, gain, assisted)) {
            decision.state = State::Reacting; return decision;
        }
        delta = assisted;
    } else if (config.mode == 0 && config.inertia_percent > 0) {
        Angles inertial;
        if (!inertial_delta(steering_, decision.target, delta, dt, effective_smoothness,
                            config.inertia_percent, 0, config.fov_degrees, inertial)) {
            decision.state = State::InvalidFrame; return decision;
        }
        delta = inertial;
    } else {
        delta.pitch *= gain;
        delta.yaw *= gain;
    }
    decision.angles = {std::clamp(frame.pose.current.pitch + delta.pitch,
                                frame.pose.minimum_pitch, frame.pose.maximum_pitch),
                       normalize_degrees(frame.pose.current.yaw + delta.yaw)};
    if (decision.angles.pitch != frame.pose.current.pitch+delta.pitch) {
        steering_.velocity.pitch = 0;
        steering_.overshoot.pitch = 0;
    }
    decision.silent = config.mode == 2;
    if (!decision.silent) {
        if (config.return_camera) {
            if (!return_origin_valid_) {
                return_origin_valid_ = true;
                return_target_ = decision.target;
                return_origin_ = {frame.pose.current.pitch - frame.recoil_applied.pitch,
                                  normalize_degrees(frame.pose.current.yaw - frame.recoil_applied.yaw)};
            }
            returning_ = false;
        } else {
            return_origin_valid_ = false;
            returning_ = false;
        }
        // Store recoil-free base view so next frame's manual delta (current - previous_view_ - next_recoil)
        // is zero when the player did not move the crosshair, even while Aim and Recoil both steer.
        previous_view_ = {decision.angles.pitch - frame.recoil_applied.pitch,
                          normalize_degrees(decision.angles.yaw - frame.recoil_applied.yaw)};
    }
    const float rem_pitch = best.angles.pitch - decision.angles.pitch;
    const float rem_yaw = normalize_degrees(best.angles.yaw - decision.angles.yaw);
    const float post_err = decision.silent ? 0.0f : std::hypot(rem_pitch, rem_yaw);
    decision.aim_settled = !config.wait_aim || post_err <= 1.25f;
    decision.state = State::Ready;
    return decision;
}

}  // namespace aim
