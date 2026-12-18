
// ================================================================================
// Наш телеграм бот: t.me/imguisource_bot
// Наш канал ImGui Source: t.me/ImGui_Source_FIXNEY
// Второй канал shit src 🧨: t.me/il2cpp_src
// ================================================================================

// ImGui overlay effects of the "Камера" / "Мир" tabs: custom crosshair and screen-space weather. Render thread only, no game access.
#pragma once
#include <cstdint>
#include <vector>

#include "imgui.h"
#include "snapshot.h"
#include "visuals_config.gen.h"
#include "world_fx.h"

namespace esp {

// Crosshair at the screen centre: shape 0 cross, 1 dot, 2 circle, 3 T. Sizes are in pixels at 1080 lines and scale with the display height.
// Returns the number of primitives added (0 when hidden: disabled, or scoped with "hide when scoped").
int draw_crosshair(ImDrawList* dl, ImVec2 display, const WorldFx& fx, bool local_scoped);

// Crosshair wallbang / surface-info indicator (Nuar cam.wallbang & sub_25FEE58): status 1=penetrable, 2=blocked, 0=none.
int draw_wallbang_indicator(ImDrawList* dl, ImVec2 display, const WorldFx& fx, uint8_t status, float falloff,
                            int32_t surface_type = -1, float thickness_m = 0.0f);

// 2D player radar (vis.radar): rotates around local yaw so "up" is the player's look direction.
int draw_radar(ImDrawList* dl, ImVec2 display, const WorldFx& fx, const VisualsConfig& cfg, const WorldSnapshot& snap);

// Snow / rain / dust falling over the screen. The simulation is deterministic for a given seed (tests).
class Weather {
public:
    explicit Weather(uint32_t seed = 0x9E3779B9u) : rng_(seed ? seed : 1u) {}
    void update(float dt, ImVec2 display, const WorldFx& fx);   // dt seconds, clamped to 0.1
    void draw(ImDrawList* dl, ImVec2 display, const WorldFx& fx) const;
    size_t count() const { return p_.size(); }
    struct P { float x, y, vx, vy, phase, scale; };
    const std::vector<P>& particles() const { return p_; }
private:
    float rnd() { rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5; return float(rng_ & 0xFFFFFF) / float(0x1000000); }
    void spawn(P& p, ImVec2 display, bool anywhere, const WorldFx& fx);
    uint32_t rng_;
    std::vector<P> p_;
    int type_ = -1;
};

}  // namespace esp
