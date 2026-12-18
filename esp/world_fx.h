
// ================================================================================
// Original upload at: @imguisource_bot
// Channels: @ImGui_Source_FIXNEY (ImGui Source), @il2cpp_src (shit src 🧨)
// ================================================================================

// Settings of the "Камера" / "Мир" tabs that are not part of the Nuar `visuals.*` schema fields used by the player ESP: filled from the menu store
// (nuar::apply_to_world_fx) and consumed by three independent users:
//   * esp/postfx.cpp          full-screen GL pass (colour correction, bloom, night, fullbright, world tint)     -- render thread
//   * game/camera_fx.cpp      Unity calls (FOV, stretch, fog, sky colour)                                       -- game thread
//   * esp/weather.cpp, draw_crosshair.cpp   ImGui overlay (weather particles, custom crosshair)                -- render thread
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace esp {

struct Rgba { float r = 1, g = 1, b = 1, a = 1; };

struct WorldFx {
    // ---- screen pass ----
    bool fullbright = false;
    float night = 0.0f;                 // 0..1 (menu slider 0..100 %, 0 = off)
    bool tint = false; Rgba tint_color{1.0f, 0.82f, 0.62f, 1.0f}; float tint_strength = 0.30f;   // the menu has a bare switch: colour / strength are fixed
    bool bloom = false; float bloom_intensity = 3.0f, bloom_threshold = 0.75f;
    bool grade = false; float temperature = 0, tint_gm = 0, saturation = 0.2f, contrast = 0.1f;   // -1..1
    // ---- camera (Unity) ----
    bool fov = false; float fov_deg = 85.0f;                      // vertical field of view; the menu has a bare switch: fixed value inside the schema range 45..100
    bool stretch = false; float stretch_factor = 0.75f;           // horizontal scale of the picture: aspect * factor (schema 75..200 %)
    bool remove_scope_zoom = false;                               // Nuar sub_26276AC / sub_2626228: keep unzoomed FOV while scoped
    float viewmodel_x = 0.0f, viewmodel_y = 0.0f, viewmodel_z = 0.0f; // Nuar sub_262EA30: arms UpperChest bone offset (-1..1 m)
    bool viewmodel_fov = false; float viewmodel_fov_deg = 45.0f;  // Nuar sub_262EA30: ArmsCamera yio+72 FOV (45..100 deg)
    bool third_person = false, knife_first_person = false;
    float camera_distance = 1.6f, shoulder_offset = 0;
    // ---- world (Unity) ----
    bool fog = false; Rgba fog_color{0.35f, 0.15f, 0.15f, 1}; float fog_start = 0, fog_end = 60;   // metres
    bool sky = false; Rgba sky_color{0.05f, 0.08f, 0.2f, 1}; int sky_mode = 0; float sky_strength = 1.0f; // 0 fill, 1 gradient
    // ---- overlay ----
    bool weather = false; int weather_type = 0;                   // 0 snow, 1 rain, 2 dust
    Rgba weather_color{0.85f, 0.92f, 1.0f, 1}; float weather_alpha = 0.65f; int weather_count = 384; float weather_radius = 12, weather_size = 0.06f, weather_wind = 0.5f, weather_wind_dir = 0;
    bool crosshair = false; int ch_shape = 0; Rgba ch_color{1, 1, 1, 1}; float ch_size = 12, ch_gap = 4, ch_thick = 1.5f; bool ch_outline = true, ch_hide_scoped = true;
    bool wallbang = false; int wb_show = 3; Rgba wb_color{1, 1, 1, 1}; float wb_scale = 1.0f;  // bit0=penetrable, bit1=blocked
    bool radar = false;
};

inline bool screen_pass_enabled(const WorldFx& f) { return f.fullbright || f.night > 0.0f || f.tint || f.bloom || f.grade; }
inline bool camera_fx_enabled(const WorldFx& f) { return f.fov || f.stretch || f.remove_scope_zoom || f.fog || f.sky || f.third_person || f.fullbright; }

// Uniform values of the composite shader (kept here so that the maths is testable without GL).
struct PostParams {
    float lift = 0;             // fullbright: gamma lift 0..0.7
    float night = 0;            // 0..1
    float saturation = 1, contrast = 1;
    float temperature = 0, tint = 0;
    float bloom = 0, bloom_threshold = 0.75f;
    float tint_strength = 0; Rgba tint_color;
};
inline PostParams compute_post_params(const WorldFx& f) {
    auto c01 = [](float v) { return std::isfinite(v) ? std::clamp(v, 0.0f, 1.0f) : 0.0f; };
    auto cs = [](float v) { return std::isfinite(v) ? std::clamp(v, -1.0f, 1.0f) : 0.0f; };
    PostParams p;
    p.lift = f.fullbright ? 0.7f : 0.0f;
    p.night = c01(f.night);
    if (f.grade) { p.saturation = 1.0f + cs(f.saturation); p.contrast = 1.0f + cs(f.contrast); p.temperature = cs(f.temperature); p.tint = cs(f.tint_gm); }
    if (f.bloom) { p.bloom = std::isfinite(f.bloom_intensity) ? std::clamp(f.bloom_intensity, 0.0f, 10.0f) * 0.2f : 0.0f; p.bloom_threshold = std::isfinite(f.bloom_threshold) ? std::clamp(f.bloom_threshold, 0.0f, 1.2f) : 0.0f; }
    if (f.tint) { p.tint_strength = c01(f.tint_strength); p.tint_color = f.tint_color; }
    return p;
}

}  // namespace esp
