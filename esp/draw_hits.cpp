
// ================================================================================
// Bot: @imguisource_bot
// Channel #1: @ImGui_Source_FIXNEY | ImGui Source
// Channel #2: @il2cpp_src | shit src 🧨
// ================================================================================

// Hit feedback: world-projected hit marker, stacked centered damage text, and segmented hit log matching Nuar 0x2680F90 / 0x2683040.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "draw_common.h"

namespace esp {

namespace {

float age_s(const DrawCtx& c, const HitEntry& h) { return c.now_ms >= h.t_ms ? float(c.now_ms - h.t_ms) / 1000.0f : 0.0f; }

float fade(float age, float life) {
    if (!(life > 0.0f) || !std::isfinite(age) || age < 0.0f || age >= life) return 0.0f;
    const float u = age / life;
    return u < 0.2f ? 1.0f : 1.0f - (u - 0.2f) / 0.8f;
}

void marker(const DrawCtx& c, const HitEntry& h, float a) {
    const VisualsConfig& cfg = c.cfg;
    const ImVec2 mid = h.on_screen ? c.map(h.screen.x, h.screen.y) : ImVec2{c.display.x * 0.5f, c.display.y * 0.5f};
    // Nuar sub_2680F90: arm = 7.0 * ui_scale (slightly larger on headshots), inner cutout = 0.25 * arm, thickness = 2.0 * ui_scale.
    const float arm = 7.0f * c.ui_scale * (h.head ? 1.25f : 1.0f);
    const float inner = arm * 0.25f;
    const float th = 2.0f * c.ui_scale * (h.head ? 1.15f : 1.0f);
    const ColorCfg& cc = cfg.hit_marker_color;
    const ImU32 col = to_u32(cc.r, cc.g, cc.b, cc.a * a);
    const float k = cfg.hit_marker_soft_glow ? std::clamp(cfg.hit_marker_soft_glow_intensity / 100.0f, 0.0f, 1.0f) : 0.0f;
    const float r = std::max(cfg.hit_marker_soft_glow_radius, 1.0f);
    for (const ImVec2 d : {ImVec2{-1, -1}, ImVec2{1, -1}, ImVec2{1, 1}, ImVec2{-1, 1}}) {
        const ImVec2 p0{mid.x + d.x * inner, mid.y + d.y * inner}, p1{mid.x + d.x * arm, mid.y + d.y * arm};
        if (k > 0.0f) for (int i = 3; i >= 1; --i) c.dl->AddLine(p0, p1, col_mul_alpha(col, k * 0.25f / float(i)), th + r * float(i) * 0.4f);
        c.dl->AddLine(p0, p1, col, th);
    }
}

void damage_text(const DrawCtx& c, const HitEntry& h, float a, int stack_idx) {
    if (!h.on_screen) return;
    const VisualsConfig& cfg = c.cfg;
    char buf[16];
    std::snprintf(buf, sizeof buf, "-%d", h.damage);
    const float scale = cfg.text_scale * (h.head ? 1.25f : 1.05f);
    const ImVec2 base = c.map(h.screen.x, h.screen.y);
    const ImVec2 sz = text_size(c, buf, scale);
    const float arm = 7.0f * c.ui_scale * (h.head ? 1.25f : 1.0f);
    // Nuar sub_2680F90: centered horizontally at hit_x, stacked upward above marker by font_h * 0.55 per simultaneous hit.
    const ImVec2 pos{base.x - sz.x * 0.5f, base.y - arm - sz.y - (sz.y * 0.55f) * float(stack_idx)};
    const ColorCfg& cc = cfg.damage_text_color;
    const ImU32 col = to_u32(cc.r, cc.g, cc.b, cc.a * a);
    if (cfg.damage_text_soft_glow) {
        const float k = std::clamp(cfg.damage_text_soft_glow_intensity / 100.0f, 0.0f, 1.0f);
        const float r = std::clamp(cfg.damage_text_soft_glow_radius * 0.15f, 0.5f, 4.0f);
        for (const ImVec2 d : {ImVec2{-r, 0}, ImVec2{r, 0}, ImVec2{0, -r}, ImVec2{0, r}}) draw_text(c, {pos.x + d.x, pos.y + d.y}, col_mul_alpha(col, k * 0.35f), buf, scale, true);
    }
    draw_text(c, pos, col, buf, scale, cfg.text_outline != 0);
}

void log(const DrawCtx& c) {
    const VisualsConfig& cfg = c.cfg;
    const float life = cfg.hit_log_duration;
    const int fields = cfg.hit_log_fields & 7;
    const int limit = std::clamp(cfg.hit_log_entries, 1, 6);
    if (!(life > 0.0f) || fields == 0) return;
    std::vector<const HitEntry*> shown;
    for (auto it = c.snap.hits.rbegin(); it != c.snap.hits.rend() && int(shown.size()) < limit; ++it)
        if (age_s(c, *it) < life) shown.push_back(&*it);
    if (shown.empty()) return;

    const float scale = cfg.text_scale * std::clamp(cfg.hit_log_scale, 0.5f, 2.0f);
    const float pad_x = std::max(8.0f * c.ui_scale, 4.0f);
    const float pad_y = std::max(4.0f * c.ui_scale, 2.0f);
    const float x = c.display.x * 0.02f * std::max(c.ui_scale, 0.1f);
    float y = c.display.y * 0.42f;
    const ColorCfg& cc = cfg.hit_log_color;

    for (auto it = shown.rbegin(); it != shown.rend(); ++it) {
        const HitEntry& h = **it;
        const float a = std::clamp((life - age_s(c, h)) / (life * 0.3f), 0.0f, 1.0f);
        // Nuar sub_2683040 multi-segment card formatting: "Hit [victim] in [part]: -[dmg] [| hp HP]"
        std::vector<std::pair<std::string, bool>> segs;
        bool has_prefix = false;
        if ((fields & 1) && !h.name.empty()) {
            segs.push_back({"Hit ", false});
            segs.push_back({h.name, true});
            has_prefix = true;
        }
        if ((fields & 2) && !h.part.empty()) {
            segs.push_back({has_prefix ? " in " : "Hit ", false});
            segs.push_back({h.part, true});
            has_prefix = true;
        }
        if (fields & 4) {
            if (has_prefix) segs.push_back({": ", false});
            else segs.push_back({"Hit ", false});
            segs.push_back({"-" + std::to_string(h.damage), true});
            if (h.hp_after >= 0) {
                segs.push_back({" | ", false});
                segs.push_back({std::to_string(h.hp_after) + " HP", h.hp_after == 0});
            }
        }
        if (segs.empty()) segs.push_back({"Hit", true});

        float total_w = 0.0f, line_h = 0.0f;
        for (const auto& sg : segs) {
            const ImVec2 ssz = text_size(c, sg.first.c_str(), scale);
            total_w += ssz.x;
            line_h = std::max(line_h, ssz.y);
        }
        const float box_h = line_h + pad_y * 2.0f;
        const float rad = std::max(box_h * 0.18f, 2.0f);
        const ImVec2 tl{x, y}, br{x + total_w + pad_x * 2.0f, y + box_h};
        const ImU32 accent = to_u32(cc.r, cc.g, cc.b, cc.a * a);
        const ImU32 muted = to_u32(0.88f, 0.90f, 0.94f, cc.a * a);
        const ImU32 bg = IM_COL32(8, 10, 14, int(175.0f * a));
        c.dl->AddRectFilled(tl, br, bg, rad);
        c.dl->AddRect(tl, br, col_mul_alpha(accent, 0.45f), rad, 0, std::max(1.0f * c.ui_scale, 1.0f));
        float cx = x + pad_x;
        const float cy = y + pad_y;
        for (const auto& sg : segs) {
            draw_text(c, {cx, cy}, sg.second ? accent : muted, sg.first.c_str(), scale, cfg.text_outline != 0);
            cx += text_size(c, sg.first.c_str(), scale).x;
        }
        y += box_h + 3.0f * c.ui_scale;
    }
}

}  // namespace

void draw_hits(const DrawCtx& c) {
    const VisualsConfig& cfg = c.cfg;
    if (c.snap.hits.empty()) return;
    if (cfg.hit_marker || cfg.damage_text) {
        int stack_idx = 0;
        for (auto it = c.snap.hits.rbegin(); it != c.snap.hits.rend(); ++it) {
            const HitEntry& h = *it;
            const float age = age_s(c, h), a = fade(age, cfg.hit_feedback_duration);
            if (a <= 0.0f) continue;
            if (cfg.hit_marker) marker(c, h, a);
            if (cfg.damage_text) {
                damage_text(c, h, a, stack_idx);
                if (h.on_screen) ++stack_idx;
            }
        }
    }
    if (cfg.hit_log) log(c);
}

}  // namespace esp
