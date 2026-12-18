
// ================================================================================
// Watermark:
// t.me/imguisource_bot
// t.me/ImGui_Source_FIXNEY (ImGui Source)
// t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#include "aim_bind.h"

#include <algorithm>
#include <cmath>

namespace nuar {

AimSettingStatus aim_setting_status(std::string_view key) {
    // Enumerate every control. Unknown keys must never silently claim a binding.
    static constexpr std::string_view bound[] = {
        "aim.on_fire", "aim.only_scoped", "aim.walls", "aim.skip", "aim.smoke",
        "aim.priority", "aim.area", "aim.smooth", "aim.fov", "aim.range",
        "aim.fov_draw", "aim.fov_color", "aim.aimpoint", "aim.aimpoint_color",
        "aim.fov_rainbow", "aim.fov_rainbow.sat", "aim.fov_rainbow.val",
        "aim.target_rainbow", "aim.target_rainbow.sat", "aim.target_rainbow.val",
        "trigger.weapon_at_rest_percent",
        "aim.reaction", "aim.switch_delay",
        "aim.hb_center",
        "auto.scope", "auto.stop", "auto.stop.mode", "auto.stop.react", "auto.stop.on_target",
        "auto.stop.lead", "auto.stop.jump", "auto.stop.between", "auto.stop.crouch", "auto.stop.on_shot",
    };
    static constexpr std::string_view partial[] = {
        "aim.enabled", "aim.mode", "aim.hitbox", "aim.inertia", "aim.multipoint", "aim.random", "aim.spread", "aim.min_damage",
        "aim.return", "aim.first", "aim.ready", "aim.pause",
        "aim.extrapolation", "aim.interpolation", "aim.backtrack",
        "aim.wait_aim", "aim.hold", "aim.buffer",
        "aim.recoil", "aim.recoil.vert", "aim.recoil.horiz", "aim.recoil.smooth", "aim.recoil.start_after", "aim.recoil.aim_only",
        "trigger.enabled", "trigger.mode", "trigger.reaction", "trigger.cond", "trigger.walls", "trigger.smoke", "trigger.hitbox", "trigger.scoped", "trigger.pause",
        "trigger.chance", "trigger.min_damage",   // evaluated from the live weapon; never verified in-game
        "auto.knife",
    };
    static constexpr std::string_view unavailable[] = {
        "",
    };
    if (std::find(std::begin(bound),std::end(bound),key) != std::end(bound)) return AimSettingStatus::Bound;
    if (std::find(std::begin(partial),std::end(partial),key) != std::end(partial)) return AimSettingStatus::Partial;
    if (std::find(std::begin(unavailable),std::end(unavailable),key) != std::end(unavailable) && !key.empty()) return AimSettingStatus::Unavailable;
    return AimSettingStatus::Unknown;
}

std::string aim_setting_label(const Model& model, std::string_view key) {
    auto label = [&](const Page& page) -> std::string {
        for (const auto& column : page.col) for (const auto& card : column) {
            if (card.toggle_key == key) return card.title;
            for (const auto& row : card.rows)
                if (row.key == key || row.color_key == key || row.color_key2 == key) return row.label;
        }
        return {};
    };
    for (const auto& section : model.sections) {
        if (auto name = label(section.page); !name.empty()) return name;
        for (const auto& tab : section.tabs) if (auto name = label(tab.page); !name.empty()) return name;
    }
    for (const auto& detail : model.details) if (auto name = label(detail.page); !name.empty()) return name;
    return std::string(key);
}

std::string aim_status_text(const Model& model, const aim::Config& requested,
    const aim::Config* applied, aim::State state, const std::string& reason) {
    if (!requested.enabled) return "Выключен";
    if (!requested.unavailable_setting.empty())
        return "Не применяется — " + aim_setting_label(model,requested.unavailable_setting);
    if (!applied) return "Ожидание данных игры";
    if (!(*applied == requested)) return "Применение настроек";
    switch (state) {
        case aim::State::Ready: return requested.mode == 2 ? "Silent — цель выбрана" : "Aim — цель выбрана";
        case aim::State::WaitingForFire: return "Включён — ожидание стрельбы";
        case aim::State::WaitingForScope: return "Включён — ожидание зума";
        case aim::State::Reacting: return "Включён — ожидание доводки или реакции";
        case aim::State::NoTarget: return "Включён — нет подходящей цели";
        case aim::State::InvalidFrame: return "Не применяется — " + reason;
        default: return "Ожидание игрового обновления";
    }
}

ResolvedAimProfile resolve_aim_profile(const Store& active, const std::string& active_id,
    const std::vector<std::pair<std::string,std::string>>& snapshots,
    const std::string& weapon, const std::string& category) {
    ResolvedAimProfile resolved{active, "general"};
    for (const char* prefix : {"aim.", "trigger.", "auto."}) resolved.store.reset_prefix(prefix);
    const std::vector<std::string> candidates{weapon.empty() ? "" : "w:"+weapon,
                                               category.empty() ? "" : "cat:"+category, "general"};
    for (const auto& id : candidates) {
        if (id.empty()) continue;
        if (id == active_id) {
            for (const char* prefix : {"aim.", "trigger.", "auto."})
                resolved.store.load(active.dump(nullptr,prefix),nullptr,prefix);
            resolved.id = id;
            return resolved;
        }
        const auto snapshot = std::find_if(snapshots.begin(),snapshots.end(),[&](const auto& item) { return item.first == id; });
        if (snapshot != snapshots.end()) {
            for (const char* prefix : {"aim.", "trigger.", "auto."})
                resolved.store.load(snapshot->second,nullptr,prefix);
            resolved.id = id;
            return resolved;
        }
    }
    return resolved;
}

aim::Config aim_config_from_store(const Store& store) {
    aim::Config config;
    config.enabled = store.b("aim.enabled");
    for (const auto& entry : store.defaults()) {
        const auto& key = entry.first;
        if (key.rfind("aim.", 0) != 0 && key.rfind("trigger.", 0) != 0 && key.rfind("auto.", 0) != 0) continue;
        if (aim_setting_status(key) == AimSettingStatus::Unknown) {
            config.unavailable_setting = "unbound setting: " + key;
            return config;
        }
        for (float value : store.find(key)->v) if (!std::isfinite(value)) {
            config.unavailable_setting = "invalid value: " + key;
            return config;
        }
    }
    for (const char* key : {"aim.mode", "aim.priority", "aim.area", "aim.skip", "aim.hitbox", "aim.first", "aim.pause"}) {
        const float value = store.f(key);
        const float maximum = (std::string_view(key) == "aim.skip" || std::string_view(key) == "aim.first") ? 1.f
                            : std::string_view(key) == "aim.hitbox" ? 3.f : 2.f;
        if (value < 0 || value > maximum || std::floor(value) != value) {
            config.unavailable_setting = std::string("invalid option: ") + key;
            return config;
        }
    }
    config.on_fire = store.b("aim.on_fire");
    config.scoped_only = store.b("aim.only_scoped");
    config.ready_only = store.b("aim.ready");
    config.return_camera = store.b("aim.return");
    config.through_walls = store.b("aim.walls");
    config.ignore_invulnerable = store.f("aim.skip") == 0;
    config.through_smoke = store.b("aim.smoke");
    config.mode = int(store.f("aim.mode"));
    config.priority = int(store.f("aim.priority"));
    config.area = int(store.f("aim.area"));
    config.hitbox_mode = int(store.f("aim.hitbox"));
    config.point_priority = int(store.f("aim.first"));
    config.pause_mode = int(store.f("aim.pause"));
    config.hitbox_center = store.b("aim.hb_center");
    config.smoothness = store.f("aim.smooth", 6);
    config.inertia_percent = store.f("aim.inertia");
    config.multipoint_percent = store.f("aim.multipoint");
    if (config.multipoint_percent<0 || config.multipoint_percent>100) {
        config.unavailable_setting="invalid value: aim.multipoint"; return config;
    }
    if (config.multipoint_percent>0) config.hitbox_center=false;
    config.random_percent = std::clamp(store.f("aim.random"), 0.0f, 100.0f);
    config.min_damage = store.f("aim.min_damage");
    if (config.min_damage < 0 || config.min_damage > 200) {
        config.unavailable_setting = "invalid value: aim.min_damage"; return config;
    }
    config.no_spread = store.b("aim.spread");
    config.fov_degrees = store.f("aim.fov", 5);
    config.max_distance = store.f("aim.range", 200);
    config.draw_fov = store.b("aim.fov_draw");
    config.draw_target = store.b("aim.aimpoint");
    config.fov_rainbow = store.b("aim.fov_rainbow");
    config.fov_rainbow_sat = std::clamp(store.f("aim.fov_rainbow.sat", 1.f), 0.f, 1.f);
    config.fov_rainbow_val = std::clamp(store.f("aim.fov_rainbow.val", 1.f), 0.f, 1.f);
    config.target_rainbow = store.b("aim.target_rainbow");
    config.target_rainbow_sat = std::clamp(store.f("aim.target_rainbow.sat", 1.f), 0.f, 1.f);
    config.target_rainbow_val = std::clamp(store.f("aim.target_rainbow.val", 1.f), 0.f, 1.f);
    if (const auto* color = store.find("aim.fov_color")) config.fov_color = color->v;
    if (const auto* color = store.find("aim.aimpoint_color")) config.target_color = color->v;
    config.reaction_ms = uint32_t(std::clamp(store.f("aim.reaction"), 0.0f, 1000.0f));
    config.switch_ms = uint32_t(std::clamp(store.f("aim.switch_delay"), 0.0f, 1000.0f));

    config.recoil.enabled = store.b("aim.recoil");
    config.recoil.with_aimbot_only = store.b("aim.recoil.aim_only");
    config.recoil.vertical_percent = std::clamp(store.f("aim.recoil.vert", 100.0f), 0.0f, 100.0f);
    config.recoil.horizontal_percent = std::clamp(store.f("aim.recoil.horiz", 100.0f), 0.0f, 100.0f);
    config.recoil.smoothing_percent = std::clamp(store.f("aim.recoil.smooth", 0.0f), 0.0f, 100.0f);
    config.recoil.start_after_shots = int(std::round(std::clamp(store.f("aim.recoil.start_after", 0.0f), 0.0f, 10.0f)));
    config.recoil.random_percent = config.random_percent;
    config.auto_scope = store.b("auto.scope");
    config.wait_aim = store.b("aim.wait_aim");
    {
        const float hold_v = store.f("aim.hold");
        if (!std::isfinite(hold_v) || hold_v < 0.0f || hold_v > 2.0f || std::floor(hold_v) != hold_v) {
            config.unavailable_setting = "invalid option: aim.hold";
            return config;
        }
        config.hold_mode = int(hold_v);
    }
    config.buffer_shot = store.b("aim.buffer");
    config.extrapolation = store.b("aim.extrapolation");
    config.interpolation = store.b("aim.interpolation");
    config.backtrack = store.b("aim.backtrack");
    {
        const float stop_mode = store.f("auto.stop.mode");
        if (stop_mode < 0.0f || stop_mode > 1.0f || std::floor(stop_mode) != stop_mode) {
            config.unavailable_setting = "invalid option: auto.stop.mode";
            return config;
        }
        const float stop_react = store.f("auto.stop.react");
        if (!std::isfinite(stop_react) || stop_react < 0.0f || stop_react > 1000.0f) {
            config.unavailable_setting = "invalid value: auto.stop.react";
            return config;
        }
        config.auto_stop.enabled = store.b("auto.stop");
        config.auto_stop.mode = int(stop_mode);
        config.auto_stop.react_ms = stop_react;
        config.auto_stop.on_target = store.b("auto.stop.on_target");
        config.auto_stop.on_shot = store.b("auto.stop.on_shot");
        config.auto_stop.lead = store.b("auto.stop.lead");
        config.auto_stop.jump = store.b("auto.stop.jump");
        config.auto_stop.between = store.b("auto.stop.between");
        config.auto_stop.crouch = store.b("auto.stop.crouch");
    }

    return config;
}
}  // namespace nuar
