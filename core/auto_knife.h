
// ================================================================================
// Get latest sources from @imguisource_bot
// Join ImGui Source: t.me/ImGui_Source_FIXNEY
// Join shit src 🧨: t.me/il2cpp_src
// ================================================================================

// Pure host-testable Auto Knife logic (modelled after Nuar sub_258A0F4 / sub_26CBA88 / sub_26CC19C).
#pragma once

#include <cstdint>

namespace auto_knife {

struct Config {
    bool enabled = false;
    float delay_ms = 0.0f;   // Clamped to [0, 250] ms per Nuar sub_258A0F4
    bool operator==(const Config&) const = default;
};

struct Target {
    uint64_t full_id = 0;
    uintptr_t pawn = 0;
    uintptr_t collider = 0;
    bool current = false;
    bool enemy = false;
    bool alive = false;
    bool protection_known = false;
    bool protected_now = true;
    bool wall_blocked = true;
};

struct Frame {
    uint64_t now_ms = 0;
    uint64_t epoch = 0;
    uint64_t local_id = 0;
    uint32_t tick = 0;
    uint8_t weapon = 0;
    bool alive = false;
    bool input_active = false;
    bool is_knife = false;
    bool weapon_ready = false;
    bool predicting = false;
    Target target;
};

enum class Status { Disabled, NoKnife, NoTarget, Reacting, Ready, Invalid };

struct Decision {
    Status status = Status::Disabled;
    Target target;
    bool attack = false;
};

class Controller {
public:
    Decision update(const Config& config, const Frame& frame);
    void reset();

private:
    Config previous_{};
    bool have_config_ = false;
    bool selected_ = false;
    uint64_t epoch_ = 0;
    uint64_t local_ = 0;
    uint64_t target_ = 0;
    uintptr_t pawn_ = 0;
    uintptr_t collider_ = 0;
    uint8_t weapon_ = 0;
    uint64_t start_ms_ = 0;
    uint64_t last_ms_ = 0;
};

}  // namespace auto_knife
