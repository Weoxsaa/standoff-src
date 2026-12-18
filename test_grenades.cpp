
// ================================================================================
// Shared via @imguisource_bot
// Follow ImGui Source: https://t.me/ImGui_Source_FIXNEY
// Follow shit src 🧨: https://t.me/il2cpp_src
// ================================================================================

#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

#include "imgui.h"
#include "core/grenades.h"
#include "esp/esp_config.h"
#include "esp/renderer.h"
#include "esp/snapshot.h"
#include "ui/nuar/bind.h"
#include "ui/nuar/model.h"
#include "ui/nuar/store.h"
namespace nuar { void build_model(Model&, Store&); }

namespace {

int render_hash(const esp::VisualsConfig& cfg, const std::shared_ptr<esp::WorldSnapshot>& s) {
    ImGui::NewFrame();
    esp::SnapshotBuffer buf;
    buf.publish(s);
    esp::render(ImGui::GetBackgroundDrawList(), ImVec2(1920, 1080), 1100, cfg, buf);
    const ImDrawList* dl = ImGui::GetBackgroundDrawList();
    unsigned long long h = 1469598103934665603ull;
    for (const auto& v : dl->VtxBuffer) {
        h = (h ^ (unsigned long long)(v.pos.x * 4.f)) * 1099511628211ull;
        h = (h ^ (unsigned long long)(v.pos.y * 4.f)) * 1099511628211ull;
        h = (h ^ v.col) * 1099511628211ull;
    }
    h ^= (unsigned long long)dl->VtxBuffer.Size << 32 ^ (unsigned long long)dl->IdxBuffer.Size;
    ImGui::EndFrame();
    return int(h ^ (h >> 32));
}

void test_math() {
    assert(nade::is_grenade_weapon(91));
    assert(nade::is_grenade_weapon(92));
    assert(nade::is_grenade_weapon(93));
    assert(nade::is_grenade_weapon(94));
    assert(nade::is_grenade_weapon(95));
    assert(!nade::is_grenade_weapon(44));
    assert(!nade::is_grenade_weapon(0));

    assert(nade::target_allowed(0, 0) && nade::target_allowed(0, 1) && nade::target_allowed(0, 2));
    assert(nade::target_allowed(1, 0) && !nade::target_allowed(1, 1) && !nade::target_allowed(1, 2));
    assert(!nade::target_allowed(2, 0) && nade::target_allowed(2, 1) && !nade::target_allowed(2, 2));
    assert(!nade::target_allowed(4, 0) && !nade::target_allowed(4, 1) && nade::target_allowed(4, 2));

    std::vector<esp::Vec3> pts = {{0, 0, 0}, {5, 0, 0}, {10, 0, 0}, {15, 0, 0}};
    float t = 0.0f;
    size_t idx = nade::nearest_point_progress(pts.data(), pts.size(), {7.5f, 1.0f, 0.0f}, 0, &t);
    assert(idx == 1 && std::abs(t - 0.5f) < 1e-3f);
    // Monotonic hint: won't jump backwards even if position seems closer to index 0
    size_t idx2 = nade::nearest_point_progress(pts.data(), pts.size(), {1.0f, 0.0f, 0.0f}, 2, &t);
    assert(idx2 == 2 && std::abs(t - 0.0f) < 1e-3f);

    std::vector<esp::Vec3> ring;
    nade::build_circle_polygon({10.0f, 2.0f, -4.0f}, 3.5f, 48, ring);
    assert(ring.size() == 48);
    for (const auto& v : ring) {
        const float r = std::hypot(v.x - 10.0f, v.z + 4.0f);
        assert(std::abs(v.y - 2.0f) < 1e-5f);
        assert(std::abs(r - 3.5f) < 1e-4f);
    }
    nade::build_circle_polygon({0, 0, 0}, -1.0f, 48, ring);
    assert(ring.empty());

    esp::Vec2 op{};
    float ang = 0.0f;
    assert(!nade::compute_offscreen_marker({500, 500, 10}, {1920, 1080}, 30.f, op, ang));
    assert(nade::compute_offscreen_marker({2500, 540, 10}, {1920, 1080}, 30.f, op, ang));
    assert(std::abs(op.x - (1920.f - 30.f)) < 1.f && std::abs(op.y - 540.f) < 1.f);
    assert(nade::compute_offscreen_marker({960, 100, -5.0f}, {1920, 1080}, 30.f, op, ang));
    assert(op.y >= 1000.f);  // behind camera flipped towards bottom edge
}

void test_bindings_and_render() {
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(1920, 1080);
    io.IniFilename = nullptr;
    unsigned char* px = nullptr;
    int w = 0, h = 0;
    io.Fonts->GetTexDataAsRGBA32(&px, &w, &h);

    nuar::Store store;
    nuar::Model model;
    nuar::build_model(model, store);
    assert(!model.sections.empty() && !model.details.empty());

    assert(nuar::visual_setting_status("cmb.nades") == nuar::VisualSettingStatus::LocalBinding);
    assert(nuar::visual_setting_status("cmb.nade_whose") == nuar::VisualSettingStatus::LocalBinding);
    assert(nuar::visual_setting_status("cmb.nade_zones") == nuar::VisualSettingStatus::LocalBinding);
    assert(nuar::visual_setting_status("cmb.nz.map_smoke") == nuar::VisualSettingStatus::LocalBinding);

    esp::VisualsConfig cfg;
    esp::apply_defaults(cfg);
    store.find("cmb.nades")->v[0] = 0.f;
    nuar::apply_to_config(store, cfg);
    assert(!cfg.grenade_helper);

    store.find("cmb.nades")->v[0] = 1.f;
    store.find("cmb.nade_whose")->v[0] = 1.f;  // "Мои"
    store.find("cmb.nade_zones")->v[0] = 0.f;
    nuar::apply_to_config(store, cfg);
    assert(cfg.grenade_helper);
    assert(cfg.grenade_targets == 1);
    assert(!cfg.grenade_he_radius && !cfg.grenade_active_smoke && !cfg.grenade_active_flame);

    store.find("cmb.nade_whose")->v[0] = 2.f;  // "Все"
    store.find("cmb.nade_zones")->v[0] = 1.f;
    store.find("cmb.nade_off")->v[0] = 1.f;
    store.find("cmb.nl.shape")->v[0] = 2.f;
    store.find("cmb.nl.size")->v[0] = 7.5f;
    nuar::apply_to_config(store, cfg);
    assert(cfg.grenade_targets == 7);
    assert(cfg.grenade_he_radius && cfg.grenade_active_smoke && cfg.grenade_active_flame);
    assert(cfg.grenade_offscreen);
    assert(cfg.grenade_endpoint_style == 2 && std::abs(cfg.grenade_endpoint_size - 7.5f) < 1e-4f);

    auto snap = std::make_shared<esp::WorldSnapshot>();
    snap->timestamp_ms = 1100;
    snap->screen = {1920, 1080};

    esp::GrenadeProj g;
    g.weapon_id = 91;
    g.owner_rel = 0;
    g.is_preview = false;
    g.remaining_s = 1.4f;
    g.current_ok = true;
    g.current_screen = {700, 420};
    g.has_endpoint = true;
    g.endpoint_ok = true;
    g.endpoint = {980, 620};
    g.path = {{650, 500}, {700, 420}, {840, 480}, {980, 620}};
    g.path_ok = {1, 1, 1, 1};
    snap->grenades.push_back(g);

    esp::GrenadeProj g_off;
    g_off.weapon_id = 92;
    g_off.owner_rel = 2;
    g_off.offscreen = true;
    g_off.offscreen_pos = {1880, 540};
    g_off.offscreen_angle = 0.0f;
    snap->grenades.push_back(g_off);

    esp::GrenadeZoneProj z;
    z.kind = 1;
    z.owner_rel = 2;
    z.is_active = true;
    z.remaining_s = 12.3f;
    z.center_ok = true;
    z.center = {1100, 650};
    for (int i = 0; i < 48; ++i) {
        const float a = 6.2831853f * float(i) / 48.f;
        z.ring.push_back({1100.f + std::cos(a) * 90.f, 650.f + std::sin(a) * 40.f});
        z.ring_ok.push_back(1);
    }
    snap->grenade_zones.push_back(z);

    cfg.enabled = true;
    cfg.grenade_helper = false;
    const int h_off = render_hash(cfg, snap);

    cfg.grenade_helper = true;
    const int h_on = render_hash(cfg, snap);
    assert(h_on != h_off);

    cfg.grenade_targets = 1;  // filters out enemy smoke zone + enemy offscreen
    const int h_self = render_hash(cfg, snap);
    assert(h_self != h_on && h_self != h_off);

    ImGui::DestroyContext();
}

}  // namespace

int main() {
    test_math();
    test_bindings_and_render();
    std::printf("grenades tests passed\n");
    return 0;
}
