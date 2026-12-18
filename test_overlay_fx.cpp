
// ================================================================================
// Эксклюзив от @imguisource_bot
// Канал: @ImGui_Source_FIXNEY (ImGui Source)
// Резерв: @il2cpp_src (shit src 🧨)
// ================================================================================

#include "esp/overlay_fx.h"
#include <cassert>
#include <cstdio>
using namespace esp;
static int verts(ImDrawList* dl) { return dl->VtxBuffer.Size; }
int main() {
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); io.DisplaySize = ImVec2(1920, 1080); io.IniFilename = nullptr;
    unsigned char* px; int w, h; io.Fonts->GetTexDataAsRGBA32(&px, &w, &h);
    const ImVec2 disp{1920, 1080};
    auto frame = [&](auto&& body) { ImGui::NewFrame(); ImDrawList* dl = ImGui::GetBackgroundDrawList(); int n = body(dl); int v = verts(dl); ImGui::EndFrame(); return std::pair<int,int>{n, v}; };
    // crosshair: off -> nothing, each shape produces geometry centred on the screen, scoped + hide -> nothing
    WorldFx fx; fx.crosshair = false;
    { auto r0 = frame([&](ImDrawList* d) { return draw_crosshair(d, disp, fx, false); }); assert(r0.first == 0 && r0.second == 0); }
    fx.crosshair = true;
    int prev = 0;
    for (int shape = 0; shape < 4; ++shape) {
        fx.ch_shape = shape;
        auto r = frame([&](ImDrawList* d) { return draw_crosshair(d, disp, fx, false); });
        assert(r.first == 1 && r.second > 0);
        if (shape == 0) prev = r.second;
        if (shape == 3) assert(r.second < prev);   // T has three arms, the cross four
    }
    fx.ch_shape = 0; fx.ch_hide_scoped = true;
    assert(frame([&](ImDrawList* d) { return draw_crosshair(d, disp, fx, true); }).first == 0);
    fx.ch_hide_scoped = false;
    assert(frame([&](ImDrawList* d) { return draw_crosshair(d, disp, fx, true); }).first == 1);
    // outline adds geometry; all vertices stay finite and around the centre
    fx.ch_outline = false; int plain = frame([&](ImDrawList* d) { return draw_crosshair(d, disp, fx, false); }).second;
    fx.ch_outline = true; assert(frame([&](ImDrawList* d) { return draw_crosshair(d, disp, fx, false); }).second > plain);
    ImGui::NewFrame(); draw_crosshair(ImGui::GetBackgroundDrawList(), disp, fx, false);
    for (const auto& v : ImGui::GetBackgroundDrawList()->VtxBuffer) assert(std::isfinite(v.pos.x) && v.pos.x > 800 && v.pos.x < 1120 && v.pos.y > 400 && v.pos.y < 680);
    ImGui::EndFrame();
    // weather: disabled -> empty; count follows the setting (16..1000); particles stay bounded; deterministic with the same seed; type change restarts
    WorldFx wf; Weather a(7), b(7);
    a.update(0.016f, disp, wf); assert(a.count() == 0);
    wf.weather = true; wf.weather_count = 300; wf.weather_type = 0;
    for (int i = 0; i < 600; ++i) { a.update(0.016f, disp, wf); b.update(0.016f, disp, wf); }
    assert(a.count() == 300 && b.count() == 300);
    for (size_t i = 0; i < a.count(); ++i) { assert(a.particles()[i].x == b.particles()[i].x && a.particles()[i].y == b.particles()[i].y); assert(a.particles()[i].y > -300 && a.particles()[i].y < 1300 && a.particles()[i].x > -400 && a.particles()[i].x < 2400); }
    wf.weather_count = 5000; a.update(0.016f, disp, wf); assert(a.count() == 1000);
    wf.weather_count = 1; a.update(0.016f, disp, wf); assert(a.count() == 16);
    for (int type = 0; type < 3; ++type) {
        wf.weather_type = type; wf.weather_count = 200;
        for (int i = 0; i < 300; ++i) a.update(0.016f, disp, wf);
        auto r = frame([&](ImDrawList* d) { a.draw(d, disp, wf); return 0; });
        assert(a.count() == 200 && r.second > 200);
    }
    a.update(NAN, disp, wf); a.update(5.0f, disp, wf); for (const auto& p : a.particles()) assert(std::isfinite(p.x) && std::isfinite(p.y));
    wf.weather = false; a.update(0.016f, disp, wf); assert(a.count() == 0);
    // wallbang indicator: off / status None -> nothing; respects wb_show bitmask (1=penetrable, 2=blocked)
    WorldFx wbf; wbf.wallbang = false;
    assert(frame([&](ImDrawList* d) { return draw_wallbang_indicator(d, disp, wbf, 1, 0.7f); }).first == 0);
    wbf.wallbang = true; wbf.wb_show = 3;
    assert(frame([&](ImDrawList* d) { return draw_wallbang_indicator(d, disp, wbf, 0, 0.0f); }).first == 0);
    assert(frame([&](ImDrawList* d) { return draw_wallbang_indicator(d, disp, wbf, 1, 0.7f, 8, 0.12f); }).first == 1);
    assert(frame([&](ImDrawList* d) { return draw_wallbang_indicator(d, disp, wbf, 2, 0.0f, 10, 0.35f); }).first == 1);
    wbf.wb_show = 1;
    assert(frame([&](ImDrawList* d) { return draw_wallbang_indicator(d, disp, wbf, 2, 0.0f); }).first == 0);
    wbf.wb_show = 2;
    assert(frame([&](ImDrawList* d) { return draw_wallbang_indicator(d, disp, wbf, 1, 0.7f); }).first == 0);
    // 2D radar: off / missing pose -> nothing; active with local pose and enemy/ally -> draws bounded geometry
    WorldFx rf; VisualsConfig cfg{}; WorldSnapshot snap;
    snap.screen = {1920, 1080};
    PlayerEsp enemy{}; enemy.id = 2; enemy.alive = true; enemy.feet = {10, 0, 20}; enemy.visible = true;
    PlayerEsp far_enemy{}; far_enemy.id = 3; far_enemy.alive = true; far_enemy.feet = {200, 0, -200}; far_enemy.visible = false;
    snap.players.push_back(enemy); snap.players.push_back(far_enemy);
    assert(frame([&](ImDrawList* d) { return draw_radar(d, disp, rf, cfg, snap); }).first == 0);
    rf.radar = true;
    assert(frame([&](ImDrawList* d) { return draw_radar(d, disp, rf, cfg, snap); }).first == 0);
    snap.local_pose_valid = true; snap.local_pos = {0, 0, 0}; snap.local_yaw_rad = 0.5f;
    auto rr = frame([&](ImDrawList* d) { return draw_radar(d, disp, rf, cfg, snap); });
    assert(rr.first == 1 && rr.second > 20);
    std::puts("overlay_fx tests passed");
}
