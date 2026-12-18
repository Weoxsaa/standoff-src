
// ================================================================================
// Bot: @imguisource_bot
// Channel #1: @ImGui_Source_FIXNEY | ImGui Source
// Channel #2: @il2cpp_src | shit src 🧨
// ================================================================================

#include "renderer.h"

#include "draw_common.h"

namespace esp {

int render(ImDrawList* dl, ImVec2 display, uint64_t now_ms, const VisualsConfig& cfg, const SnapshotBuffer& buf) {
    const auto snap = buf.latest();
    const bool any_enabled = cfg.enabled || cfg.hit_marker || cfg.damage_text || cfg.hit_log || cfg.afterimage || cfg.particles || cfg.backtrack || cfg.trails || cfg.jump_circles;
    if (!dl || !snap || !any_enabled || !finite_f(display.x) || !finite_f(display.y) || !(display.x > 0.0f) || !(display.y > 0.0f)) return 0;
    if (!snapshot_usable(*snap, now_ms)) return 0;
    const float sx = display.x / snap->screen.x, sy = display.y / snap->screen.y;
    if (!finite_f(sx) || !finite_f(sy) || sx <= 0.f || sy <= 0.f) return 0;
    DrawCtx c{dl, cfg, *snap, display, sx, sy, 1.0f, now_ms};
    int drawn = 0;
    if (cfg.enabled) {
        draw_tracers(c);
        draw_footsteps(c);
        draw_trails(c);
        draw_jump_circles(c);
        draw_ghosts(c);
        draw_grenades(c);
        drawn = draw_players(c);
        draw_dropped(c);
        draw_bomb(c);
    } else if (cfg.afterimage || cfg.backtrack || cfg.trails || cfg.jump_circles) {
        draw_trails(c);
        draw_jump_circles(c);
        draw_ghosts(c);
    }
    draw_hit_particles(c);
    draw_hits(c);   // on top; hit feedback has its own toggles and works with the ESP master switch off
    return drawn;
}

}  // namespace esp
