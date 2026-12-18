
// ================================================================================
// >> TG BOT: @imguisource_bot
// >> CHANNEL: @ImGui_Source_FIXNEY (ImGui Source)
// >> BACKUP: @il2cpp_src (shit src 🧨)
// ================================================================================

#include "esp/world_fx.h"
#include "ui/nuar/bind.h"
#include "ui/nuar/model.h"
#include <cassert>
#include <cstdio>
namespace nuar { void build_model(Model&, Store&); }
using namespace esp;
static bool near(float a, float b, float e = 1e-4f) { return std::fabs(a - b) <= e; }
int main() {
    nuar::Model m; nuar::Store s; nuar::build_model(m, s);
    WorldFx f; nuar::apply_to_world_fx(s, f);
    // menu defaults: everything off, slider defaults as shown in the menu
    assert(!screen_pass_enabled(f) && !camera_fx_enabled(f) && !f.weather && !f.crosshair);
    assert(near(f.saturation, 0.2f) && near(f.contrast, 0.1f) && near(f.bloom_intensity, 3.f) && near(f.bloom_threshold, 0.75f));
    // Camera settings reach the runtime snapshot independently of ESP master.
    s.find("cam.third")->v[0]=1; s.find("cam.third.knife")->v[0]=1;
    s.find("cam.third.dist")->v[0]=7.5f; s.find("cam.third.side")->v[0]=-.8f;
    s.find("vis.esp")->v[0]=0;
    nuar::apply_to_world_fx(s,f);
    assert(f.third_person&&f.knife_first_person&&camera_fx_enabled(f));
    assert(near(f.camera_distance,7.5f)&&near(f.shoulder_offset,-.8f));
    VisualsConfig cfg{};nuar::apply_to_config(s,cfg);
    assert(!cfg.enabled&&cfg.third_person&&cfg.third_person_knife_first_person);
    assert(cfg.third_person_camera_distance==7.5f&&near(cfg.third_person_shoulder_offset,-.8f));
    nuar::Store imported;nuar::Model imported_model;nuar::build_model(imported_model,imported);
    nuar::init_store_from_config(imported,cfg,false);WorldFx restored;nuar::apply_to_world_fx(imported,restored);
    assert(restored.third_person&&restored.knife_first_person&&restored.camera_distance==7.5f&&near(restored.shoulder_offset,-.8f));
    s.find("cam.third.dist")->v[0]=100; s.find("cam.third.side")->v[0]=-100;
    nuar::apply_to_world_fx(s,f);assert(f.camera_distance==7.5f&&f.shoulder_offset==-1);
    s.find("cam.third.dist")->v[0]=NAN;nuar::apply_to_world_fx(s,f);assert(f.camera_distance==1.6f);
    s.find("cam.third")->v[0]=0;nuar::apply_to_world_fx(s,f);assert(!f.third_person);
    // each switch turns on its own part
    
    s.find("wld.fullbright")->v[0] = 1.f; nuar::apply_to_world_fx(s, f); assert(f.fullbright && screen_pass_enabled(f));
    s.find("wld.fullbright")->v[0] = 0.f; s.find("wld.night")->v[0] = 40.f; nuar::apply_to_world_fx(s, f); assert(near(f.night, 0.4f) && screen_pass_enabled(f));
    s.find("wld.night")->v[0] = 0.f;
    s.find("wld.color")->v[0] = 1.f; s.find("wld.cc.temp")->v[0] = -50.f; nuar::apply_to_world_fx(s, f);
    assert(f.grade && near(f.temperature, -0.5f));
    PostParams p = compute_post_params(f);
    assert(near(p.saturation, 1.2f) && near(p.contrast, 1.1f) && near(p.temperature, -0.5f) && near(p.bloom, 0.f) && near(p.night, 0.f) && near(p.lift, 0.f));
    // out-of-range / non-finite values are clamped, never passed on
    s.find("wld.cc.sat")->v[0] = 500.f; s.find("wld.night")->v[0] = NAN; nuar::apply_to_world_fx(s, f);
    assert(near(f.saturation, 1.f) && near(f.night, 0.f));
    WorldFx weird; weird.grade = true; weird.saturation = NAN; weird.bloom = true; weird.bloom_intensity = INFINITY;
    PostParams pw = compute_post_params(weird); assert(near(pw.saturation, 1.f) && near(pw.bloom, 0.f));
    // fog distance options of the menu: 0-60, 0-30, 0-120
    s.find("wld.fog")->v[0] = 1.f; for (int i = 0; i < 3; ++i) { s.find("wld.fog.dist")->v[0] = float(i); nuar::apply_to_world_fx(s, f); assert(f.fog && f.fog_start == 0.f && f.fog_end == (i == 0 ? 60.f : i == 1 ? 30.f : 120.f)); }
    s.find("cam.fov")->v[0] = 1.f; s.find("cam.stretch")->v[0] = 1.f; nuar::apply_to_world_fx(s, f); assert(f.fov && f.stretch && camera_fx_enabled(f));
    s.find("cam.no_zoom")->v[0] = 1.f;
    s.find("cam.wx")->v[0] = 0.25f; s.find("cam.wy")->v[0] = -0.15f; s.find("cam.wz")->v[0] = 0.4f;
    s.find("cam.wfov")->v[0] = 1.f; s.find("cam.wfov.val")->v[0] = 80.f;
    nuar::apply_to_world_fx(s, f);
    assert(f.remove_scope_zoom && near(f.viewmodel_x, 0.25f) && near(f.viewmodel_y, -0.15f) && near(f.viewmodel_z, 0.4f)
        && f.viewmodel_fov && near(f.viewmodel_fov_deg, 80.f));
    {
        VisualsConfig vc{}; nuar::apply_to_config(s, vc);
        assert(vc.remove_scope_zoom && vc.viewmodel_fov && near(vc.viewmodel_fov_value, 80.f));
        assert(near(vc.viewmodel_x, 0.25f) && near(vc.viewmodel_y, -0.15f) && near(vc.viewmodel_z, 0.4f));
    }
    // crosshair, wallbang and weather read their own keys
    s.find("cam.crosshair")->v[0] = 1.f; s.find("cam.ch.shape")->v[0] = 3.f; s.find("cam.ch.size")->v[0] = 99.f; nuar::apply_to_world_fx(s, f);
    assert(f.crosshair && f.ch_shape == 3 && f.ch_size == 40.f);
    s.find("cam.wallbang")->v[0] = 1.f; s.find("cam.wb.show")->v[0] = 1.f; s.find("cam.wb.scale")->v[0] = 1.5f; nuar::apply_to_world_fx(s, f);
    assert(f.wallbang && f.wb_show == 1 && near(f.wb_scale, 1.5f));
    s.find("vis.radar")->v[0] = 1.f; nuar::apply_to_world_fx(s, f); assert(f.radar);
    s.find("wld.weather")->v[0] = 1.f; s.find("wld.we.type")->v[0] = 1.f; s.find("wld.we.count")->v[0] = 5000.f; nuar::apply_to_world_fx(s, f);
    assert(f.weather && f.weather_type == 1 && f.weather_count == 1000);
    std::puts("world_fx tests passed");
}
