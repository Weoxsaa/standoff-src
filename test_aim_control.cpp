
// ================================================================================
// Телеграм экосистема:
// - Бот: t.me/imguisource_bot
// - Канал 1: t.me/ImGui_Source_FIXNEY (ImGui Source)
// - Канал 2: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#include "core/aim_control.h"
#include "core/aim_motion.h"
#include "core/aim_scope.h"
#include "ui/nuar/aim_bind.h"
#include "ui/nuar/model.h"
#include "game/smoke_service.h"
#include "fake_mem.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <vector>

namespace nuar { void build_model(Model&, Store&); }

namespace {
bool near(float a, float b) { return std::fabs(a-b) < 0.002f; }
aim::Frame frame() {
    aim::Frame f;
    f.now_ms = 1000; f.generation = 1; f.local_alive = true; f.input_active = true;
    f.pose.rows = {{{1,0,0},{0,1,0},{0,0,1},{1,0,0},{0,1,0},{0,0,1}}};
    f.pose.minimum_pitch = -89; f.pose.maximum_pitch = 89;
    f.candidates.push_back({1,{1,0,10},100,true,true,true,true,false,true,false});
    return f;
}
}

int main() {
    using namespace aim;
    assert((game::net::NetId{0x01010002,1,1,2}.consistent()));
    assert((!game::net::NetId{0x01010002,2,1,2}.consistent()));
    assert((!game::net::NetId{}.consistent()));
    Config c; c.enabled = true; c.on_fire = false; c.smoothness = 1; c.fov_degrees = 30;
    Controller control;
    Frame f = frame();
    auto d = control.update(c,f,1.0f/60);
    assert(d.state == State::Ready && !d.silent && d.target == 1 && d.angles.yaw > 5);
    {
        // Full azimuth coverage: the old area test only used a front-facing
        // point marked off-screen, which could not catch a rear-target failure.
        for (int mode : {0,2}) for (int pitch : {-60,0,60}) for (int yaw=-180;yaw<180;yaw+=15) {
            auto input=frame();
            Config config=c; config.mode=mode; config.area=2; config.fov_degrees=1;
            const float p=float(pitch)/57.296f,y=float(yaw)/57.296f;
            input.candidates[0].point={10*std::cos(p)*std::sin(y),-10*std::sin(p),10*std::cos(p)*std::cos(y)};
            input.candidates[0].on_screen=false;
            Controller full_circle;
            const auto actual=full_circle.update(config,input,1.f/60);
            assert(actual.state==State::Ready && actual.silent==(mode==2));
            assert(std::fabs(normalize_degrees(actual.angles.yaw-float(yaw)))<0.005f);
            assert(std::fabs(actual.angles.pitch-float(pitch))<0.005f);
        }
        for (int mode : {0,2}) {
            auto input=frame(); input.candidates[0].point={8,0,10};
            Config config=c; config.mode=mode; config.fov_degrees=1;
            Controller areas;
            assert(areas.update(config,input,0.016f).state==State::NoTarget);
            config.area=1;
            assert(areas.update(config,input,0.016f).state==State::Ready);
            input.candidates[0].on_screen=false;
            assert(areas.update(config,input,0.016f).state==State::NoTarget);
            config.area=2;
            assert(areas.update(config,input,0.016f).state==State::Ready);
            // A saved circle radius of zero must not disable the other areas.
            config.fov_degrees=0;
            assert(areas.update(config,input,0.016f).state==State::Ready);
            config.area=1; input.candidates[0].on_screen=true;
            assert(areas.update(config,input,0.016f).state==State::Ready);
            config.area=0;
            assert(areas.update(config,input,0.016f).state==State::InvalidFrame);
        }
        auto input=frame(); Config config=c; config.mode=2;
        TargetSolution before,after;
        assert(solve_candidate(config,input,input.candidates[0],before));
        input.candidates[0].point={8,0,10}; // target moved between local update and capture
        assert(!solve_candidate(config,input,input.candidates[0],after)); // outside circle
        config.area=1;
        assert(solve_candidate(config,input,input.candidates[0],after) && after.angles.yaw>before.angles.yaw+30);
        input.candidates[0].on_screen=false;
        assert(!solve_candidate(config,input,input.candidates[0],after));
        config.area=2; input.candidates[0].point={0,0,-10};
        assert(solve_candidate(config,input,input.candidates[0],after) && std::fabs(after.angles.yaw)>179);
        input.candidates[0].visible=false;
        assert(!solve_candidate(config,input,input.candidates[0],after));
        config.through_walls=true; input.candidates[0].smoke_blocked=true;
        assert(!solve_candidate(config,input,input.candidates[0],after));
        input.candidates[0].smoke_blocked=false; input.candidates[0].health=0;
        assert(!solve_candidate(config,input,input.candidates[0],after));
    }
    f.input_active = false;
    assert(control.update(c,f,0.01f).state == State::InvalidFrame);
    f.input_active = true;
    c.inertia_percent = 50; control.reset();
    d = control.update(c,f,1.0f/60);
    assert(d.state == State::Ready && d.angles.yaw > 0 && d.angles.yaw < 5);
    c.inertia_percent = 0;
    c.mode = 2; c.smoothness = 20;
    d = control.update(c,f,1.0f/60);
    assert(d.state == State::Ready && d.silent && near(d.angles.yaw,5.7106f));
    c.on_fire = true;
    // Silent keeps the target armed without fire (the trigger "by aim" relies on it); fire is gated at shot time.
    assert(control.update(c,f,0.01f).state == State::Ready);
    c.mode = 0;
    assert(control.update(c,f,0.01f).state == State::WaitingForFire);
    c.mode = 2;
    f.fire_known = true; f.firing = true;
    assert(control.update(c,f,0.01f).state == State::Ready);
    c.scoped_only = true;
    assert(control.update(c,f,0.01f).state == State::WaitingForScope);
    f.scoped = true;
    assert(control.update(c,f,0.01f).state == State::Ready);
    c.on_fire = c.scoped_only = false;
    {
        // Silent: instant at any moment — no reaction, switch delay, movement/air pause or readiness wait.
        Config sc = c; sc.mode = 2; sc.reaction_ms = 500; sc.switch_ms = 500; sc.pause_mode = 2; sc.ready_only = true;
        sc.on_fire = true;
        Controller sil; auto in = frame();
        in.moving_known = true; in.moving = true; in.grounded_known = true; in.grounded = false;
        in.weapon_ready_known = true; in.weapon_ready = false; in.fire_known = true; in.firing = false;
        auto r = sil.update(sc, in, 0.016f);
        assert(r.state == State::Ready && r.silent && r.target == 1 && r.aim_settled);
        in.now_ms += 16; in.candidates[0].health = 0;
        auto rival = frame().candidates[0]; rival.id = 2; rival.point = {0.5f, 0, 10};
        in.candidates.push_back(rival);
        r = sil.update(sc, in, 0.016f);
        assert(r.state == State::Ready && r.target == 2);   // switches immediately
        sc.pause_mode = 1;
        assert(sil.update(sc, in, 0.016f).state == State::Ready);
        // Non-silent still honours pause / reaction.
        Config nc = sc; nc.mode = 0; nc.on_fire = false; nc.ready_only = false;
        Controller norm;
        assert(norm.update(nc, in, 0.016f).state == State::NoTarget);
    }
    c.mode = 0;
    c.reaction_ms = 200; control.reset(); f = frame();
    assert(control.update(c,f,0.01f).state == State::Reacting);
    f.now_ms += 199;
    assert(control.update(c,f,0.01f).state == State::Reacting);
    f.now_ms += 1;
    assert(control.update(c,f,0.01f).state == State::Ready);
    f.now_ms += 251;
    assert(control.update(c,f,0.01f).state == State::Reacting);  // stale acquisition restarts reaction
    c.reaction_ms = 0; c.switch_ms = 100; control.reset(); f = frame();
    assert(control.update(c,f,0.01f).target == 1);
    f.now_ms += 10; f.candidates.push_back({2,{0,0,10},100,true,true,true,true,false,true,false});
    assert(control.update(c,f,0.01f).target == 1);
    f.now_ms += 99;
    assert(control.update(c,f,0.01f).target == 1);
    f.now_ms += 1;
    assert(control.update(c,f,0.01f).target == 2);
    f.candidates[1].health = 0;
    assert(control.update(c,f,0.01f).target == 1);
    f.candidates[0].enemy = false;
    assert(control.update(c,f,0.01f).state == State::NoTarget);
    f = frame(); c.fov_degrees = 1;
    assert(control.update(c,f,0.01f).state == State::NoTarget);
    c.area = 1; f.candidates[0].on_screen = false;
    assert(control.update(c,f,0.01f).state == State::NoTarget);
    c.area = 2;
    assert(control.update(c,f,0.01f).state == State::Ready);
    f.candidates[0].visible = false;
    assert(control.update(c,f,0.01f).state == State::NoTarget);
    c.through_walls = true;
    assert(control.update(c,f,0.01f).state == State::Ready);
    f.candidates[0].smoke_blocked = true;
    assert(control.update(c,f,0.01f).state == State::NoTarget);
    f.candidates[0].smoke_blocked = false; f.candidates[0].smoke_known = false;
    assert(control.update(c,f,0.01f).state == State::NoTarget);
    c.through_smoke = true;
    assert(control.update(c,f,0.01f).state == State::Ready);
    f.candidates[0].invulnerable = true;
    assert(control.update(c,f,0.01f).state == State::NoTarget);
    f.candidates[0].invulnerable = false; f.candidates[0].invulnerability_known = false;
    assert(control.update(c,f,0.01f).state == State::NoTarget);
    c.ignore_invulnerable = false;
    assert(control.update(c,f,0.01f).state == State::Ready);
    c.max_distance = 1;
    assert(control.update(c,f,0.01f).state == State::NoTarget);
    c.unavailable_setting = "test";
    assert(control.update(c,f,0.01f).state == State::UnavailableSetting);
    c.enabled = false;
    assert(control.update(c,f,0.01f).state == State::Disabled);
    c = Config{}; c.enabled = true; c.on_fire = false; c.mode = 1; c.smoothness = 1; c.fov_degrees = 30;
    f = frame(); control.reset();
    assert(control.update(c,f,0.01f).state == State::Reacting);
    f.now_ms += 16; f.pose.current.yaw = 1;
    d = control.update(c,f,0.01f);
    assert(d.state == State::Ready && d.angles.yaw > 1 && d.angles.yaw <= 2.001f);

    nuar::Model model; nuar::Store store; nuar::build_model(model,store);
    size_t combat_keys = 0;
    for (const auto& entry : store.defaults()) {
        const auto& key = entry.first;
        if (key.rfind("aim.",0) && key.rfind("trigger.",0) && key.rfind("auto.",0)) continue;
        ++combat_keys;
        assert(nuar::aim_setting_status(key) != nuar::AimSettingStatus::Unknown);
    }
    assert(combat_keys == 66);
    assert(nuar::aim_setting_status("aim.future") == nuar::AimSettingStatus::Unknown);
    {
        auto unknown = store; unknown.def("aim.future",1);
        assert(!nuar::aim_config_from_store(unknown).unavailable_setting.empty());
    }
    store.find("aim.enabled")->v[0] = 1;
    assert(nuar::aim_config_from_store(store).unavailable_setting.empty());
    store.find("aim.skip")->v[0] = 1; store.find("aim.smoke")->v[0] = 1;
    auto bound = nuar::aim_config_from_store(store);
    assert(bound.enabled && bound.unavailable_setting.empty());
    {
        auto copy = store; copy.find("aim.backtrack")->v[0] = 1;
        auto bt = nuar::aim_config_from_store(copy);
        assert(bt.unavailable_setting.empty() && bt.backtrack);
    }
    for (const char* key : {"aim.extrapolation", "aim.interpolation", "aim.wait_aim", "aim.hold", "aim.buffer", "auto.knife"}) {
        auto copy = store; copy.find(key)->v[0] = 1;
        assert(nuar::aim_config_from_store(copy).unavailable_setting.empty());
    }
    {
        auto copy = store;
        copy.find("aim.wait_aim")->v[0] = 1;
        copy.find("aim.hold")->v[0] = 2;
        copy.find("aim.buffer")->v[0] = 1;
        copy.find("aim.extrapolation")->v[0] = 1;
        copy.find("aim.interpolation")->v[0] = 1;
        auto nb = nuar::aim_config_from_store(copy);
        assert(nb.wait_aim && nb.hold_mode == 2 && nb.buffer_shot && nb.extrapolation && nb.interpolation);
        copy.find("aim.hold")->v[0] = 3;
        assert(!nuar::aim_config_from_store(copy).unavailable_setting.empty());
    }
    {
        // aim.hold preserves active lock up to hold window after firing ends; aim.wait_aim reports settled state.
        Config hc{}; hc.enabled = true; hc.on_fire = true; hc.hold_mode = 1; hc.wait_aim = true;
        hc.smoothness = 8.0f; hc.fov_degrees = 30.0f;
        Controller hctrl;
        auto hf = frame(); hf.fire_known = true; hf.firing = true;
        auto d0 = hctrl.update(hc, hf, 1.f / 60);
        assert(d0.state == State::Ready && !d0.aim_settled); // smoothing=8 still converging (>1.25 deg)
        hf.firing = false; hf.now_ms += 32; hf.pose.current = d0.angles;
        auto d1 = hctrl.update(hc, hf, 1.f / 60);
        assert(d1.state == State::Ready); // within 48ms Short hold window
        hf.now_ms += 20; // >48ms since last_firing_ms
        auto d2 = hctrl.update(hc, hf, 1.f / 60);
        assert(d2.state == State::WaitingForFire);
        hc.mode = 2; hc.on_fire = false;
        assert(hctrl.update(hc, hf, 1.f / 60).aim_settled);
    }
    {
        // TargetMotionTracker interpolation & velocity extrapolation + teleport jump guard.
        TargetMotionTracker mt;
        const MotionConfig mc{true, true, 0.02f, 12.0f};
        const auto p0 = mt.filter(1, 1000, 1, 1, {0.0f, 0.0f, 10.0f}, mc);
        assert(near(p0.x, 0.0f));
        const auto p1 = mt.filter(1, 1020, 1, 1, {0.10f, 0.0f, 10.0f}, mc); // speed = 5 m/s
        // interp = 0.065, + 5.0 * 0.02 = 0.165
        assert(near(p1.x, 0.165f));
        // Teleport jump > 12 m/s resets history cleanly instead of extrapolating wildly.
        const auto p_jump = mt.filter(1, 1030, 1, 1, {5.0f, 0.0f, 10.0f}, mc);
        assert(near(p_jump.x, 5.0f));
    }
    {
        auto copy = store;
        copy.find("auto.scope")->v[0] = 1;
        copy.find("auto.stop")->v[0] = 1;
        copy.find("auto.stop.mode")->v[0] = 1;
        copy.find("auto.stop.react")->v[0] = 150;
        copy.find("auto.stop.on_target")->v[0] = 1;
        copy.find("auto.stop.on_shot")->v[0] = 1;
        copy.find("auto.stop.lead")->v[0] = 1;
        copy.find("auto.stop.jump")->v[0] = 1;
        copy.find("auto.stop.between")->v[0] = 1;
        copy.find("auto.stop.crouch")->v[0] = 1;
        auto ac = nuar::aim_config_from_store(copy);
        assert(ac.unavailable_setting.empty() && ac.auto_scope && ac.auto_stop.enabled
            && ac.auto_stop.mode == 1 && ac.auto_stop.react_ms == 150.0f
            && ac.auto_stop.on_target && ac.auto_stop.on_shot && ac.auto_stop.lead
            && ac.auto_stop.jump && ac.auto_stop.between && ac.auto_stop.crouch);
        copy.find("auto.stop.mode")->v[0] = 2;
        assert(!nuar::aim_config_from_store(copy).unavailable_setting.empty());
        copy.find("auto.stop.mode")->v[0] = 0;
        copy.find("auto.stop.react")->v[0] = 1200;
        assert(!nuar::aim_config_from_store(copy).unavailable_setting.empty());

        Config sc{}; sc.enabled = true; sc.on_fire = false; sc.scoped_only = true;
        sc.auto_scope = true; sc.smoothness = 1; sc.fov_degrees = 30;
        Controller sc_ctrl;
        auto in = frame();
        in.scoped = false; in.weapon_has_scope = true;
        auto d_wait = sc_ctrl.update(sc, in, 1.f / 60);
        assert(d_wait.state == State::WaitingForScope && d_wait.want_scope && d_wait.target_detected);
        in.scoped = true; in.now_ms += 16;
        auto d_ready = sc_ctrl.update(sc, in, 1.f / 60);
        assert(d_ready.state == State::Ready && !d_ready.want_scope && d_ready.target_detected);
    }
    {
        auto copy = store;
        copy.find("aim.min_damage")->v[0] = 45;
        auto md = nuar::aim_config_from_store(copy);
        assert(md.unavailable_setting.empty() && md.min_damage == 45.0f);
        md.fov_degrees = 30;
        auto input = frame();
        input.candidates[0].damage_known = true;
        input.candidates[0].damage = 44.0f;
        TargetSolution sol;
        assert(!solve_candidate(md, input, input.candidates[0], sol));
        input.candidates[0].damage = 45.0f;
        assert(solve_candidate(md, input, input.candidates[0], sol));
        input.candidates[0].damage_known = false;
        assert(!solve_candidate(md, input, input.candidates[0], sol));
    }
    {
        // aim.return (80ms smooth return), aim.pause (airborne & moving), aim.ready, aim.first (damage vs visibility).
        auto copy = store;
        copy.find("aim.return")->v[0] = 1;
        copy.find("aim.ready")->v[0] = 1;
        copy.find("aim.first")->v[0] = 1;
        copy.find("aim.pause")->v[0] = 2;
        auto ext = nuar::aim_config_from_store(copy);
        assert(ext.unavailable_setting.empty() && ext.return_camera && ext.ready_only
            && ext.point_priority == 1 && ext.pause_mode == 2);

        Config rc{}; rc.enabled = true; rc.on_fire = true; rc.return_camera = true;
        rc.smoothness = 1; rc.fov_degrees = 30;
        Controller ctrl;
        auto in = frame(); in.fire_known = true; in.firing = true;
        auto d1 = ctrl.update(rc, in, 1.f / 60);
        assert(d1.state == State::Ready && !d1.returning && d1.angles.yaw > 5.0f);
        // Release fire -> 80ms smooth return back to pre-aim yaw 0.
        in.firing = false;
        in.pose.current = d1.angles;
        in.now_ms += 16;
        auto r0 = ctrl.update(rc, in, 1.f / 60);
        assert(r0.state == State::WaitingForFire && r0.returning && near(r0.angles.yaw, d1.angles.yaw));
        in.now_ms += 40;  // 50% of 80ms
        auto r50 = ctrl.update(rc, in, 1.f / 60);
        assert(r50.returning && near(r50.angles.yaw, d1.angles.yaw * 0.5f));
        in.now_ms += 40;  // 100% of 80ms
        auto r100 = ctrl.update(rc, in, 1.f / 60);
        assert(r100.returning && near(r100.angles.yaw, 0.0f));
        in.now_ms += 16;  // done returning
        auto rdone = ctrl.update(rc, in, 1.f / 60);
        assert(!rdone.returning);

        // pause_mode=1 (airborne) and pause_mode=2 (moving) and ready_only.
        Config pc{}; pc.enabled = true; pc.on_fire = false; pc.smoothness = 1; pc.fov_degrees = 30;
        pc.pause_mode = 1; ctrl.reset(); in = frame();
        assert(ctrl.update(pc, in, 1.f / 60).state == State::NoTarget);  // grounded unknown -> paused
        in.grounded_known = true; in.grounded = false;
        assert(ctrl.update(pc, in, 1.f / 60).state == State::NoTarget);
        in.grounded = true;
        assert(ctrl.update(pc, in, 1.f / 60).state == State::Ready);
        pc.pause_mode = 2; in.moving_known = true; in.moving = true;
        assert(ctrl.update(pc, in, 1.f / 60).state == State::NoTarget);
        in.moving = false;
        assert(ctrl.update(pc, in, 1.f / 60).state == State::Ready);
        pc.ready_only = true; in.weapon_ready_known = true; in.weapon_ready = false;
        assert(ctrl.update(pc, in, 1.f / 60).state == State::WaitingForFire);
        in.weapon_ready = true;
        assert(ctrl.update(pc, in, 1.f / 60).state == State::Ready);

        // point_priority=0 (damage) vs point_priority=1 (visibility) on same player.
        Config fc{}; fc.enabled = true; fc.on_fire = false; fc.through_walls = true; fc.smoothness = 1; fc.fov_degrees = 30;
        in = frame(); in.candidates.clear();
        // Point 1: closer to crosshair, wallbang, higher damage (80)
        in.candidates.push_back({1, {0.2f, 0, 10}, 100, true, true, true, true, false, true, false, 1, true, 80.0f, false});
        // Point 2: farther from crosshair, directly visible, lower damage (40)
        in.candidates.push_back({1, {2.0f, 0, 10}, 100, true, true, true, true, false, true, false, 2, true, 40.0f, true});
        fc.point_priority = 0; ctrl.reset();
        assert(ctrl.update(fc, in, 1.f / 60).point_id == 1);  // higher damage wins
        fc.point_priority = 1; ctrl.reset();
        assert(ctrl.update(fc, in, 1.f / 60).point_id == 2);  // direct visibility wins
    }
    {
        auto copy = store;
        copy.find("aim.random")->v[0] = 50;
        copy.find("aim.spread")->v[0] = 1;
        auto rs = nuar::aim_config_from_store(copy);
        assert(rs.unavailable_setting.empty() && rs.random_percent == 50.0f
            && rs.recoil.random_percent == 50.0f && rs.no_spread);
    }
    {
        auto copy = store;
        copy.find("aim.recoil")->v[0] = 1;
        copy.find("aim.recoil.vert")->v[0] = 85;
        copy.find("aim.recoil.horiz")->v[0] = 40;
        copy.find("aim.recoil.smooth")->v[0] = 25;
        copy.find("aim.recoil.start_after")->v[0] = 3;
        copy.find("aim.recoil.aim_only")->v[0] = 1;
        auto rc = nuar::aim_config_from_store(copy);
        assert(rc.unavailable_setting.empty() && rc.recoil.enabled && rc.recoil.with_aimbot_only);
        assert(rc.recoil.vertical_percent == 85 && rc.recoil.horizontal_percent == 40
            && rc.recoil.smoothing_percent == 25 && rc.recoil.start_after_shots == 3);
    }
    {auto copy=store;copy.find("trigger.enabled")->v[0]=1;assert(nuar::aim_config_from_store(copy).unavailable_setting.empty());}
    struct BoolBinding { const char* key; bool Config::*field; };
    for (const auto& binding : std::vector<BoolBinding>{{"aim.enabled",&Config::enabled},
         {"aim.on_fire",&Config::on_fire}, {"aim.only_scoped",&Config::scoped_only},
         {"aim.walls",&Config::through_walls}, {"aim.smoke",&Config::through_smoke},
         {"aim.fov_draw",&Config::draw_fov}, {"aim.aimpoint",&Config::draw_target},
         {"aim.hb_center",&Config::hitbox_center}, {"aim.spread",&Config::no_spread}}) {
        for (int value : {0,1}) {
            auto copy = store; copy.find(binding.key)->v[0] = float(value);
            assert((nuar::aim_config_from_store(copy).*binding.field) == bool(value));
        }
    }
    struct FloatBinding { const char* key; float Config::*field; float value; };
    for (const auto& binding : std::vector<FloatBinding>{{"aim.smooth",&Config::smoothness,12.5f},
         {"aim.inertia",&Config::inertia_percent,73}, {"aim.fov",&Config::fov_degrees,17},
         {"aim.range",&Config::max_distance,89}, {"aim.multipoint",&Config::multipoint_percent,65}}) {
        auto copy = store; copy.find(binding.key)->v[0] = binding.value;
        assert((nuar::aim_config_from_store(copy).*binding.field) == binding.value);
    }
    for(float value:{0.f,0.5f,1.f,100.f}) {
        auto copy=store; copy.find("aim.multipoint")->v[0]=value;
        const auto config=nuar::aim_config_from_store(copy);
        assert(config.multipoint_percent==value && config.unavailable_setting.empty());
    }
    for(float value:{-0.1f,100.1f,NAN,INFINITY}) {
        auto copy=store; copy.find("aim.multipoint")->v[0]=value;
        assert(!nuar::aim_config_from_store(copy).unavailable_setting.empty());
    }
    {
        auto copy=store; copy.find("aim.hb_center")->v[0]=1; copy.find("aim.multipoint")->v[0]=70;
        assert(!nuar::aim_config_from_store(copy).hitbox_center && copy.b("aim.hb_center"));
        auto loaded=store; assert(loaded.load(copy.dump())>0);
        assert(loaded.b("aim.hb_center") && !nuar::aim_config_from_store(loaded).hitbox_center);
        loaded.find("aim.multipoint")->v[0]=0;
        assert(nuar::aim_config_from_store(loaded).hitbox_center);
    }
    struct IntBinding { const char* key; int Config::*field; };
    for (const auto& binding : std::vector<IntBinding>{{"aim.mode",&Config::mode},
         {"aim.priority",&Config::priority}, {"aim.area",&Config::area}, {"aim.hitbox",&Config::hitbox_mode}}) {
        for (int value : {0,1,2}) {
            auto copy = store; copy.find(binding.key)->v[0] = float(value);
            assert((nuar::aim_config_from_store(copy).*binding.field) == value);
        }
    }
    for (int value : {0,1,2,3}) {
        auto copy=store; copy.find("aim.hitbox")->v[0]=float(value);
        const auto config=nuar::aim_config_from_store(copy);
        assert(config.hitbox_mode==value && config.unavailable_setting.empty());
    }
    for (float value : {4.f,-1.f,0.5f,NAN,INFINITY}) {
        auto copy=store; copy.find("aim.hitbox")->v[0]=value;
        assert(!nuar::aim_config_from_store(copy).unavailable_setting.empty());
    }
    {
        Config config; config.enabled=true; config.on_fire=false;
        config.mode=0; config.fov_degrees=30; config.priority=2; config.reaction_ms=100; config.switch_ms=200;
        Controller live; auto input=frame();
        input.candidates[0].point_id=2;
        auto closer=input.candidates[0]; closer.point={0.1f,0,10}; closer.point_id=1;
        input.candidates.push_back(closer);
        auto result=live.update(config,input,0.016f);
        assert(result.state==State::Reacting && result.point_id==1);
        input.now_ms+=100;
        std::reverse(input.candidates.begin(),input.candidates.end());
        result=live.update(config,input,0.016f);
        assert(result.state==State::Ready && result.point_id==1);
        // Changing a point on the same actor preserves the actor reaction timer.
        input.candidates[0].visible=false;
        input.now_ms+=16;
        result=live.update(config,input,0.016f);
        assert(result.state==State::Ready && result.target==1 && result.point_id==2);
        // During a delayed switch, use the best current point, not the last one.
        input.candidates[0].visible=true;
        auto rival=closer; rival.id=2; rival.health=1;
        input.candidates.push_back(rival);
        input.now_ms+=16;
        result=live.update(config,input,0.016f);
        assert(result.target==1 && result.point_id==1);
        input.now_ms+=200;
        result=live.update(config,input,0.016f);
        assert(result.target==2 && result.state==State::Reacting);
    }
    {
        auto copy = store;
        copy.find("aim.reaction")->v[0]=123; copy.find("aim.switch_delay")->v[0]=456;
        copy.find("aim.fov_color")->v={0.1f,0.2f,0.3f,0.4f};
        copy.find("aim.aimpoint_color")->v={0.5f,0.6f,0.7f,0.8f};
        const auto config = nuar::aim_config_from_store(copy);
        assert(config.reaction_ms==123 && config.switch_ms==456);
        assert(config.fov_color==copy.find("aim.fov_color")->v);
        assert(config.target_color==copy.find("aim.aimpoint_color")->v);
        assert(nuar::aim_status_text(model,config,nullptr,State::Ready,"")=="Ожидание данных игры");
        assert(nuar::aim_status_text(model,config,&config,State::WaitingForFire,"")=="Включён — ожидание стрельбы");
        auto pending = config; pending.mode=2;
        assert(nuar::aim_status_text(model,pending,&config,State::Ready,"")=="Применение настроек");
        pending.unavailable_setting="aim.backtrack";
        assert(nuar::aim_status_text(model,pending,&config,State::Ready,"")=="Не применяется — Backtrack");
        pending.enabled=false;
        assert(nuar::aim_status_text(model,pending,&config,State::Ready,"")=="Выключен");
        auto loaded = store; assert(loaded.load(copy.dump())>0);
        assert(nuar::aim_config_from_store(loaded)==config);
    }
    {
        Config config; config.enabled=true; config.on_fire=false;
        config.fov_degrees=30; config.reaction_ms=100;
        Controller live; auto input=frame();
        assert(live.update(config,input,0.016f).state==State::Reacting);
        input.now_ms+=100;
        assert(live.update(config,input,0.016f).state==State::Ready);
        config.draw_fov=true; config.target_color[0]=0.3f;
        input.now_ms+=16;
        assert(live.update(config,input,0.016f).state==State::Ready);
        config.fov_degrees=20; input.now_ms+=16;
        assert(live.update(config,input,0.016f).state==State::Reacting);
        config.reaction_ms=0; config.inertia_percent=80; input.now_ms+=16;
        assert(live.update(config,input,0.016f).state==State::Ready);
        config.smoothness=19; input.now_ms+=16;
        const auto changed=live.update(config,input,0.016f);
        Controller fresh;
        const auto expected=fresh.update(config,input,0.016f);
        assert(near(changed.angles.yaw,expected.angles.yaw));
        assert(near(changed.angles.pitch,expected.angles.pitch));
    }
    for (float invalid : {NAN, INFINITY, 1e30f, -1.0f, 0.5f}) {
        auto copy = store; copy.find("aim.mode")->v[0] = invalid;
        assert(!nuar::aim_config_from_store(copy).unavailable_setting.empty());
    }
    nuar::Store restored = store;
    assert(restored.load(store.dump()) > 0);
    assert(nuar::aim_config_from_store(restored) == bound);
    {
        Fake memory;
        const auto pawn = memory.object(memory.klass("uym"),0x80);
        const auto systems = memory.object(memory.klass("hoe"),0x60);
        const auto owner = memory.object(memory.klass("tfk"),0x70);
        const auto service = memory.object(memory.klass("syz"),0x30);
        const auto query = memory.object(memory.klass("ips"),0x30);
        memory.put<uint64_t>(pawn+0x20,systems);
        const auto array = memory.array_of({owner});
        memory.put<uint64_t>(systems+0x10,array);
        memory.put<uint64_t>(owner+0x18,pawn);
        memory.put<uint64_t>(owner+0x30,service);
        memory.put<uint64_t>(service+0x18,query);
        game::net::NetReader reader([&](uintptr_t address,void* out,size_t count) { return memory.rd(address,out,count); });
        auto found = game::find_smoke_service(reader,pawn);
        assert(found.kind == game::SmokeService::VolumeQuery && found.object == service);
        memory.put<uint64_t>(service+0x18,0);
        assert(game::find_smoke_service(reader,pawn).kind == game::SmokeService::Unavailable);
        const auto empty_service = memory.object(memory.klass("dmw"),0x20);
        memory.put<uint64_t>(owner+0x30,empty_service);
        assert(game::find_smoke_service(reader,pawn).kind == game::SmokeService::Clear);
        memory.put<uint64_t>(owner+0x18,pawn+8);
        assert(game::find_smoke_service(reader,pawn).kind == game::SmokeService::Unavailable);
        memory.put<uint64_t>(owner+0x18,pawn);
        memory.put<uint64_t>(array+0x18,100000);
        assert(game::find_smoke_service(reader,pawn).kind == game::SmokeService::Unavailable);
    }
    auto category = store; category.find("aim.smooth")->v[0] = 9;
    auto weapon = store; weapon.find("aim.mode")->v[0] = 2;
    const std::vector<std::pair<std::string,std::string>> profiles{
        {"cat:rifles",category.dump()}, {"w:AKR",weapon.dump()}};
    auto resolved = nuar::resolve_aim_profile(store,"general",profiles,"AKR","rifles");
    assert(resolved.id == "w:AKR" && resolved.store.f("aim.mode") == 2);
    resolved = nuar::resolve_aim_profile(store,"general",profiles,"M4","rifles");
    assert(resolved.id == "cat:rifles" && resolved.store.f("aim.smooth") == 9);
    resolved = nuar::resolve_aim_profile(store,"general",profiles,"USP","pistols");
    assert(resolved.id == "general" && resolved.store.f("aim.mode") == store.f("aim.mode"));
    auto edited = weapon; edited.find("aim.fov")->v[0] = 17;
    resolved = nuar::resolve_aim_profile(edited,"w:AKR",profiles,"AKR","rifles");
    assert(resolved.id == "w:AKR" && resolved.store.f("aim.fov") == 17);
    resolved = nuar::resolve_aim_profile(edited,"w:AKR",profiles,"M4","rifles");
    assert(resolved.id == "cat:rifles" && resolved.store.f("aim.fov") == category.f("aim.fov"));

    Angles view{10,175}, simulation = view;
    bool alive = true, fail_write = false;
    int calls = 0, writes = 0;
    ScopeApi api{
        [&] { return alive; },
        [&](Angles& out) { out=view; return true; },
        [&](Angles value) { view=value; ++writes; if (fail_write) { fail_write=false; return false; } return true; },
        [&](Angles value) { simulation=value; return true; },
    };
    assert(capture_silently(api,{20,-175},[&] {
        ++calls; assert(view.pitch == 20 && view.yaw == -175);
        view.pitch += 2; view.yaw += 3;
    }));
    assert(calls == 1 && near(view.pitch,12) && near(view.yaw,178));
    assert(near(simulation.pitch,12) && near(simulation.yaw,178) && writes == 2);
    calls = writes = 0; fail_write=true; view={10,175};
    assert(!capture_silently(api,{20,-175},[&] { ++calls; assert(near(view.pitch,10)); }));
    assert(calls == 1 && near(view.pitch,10));
    calls = writes = 0; view={10,175};
    assert(!capture_silently(api,{20,-175},[&] { ++calls; alive=false; }));
    assert(calls == 1 && writes == 1);  // destroyed identity receives no restoration write
    alive=true; view={10,175};
    try {
        capture_silently(api,{20,-175},[&] { throw std::runtime_error("callback"); });
        assert(false);
    } catch (const std::runtime_error&) {
        assert(near(view.pitch,10) && near(view.yaw,175));
    }
    std::puts("aim control tests passed (selection, activation, profiles, invalid settings and scoped restoration)");
}
