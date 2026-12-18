
// ================================================================================
// Find more on @imguisource_bot | @ImGui_Source_FIXNEY | @il2cpp_src
// ================================================================================

// Pure auto-scope controller modelled after Nuar sub_256F550 / sub_2571214 / sub_25713D4.
// Requests one scope pulse via xws+0x34 and sets predicted scoped state (xws+0x3D) while holding fire
// until boe+0x94 reaches kStateInScope (1), avoiding repeated toggles across frames.
#pragma once
#include <cstdint>

namespace auto_scope {

struct Input {
    uint64_t now_ms = 0;
    uint64_t generation = 0;
    uint32_t tick = 0;
    uint8_t weapon_id = 0;
    bool enabled = false;
    bool alive = false;
    bool input_active = false;
    bool weapon_has_scope = false;
    bool weapon_ready = false;
    bool ammo_available = false;
    bool currently_scoped = false;
    bool target_active = false;
    bool manual_scope_pressed = false;
    bool manual_aim_pressed = false;
};

struct Output {
    bool request_scope = false;
    bool predict_scoped = false;
    bool hold_shot = false;
};

class Controller {
public:
    static constexpr uint64_t kToggleCooldownMs = 250;

    void reset() {
        generation_ = 0;
        weapon_id_ = 0;
        pending_ = false;
        pending_ms_ = 0;
        pending_tick_ = 0;
        last_ms_ = 0;
    }

    Output step(const Input& in) {
        if (!in.enabled || !in.alive || !in.input_active || !in.weapon_has_scope || !in.weapon_id) {
            reset();
            return {};
        }
        if (generation_ != in.generation || weapon_id_ != in.weapon_id || in.now_ms < last_ms_) {
            reset();
        }
        generation_ = in.generation;
        weapon_id_ = in.weapon_id;
        last_ms_ = in.now_ms;

        if (in.currently_scoped) {
            pending_ = false;
            return {};
        }
        if (in.manual_scope_pressed || in.manual_aim_pressed) {
            pending_ = false;
            return {};
        }
        if (!in.target_active) {
            if (pending_ && in.now_ms >= pending_ms_ && (in.now_ms - pending_ms_) >= kToggleCooldownMs) {
                pending_ = false;
            }
            return {};
        }

        Output out;
        out.hold_shot = true;
        if (!in.weapon_ready || !in.ammo_available) {
            if (pending_ && in.now_ms >= pending_ms_ && (in.now_ms - pending_ms_) >= kToggleCooldownMs) {
                pending_ = false;
            }
            return out;
        }
        const bool cooldown_expired = !pending_
            || (in.now_ms >= pending_ms_ && (in.now_ms - pending_ms_) >= kToggleCooldownMs && in.tick != pending_tick_);
        if (cooldown_expired) {
            pending_ = true;
            pending_ms_ = in.now_ms;
            pending_tick_ = in.tick;
            out.request_scope = true;
            out.predict_scoped = true;
        } else {
            out.predict_scoped = true;
        }
        return out;
    }

private:
    uint64_t generation_ = 0;
    uint8_t weapon_id_ = 0;
    bool pending_ = false;
    uint64_t pending_ms_ = 0;
    uint32_t pending_tick_ = 0;
    uint64_t last_ms_ = 0;
};

}  // namespace auto_scope
