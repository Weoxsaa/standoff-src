
// ================================================================================
// [METADATA]
// BOT=https://t.me/imguisource_bot
// MAIN_CHANNEL=https://t.me/ImGui_Source_FIXNEY
// EXTRA_CHANNEL=https://t.me/il2cpp_src
// ================================================================================

// Movement features (air strafe, auto jump, edge jump, fast stop) restored from Nuar: hooks bni.baqa and bni.oaow, see core/movement.h and docs/NUAR_MOVEMENT.md.
#pragma once
#include <cstdint>

#include "../core/movement.h"

namespace game {

bool install_movement(uintptr_t unity_base);
void publish_movement(const movement::Settings& settings);
// Called after a movement hook edited the local xws command (move / jump / crouch bytes).
void set_command_edit_callback(void (*cb)(uintptr_t command));
void publish_auto_stop(const movement::AutoStopConfig& config);
// Called after the local player's command is built (hooked kjn.bvdw): the movement hooks act only on that exact command object.
void movement_observe_command(uintptr_t command);
// Tracks NetCode prediction replay depth so movement hooks skip historical re-simulations.
void movement_enter_prediction();
void movement_leave_prediction();
// Updated by AimRuntime and TriggerUnity/TriggerRuntime to drive auto.stop (Nuar sub_25559D0).
void movement_report_aim(uint64_t now_ms, bool has_target, bool firing, bool weapon_ready);
void movement_report_trigger(uint64_t now_ms, bool has_target, bool shot_fired, bool weapon_ready);

struct MovementStats {
    uint32_t air_calls = 0, air_applied = 0, jump_calls = 0, jump_applied = 0;
    uint32_t edge_applied = 0, fast_stop_applied = 0, auto_stop_applied = 0;
};
MovementStats movement_stats();

}  // namespace game
