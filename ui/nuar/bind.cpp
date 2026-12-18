
// ================================================================================
// Скачано через бота @imguisource_bot
// Каналы проекта:
// -> ImGui Source: t.me/ImGui_Source_FIXNEY
// -> shit src 🧨: t.me/il2cpp_src
// ================================================================================

#include "bind.h"

#include <cstring>
#include <algorithm>
#include <cmath>
#include <string>

#include "../../core/hit_sound.h"

namespace nuar {

namespace {

enum class K { Bool, MaskBit, Float, Int, Color, BoxStyle, Swap12, BarSide, HitSound };
struct Bind { const char* store_key; const char* schema_key; K kind; uint32_t mask = 0; };

constexpr Bind kBinds[] = {
    {"cam.third", "visuals.third_person", K::Bool},
    {"cam.third.knife", "visuals.third_person_knife_first_person", K::Bool},
    {"cam.third.dist", "visuals.third_person_camera_distance", K::Float},
    {"cam.third.side", "visuals.third_person_shoulder_offset", K::Float},
    {"vis.esp", "visuals.enabled", K::Bool},
    {"vis.allies", "visuals.include_teammates", K::Bool},
    {"vis.allies.color", "visuals.ally_color", K::Color},
    {"vis.box", "visuals.box", K::Bool},
    {"vis.box.type", "visuals.box_style", K::BoxStyle},
    {"vis.box.thickness", "visuals.box_thickness", K::Float},
    {"vis.box.padding", "visuals.box_padding", K::Float},
    {"vis.box.rounding", "visuals.box_rounding", K::Float},
    {"vis.box.color.visible", "visuals.enemy_box_visible_color", K::Color},
    {"vis.box.color.hidden", "visuals.enemy_box_hidden_color", K::Color},
    {"vis.box.fill", "visuals.box_fill", K::Bool},
    {"vis.box.fill.color", "visuals.box_fill_color", K::Color},
    {"vis.skeleton", "visuals.skeleton", K::Bool},
    {"vis.skeleton.parts", "visuals.skeleton_parts", K::Int},
    {"vis.skeleton.thickness", "visuals.skeleton_thickness", K::Float},
    {"vis.skeleton.joints", "visuals.skeleton_joints", K::Bool},
    {"vis.skeleton.color.visible", "visuals.enemy_skeleton_visible_color", K::Color},
    {"vis.skeleton.color.hidden", "visuals.enemy_skeleton_hidden_color", K::Color},
    {"vis.head_dot.size", "visuals.head_dot_size", K::Float},
    {"vis.head_dot.style", "visuals.head_dot_style", K::Int},
    {"vis.head_dot.color.visible", "visuals.enemy_head_dot_visible_color", K::Color},
    {"vis.head_dot.color.hidden", "visuals.enemy_head_dot_hidden_color", K::Color},
    {"vis.hitboxes", "visuals.hitboxes", K::Bool},
    {"vis.hb.enemy", "visuals.hitbox_targets", K::MaskBit, 1u},
    {"vis.hb.ally", "visuals.hitbox_targets", K::MaskBit, 2u},
    {"vis.hb.self", "visuals.hitbox_targets", K::MaskBit, 4u},
    {"vis.hb.enemy.c1", "visuals.hitbox_enemy_visible_color", K::Color},
    {"vis.hb.enemy.c2", "visuals.hitbox_enemy_occluded_color", K::Color},
    {"vis.hb.ally.c1", "visuals.hitbox_ally_visible_color", K::Color},
    {"vis.hb.ally.c2", "visuals.hitbox_ally_occluded_color", K::Color},
    {"vis.hb.self.c1", "visuals.hitbox_own_visible_color", K::Color},
    {"vis.hb.self.c2", "visuals.hitbox_own_occluded_color", K::Color},
    {"vis.hb.visible", "visuals.hitbox_only_visible", K::Bool},
    {"vis.hb.range", "visuals.hitbox_max_distance", K::Float},
    {"vis.hb.parts", "visuals.hitbox_parts", K::Int},
    {"vis.hb.type", "visuals.hitbox_style", K::Int},
    {"vis.hb.thickness", "visuals.hitbox_thickness", K::Float},
    {"vis.outline", "visuals.outline", K::Bool},
    {"vis.text_outline", "visuals.text_outline", K::Bool},
    {"vis.scale", "visuals.text_scale", K::Float},
    {"vis.fade_dist", "visuals.distance_fade", K::Bool},
    {"vis.fade_death", "visuals.death_fade", K::Bool},
    {"vis.fade_death.time", "visuals.death_fade_duration", K::Float},
    {"vis.name", "visuals.name", K::Bool},
    {"vis.name.color", "visuals.name_color", K::Color},
    {"vis.distance", "visuals.distance", K::Bool},
    {"vis.distance.color", "visuals.distance_color", K::Color},
    {"vis.ping", "visuals.ping", K::Bool},
    {"vis.ping.color", "visuals.ping_color", K::Color},
    {"vis.money", "visuals.money", K::Bool},
    {"vis.money.color", "visuals.money_color", K::Color},
    {"vis.weapon", "visuals.weapon", K::Bool},
    {"vis.weapon.color", "visuals.weapon_color", K::Color},
    {"vis.weapon.show", "visuals.weapon_display", K::Int},
    {"vis.weapon.side", "visuals.player_esp_placements.weapon_ammo", K::Int},
    {"vis.loadout", "visuals.loadout", K::Bool},
    {"vis.loadout.color", "visuals.loadout_color", K::Color},
    {"vis.loadout.show", "visuals.loadout_display", K::Int},
    {"vis.loadout.side", "visuals.player_esp_placements.loadout", K::Int},
    {"vis.name.side", "visuals.player_esp_placements.name_avatar", K::Int},
    {"vis.distance.side", "visuals.player_esp_placements.telemetry", K::Int},
    {"vis.money.side", "visuals.player_esp_placements.money", K::Int},
    {"vis.health_text.side", "visuals.player_esp_placements.health_text", K::Int},
    {"vis.armor_text.side", "visuals.player_esp_placements.armor_text", K::Int},
    {"vis.st_bomb", "visuals.bomb", K::Bool},
    {"vis.st_bomb.color", "visuals.bomb_color", K::Color},
    {"vis.st_bomb.side", "visuals.player_esp_placements.bomb", K::Int},
    {"vis.st_armor", "visuals.armor_indicator", K::Bool},
    {"vis.st_armor.color", "visuals.armor_indicator_color", K::Color},
    {"vis.st_scope", "visuals.scope_indicator", K::Bool},
    {"vis.st_scope.color", "visuals.scope_indicator_color", K::Color},
    {"vis.st_blind", "visuals.blind_indicator", K::Bool},
    {"vis.st_blind.color", "visuals.blind_indicator_color", K::Color},
    {"vis.st_reload", "visuals.reload_indicator", K::Bool},
    {"vis.st_reload.color", "visuals.reload_indicator_color", K::Color},
    {"vis.st_spawn", "visuals.spawn_protection_indicator", K::Bool},
    {"vis.st_spawn.color", "visuals.spawn_protection_indicator_color", K::Color},
    {"vis.health", "visuals.health_bar", K::Bool},
    {"vis.health.pos", "visuals.health_bar_position", K::BarSide},
    {"vis.health.color_full", "visuals.full_health_color", K::Color},
    {"vis.health.color_low", "visuals.low_health_color", K::Color},
    {"vis.health.num", "visuals.health_bar_text", K::Bool},
    {"vis.health.num.color", "visuals.health_bar_text_color", K::Color},
    {"vis.armor", "visuals.armor_bar", K::Bool},
    {"vis.armor.pos", "visuals.armor_bar_position", K::BarSide},
    {"vis.armor.color", "visuals.armor_bar_color", K::Color},
    {"vis.armor.num", "visuals.armor_bar_text", K::Bool},
    {"vis.armor.num.color", "visuals.armor_bar_text_color", K::Color},
    {"vis.health_text", "visuals.health_text", K::Bool},
    {"vis.health_text.color", "visuals.health_text_color", K::Color},
    {"vis.armor_text", "visuals.armor_text", K::Bool},
    {"vis.armor_text.color", "visuals.armor_text_color", K::Color},
    {"vis.lines", "visuals.snaplines", K::Bool},
    {"vis.lines.origin", "visuals.snapline_origin", K::Swap12},
    {"vis.lines.target", "visuals.snapline_target", K::Swap12},
    {"vis.lines.thickness", "visuals.snapline_thickness", K::Float},
    {"vis.lines.color.visible", "visuals.enemy_snapline_visible_color", K::Color},
    {"vis.lines.color.hidden", "visuals.enemy_snapline_hidden_color", K::Color},
    {"vis.arrows", "visuals.offscreen_arrows", K::Bool},
    {"vis.arrows.size", "visuals.offscreen_arrow_size", K::Float},
    {"vis.arrows.color.visible", "visuals.enemy_arrow_visible_color", K::Color},
    {"vis.arrows.color.hidden", "visuals.enemy_arrow_hidden_color", K::Color},
    {"wld.dropped", "visuals.dropped_weapons", K::Bool},
    {"wld.dr.color", "visuals.dropped_weapon_color", K::Color},
    {"wld.dr.scale", "visuals.dropped_weapon_scale", K::Float},
    {"wld.dr.range", "visuals.dropped_weapon_max_distance", K::Float},
    {"wld.dr.ammo_color", "visuals.dropped_weapon_ammo_gradient", K::Bool},
    {"wld.dr.a0", "visuals.dropped_weapon_ammo_empty_color", K::Color},
    {"wld.dr.a25", "visuals.dropped_weapon_ammo_low_color", K::Color},
    {"wld.dr.a50", "visuals.dropped_weapon_ammo_medium_color", K::Color},
    {"wld.dr.a100", "visuals.dropped_weapon_ammo_full_color", K::Color},
    {"wld.bomb", "visuals.bomb_status", K::Bool},
    {"wld.bomb.scale", "visuals.bomb_status_scale", K::Float},
    {"wld.bomb.alpha", "visuals.bomb_status_opacity", K::Float},
    {"wld.bomb.damage", "visuals.bomb_damage", K::Bool},
    {"wld.bomb.c_bomb", "visuals.bomb_status_color", K::Color},
    {"wld.bomb.c_defuse", "visuals.bomb_defuse_color", K::Color},
    {"cmb.damage", "visuals.damage_text", K::Bool},
    {"cmb.dmg.color", "visuals.damage_text_color", K::Color},
    {"cmb.dmg.glow", "visuals.damage_text_soft_glow", K::Bool},
    {"cmb.marker", "visuals.hit_marker", K::Bool},
    {"cmb.hm.color", "visuals.hit_marker_color", K::Color},
    {"cmb.hm.glow", "visuals.hit_marker_soft_glow", K::Bool},
    {"cmb.sound", "visuals.hit_sound", K::HitSound},
    {"cmb.logs", "visuals.hit_log", K::Bool},
    {"cmb.lg.color", "visuals.hit_log_color", K::Color},
    {"cmb.lg.time", "visuals.hit_log_duration", K::Float},
    {"cmb.tracers", "visuals.hit_tracer", K::Bool},
    {"cmb.tr.self", "visuals.hit_tracer_targets", K::MaskBit, 1},
    {"cmb.tr.enemy", "visuals.hit_tracer_targets", K::MaskBit, 2},
    {"cmb.tr.ally", "visuals.hit_tracer_targets", K::MaskBit, 4},
    {"cmb.tr.self.c", "visuals.hit_tracer_color", K::Color},
    {"cmb.tr.enemy.c", "visuals.hit_tracer_enemy_color", K::Color},
    {"cmb.tr.ally.c", "visuals.hit_tracer_ally_color", K::Color},
    {"cmb.tr.thick", "visuals.hit_tracer_thickness", K::Float},
    {"cmb.tr.glow", "visuals.hit_tracer_soft_glow", K::Bool},
    {"cmb.nades", "visuals.grenade_helper", K::Bool},
    {"cmb.nade_path", "visuals.grenade_trail", K::Bool},
    {"cmb.nade_path.color", "visuals.grenade_path_color", K::Color},
    {"cmb.nade_land", "visuals.grenade_endpoint", K::Bool},
    {"cmb.nade_land.color", "visuals.grenade_endpoint_color", K::Color},
    {"cmb.nl.shape", "visuals.grenade_endpoint_style", K::Int},
    {"cmb.nl.size", "visuals.grenade_endpoint_size", K::Float},
    {"cmb.nade_icon", "visuals.grenade_icon", K::Bool},
    {"cmb.nade_timer", "visuals.grenade_timer", K::Bool},
    {"cmb.nade_timer.color", "visuals.grenade_timer_color", K::Color},
    {"cmb.nade_off", "visuals.grenade_offscreen", K::Bool},
    {"cmb.nade_zones.style", "visuals.grenade_area_style", K::Int},
    {"cmb.nz.radius", "visuals.grenade_he_radius", K::Bool},
    {"cmb.nz.smoke", "visuals.grenade_smoke_effect", K::Bool},
    {"cmb.nz.fire", "visuals.grenade_flame_effect", K::Bool},
    {"cmb.nz.map_smoke", "visuals.grenade_active_smoke", K::Bool},
    {"cmb.nz.map_fire", "visuals.grenade_active_flame", K::Bool},
    {"cmb.nz.c_boom", "visuals.grenade_he_radius_color", K::Color},
    {"cmb.nz.c_smoke", "visuals.grenade_smoke_color", K::Color},
    {"cmb.nz.c_fire", "visuals.grenade_flame_color", K::Color},
    {"cam.no_zoom", "visuals.remove_scope_zoom", K::Bool},
    {"cam.wx", "visuals.viewmodel_x", K::Float},
    {"cam.wy", "visuals.viewmodel_y", K::Float},
    {"cam.wz", "visuals.viewmodel_z", K::Float},
    {"cam.wfov", "visuals.viewmodel_fov", K::Bool},
    {"cam.wfov.val", "visuals.viewmodel_fov_value", K::Float},
    {"vis.steps", "visuals.footsteps", K::Bool},
    {"vis.steps.enemy", "visuals.footstep_targets", K::MaskBit, 1u},
    {"vis.steps.ally", "visuals.footstep_targets", K::MaskBit, 2u},
    {"vis.steps.enemy.c", "visuals.enemy_footstep_color", K::Color},
    {"vis.steps.ally.c", "visuals.ally_footstep_color", K::Color},
    {"vis.steps.time", "visuals.footstep_duration", K::Float},
    {"vis.steps.radius", "visuals.footstep_radius", K::Float},
    {"vis.steps.range", "visuals.footstep_max_distance", K::Float},
    {"vis.glow", "visuals.esp_soft_glow", K::Bool},
    {"vis.avatar", "visuals.avatar", K::Bool},
    {"vis.avatar.tint", "visuals.avatar_tint", K::Color},
    {"vis.avatar.pos", "visuals.avatar_position", K::Int},
    {"vis.avatar.scale", "visuals.avatar_scale", K::Float},
    {"vis.avatar.round", "visuals.avatar_rounding", K::Float},
    {"vis.trail", "visuals.trails", K::Bool},
    {"vis.trail.self", "visuals.trail_targets", K::MaskBit, 1u},
    {"vis.trail.enemy", "visuals.trail_targets", K::MaskBit, 2u},
    {"vis.trail.ally", "visuals.trail_targets", K::MaskBit, 4u},
    {"vis.trail.self.c", "visuals.trail_own_color", K::Color},
    {"vis.trail.enemy.c", "visuals.trail_enemy_color", K::Color},
    {"vis.trail.ally.c", "visuals.trail_ally_color", K::Color},
    {"vis.trail.visible", "visuals.trail_only_visible", K::Bool},
    {"vis.trail.range", "visuals.trail_max_distance", K::Float},
    {"vis.trail.style", "visuals.trail_style", K::Int},
    {"vis.trail.width", "visuals.trail_width", K::Float},
    {"vis.trail.taper", "visuals.trail_taper", K::Bool},
    {"vis.trail.time", "visuals.trail_duration", K::Float},
    {"wld.jump", "visuals.jump_circles", K::Bool},
    {"wld.jc.land", "visuals.jump_circle_on_landing", K::Bool},
    {"wld.jc.time", "visuals.jump_circle_duration", K::Float},
    {"wld.jc.color", "visuals.jump_circle_color", K::Color},
    {"wld.jc.radius", "visuals.jump_circle_radius", K::Float},
    {"wld.jc.width", "visuals.jump_circle_width", K::Float},
    {"cmb.ghost", "visuals.afterimage", K::Bool},
    {"cmb.gh.color", "visuals.afterimage_color", K::Color},
    {"cmb.gh.event", "visuals.afterimage_event", K::Int},
    {"cmb.gh.style", "visuals.afterimage_style", K::Int},
    {"cmb.gh.thick", "visuals.afterimage_thickness", K::Float},
    {"cmb.gh.fade", "visuals.afterimage_disappearance", K::Int},
    {"cmb.gh.time", "visuals.afterimage_duration", K::Float},
    {"cmb.particles", "visuals.particles", K::Bool},
    {"cmb.pt.color", "visuals.particles_color", K::Color},
    {"cmb.pt.event", "visuals.particles_event", K::Int},
    {"cmb.pt.style", "visuals.particles_style", K::Int},
    {"cmb.pt.count", "visuals.particles_amount", K::Int},
    {"cmb.pt.time", "visuals.particles_duration", K::Float},
    {"mod.history", "visuals.backtrack", K::Bool},
    {"mod.history.c", "visuals.backtrack_color", K::Color},
    {"mod.history.style", "visuals.backtrack_style", K::Int},
    {"cam.wallbang", "visuals.surface_info", K::Bool},
    {"cam.wb.color", "visuals.surface_info_color", K::Color},
    {"cam.wb.scale", "visuals.surface_info_scale", K::Float},
    {"cam.wb.show", "visuals.surface_info_states", K::Int},
};

const esp::CfgMeta* meta_of(const char* key) {
    for (unsigned i = 0; i < esp::kVisualsMetaCount; ++i) if (!std::strcmp(esp::kVisualsMeta[i].key, key)) return &esp::kVisualsMeta[i];
    return nullptr;
}

}  // namespace

VisualSettingStatus visual_setting_status(std::string_view key) {
    if (key == "cmb.hm.time" || key == "cmb.dmg.time" || key == "cmb.lg.show" || key == "cmb.lg.view" ||
        key == "cmb.nade_whose" || key == "cmb.nade_zones" || key == "cmb.nl.color" ||
        key == "mod.show" || key.rfind("mod.enemy", 0) == 0 || key.rfind("mod.ally", 0) == 0 ||
        key.rfind("mod.own_", 0) == 0 || key.rfind("mod.history", 0) == 0)
        return VisualSettingStatus::LocalBinding;   // handled in apply_to_config / chams_from_store
    if (key == "vis.show" || key == "wld.fullbright" || key == "wld.night" || key == "wld.bloom" ||
        key == "wld.bl.int" || key == "wld.bl.thr" || key == "wld.color" || key == "wld.cc.temp" ||
        key == "wld.cc.tint" || key == "wld.cc.sat" || key == "wld.cc.con" || key == "wld.tint" ||
        key == "wld.fog" || key == "wld.fog.color" || key == "wld.fog.dist" ||
        key == "wld.sky" || key == "wld.sky.color" || key == "wld.sky.mode" ||
        key == "wld.weather" || key == "wld.we.type" || key == "wld.we.color" || key == "wld.we.alpha" ||
        key == "wld.we.count" || key == "wld.we.radius" || key == "wld.we.size" || key == "wld.we.wind" || key == "wld.we.winddir" ||
        key == "cam.fov" || key == "cam.stretch" || key == "cam.crosshair" || key.rfind("cam.ch.", 0) == 0 || key == "vis.radar")
        return VisualSettingStatus::LocalBinding;
    // Partial: the control is bound and drawn, but part of its data is not read from the game yet (blind not read from net objects yet; skeleton animation unbound / host uses preview pose; 3D box fallback on host)
    if (key == "vis.box.type" || key == "vis.skeleton" || key == "vis.st_blind") return VisualSettingStatus::Partial;
    for (const auto& b : kBinds) if (key == b.store_key && meta_of(b.schema_key)) return VisualSettingStatus::LocalBinding;
    return VisualSettingStatus::NotImplemented;
}

bool visual_setting_is_toggle(std::string_view key) {
    for (const auto& b : kBinds) if (key == b.store_key) return (b.kind == K::Bool || b.kind == K::MaskBit) && meta_of(b.schema_key);
    return false;
}

void init_store_from_config(Store& s, const esp::VisualsConfig& c, bool import_colors) {
    for (const Bind& b : kBinds) {
        if (b.kind == K::Color && !import_colors) continue;
        const esp::CfgMeta* m = meta_of(b.schema_key);
        Value* cur = s.find(b.store_key);
        if (!m || !cur) continue;
        const auto* p = reinterpret_cast<const uint8_t*>(&c) + m->offset;
        Value v = *cur;
        switch (b.kind) {
        case K::Bool: v.v[0] = *p ? 1.f : 0.f; break;
        case K::MaskBit: {
            uint32_t bits;
            std::memcpy(&bits, p, sizeof bits);
            v.v[0] = (bits & b.mask) ? 1.f : 0.f;
            break;
        }
        case K::Int: case K::BoxStyle: case K::Swap12: case K::BarSide: case K::HitSound: {
            int32_t i; if (m->size == 1) i = *p; else std::memcpy(&i, p, 4);
            if (b.kind == K::BoxStyle) i = i == 4 ? 3 : std::clamp(i, 0, 2);
            if (b.kind == K::Swap12) i = i == 1 ? 2 : i == 2 ? 1 : 0;
            if (b.kind == K::BarSide) i = i == 2 ? 3 : i == 3 ? 2 : std::clamp(i, 0, 1);
            if (b.kind == K::HitSound) i = hitsound::cfg_to_combo(i);
            v.v[0] = float(i); break;
        }
        case K::Float: std::memcpy(&v.v[0], p, 4); break;
        case K::Color: { esp::ColorCfg cc; std::memcpy(&cc, p, sizeof cc); v.v = {cc.r, cc.g, cc.b, cc.a}; break; }
        }
        s.rebase(b.store_key, v);
    }
    if (const auto* value = s.find("vis.show")) { Value v = *value; v.v[0] = c.only_visible ? 1.f : 0.f; s.rebase("vis.show", v); }
}

void apply_to_config(const Store& s, esp::VisualsConfig& c) {
    for (const Bind& b : kBinds) {
        const esp::CfgMeta* m = meta_of(b.schema_key);
        const auto* it = s.find(b.store_key);
        if (!m || !it) continue;
        auto* p = reinterpret_cast<uint8_t*>(&c) + m->offset;
        switch (b.kind) {
        case K::Bool: *p = std::isfinite(it->v[0]) && it->v[0] >= 0.5f ? 1 : 0; break;
        case K::MaskBit: {
            uint32_t bits;
            std::memcpy(&bits, p, sizeof bits);
            if (std::isfinite(it->v[0]) && it->v[0] >= 0.5f) bits |= b.mask;
            else bits &= ~b.mask;
            std::memcpy(p, &bits, sizeof bits);
            break;
        }
        case K::Int: case K::BoxStyle: case K::Swap12: case K::BarSide: case K::HitSound: {
            if (!std::isfinite(it->v[0])) break;
            const float hi = b.kind == K::BarSide || b.kind == K::BoxStyle ? 3.f
                           : b.kind == K::HitSound ? float(hitsound::kComboCount - 1)
                                                   : m->hi;
            int32_t i = int32_t(std::round(std::clamp(it->v[0], 0.f, hi)));
            if (b.kind == K::BoxStyle && i == 3) i = 4;
            if (b.kind == K::Swap12) i = i == 1 ? 2 : i == 2 ? 1 : 0;
            if (b.kind == K::BarSide) i = i == 2 ? 3 : i == 3 ? 2 : i;
            if (b.kind == K::HitSound) i = hitsound::combo_to_cfg(i);
            if (m->size == 1) *p = uint8_t(i); else std::memcpy(p, &i, 4); break;
        }
        case K::Float: { if (!std::isfinite(it->v[0])) break; float v = std::clamp(it->v[0], m->lo, m->hi); std::memcpy(p, &v, 4); break; }
        case K::Color: { auto f = [](float v){ return std::isfinite(v) ? std::clamp(v, 0.f, 1.f) : 0.f; }; esp::ColorCfg cc{f(it->v[0]), f(it->v[1]), f(it->v[2]), f(it->v[3])}; std::memcpy(p, &cc, sizeof cc); break; }
        }
    }
    // Several menu rows share one schema field: "telemetry" holds distance AND ping (the distance row wins, the ping row is used when distance is off);
    // "status_indicators" holds the five state rows (the side of the first enabled one).
    {
        auto side = [&](const char* k) { const auto* v = s.find(k); return v && std::isfinite(v->v[0]) ? uint8_t(std::clamp(int(std::round(v->v[0])), 0, 4)) : uint8_t(0); };
        if (!s.b("vis.name") && s.b("vis.avatar")) c.player_esp_placements_name_avatar = side("vis.avatar.side");
        if (!s.b("vis.distance") && s.b("vis.ping")) c.player_esp_placements_telemetry = side("vis.ping.side");
        uint8_t st = 0;
        for (const char* k : {"vis.st_armor", "vis.st_scope", "vis.st_blind", "vis.st_reload", "vis.st_spawn"})
            if (s.b(k)) { st = side((std::string(k) + ".side").c_str()); break; }
        c.player_esp_placements_status_indicators = st;
    }
    // Hit feedback: the marker and the damage text share one duration field (the marker row wins, the damage row is used when the marker is off).
    {
        auto num = [&](const char* k, float fb) { const auto* v = s.find(k); return v && std::isfinite(v->v[0]) ? v->v[0] : fb; };
        const bool marker = s.b("cmb.marker");
        c.hit_feedback_duration = std::clamp(num(marker || !s.b("cmb.damage") ? "cmb.hm.time" : "cmb.dmg.time", 0.8f), 0.1f, 3.0f);
        c.hit_log_fields = int32_t(std::clamp(int(std::round(num("cmb.lg.show", 7.f))), 0, 7));
        // menu options of "Вид": "1.00x · 2", "0.8x · 3", "1.2x · 2" (scale · entries)
        const int view = std::clamp(int(std::round(num("cmb.lg.view", 0.f))), 0, 2);
        c.hit_log_scale = view == 1 ? 0.8f : view == 2 ? 1.2f : 1.0f;
        c.hit_log_entries = view == 1 ? 3 : 2;
    }
    // "Показывать": 1 = only visible
    if (const auto* sh = s.find("vis.show")) {
        c.only_visible = std::isfinite(sh->v[0]) && std::round(sh->v[0]) == 1.f;
    }
    // Grenades: "Чьи гранаты" (0/2 = all, 1 = self) & "Зоны" master switch
    {
        const auto* wh = s.find("cmb.nade_whose");
        const int w = wh && std::isfinite(wh->v[0]) ? int(std::round(wh->v[0])) : 0;
        c.grenade_targets = (w == 1) ? 1 : 7;
        if (!s.b("cmb.nade_zones")) {
            c.grenade_he_radius = false;
            c.grenade_smoke_effect = false;
            c.grenade_flame_effect = false;
            c.grenade_active_smoke = false;
            c.grenade_active_flame = false;
        }
        // If cmb.nl.color in details was edited away from its default while cmb.nade_land.color is still default, honor it
        if (const Value* nlc = s.find("cmb.nl.color"); nlc && std::isfinite(nlc->v[0])) {
            const Value* topc = s.find("cmb.nade_land.color");
            const bool top_is_def = !topc || (std::abs(topc->v[0] - 1.f) < 1e-3f && std::abs(topc->v[1] - 1.f) < 1e-3f && std::abs(topc->v[2] - 1.f) < 1e-3f);
            if (top_is_def) {
                auto cl = [](float x) { return std::isfinite(x) ? std::clamp(x, 0.f, 1.f) : 0.f; };
                c.grenade_endpoint_color = {cl(nlc->v[0]), cl(nlc->v[1]), cl(nlc->v[2]), cl(nlc->v[3])};
            }
        }
    }
    // Backtrack history combos: "Игроки" (0=enemy, 1=ally, 2=all) & "История" (0=0.75s x4, 1=0.5s x3, 2=1.0s x6)
    {
        auto num = [&](const char* k, float fb) { const auto* v = s.find(k); return v && std::isfinite(v->v[0]) ? v->v[0] : fb; };
        const int who = std::clamp(int(std::round(num("mod.history.who", 0.f))), 0, 2);
        c.backtrack_targets = (who == 0) ? 1 : (who == 1 ? 2 : 3);
        const int len = std::clamp(int(std::round(num("mod.history.len", 0.f))), 0, 2);
        c.backtrack_duration = (len == 1) ? 0.5f : (len == 2 ? 1.0f : 0.75f);
        c.backtrack_copies = (len == 1) ? 3 : (len == 2 ? 6 : 4);
        c.backtrack_through_walls = s.b("mod.history.visible") ? 0 : 1;
    }
}

void apply_to_world_fx(const Store& s, esp::WorldFx& f) {
    auto num = [&](const char* k, float fb) { const Value* v = s.find(k); return v && std::isfinite(v->v[0]) ? v->v[0] : fb; };
    auto col = [&](const char* k, esp::Rgba fb) {
        const Value* v = s.find(k);
        if (!v) return fb;
        auto c = [](float x) { return std::isfinite(x) ? std::clamp(x, 0.f, 1.f) : 0.f; };
        return esp::Rgba{c(v->v[0]), c(v->v[1]), c(v->v[2]), c(v->v[3])};
    };
    auto idx = [&](const char* k, int hi) { return std::clamp(int(std::round(num(k, 0.f))), 0, hi); };
    // screen pass
    f.fullbright = s.b("wld.fullbright");
    f.night = std::clamp(num("wld.night", 0.f), 0.f, 100.f) / 100.f;
    f.tint = s.b("wld.tint");
    f.bloom = s.b("wld.bloom");
    f.bloom_intensity = std::clamp(num("wld.bl.int", 3.f), 0.f, 10.f);
    f.bloom_threshold = std::clamp(num("wld.bl.thr", 75.f), 0.f, 100.f) / 100.f;
    f.grade = s.b("wld.color");
    f.temperature = std::clamp(num("wld.cc.temp", 0.f), -100.f, 100.f) / 100.f;
    f.tint_gm = std::clamp(num("wld.cc.tint", 0.f), -100.f, 100.f) / 100.f;
    f.saturation = std::clamp(num("wld.cc.sat", 20.f), -100.f, 100.f) / 100.f;
    f.contrast = std::clamp(num("wld.cc.con", 10.f), -100.f, 100.f) / 100.f;
    // camera
    f.fov = s.b("cam.fov");
    f.stretch = s.b("cam.stretch");
    f.remove_scope_zoom = s.b("cam.no_zoom");
    f.viewmodel_x = std::clamp(num("cam.wx", 0.f), -1.f, 1.f);
    f.viewmodel_y = std::clamp(num("cam.wy", 0.f), -1.f, 1.f);
    f.viewmodel_z = std::clamp(num("cam.wz", 0.f), -1.f, 1.f);
    f.viewmodel_fov = s.b("cam.wfov");
    f.viewmodel_fov_deg = std::clamp(num("cam.wfov.val", 45.f), 45.f, 100.f);
    f.third_person = s.b("cam.third");
    f.knife_first_person = s.b("cam.third.knife");
    f.camera_distance = std::clamp(num("cam.third.dist", 1.6f), 1.f, 7.5f);
    f.shoulder_offset = std::clamp(num("cam.third.side", 0.f), -1.f, 1.f);
    // world
    f.fog = s.b("wld.fog");
    f.fog_color = col("wld.fog.color", f.fog_color);
    { const int d = idx("wld.fog.dist", 2); f.fog_start = 0.f; f.fog_end = d == 1 ? 30.f : d == 2 ? 120.f : 60.f; }   // menu options "0–60 m", "0–30 m", "0–120 m"
    f.sky = s.b("wld.sky");
    f.sky_color = col("wld.sky.color", f.sky_color);
    f.sky_mode = idx("wld.sky.mode", 1);
    // overlay
    f.weather = s.b("wld.weather");
    f.weather_type = idx("wld.we.type", 2);
    f.weather_color = col("wld.we.color", f.weather_color);
    f.weather_alpha = std::clamp(num("wld.we.alpha", 65.f), 0.f, 100.f) / 100.f;
    f.weather_count = int(std::clamp(num("wld.we.count", 384.f), 16.f, 1000.f));
    f.weather_radius = std::clamp(num("wld.we.radius", 12.f), 2.f, 40.f);
    f.weather_size = std::clamp(num("wld.we.size", 0.06f), 0.01f, 0.3f);
    f.weather_wind = std::clamp(num("wld.we.wind", 0.5f), 0.f, 5.f);
    f.weather_wind_dir = std::clamp(num("wld.we.winddir", 0.f), 0.f, 360.f);
    f.crosshair = s.b("cam.crosshair");
    f.ch_shape = idx("cam.ch.shape", 3);
    f.ch_color = col("cam.ch.color", f.ch_color);
    f.ch_size = std::clamp(num("cam.ch.size", 12.f), 2.f, 40.f);
    f.ch_gap = std::clamp(num("cam.ch.gap", 4.f), 0.f, 20.f);
    f.ch_thick = std::clamp(num("cam.ch.thick", 1.5f), 0.5f, 6.f);
    f.ch_outline = s.b("cam.ch.outline");
    f.ch_hide_scoped = s.b("cam.ch.hide_scope");
    f.wallbang = s.b("cam.wallbang");
    f.wb_show = std::clamp(int(std::round(num("cam.wb.show", 3.f))), 0, 3);
    f.wb_color = col("cam.wb.color", f.wb_color);
    f.wb_scale = std::clamp(num("cam.wb.scale", 1.f), 0.5f, 2.f);
    f.radar = s.b("vis.radar");
}

}  // namespace nuar
