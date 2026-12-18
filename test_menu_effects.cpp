
// ================================================================================
// Watermark:
// t.me/imguisource_bot
// t.me/ImGui_Source_FIXNEY (ImGui Source)
// t.me/il2cpp_src (shit src 🧨)
// ================================================================================

// Audit: with every ESP-related menu toggle on, switching ONE toggle off must change what is drawn (on a snapshot that carries data for it).
// Toggles that fail are printed; the test fails only for toggles listed as expected-effective in kMustWork.
#include <cassert>
#include <cstdio>
#include <set>
#include <string>
#include <vector>
#include "../src/esp/esp_config.h"
#include "../src/esp/renderer.h"
#include "../src/ui/nuar/bind.h"
#include "../src/ui/nuar/model.h"
namespace nuar { void build_model(Model&, Store&); }
using namespace esp;

static std::shared_ptr<WorldSnapshot> scene() {
    auto s = std::make_shared<WorldSnapshot>();
    s->screen = {1920, 1080}; s->timestamp_ms = 1000;
    auto make = [&](uint64_t id, float cx, bool vis, bool team, bool on_screen) {
        PlayerEsp p; p.id = id; p.distance_m = 18; p.visible = vis; p.teammate = team; p.alive = true;
        p.has_vitals = true; p.hp = 64; p.armor = 40; p.money = 2400; p.ping_ms = 35; p.name = "Player"; p.has_weapon = true; p.weapon = "AKR"; p.ammo = 20; p.ammo_max = 90;
        auto& sc = p.screen;
        sc.feet = {cx, 800, 10}; sc.head = {cx, 330, 10}; sc.feet_ok = sc.head_ok = true;
        sc.rect_left = cx - 60; sc.rect_right = cx + 60; sc.rect_top = 300; sc.rect_bottom = 820; sc.rect_visible = on_screen;
        const float dd = 20;
        sc.box3d.p[0] = {cx - 60, 800}; sc.box3d.p[1] = {cx + 60, 800}; sc.box3d.p[2] = {cx + 60 + dd, 800 - dd}; sc.box3d.p[3] = {cx - 60 + dd, 800 - dd};
        sc.box3d.p[4] = {cx - 60, 330}; sc.box3d.p[5] = {cx + 60, 330}; sc.box3d.p[6] = {cx + 60 + dd, 330 - dd}; sc.box3d.p[7] = {cx - 60 + dd, 330 - dd};
        sc.box3d_ok = true;
        p.preview_pose = {{{cx - 20, 450}, {cx + 20, 450}, false}, {{cx, 450}, {cx, 600}, false}, {{cx, 330}, {cx, 380}, true}};
        PlayerEsp::HitboxBox3d hb{}; hb.group = 0;
        for (int i = 0; i < 8; ++i) hb.p[i] = sc.box3d.p[i];
        p.hitboxes.push_back(hb);
        if (!on_screen) { sc.head = {2400, 300, 5}; }
        return p;
    };
    auto p1 = make(1, 400, true, false, true);
    p1.items = {46, 70, 100, 91, 92}; p1.has_bomb = true; p1.helmet = true; p1.scoped = true; p1.reloading = true; p1.spawn_protect = true;
    p1.weapon = "M4"; p1.has_weapon = true;
    s->players.push_back(p1);
    auto p2 = make(2, 900, false, false, true);
    p2.distance_m = 90;                                  // far and hidden: distance fade applies (ignore_visible is on by default)
    s->players.push_back(p2);
    s->players.push_back(make(3, 1400, true, true, true));
    s->players.push_back(make(4, 0, true, false, false));
    auto dead = make(5, 1700, true, false, true); dead.alive = false; dead.death_age_s = 0.05f;   // a ghost for the death fade
    s->players.push_back(dead);
    auto selfp = make(99, 700, true, true, true); selfp.is_local = true;
    s->players.push_back(selfp);
    s->tracers.push_back({{960, 1000}, {960, 500}, 1.f, 1});
    s->tracers.push_back({{960, 1000}, {400, 500}, 1.f, 2});
    s->tracers.push_back({{960, 1000}, {1400, 500}, 1.f, 4});
    for (int i = 0; i < 2; ++i) {   // two fresh hits (the test frame is at t = 1100 ms): marker, damage text and log all have something to show
        HitEntry h; h.t_ms = 1050 - uint64_t(i) * 20; h.damage = 30 + i * 20; h.hp_after = i == 0 ? 0 : 70; h.head = i == 0; h.part = i == 0 ? "Head" : "Torso"; h.name = "Bot"; h.on_screen = true; h.screen = {960.f + 200.f * float(i), 500};
        s->hits.push_back(h);
    }
    DroppedWeapon d; d.on_screen = true; d.screen = {1700, 700}; d.distance_m = 6; d.ammo = 12; d.ammo_max = 30; d.name = "AWM"; d.category = 3; s->dropped.push_back(d);
    s->bomb.state = BombInfo::Planted; s->bomb.on_screen = true; s->bomb.screen = {960, 150}; s->bomb.seconds_left = 22; s->bomb.damage_hp = 60;
    GrenadeProj g; g.weapon_id = 91; g.owner_rel = 0; g.remaining_s = 1.2f; g.current_ok = true; g.current_screen = {620, 420};
    g.has_endpoint = true; g.endpoint_ok = true; g.endpoint = {860, 560}; g.path = {{540, 480}, {620, 420}, {860, 560}}; g.path_ok = {1, 1, 1};
    s->grenades.push_back(g);
    {
        GrenadeProj goff; goff.weapon_id = 91; goff.owner_rel = 2; goff.remaining_s = 1.1f; goff.offscreen = true;
        goff.offscreen_pos = {1840.f, 520.f}; goff.offscreen_angle = 0.0f;
        s->grenades.push_back(goff);
    }
    for (int k = 0; k < 5; ++k) {
        GrenadeZoneProj z; z.kind = uint8_t(k % 3); z.owner_rel = 0; z.is_active = (k >= 3);
        if (k == 3) z.kind = 1;
        if (k == 4) z.kind = 2;
        z.remaining_s = 5.0f; z.center_ok = true; z.center = {860.f + float(k) * 40.f, 560.f};
        for (int i = 0; i < 48; ++i) {
            const float a = 6.2831853f * float(i) / 48.f;
            z.ring.push_back({z.center.x + std::cos(a) * 50.f, z.center.y + std::sin(a) * 25.f});
            z.ring_ok.push_back(1);
        }
        s->grenade_zones.push_back(std::move(z));
    }
    for (int f = 0; f < 2; ++f) {
        FootstepEntry fe;
        fe.t_ms = 1000;
        fe.teammate = (f == 1);
        fe.distance_m = 15.f;
        fe.center_ok = true;
        fe.center = {600.f + 400.f * float(f), 780.f};
        for (int k = 0; k < 16; ++k) {
            const float a = 6.2831853f * float(k) / 16.f;
            fe.ring[size_t(k)] = {fe.center.x + std::cos(a) * 35.f, fe.center.y + std::sin(a) * 18.f};
            fe.ring_ok[size_t(k)] = 1;
        }
        s->footsteps.push_back(fe);
    }
    for (int tm = 0; tm < 3; ++tm) {
        TrailProj tr;
        tr.target_mask = uint8_t(1u << tm);
        tr.visible = true;
        tr.distance_m = 12.0f;
        tr.pts = {{{300.f + float(tm) * 200.f, 700.f}, true, 0.4f}, {{330.f + float(tm) * 200.f, 680.f}, true, 0.7f}, {{360.f + float(tm) * 200.f, 660.f}, true, 1.0f}};
        s->trails.push_back(std::move(tr));
    }
    {   // hidden enemy trail tests vis.trail.visible independently of vis.trail.enemy
        TrailProj htr;
        htr.target_mask = 2u; htr.visible = false; htr.distance_m = 14.0f;
        htr.pts = {{{540.f, 740.f}, true, 0.5f}, {{570.f, 720.f}, true, 0.9f}};
        s->trails.push_back(std::move(htr));
    }
    {
        JumpCircleProj jc; jc.t_ms = 950; jc.ok = true; jc.alpha = 0.75f;
        for (int k = 0; k < 24; ++k) {
            const float a = 6.2831853f * float(k) / 24.f;
            jc.ring[size_t(k)] = {700.f + std::cos(a) * 45.f, 810.f + std::sin(a) * 20.f};
            jc.ring_ok[size_t(k)] = 1;
        }
        s->jump_circles.push_back(jc);
    }
    {
        GhostSkeleton gs; gs.t_ms = 950; gs.duration_s = 1.0f; gs.kind = 1; gs.teammate = false; gs.visible = true; gs.is_kill = true;
        gs.segs = {{{500, 420}, {500, 580}, false}, {{480, 440}, {520, 440}, false}, {{500, 390}, {500, 420}, true}};
        s->ghosts.push_back(std::move(gs));
    }
    return s;
}
static int geometry(const VisualsConfig& cfg, const std::shared_ptr<WorldSnapshot>& s) {
    ImGui::NewFrame();
    SnapshotBuffer b; b.publish(s);
    esp::render(ImGui::GetBackgroundDrawList(), ImVec2(1920, 1080), 1100, cfg, b);
    const ImDrawList* dl = ImGui::GetBackgroundDrawList();
    // fold positions and colours too: a toggle that only recolours something still counts
    unsigned long long h = 1469598103934665603ull;
    for (const auto& v : dl->VtxBuffer) { h = (h ^ (unsigned long long)(v.pos.x * 4)) * 1099511628211ull; h = (h ^ (unsigned long long)(v.pos.y * 4)) * 1099511628211ull; h = (h ^ v.col) * 1099511628211ull; }
    h ^= (unsigned long long)dl->VtxBuffer.Size << 32 ^ (unsigned long long)dl->IdxBuffer.Size;
    ImGui::EndFrame();
    return int(h ^ (h >> 32));
}
int main() {
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(1920, 1080); io.IniFilename = nullptr;
    unsigned char* px; int w, h; io.Fonts->GetTexDataAsRGBA32(&px, &w, &h);
    VisualsConfig cfg; apply_defaults(cfg);
    nuar::Model model; nuar::Store store; nuar::build_model(model, store);
    nuar::init_store_from_config(store, cfg, true);
    {
        nuar::Store tracer_store = store;
        auto tracer_cfg = cfg;
        tracer_cfg.hit_tracer_targets = 5;
        nuar::init_store_from_config(tracer_store, tracer_cfg, true);
        assert(tracer_store.b("cmb.tr.self"));
        assert(!tracer_store.b("cmb.tr.enemy"));
        assert(tracer_store.b("cmb.tr.ally"));
        tracer_store.find("cmb.tr.enemy")->v[0] = 1.f;
        nuar::apply_to_config(tracer_store, tracer_cfg);
        assert(tracer_cfg.hit_tracer_targets == 7);
    }
    auto snap = scene();
    std::vector<std::string> bool_keys;
    for (const auto& d : store.defaults()) {
        const std::string& k = d.first;
        if (k.rfind("vis.", 0) != 0 && k.rfind("wld.", 0) != 0 && k.rfind("cmb.", 0) != 0) continue;
        if (!nuar::visual_setting_is_toggle(k)) continue;
        bool is_bool = true;
        if (is_bool) bool_keys.push_back(k);
    }
    // everything on
    for (const auto& k : bool_keys) store.find(k)->v[0] = 1.f;
    VisualsConfig all; apply_defaults(all); nuar::apply_to_config(store, all);
    const int base = geometry(all, snap);
    std::vector<std::string> dead;
    for (const auto& k : bool_keys) {
        auto* val = store.find(k); const float keep = val->v[0]; val->v[0] = 0.f;
        VisualsConfig c; apply_defaults(c); nuar::apply_to_config(store, c);
        const int g = geometry(c, snap);
        val->v[0] = keep;
        if (g == base) dead.push_back(k);
    }
    std::printf("toggles tested: %zu, no visible effect: %zu\n", bool_keys.size(), dead.size());
    for (const auto& k : dead) std::printf("  NO EFFECT: %s\n", k.c_str());
    // Placement ("Сторона"): moving each bound label from its default side to "Слева" (3) must change the picture.
    {
        std::vector<std::string> sides;
        // Camera shoulder offset is a world-space float, not an ESP placement.
        for (const auto& d : store.defaults()) { const std::string& k = d.first; if (k.rfind("vis.",0)==0 && k.size() > 5 && k.compare(k.size() - 5, 5, ".side") == 0 && nuar::visual_setting_status(k) == nuar::VisualSettingStatus::LocalBinding) sides.push_back(k); }
        std::printf("placements tested: %zu\n", sides.size());
        assert(sides.size() >= 8);
        int bad_sides = 0;
        for (const auto& k : sides) {
            auto* val = store.find(k); const float keep = val->v[0]; val->v[0] = 3.f;
            VisualsConfig c; apply_defaults(c); nuar::apply_to_config(store, c);
            const int g = geometry(c, snap);
            val->v[0] = keep;
            if (g == base) { std::printf("  PLACEMENT NO EFFECT: %s\n", k.c_str()); ++bad_sides; }
        }
        if (bad_sides) return 1;
    }
    // Known exceptions: blind (not read from remote pawns yet), wld.jc.land (controls producer landing vs takeoff trigger, not static snapshot render).
    const std::set<std::string> allowed = {"vis.st_blind", "wld.jc.land"};
    int bad = 0;
    for (const auto& k : dead) if (!allowed.count(k)) { std::printf("  UNEXPECTED: %s\n", k.c_str()); ++bad; }
    if (bad) return 1;
    std::puts("menu effects test passed");
    return 0;
}
