
// ================================================================================
// Telegram community:
// Bot: @imguisource_bot
// ImGui Source: @ImGui_Source_FIXNEY
// shit src 🧨: @il2cpp_src
// ================================================================================

#pragma once
#include <cstdint>

#include "color.h"
#include "imgui.h"
#include "snapshot.h"
#include "visuals_config.gen.h"

namespace esp {

struct DrawCtx {
    ImDrawList* dl;
    const VisualsConfig& cfg;
    const WorldSnapshot& snap;
    ImVec2 display;         // current display size in pixels
    float sx, sy;           // snapshot pixel space -> display (display / snapshot.screen)
    float ui_scale = 1.0f;  // Nuar derives this from the layout struct built by 0x269370C; not established, so 1.0
    uint64_t now_ms;
    ImVec2 map(float x, float y) const { return {x * sx, y * sy}; }
};

// Text with the payload's "text_outline" look: a 1 px black outline in 4 directions, then the text.
void draw_text(const DrawCtx& c, ImVec2 pos, ImU32 col, const char* text, float scale, bool centered_x);
ImVec2 text_size(const DrawCtx& c, const char* text, float scale);

void draw_tracers(const DrawCtx& c);   // restored from payload 0x267EE38
void draw_hits(const DrawCtx& c);      // hit marker, damage text, hit log (own implementation, see the file header)
int draw_players(const DrawCtx& c);   // count of records that emit geometry
void draw_dropped(const DrawCtx& c);   // behaviour-level restoration of 0x2694618
void draw_bomb(const DrawCtx& c);      // behaviour-level restoration of 0x2694C70
void draw_grenades(const DrawCtx& c);  // restored from payload 0x267F89C / 0x2696294
void draw_footsteps(const DrawCtx& c); // restored from payload 0x267F22C
void draw_trails(const DrawCtx& c);    // Nuar 0x260D2C0 player trails
void draw_jump_circles(const DrawCtx& c); // Nuar 0x26130F8 landing/jump circles
void draw_ghosts(const DrawCtx& c);    // Nuar 0x268408C backtrack history & 0x2683500 hit afterimage
void draw_hit_particles(const DrawCtx& c); // Nuar 0x25E88F4 hit/kill particles

}  // namespace esp
