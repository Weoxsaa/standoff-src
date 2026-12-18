
// ================================================================================
// Protected source: @imguisource_bot
// Official channels: t.me/ImGui_Source_FIXNEY & t.me/il2cpp_src
// ================================================================================

#include "core/trigger_control.h"
#include "core/trigger_timing.h"
#include <cassert>
#include <cstdio>
#include <cmath>
#include <functional>
using namespace trigger;
Frame frame(){Frame f;f.now_ms=1000;f.epoch=1;f.local_id=0x10001;f.weapon=43;f.alive=f.input_active=f.weapon_ready=f.ammo=true;
 f.crosshair.full_id=0x20001;f.crosshair.pawn=0x123450;f.crosshair.group=1;
 f.crosshair.current=f.crosshair.enemy=f.crosshair.alive=f.crosshair.protection_known=f.crosshair.visible=f.crosshair.smoke_known=true;
 f.crosshair.protected_now=f.crosshair.smoke_blocked=false;return f;}
int main(){
 Config c;c.enabled=true;c.reaction_ms=100;Controller r;auto f=frame();
 assert(r.update(c,f).status==Status::Reacting);f.now_ms+=99;assert(r.update(c,f).status==Status::Reacting);
 ++f.now_ms;assert(r.update(c,f).status==Status::Ready);
 // Pool address alone cannot keep an earlier target's reaction timer alive.
 ++f.crosshair.full_id;assert(r.update(c,f).status==Status::Reacting);f.now_ms+=100;assert(r.update(c,f).status==Status::Ready);
 ++f.epoch;assert(r.update(c,f).status==Status::Reacting);
 c.reaction_ms=0;assert(r.update(c,f).status==Status::Ready);
 c.enabled=false;assert(r.update(c,f).status==Status::Disabled);c.enabled=true;
 for(auto change:std::initializer_list<std::function<void(Frame&)>>{
  [](Frame& x){x.predicting=true;},[](Frame& x){x.ammo=false;},[](Frame& x){x.weapon_ready=false;},
  [](Frame& x){x.input_active=false;},[](Frame& x){x.alive=false;}}){auto v=f;change(v);assert(r.update(c,v).status==Status::Invalid);}
 for(auto change:std::initializer_list<std::function<void(Target&)>>{
  [](Target& x){x.current=false;},[](Target& x){x.enemy=false;},[](Target& x){x.alive=false;},
  [](Target& x){x.protection_known=false;},[](Target& x){x.protected_now=true;},
  [](Target& x){x.visible=false;},[](Target& x){x.smoke_known=false;},[](Target& x){x.smoke_blocked=true;}}){
  auto v=f;change(v.crosshair);assert(r.update(c,v).status==Status::NoTarget);
 }
 c.hit_chance=80;assert(r.update(c,f).status==Status::NoTarget);
 f.crosshair.chance_known=true;f.crosshair.chance=90;assert(r.update(c,f).status==Status::Ready);
 f.crosshair.chance=NAN;assert(r.update(c,f).status==Status::NoTarget);c.hit_chance=0;
 c.conditions.minimum_damage=30;assert(r.update(c,f).status==Status::NoTarget);
 f.crosshair.damage_known=true;f.crosshair.damage=35;assert(r.update(c,f).status==Status::Ready);
 c.conditions.pause_airborne=true;assert(r.update(c,f).status==Status::Invalid);
 f.grounded_known=f.grounded=true;assert(r.update(c,f).status==Status::Ready);
 c.conditions.pause_airborne=false;c.conditions.minimum_damage=0;
 f.aim=f.crosshair;f.crosshair={};c.mode=2;assert(r.update(c,f).status==Status::Ready);
 c.mode=0;assert(r.update(c,f).status==Status::NoTarget);c.mode=1;assert(r.update(c,f).status==Status::Ready);
 c.weapon_id=f.weapon+1;assert(r.update(c,f).status==Status::Invalid);c.weapon_id=f.weapon;assert(r.update(c,f).status==Status::Ready);
 c.unavailable="native evaluator missing";assert(r.update(c,f).status==Status::Unavailable);
 assert(reaction_delay(100,0,1,2,43,9,8,675)==100);
 assert(reaction_delay(1000,0,1,2,43,9,8,675)==675);
 {
  Config sc;sc.enabled=true;sc.auto_scope=true;sc.reaction_ms=0;
  Controller sc_ctrl;auto sf=frame();sf.weapon_has_scope=true;sf.scoped=false;
  auto d1=sc_ctrl.update(sc,sf);
  assert(d1.status==Status::Reacting&&d1.want_scope&&d1.target_detected);
  sf.scoped=true;sf.now_ms+=16;
  auto d2=sc_ctrl.update(sc,sf);
  assert(d2.status==Status::Ready&&!d2.want_scope&&d2.target_detected);
 }
 {
  // wait_aim defers ready without restarting reaction timer; buffer_shot survives brief weapon_ready dip.
  Config wc;wc.enabled=true;wc.wait_aim=true;wc.buffer_shot=true;wc.reaction_ms=32;wc.delay_ms=32;
  Controller ctrl;auto wf=frame();wf.aim_settled=false;
  assert(ctrl.update(wc,wf).status==Status::Reacting);
  wf.now_ms+=40;assert(ctrl.update(wc,wf).status==Status::Reacting); // reaction elapsed, still waiting aim settle
  wf.weapon_ready=false;wf.now_ms+=16;
  assert(ctrl.update(wc,wf).status==Status::Reacting); // buffered across brief unready frame
  wf.weapon_ready=true;wf.aim_settled=true;wf.now_ms+=16;
  assert(ctrl.update(wc,wf).status==Status::Ready);
 }
 {
  // auto_knife: weapon type gate, wall occlusion check, [0..250]ms delay clamp, target/identity resets.
  auto_knife::Config kc;kc.enabled=true;kc.delay_ms=400.0f; // clamps to 250ms
  auto_knife::Controller kctrl;
  auto_knife::Frame kf;kf.now_ms=1000;kf.epoch=1;kf.local_id=0x10001;kf.tick=10;kf.weapon=70;
  kf.alive=kf.input_active=kf.is_knife=kf.weapon_ready=true;
  kf.target.full_id=0x20001;kf.target.pawn=0x123400;kf.target.collider=0x55;
  kf.target.current=kf.target.enemy=kf.target.alive=kf.target.protection_known=true;
  kf.target.protected_now=false;kf.target.wall_blocked=true;
  assert(kctrl.update(kc,kf).status==auto_knife::Status::NoTarget);
  kf.target.wall_blocked=false;
  assert(kctrl.update(kc,kf).status==auto_knife::Status::Reacting);
  kf.now_ms+=249;assert(!kctrl.update(kc,kf).attack);
  kf.now_ms+=1;auto kd=kctrl.update(kc,kf);assert(kd.status==auto_knife::Status::Ready&&kd.attack);
  kf.is_knife=false;assert(kctrl.update(kc,kf).status==auto_knife::Status::NoKnife);
 }
 puts("trigger: conditions, reaction lifetime, identity changes, prediction, auto.scope, wait_aim, buffer and auto_knife passed");
}
