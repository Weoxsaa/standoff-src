
// ================================================================================
// [METADATA]
// BOT=https://t.me/imguisource_bot
// MAIN_CHANNEL=https://t.me/ImGui_Source_FIXNEY
// EXTRA_CHANNEL=https://t.me/il2cpp_src
// ================================================================================

#pragma once
#include <cstdint>

#include "imgui.h"
#include "snapshot.h"
#include "visuals_config.gen.h"

namespace esp {

// Draws the latest snapshot onto the background draw list. Call on the render thread between NewFrame() and Render().
// Order follows Nuar's dispatcher (payload 0x263A9C0): tracers, players, dropped weapons, bomb. Passes of the payload that are not
// restored (afterimage, backtrack, footsteps, grenades, penetration indicator, chams) are absent. Hit marker / damage text / hit log (draw_hits.cpp) are an
// own implementation drawn last.
// Returns the number of records that emitted geometry, not the number of candidates in the snapshot.
int render(ImDrawList* dl, ImVec2 display, uint64_t now_ms, const VisualsConfig& cfg, const SnapshotBuffer& buf);

}  // namespace esp
