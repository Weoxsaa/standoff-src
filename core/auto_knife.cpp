
// ================================================================================
// Original upload at: @imguisource_bot
// Channels: @ImGui_Source_FIXNEY (ImGui Source), @il2cpp_src (shit src 🧨)
// ================================================================================

#include "auto_knife.h"

#include <algorithm>
#include <cmath>

namespace auto_knife {

void Controller::reset() {
    selected_ = false;
    epoch_ = local_ = target_ = start_ms_ = last_ms_ = 0;
    pawn_ = collider_ = 0;
    weapon_ = 0;
}

Decision Controller::update(const Config& config, const Frame& frame) {
    Decision d;
    if (!have_config_ || !(previous_ == config)) {
        reset();
        previous_ = config;
        have_config_ = true;
    }
    if (!config.enabled) {
        reset();
        return d;
    }
    if (!std::isfinite(config.delay_ms) || !frame.epoch || !frame.local_id || !frame.alive
        || !frame.input_active || frame.predicting || (selected_ && frame.now_ms < last_ms_)) {
        reset();
        d.status = Status::Invalid;
        return d;
    }
    if (!frame.is_knife || !frame.weapon) {
        reset();
        d.status = Status::NoKnife;
        return d;
    }
    if (!frame.weapon_ready) {
        reset();
        d.status = Status::NoTarget;
        return d;
    }
    const Target& t = frame.target;
    const bool valid_target = t.full_id != 0 && t.full_id != frame.local_id && t.pawn != 0
        && t.current && t.enemy && t.alive && t.protection_known && !t.protected_now && !t.wall_blocked;
    if (!valid_target) {
        reset();
        d.status = Status::NoTarget;
        return d;
    }
    if (!selected_ || epoch_ != frame.epoch || local_ != frame.local_id
        || target_ != t.full_id || pawn_ != t.pawn || collider_ != t.collider || weapon_ != frame.weapon) {
        selected_ = true;
        epoch_ = frame.epoch;
        local_ = frame.local_id;
        target_ = t.full_id;
        pawn_ = t.pawn;
        collider_ = t.collider;
        weapon_ = frame.weapon;
        start_ms_ = frame.now_ms;
    }
    last_ms_ = frame.now_ms;
    d.target = t;
    // Nuar sub_258A0F4 lines 2539378..2539388: delay clamped to [0, 250] ms, rounded as float + 0.5f.
    const float clamped = std::clamp(config.delay_ms, 0.0f, 250.0f);
    const uint64_t required_ms = static_cast<uint64_t>(clamped + 0.5f);
    if ((frame.now_ms - start_ms_) < required_ms) {
        d.status = Status::Reacting;
        return d;
    }
    d.status = Status::Ready;
    d.attack = true;
    return d;
}

}  // namespace auto_knife
