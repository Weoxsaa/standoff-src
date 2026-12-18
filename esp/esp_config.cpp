
// ================================================================================
// Verified source from @imguisource_bot
// Main chat/ch: @ImGui_Source_FIXNEY (ImGui Source)
// Reserve: @il2cpp_src (shit src 🧨)
// ================================================================================

#include "esp_config.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <sstream>

namespace esp {

static void col(ColorCfg& c, float r, float g, float b, float a = 1.0f) { c.r = r; c.g = g; c.b = b; c.a = a; }

void apply_defaults(VisualsConfig& c) {
    std::memset(&c, 0, sizeof c);
    c.enabled = 1;
    c.only_visible = 0;
    c.include_teammates = 0;
    c.third_person_camera_distance = 1.6f;
    col(c.ally_color, 0.25f, 0.65f, 1.0f);
    c.box = 1; c.box_style = 1; c.box_thickness = 1.5f; c.box_rounding = 0.0f; c.box_padding = 0.0f;
    c.outline = 1; c.box_fill = 0; col(c.box_fill_color, 1, 0, 0, 0.15f);
    col(c.enemy_box_visible_color, 1.0f, 0.2f, 0.2f); col(c.enemy_box_hidden_color, 1.0f, 0.8f, 0.2f);
    c.head_dot_size = 0.0f; c.head_dot_style = 0;   // no menu control exists for it: off (a dot nobody asked for was drawn on every head)
    col(c.enemy_head_dot_visible_color, 1.0f, 0.2f, 0.2f); col(c.enemy_head_dot_hidden_color, 1.0f, 0.8f, 0.2f);
    // colours of the loadout line and the state tags: the menu's defaults (details.cpp)
    col(c.loadout_color, 0.7f, 0.8f, 1.0f); col(c.bomb_color, 1.0f, 0.25f, 0.25f); col(c.armor_indicator_color, 0.35f, 0.65f, 1.0f);
    col(c.scope_indicator_color, 0.3f, 0.85f, 1.0f); col(c.blind_indicator_color, 1.0f, 0.85f, 0.35f); col(c.reload_indicator_color, 0.8f, 0.55f, 1.0f);
    col(c.spawn_protection_indicator_color, 0.4f, 1.0f, 0.65f);
    c.skeleton = 0; c.skeleton_parts = 0; c.skeleton_thickness = 1.5f;
    col(c.enemy_skeleton_visible_color, 0.2f, 1.f, 0.28f);
    col(c.enemy_skeleton_hidden_color, 1.f, 0.1f, 0.1f);
    c.snaplines = 0; c.snapline_thickness = 1.0f; c.snapline_origin = 0; c.snapline_target = 0;
    col(c.enemy_snapline_visible_color, 1.0f, 0.2f, 0.2f, 0.8f); col(c.enemy_snapline_hidden_color, 1.0f, 0.8f, 0.2f, 0.8f);
    c.offscreen_arrows = 1; c.offscreen_arrow_size = 1.0f;
    col(c.enemy_arrow_visible_color, 1.0f, 0.2f, 0.2f); col(c.enemy_arrow_hidden_color, 1.0f, 0.8f, 0.2f);
    c.name = 1; c.distance = 1; c.weapon = 1; c.ping = 0; c.money = 0; c.loadout = 0; c.weapon_display = 1;   // 1: name + ammo (icons are not drawn yet)
    col(c.name_color, 1, 1, 1); col(c.distance_color, 0.45f, 0.65f, 1); col(c.weapon_color, 0.9f, 0.45f, 1);
    col(c.ping_color, 0.3f, 0.9f, 0.5f); col(c.money_color, 0.3f, 0.9f, 0.5f);
    col(c.full_health_color, 0.2f, 1, 0.3f); col(c.low_health_color, 1, 0.2f, 0.1f);
    col(c.health_text_color, 1, 1, 1); col(c.armor_text_color, 0.6f, 0.8f, 1);
    c.health_bar = 1; c.health_bar_position = 1; c.health_bar_text = 1; col(c.health_bar_text_color, 1, 1, 1);
    c.armor_bar = 1; c.armor_bar_position = 1; col(c.armor_bar_color, 0.3f, 0.6f, 1.0f); col(c.armor_bar_text_color, 1, 1, 1);
    c.text_scale = 1.0f; c.text_outline = 1;
    c.distance_fade = 0; c.distance_fade_start = 40.0f; c.distance_fade_end = 120.0f; c.distance_fade_ignore_visible = 1;
    c.hit_tracer = 1; c.hit_tracer_thickness = 1.5f; c.hit_tracer_duration = 1.0f; c.hit_tracer_targets = 7;
    c.hit_tracer_soft_glow_intensity = 50.0f;
    c.hit_tracer_soft_glow_radius = 4.0f;
    c.hit_feedback_duration = 0.8f; c.hit_log_duration = 2.5f; c.hit_log_scale = 1.0f; c.hit_log_entries = 2; c.hit_log_fields = 7;
    c.hit_marker_soft_glow_intensity = c.damage_text_soft_glow_intensity = 50.0f; c.hit_marker_soft_glow_radius = c.damage_text_soft_glow_radius = 4.0f;
    col(c.hit_marker_color, 1, 1, 1); col(c.damage_text_color, 1, 1, 1); col(c.hit_log_color, 0.7f, 1.0f, 0.2f);
    col(c.hit_tracer_color, 1, 1, 1); col(c.hit_tracer_enemy_color, 1.0f, 0.3f, 0.3f); col(c.hit_tracer_ally_color, 0.3f, 0.7f, 1.0f);
    c.bomb_status = 1; c.bomb_status_opacity = 100.0f; c.bomb_status_scale = 1.0f; c.bomb_damage = 1;
    col(c.bomb_status_color, 1.0f, 0.55f, 0.1f); col(c.bomb_defuse_color, 0.3f, 1.0f, 0.4f); col(c.bomb_color, 1.0f, 0.55f, 0.1f);
    c.dropped_weapons = 1; c.dropped_weapon_scale = 1.0f; c.dropped_weapon_max_distance = 30.0f; c.dropped_weapon_display = 0; c.dropped_weapon_categories = 0x7F;
    col(c.dropped_weapon_color, 0.9f, 0.9f, 0.9f); c.dropped_weapon_ammo_gradient = 1;
    col(c.dropped_weapon_ammo_empty_color, 1.0f, 0.2f, 0.2f); col(c.dropped_weapon_ammo_low_color, 1.0f, 0.6f, 0.2f);
    col(c.dropped_weapon_ammo_medium_color, 1.0f, 0.95f, 0.3f); col(c.dropped_weapon_ammo_full_color, 0.4f, 1.0f, 0.4f);
    c.footsteps = 0; c.footstep_targets = 3; c.footstep_duration = 3.0f; c.footstep_radius = 0.55f; c.footstep_max_distance = 100.0f;
    col(c.enemy_footstep_color, 1.0f, 0.15f, 0.15f); col(c.ally_footstep_color, 0.2f, 0.65f, 1.0f);
    c.hitboxes = 0; c.hitbox_targets = 1; c.hitbox_parts = 0; c.hitbox_style = 0;
    c.hitbox_thickness = 1.5f; c.hitbox_only_visible = 0; c.hitbox_max_distance = 100.0f;
    col(c.hitbox_enemy_visible_color, 0.2f, 1.0f, 0.28f); col(c.hitbox_enemy_occluded_color, 1.0f, 0.1f, 0.1f);
    col(c.hitbox_ally_visible_color, 0.2f, 0.65f, 1.0f); col(c.hitbox_ally_occluded_color, 0.2f, 0.35f, 1.0f);
    col(c.hitbox_own_visible_color, 0.65f, 0.35f, 1.0f); col(c.hitbox_own_occluded_color, 0.45f, 0.25f, 0.8f);
    c.grenade_helper = 0; c.grenade_targets = 7; c.grenade_trail = 0; c.grenade_endpoint = 0;
    c.grenade_endpoint_style = 0; c.grenade_endpoint_size = 4.0f; c.grenade_icon = 1; c.grenade_timer = 0;
    c.grenade_offscreen = 0; c.grenade_area_style = 0;
    c.grenade_he_radius = 1; c.grenade_smoke_effect = 1; c.grenade_flame_effect = 1;
    c.grenade_active_smoke = 1; c.grenade_active_flame = 1;
    col(c.grenade_path_color, 0.4f, 0.75f, 1.0f, 1.0f);
    col(c.grenade_endpoint_color, 1.0f, 1.0f, 1.0f, 1.0f);
    col(c.grenade_timer_color, 1.0f, 1.0f, 1.0f, 1.0f);
    col(c.grenade_he_radius_color, 1.0f, 0.25f, 0.2f, 0.6f);
    col(c.grenade_smoke_color, 0.65f, 0.7f, 0.8f, 0.6f);
    col(c.grenade_flame_color, 1.0f, 0.4f, 0.1f, 0.7f);
    c.esp_soft_glow = 0; c.esp_soft_glow_intensity = 50.0f; c.esp_soft_glow_radius = 6.0f;
    c.avatar = 0; col(c.avatar_tint, 1.0f, 1.0f, 1.0f, 1.0f); c.avatar_position = 0; c.avatar_scale = 1.0f; c.avatar_rounding = 44.0f;
    c.background = 0; col(c.background_color, 0.04f, 0.05f, 0.07f, 0.72f);
    c.trails = 0; c.trail_targets = 1; c.trail_style = 0; c.trail_duration = 1.5f; c.trail_width = 0.08f; c.trail_taper = 1; c.trail_only_visible = 0; c.trail_max_distance = 100.0f;
    col(c.trail_own_color, 0.1f, 0.85f, 1.0f); col(c.trail_enemy_color, 1.0f, 0.15f, 0.15f); col(c.trail_ally_color, 0.2f, 0.65f, 1.0f);
    c.trail_soft_glow = 0; c.trail_soft_glow_intensity = 50.0f; c.trail_soft_glow_radius = 6.0f;
    c.jump_circles = 0; col(c.jump_circle_color, 0.6f, 0.4f, 1.0f, 0.4f); c.jump_circle_opacity = 1.0f; c.jump_circle_radius = 1.2f; c.jump_circle_duration = 0.75f; c.jump_circle_width = 0.045f; c.jump_circle_on_landing = 0;
    c.backtrack = 0; c.backtrack_through_walls = 1; c.backtrack_targets = 1; c.backtrack_style = 0; col(c.backtrack_color, 0.6f, 0.4f, 1.0f, 0.4f); c.backtrack_duration = 0.75f; c.backtrack_copies = 4; c.backtrack_skeleton_thickness = 1.5f; c.backtrack_appearance_soft_glow_intensity = 50.0f; c.backtrack_appearance_soft_glow_radius = 6.0f;
    c.afterimage = 0; col(c.afterimage_color, 1.0f, 1.0f, 1.0f); c.afterimage_event = 0; c.afterimage_style = 0; c.afterimage_thickness = 1.5f; c.afterimage_disappearance = 0; c.afterimage_duration = 1.0f; c.afterimage_appearance_soft_glow_intensity = 50.0f; c.afterimage_appearance_soft_glow_radius = 6.0f;
    c.particles = 0; col(c.particles_color, 1.0f, 0.7f, 0.2f); c.particles_event = 0; c.particles_style = 0; c.particles_amount = 48; c.particles_duration = 1.0f;
    c.surface_info = 0; col(c.surface_info_color, 1.0f, 1.0f, 1.0f); c.surface_info_scale = 1.0f; c.surface_info_states = 3; c.surface_info_show_material = 1; c.surface_info_show_thickness = 1;
}

static const CfgMeta* find_meta(const std::string& key) {
    for (unsigned i = 0; i < kVisualsMetaCount; ++i)
        if (key == kVisualsMeta[i].key) return &kVisualsMeta[i];
    return nullptr;
}

int load_config_text(VisualsConfig& c, const std::string& text, std::string* errors) {
    std::istringstream in(text);
    std::string line;
    int applied = 0, ln = 0;
    auto fail = [&](const std::string& m) { if (errors) *errors += "line " + std::to_string(ln) + ": " + m + "\n"; };
    while (std::getline(in, line)) {
        ++ln;
        const size_t hash = line.find('#');
        if (hash != std::string::npos) line.resize(hash);
        const size_t eq = line.find('=');
        if (eq == std::string::npos) { if (line.find_first_not_of(" \t\r") != std::string::npos) fail("expected key=value"); continue; }
        auto trim = [](std::string s) { s.erase(0, s.find_first_not_of(" \t\r")); s.erase(s.find_last_not_of(" \t\r") + 1); return s; };
        const std::string key = trim(line.substr(0, eq)), val = trim(line.substr(eq + 1));
        const CfgMeta* m = find_meta(key);
        if (!m) { fail("unknown key " + key); continue; }
        auto* base = reinterpret_cast<uint8_t*>(&c) + m->offset;
        if (m->size == 16 && m->kind == 4) {
            ColorCfg v{};
            int consumed = 0;
            if (std::sscanf(val.c_str(), "%f,%f,%f,%f%n", &v.r, &v.g, &v.b, &v.a, &consumed) != 4 || size_t(consumed) != val.size() || !std::isfinite(v.r) || !std::isfinite(v.g) || !std::isfinite(v.b) || !std::isfinite(v.a)) { fail("colour needs four finite values"); continue; }
            v.r = std::clamp(v.r, 0.f, 1.f); v.g = std::clamp(v.g, 0.f, 1.f); v.b = std::clamp(v.b, 0.f, 1.f); v.a = std::clamp(v.a, 0.f, 1.f);
            std::memcpy(base, &v, sizeof v);
        } else if (m->size == 16) { fail(key + " has an unknown 16-byte layout, not settable"); continue; }
        else {
            char* end = nullptr;
            double d = std::strtod(val.c_str(), &end);
            if (end == val.c_str() || *end != '\0' || !std::isfinite(d)) { fail("not a finite number: " + val); continue; }
            // The independent renderer supports a fourth bar side (top) in addition to the legacy schema.
            const double hi = key == "visuals.health_bar_position" || key == "visuals.armor_bar_position" ? 3.0 : double(m->hi);
            if (hi > m->lo) d = std::clamp(d, double(m->lo), hi);
            if (m->size == 1) *base = m->kind == 0 ? uint8_t(d != 0.0) : uint8_t(std::clamp(d, 0.0, 255.0));
            else if (m->size == 4 && m->kind == 2) { if (std::abs(d) > std::numeric_limits<float>::max()) { fail("float out of range"); continue; } float f = float(d); std::memcpy(base, &f, 4); }
            else if (m->size == 4) { int32_t i = int32_t(std::clamp(d, double(INT32_MIN), double(INT32_MAX))); std::memcpy(base, &i, 4); }
            else { fail("unsupported field size"); continue; }
        }
        ++applied;
    }
    return applied;
}

std::string dump_config_text(const VisualsConfig& c, const char* const* keys, unsigned n) {
    std::string out;
    char b[160];
    auto one = [&](const CfgMeta& m) {
        const auto* base = reinterpret_cast<const uint8_t*>(&c) + m.offset;
        if (m.size == 16 && m.kind == 4) {
            ColorCfg v; std::memcpy(&v, base, sizeof v);
            std::snprintf(b, sizeof b, "%s=%.4f,%.4f,%.4f,%.4f\n", m.key, v.r, v.g, v.b, v.a);
        } else if (m.size == 16) return;
        else if (m.size == 1) std::snprintf(b, sizeof b, "%s=%d\n", m.key, int(*base));
        else if (m.kind == 2) { float f; std::memcpy(&f, base, 4); std::snprintf(b, sizeof b, "%s=%.6g\n", m.key, double(f)); }
        else { int32_t v; std::memcpy(&v, base, 4); std::snprintf(b, sizeof b, "%s=%d\n", m.key, int(v)); }
        out += b;
    };
    if (keys) { for (unsigned i = 0; i < n; ++i) if (const CfgMeta* m = find_meta(keys[i])) one(*m); }
    else for (unsigned i = 0; i < kVisualsMetaCount; ++i) one(kVisualsMeta[i]);
    return out;
}

}  // namespace esp
