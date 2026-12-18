
// ================================================================================
// Telegram Hub: @imguisource_bot / ImGui Source @ImGui_Source_FIXNEY / shit src 🧨 @il2cpp_src
// ================================================================================

// Headless smoke test: runs the real drawers on an ImGui context without a GPU and checks that geometry is produced.
// This proves the drawing code runs and emits primitives; it does NOT prove how it looks inside the game.
#include <cassert>
#include <cstdio>
#include <limits>
#include "../src/esp/esp_config.h"
#include "../src/esp/renderer.h"
#include "../src/ui/nuar/bind.h"
#include "../src/ui/nuar/model.h"
namespace nuar { void build_model(Model&, Store&); }
using namespace esp;
static int verts(const VisualsConfig& cfg, std::shared_ptr<WorldSnapshot> s, uint64_t now, int* drawn = nullptr) {
    ImGui::NewFrame();
    SnapshotBuffer b; b.publish(s);
    const int n = esp::render(ImGui::GetBackgroundDrawList(), ImVec2(1920, 1080), now, cfg, b);
    if (drawn) *drawn = n;
    const int v = ImGui::GetBackgroundDrawList()->VtxBuffer.Size;
    for (const auto& vertex : ImGui::GetBackgroundDrawList()->VtxBuffer) {
        assert(finite_f(vertex.pos.x) && finite_f(vertex.pos.y));
    }
    ImGui::EndFrame();
    return v;
}
int main() {
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(1920, 1080); io.IniFilename = nullptr;
    unsigned char* px; int w, h; io.Fonts->GetTexDataAsRGBA32(&px, &w, &h);
    VisualsConfig cfg; apply_defaults(cfg);
    auto snap = std::make_shared<WorldSnapshot>();
    snap->screen = {1920, 1080}; snap->timestamp_ms = 1000;
    PlayerEsp p; p.id = 1; p.distance_m = 25; p.has_vitals = true; p.hp = 70; p.armor = 50; p.name = "Bot"; p.has_weapon = true; p.weapon = "AKR"; p.ammo = 20; p.ammo_max = 30;
    auto& s = p.screen; s.rect_left = 900; s.rect_right = 1020; s.rect_top = 300; s.rect_bottom = 800; s.rect_visible = true;
    s.head = {960, 330, 10}; s.feet = {960, 780, 10}; s.head_ok = true;
    snap->players.push_back(p);
    int drawn = 0;
    const int v_box = verts(cfg, snap, 1100, &drawn);
    assert(drawn == 1 && v_box > 100);                       // box + outline + bars + labels
    // stale snapshot -> nothing
    assert(verts(cfg, snap, 1600, &drawn) == 0 && drawn == 0);
    auto invalid = std::make_shared<WorldSnapshot>(*snap);
    invalid->screen.x = std::numeric_limits<float>::infinity();
    assert(verts(cfg, invalid, 1100, &drawn) == 0 && drawn == 0);
    invalid->screen.x = std::numeric_limits<float>::quiet_NaN();
    assert(verts(cfg, invalid, 1100, &drawn) == 0 && drawn == 0);
    invalid->screen.x = std::numeric_limits<float>::min();
    assert(verts(cfg, invalid, 1100, &drawn) == 0 && drawn == 0);
    auto broken = std::make_shared<WorldSnapshot>(*snap);
    broken->players[0].screen.box3d_ok = true;
    broken->players[0].screen.box3d.p[0].x = std::numeric_limits<float>::infinity();
    VisualsConfig three = cfg; three.box_style = 4;
    verts(three, broken, 1100);
    // enabled=0 -> nothing
    VisualsConfig off = cfg; off.enabled = 0;
    assert(verts(off, snap, 1100) == 0);
    // only_visible hides a hidden player
    auto hidden = std::make_shared<WorldSnapshot>(*snap); hidden->players[0].visible = false;
    VisualsConfig ov = cfg; ov.only_visible = 1;
    assert(verts(ov, hidden, 1100, &drawn) == 0 && drawn == 0);
    // hit feedback: nothing while the toggles are off; each part produces geometry; it works with the ESP master switch off; expired entries vanish
    {
        auto hs = std::make_shared<WorldSnapshot>(); hs->screen = {1920, 1080}; hs->timestamp_ms = 1000;
        HitEntry h; h.t_ms = 1000; h.damage = 42; h.head = true; h.part = "Head"; h.name = "Bot"; h.on_screen = true; h.screen = {960, 500};
        hs->hits.push_back(h);
        VisualsConfig base = cfg; base.enabled = 0; base.hit_marker = base.damage_text = base.hit_log = 0;
        assert(verts(base, hs, 1100) == 0);
        VisualsConfig m = base; m.hit_marker = 1;  const int vm = verts(m, hs, 1100); assert(vm > 0);
        VisualsConfig t = base; t.damage_text = 1; const int vt = verts(t, hs, 1100); assert(vt > 0);
        VisualsConfig l = base; l.hit_log = 1;     const int vl = verts(l, hs, 1100); assert(vl > 0);
        VisualsConfig all = base; all.hit_marker = all.damage_text = all.hit_log = 1;
        assert(verts(all, hs, 1100) == vm + vt + vl);
        assert(verts(all, hs, 1000 + 4000) == 0);                       // snapshot is stale anyway
        auto old = std::make_shared<WorldSnapshot>(*hs); old->timestamp_ms = 5000; old->hits[0].t_ms = 1000;
        assert(verts(all, old, 5100) == 0);                              // hit is 4.1 s old: past every duration
        VisualsConfig fields = l; fields.hit_log_fields = 0; assert(verts(fields, hs, 1100) == 0);
        auto off_screen = std::make_shared<WorldSnapshot>(*hs); off_screen->hits[0].on_screen = false;
        assert(verts(t, off_screen, 1100) == 0);                         // floating text needs a screen position
        VisualsConfig glow = m; glow.hit_marker_soft_glow = 1; assert(verts(glow, hs, 1100) > vm);
        auto bad = std::make_shared<WorldSnapshot>(*hs); bad->hits[0].screen = {std::numeric_limits<float>::quiet_NaN(), 1};
        verts(t, bad, 1100);
    }
    // tracer: kind mask gating and clipping (segment fully outside the display is dropped)
    auto tr = std::make_shared<WorldSnapshot>(); tr->screen = {1920, 1080}; tr->timestamp_ms = 1000;
    tr->tracers.push_back({{100, 100}, {900, 600}, 1.0f, 2});
    VisualsConfig tc = cfg; tc.hit_tracer_targets = 2;
    assert(verts(tc, tr, 1100) > 0);
    tc.hit_tracer_targets = 4; assert(verts(tc, tr, 1100) == 0);           // enemy-only tracer, ally mask
    tr->tracers[0] = {{-500, -500}, {-100, -50}, 1.0f, 2}; tc.hit_tracer_targets = 2;
    assert(verts(tc, tr, 1100) == 0);                                       // fully outside
    // bomb and dropped weapons
    auto wd = std::make_shared<WorldSnapshot>(); wd->screen = {1920, 1080}; wd->timestamp_ms = 1000;
    wd->bomb.state = BombInfo::Planted; wd->bomb.seconds_left = 20; wd->bomb.on_screen = true; wd->bomb.screen = {960, 200};
    DroppedWeapon d; d.on_screen = true; d.screen = {500, 500}; d.distance_m = 5; d.ammo = 5; d.ammo_max = 30; d.name = "AWM"; d.category = 1; wd->dropped.push_back(d);
    assert(verts(cfg, wd, 1100) > 100);
    wd->bomb.damage_hp = std::numeric_limits<float>::infinity();
    wd->bomb.screen.x = std::numeric_limits<float>::quiet_NaN();
    wd->dropped[0].distance_m = std::numeric_limits<float>::quiet_NaN();
    assert(verts(cfg, wd, 1100) == 0);
    // footsteps (sub_267F22C): enemy/ally mask, max distance, duration expiry
    {
        auto fs = std::make_shared<WorldSnapshot>(); fs->screen = {1920, 1080}; fs->timestamp_ms = 1000;
        FootstepEntry fe; fe.t_ms = 1000; fe.teammate = false; fe.distance_m = 18.f;
        fe.center_ok = true; fe.center = {800, 700};
        for (int k = 0; k < 16; ++k) {
            const float a = 6.2831853f * float(k) / 16.f;
            fe.ring[size_t(k)] = {fe.center.x + std::cos(a) * 30.f, fe.center.y + std::sin(a) * 15.f};
            fe.ring_ok[size_t(k)] = 1;
        }
        fs->footsteps.push_back(fe);
        VisualsConfig fc = cfg; fc.footsteps = 1; fc.footstep_targets = 1; fc.footstep_duration = 3.f; fc.footstep_max_distance = 50.f;
        assert(verts(fc, fs, 1200) > 0);
        fc.footstep_targets = 2; assert(verts(fc, fs, 1200) == 0);  // enemy step with ally-only mask
        fc.footstep_targets = 1; fc.footstep_max_distance = 10.f; assert(verts(fc, fs, 1200) == 0);  // beyond range
        fc.footstep_max_distance = 50.f; fs->timestamp_ms = 5000;
        assert(verts(fc, fs, 5100) == 0);  // expired (> 3.0s)
    }
    // Exercise the real menu model and its configuration bridge with a synthetic scene.
    nuar::Model model; nuar::Store store; nuar::build_model(model, store);
    nuar::init_store_from_config(store, cfg, true);
    assert(store.load("vis.box.type=3\nvis.health.pos=2\nvis.armor.pos=3\nvis.lines.origin=1\nvis.lines.target=2\nvis.arrows.size=0.5\nvis.distance.color=1,0,1,1\nvis.health.color_full=0,1,0,1\n") == 8);
    VisualsConfig mapped = cfg; nuar::apply_to_config(store, mapped);
    assert(mapped.box_style == 4 && mapped.health_bar_position == 3 && mapped.armor_bar_position == 2);
    assert(mapped.snapline_origin == 2 && mapped.snapline_target == 1);
    assert(mapped.offscreen_arrow_size == 0.5f && mapped.distance_color.b == 1.f && mapped.distance_color.g == 0.f);
    assert(store.load("vis.box.thickness=1e30\nvis.distance.color=2,-1,0.5,1\n") == 2);
    nuar::apply_to_config(store, mapped);
    assert(mapped.box_thickness == 4.f && mapped.distance_color.r == 1.f && mapped.distance_color.g == 0.f);
    auto geometry = std::make_shared<WorldSnapshot>(*snap);
    mapped.box=0; mapped.head_dot_size=0; mapped.name=0; mapped.weapon=0; mapped.health_bar=0; mapped.armor_bar=0;
    mapped.health_text=0; mapped.armor_text=0; mapped.snaplines=0; mapped.ping=0; mapped.money=0; mapped.distance=1; mapped.text_outline=0;
    mapped.distance_color={1,0,1,1};
    ImGui::NewFrame(); SnapshotBuffer only_text; only_text.publish(geometry);
    esp::render(ImGui::GetBackgroundDrawList(), ImVec2(1920,1080), 1100, mapped, only_text);
    auto* dl=ImGui::GetBackgroundDrawList(); assert(dl->VtxBuffer.Size>0);
    for (const auto& v : dl->VtxBuffer) assert((v.col & 0x00ffffffu)==0x00ff00ffu);
    ImGui::EndFrame();
    mapped.distance=0; assert(verts(mapped,geometry,1100,&drawn)==0 && drawn==0);
    // Isolate each label and verify absent data does not become a fabricated zero.
    auto missing = std::make_shared<WorldSnapshot>(*geometry);
    auto& absent = missing->players.front();
    absent.distance_m = std::numeric_limits<float>::quiet_NaN();
    absent.money = -1; absent.ping_ms = -1; absent.hp = -1; absent.armor = -1;
    mapped.money=1; mapped.ping=1; mapped.health_text=1; mapped.armor_text=1; mapped.distance=1;
    assert(verts(mapped,missing,1100)==0);
    absent.money=0; absent.has_vitals=false;
    assert(verts(mapped,missing,1100)>0);
    absent.money=-1; absent.ping_ms=0;
    assert(verts(mapped,missing,1100)>0);
    mapped.money=0; mapped.ping=0; mapped.health_text=0; mapped.armor_text=0; mapped.distance=0;
    // Explicit synthetic pose data, never inferred from missing game information.
    assert(store.load("vis.skeleton=1\nvis.skeleton.parts=0\nvis.skeleton.thickness=2\nvis.skeleton.joints=0\nvis.skeleton.color.visible=0,1,0,1\n") == 5);
    VisualsConfig pose=cfg; nuar::apply_to_config(store,pose);
    pose.box=pose.name=pose.distance=pose.weapon=pose.health_bar=pose.armor_bar=pose.health_text=pose.armor_text=pose.snaplines=pose.ping=pose.money=0;
    pose.head_dot_size=0; pose.outline=0;
    assert(pose.skeleton && pose.skeleton_thickness==2.f && pose.enemy_skeleton_visible_color.g==1.f);
    assert(verts(pose,geometry,1100)==0);
    auto posed=std::make_shared<WorldSnapshot>(*geometry);
    posed->players[0].preview_pose={{{950,400},{960,500},false},{{960,330},{960,380},true},{{NAN,0},{0,10},false}};
    const int body=verts(pose,posed,1100); assert(body>0);
    ImGui::NewFrame(); SnapshotBuffer pose_buffer; pose_buffer.publish(posed);
    esp::render(ImGui::GetBackgroundDrawList(), {1920,1080},1100,pose,pose_buffer);
    for(const auto& v:ImGui::GetBackgroundDrawList()->VtxBuffer) {
        assert((v.col & 0x00ffffffu)==0x0000ff00u);
        assert(v.pos.x>=946.f && v.pos.x<=964.f && v.pos.y>=396.f && v.pos.y<=504.f);
    }
    ImGui::EndFrame();
    pose.skeleton_joints=1; assert(verts(pose,posed,1100)>body);
    pose.skeleton_joints=0; pose.skeleton_parts=1; assert(verts(pose,posed,1100)>0);
    pose.skeleton_parts=0; pose.skeleton_joints=0;
    auto team=std::make_shared<WorldSnapshot>(*posed); team->players[0].teammate=true;
    pose.include_teammates=0; assert(verts(pose,team,1100)==0);
    pose.include_teammates=1; assert(verts(pose,team,1100)>0);
    pose.skeleton=0; pose.box=1; pose.box_style=4;
    const int fallback=verts(pose,geometry,1100); assert(fallback>0);
    auto cube=std::make_shared<WorldSnapshot>(*geometry);
    auto& cube_screen=cube->players[0].screen;
    cube_screen.box3d_ok=true;
    cube_screen.box3d={{{900,780},{1000,780},{1020,760},{920,760},{900,330},{1000,330},{1020,310},{920,310}}};
    assert(verts(pose,cube,1100)>fallback);
    cube_screen.box3d.p[0].x=NAN; assert(verts(pose,cube,1100)==fallback);
    cube_screen.box3d={}; assert(verts(pose,cube,1100)==fallback);
    pose.box_style=0; pose.distance_fade=1; pose.distance_fade_ignore_visible=0; pose.distance_fade_start=10; pose.distance_fade_end=50;
    auto far=std::make_shared<WorldSnapshot>(*geometry); far->players[0].distance_m=50;
    assert(verts(pose,far,1100)==0);
    far->players[0].distance_m=30;
    pose.enemy_box_visible_color={1,0,0,1};
    ImGui::NewFrame(); SnapshotBuffer faded; faded.publish(far);
    esp::render(ImGui::GetBackgroundDrawList(), {1920,1080},1100,pose,faded);
    unsigned max_alpha=0;
    for(const auto& v:ImGui::GetBackgroundDrawList()->VtxBuffer) {
        assert((v.col&0x00ffffffu)==0x000000ffu);
        max_alpha=std::max(max_alpha,unsigned(v.col>>24));
    }
    assert(max_alpha==128);
    ImGui::EndFrame();
    far->players[0].distance_m=NAN; assert(verts(pose,far,1100)>0);
    far->players[0].distance_m=100;
    pose.distance_fade_start=50; pose.distance_fade_end=10;
    assert(verts(pose,far,1100)>0);
    // Reuse one buffer across frames to verify source loss and scene replacement.
    auto render_current = [&](const SnapshotBuffer& b, const VisualsConfig& c, uint64_t now) {
        ImGui::NewFrame();
        auto* draw = ImGui::GetBackgroundDrawList();
        const int count = render(draw, {1920,1080}, now, c, b);
        for (const auto& v : draw->VtxBuffer) assert(finite_f(v.pos.x) && finite_f(v.pos.y));
        int n = draw->VtxBuffer.Size;
        ImGui::EndFrame();
        return std::pair<int,int>{count,n};
    };
    assert(nuar::visual_setting_status("vis.skeleton") == nuar::VisualSettingStatus::Partial);
    assert(nuar::visual_setting_status("vis.fade_death") == nuar::VisualSettingStatus::LocalBinding);
    assert(nuar::visual_setting_status("vis.show") == nuar::VisualSettingStatus::LocalBinding);   // visibility comes from Physics.Linecast now
    assert(nuar::visual_setting_status("vis.st_scope") == nuar::VisualSettingStatus::LocalBinding && nuar::visual_setting_status("vis.st_blind") == nuar::VisualSettingStatus::Partial);
    assert(nuar::visual_setting_status("vis.box") == nuar::VisualSettingStatus::LocalBinding);
    auto saved = store.dump();
    nuar::Store restored; nuar::Model restored_model;
    nuar::build_model(restored_model, restored);
    nuar::init_store_from_config(restored, cfg, true);
    assert(restored.load(saved) == int(restored.defaults().size()));
    VisualsConfig replay = cfg;
    nuar::apply_to_config(restored, replay);
    assert(replay.box_style == 4 && replay.health_bar_position == 3 && replay.armor_bar_position == 2 && replay.box_thickness == 4.f);
    assert(replay.distance_color.g == 0.f && replay.distance_color.b == 0.5f);
    SnapshotBuffer live;
    assert(render_current(live, cfg, 1100).second == 0);
    live.publish(snap);
    assert(render_current(live, cfg, 1100).first == 1);
    auto scene = std::make_shared<WorldSnapshot>(*snap);
    scene->timestamp_ms = 1200;
    scene->players.resize(128, p);
    for (size_t i = 0; i < scene->players.size(); ++i) scene->players[i].id = i+1;
    live.publish(scene);
    assert(render_current(live, cfg, 1200).first == 128);
    auto cleared = std::make_shared<WorldSnapshot>();
    cleared->screen = {1280,720}; cleared->timestamp_ms = 1300;
    live.publish(cleared);
    assert(render_current(live, cfg, 1300).second == 0);
    live.publish(nullptr);
    assert(render_current(live, cfg, 1300).second == 0);
    std::puts("autonomous scene tests passed (configuration reload, 128 records, scene change and unavailable source)");
    ImGui::DestroyContext();
    std::puts("render smoke tests passed");
}
