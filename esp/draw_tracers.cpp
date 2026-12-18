
// ================================================================================
// t.me/imguisource_bot | t.me/ImGui_Source_FIXNEY (ImGui Source) | t.me/il2cpp_src (shit src 🧨)
// ================================================================================

// Hit tracers. Restored from payload RVA 0x267EE38 (sub_267EE38):
//  * entries are 24 bytes: segment end points in snapshot pixels, an age factor, and a bit-mask `kind`;
//  * an entry is drawn only if (hit_tracer_targets & kind) != 0;
//  * the segment is scaled snapshot->display and clipped to the display rectangle (Liang-Barsky); a segment fully outside is dropped;
//  * colour: kind == 4 -> hit_tracer_ally_color, kind == 2 -> hit_tracer_enemy_color, otherwise hit_tracer_color;
//    alpha = colour.a * clamp(age_factor, 0, 1) (non-finite -> 0); thickness = hit_tracer_thickness * ui_scale;
//  * optional soft glow (hit_tracer_soft_glow): in the payload a separate bloom pass (0x262A168); here approximated by wider translucent strokes.
#include <algorithm>
#include <cmath>

#include "draw_common.h"

namespace esp {

// Liang-Barsky. Returns false if the segment misses [0,w]x[0,h].
static bool clip_segment(float w, float h, ImVec2& a, ImVec2& b) {
    float t0 = 0.0f, t1 = 1.0f;
    const float dx = b.x - a.x, dy = b.y - a.y;
    const float p[4] = {-dx, dx, -dy, dy};
    const float q[4] = {a.x, w - a.x, a.y, h - a.y};
    for (int i = 0; i < 4; ++i) {
        if (p[i] == 0.0f) { if (q[i] < 0.0f) return false; continue; }
        const float r = q[i] / p[i];
        if (p[i] < 0.0f) { if (r > t1) return false; t0 = std::max(t0, r); }
        else { if (r < t0) return false; t1 = std::min(t1, r); }
    }
    const ImVec2 na{a.x + dx * t0, a.y + dy * t0}, nb{a.x + dx * t1, a.y + dy * t1};
    a = na; b = nb;
    return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(b.x) && std::isfinite(b.y);
}

void draw_tracers(const DrawCtx& c) {
    const VisualsConfig& cfg = c.cfg;
    if (!cfg.hit_tracer) return;
    const float thickness = cfg.hit_tracer_thickness * c.ui_scale;
    for (const TracerEntry& t : c.snap.tracers) {
        if ((uint32_t(cfg.hit_tracer_targets) & t.kind) == 0) continue;
        ImVec2 a = c.map(t.a.x, t.a.y), b = c.map(t.b.x, t.b.y);
        if (!clip_segment(c.display.x, c.display.y, a, b)) continue;
        const ColorCfg& cc = t.kind == 4 ? cfg.hit_tracer_ally_color : t.kind == 2 ? cfg.hit_tracer_enemy_color : cfg.hit_tracer_color;
        float fade = t.alpha;
        if (!std::isfinite(fade) || fade < 0.0f) fade = 0.0f;
        fade = std::min(fade, 1.0f);
        const ImU32 col = to_u32(cc.r, cc.g, cc.b, cc.a * fade);
        if (cfg.hit_tracer_soft_glow) {
            const float k = std::clamp(cfg.hit_tracer_soft_glow_intensity / 100.0f, 0.0f, 1.0f);
            const float r = std::max(cfg.hit_tracer_soft_glow_radius, 1.0f);
            for (int i = 3; i >= 1; --i) c.dl->AddLine(a, b, col_mul_alpha(col, k * 0.25f / float(i)), thickness + r * float(i) * 0.6f);
        }
        c.dl->AddLine(a, b, col, thickness);
    }
}

}  // namespace esp
