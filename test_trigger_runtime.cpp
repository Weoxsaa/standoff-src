
// ================================================================================
// Telegram:
// - Bot: https://t.me/imguisource_bot
// - ImGui Source: https://t.me/ImGui_Source_FIXNEY
// - shit src 🧨: https://t.me/il2cpp_src
// ================================================================================

#include "game/trigger_runtime.h"
#include "fake_mem.h"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace game;
struct Fixture {
 Fake f;uintptr_t command,simulation,pawn,world;trigger::Config config;trigger::Frame frame;
 std::unique_ptr<TriggerRuntime> runtime;int writes=0;bool live=true,write_noop=false,change_settings=false,change_on_current=false,change_owner=false;
 Fixture(){
  simulation=f.object(f.klass("pse"),128);pawn=f.object(f.klass("Pawn"),128);world=f.object(f.klass("rxc"),128);
  f.put<uint64_t>(simulation+24,pawn);f.put<uint64_t>(simulation+32,world);f.put<uint64_t>(pawn+16,0x10001);
  command=f.object(f.klass("rbq"),128);f.put<uint32_t>(command+16,20);f.put<float>(command+20,.02f);
  frame.now_ms=1000;frame.epoch=1;frame.local_id=0x10001;frame.tick=20;frame.weapon=43;
  frame.alive=frame.input_active=frame.weapon_ready=frame.ammo=true;
  auto& t=frame.crosshair;t.full_id=0x20001;t.pawn=0x120000;t.group=1;t.current=t.enemy=t.alive=t.protection_known=t.visible=t.smoke_known=true;t.protected_now=t.smoke_blocked=false;
  TriggerApi a;a.read=[&](uintptr_t p,void* out,size_t n){return f.rd(p,out,n);};
  a.write=[&](uintptr_t p,const void* bytes,size_t n){assert(p==command+50&&n==1);++writes;if(!write_noop)f.put<uint8_t>(p,*static_cast<const uint8_t*>(bytes));return true;};
  a.evaluate=[&](uintptr_t,uintptr_t,const trigger::Config&,trigger::Frame& out){out=frame;if(change_settings){auto c=config;c.enabled=false;runtime->publish(c);}return true;};
  a.current=[&](uintptr_t,uintptr_t,const trigger::Config&,const auto&,const auto&){if(change_on_current){auto c=config;c.enabled=false;runtime->publish(c);}if(change_owner)f.put<uint64_t>(pawn+16,0x10002);return live;};runtime=std::make_unique<TriggerRuntime>(a);config.enabled=true;runtime->publish(config);
 }
 bool prepare(){return runtime->prepare(simulation,command);}
};
int main(){
 {Fixture x;assert(x.prepare()&&x.writes==1);assert(!x.prepare()&&x.writes==1);x.f.put<uint8_t>(x.command+50,0);assert(!x.prepare()&&x.writes==1);
  x.f.put<uint32_t>(x.command+16,21);x.frame.tick=21;assert(x.prepare()&&x.writes==2);}
 {Fixture x;x.live=false;assert(!x.prepare()&&x.writes==0);}
 {Fixture x;x.change_settings=true;assert(!x.prepare()&&x.writes==0);}
 {Fixture x;x.change_on_current=true;assert(!x.prepare()&&x.writes==0);}
 {Fixture x;x.change_owner=true;assert(!x.prepare()&&x.writes==0);}
 {Fixture x;x.frame.tick=21;assert(!x.prepare()&&x.writes==0);}
 {Fixture x;x.frame.predicting=true;assert(!x.prepare()&&x.writes==0);}
 {Fixture x;x.write_noop=true;assert(!x.prepare()&&x.writes==1);}
 {Fixture x;x.f.put<float>(x.command+20,NAN);assert(!x.prepare()&&x.writes==0);}
 {Fixture x;x.f.put<uint8_t>(x.command+50,1);assert(!x.prepare()&&x.writes==0);}
 {
  Fake f;uintptr_t sim=f.object(f.klass("pse"),128),pawn=f.object(f.klass("Pawn"),128),world=f.object(f.klass("rxc"),128),cmd=f.object(f.klass("rbq"),128);
  f.put<uint64_t>(sim+24,pawn);f.put<uint64_t>(sim+32,world);f.put<uint64_t>(pawn+16,0x10001);
  f.put<uint32_t>(cmd+16,20);f.put<float>(cmd+20,.02f);
  trigger::Config c;c.enabled=true;c.auto_scope=true;
  trigger::Frame fr;fr.now_ms=1000;fr.epoch=1;fr.local_id=0x10001;fr.tick=20;fr.weapon=43;
  fr.alive=fr.input_active=fr.weapon_ready=fr.ammo=fr.weapon_has_scope=true;fr.scoped=false;
  auto& t=fr.crosshair;t.full_id=0x20001;t.pawn=0x120000;t.group=1;t.current=t.enemy=t.alive=t.protection_known=t.visible=t.smoke_known=true;t.protected_now=t.smoke_blocked=false;
  int scope_pulses=0,atk_pulses=0,combat_shots=0;
  TriggerApi a;a.read=[&](uintptr_t p,void* out,size_t n){return f.rd(p,out,n);};
  a.write=[&](uintptr_t p,const void* b,size_t n){
   uint8_t v=*static_cast<const uint8_t*>(b);
   if(p==cmd+52){assert(n==1&&v==1);++scope_pulses;f.put<uint8_t>(p,v);return true;}
   if(p==cmd+61){assert(n==1&&v==1);f.put<uint8_t>(p,v);return true;}
   assert(p==cmd+50&&n==1);++atk_pulses;f.put<uint8_t>(p,v);return true;
  };
  a.evaluate=[&](uintptr_t,uintptr_t,const trigger::Config&,trigger::Frame& out){out=fr;return true;};
  a.current=[&](uintptr_t,uintptr_t,const trigger::Config&,const auto&,const auto&){return true;};
  a.report_combat=[&](uint64_t,bool has_t,bool shot,bool){if(has_t&&shot)++combat_shots;};
  TriggerRuntime rt(a);rt.publish(c);
  // First tick: requests single scope toggle + holds fire.
  assert(!rt.prepare(sim,cmd)&&scope_pulses==1&&atk_pulses==0&&combat_shots==0);
  // Second tick while scope is still opening: no duplicate scope pulse, still holds fire.
  f.put<uint8_t>(cmd+52,0);f.put<uint32_t>(cmd+16,21);fr.tick=21;fr.now_ms=1016;
  assert(!rt.prepare(sim,cmd)&&scope_pulses==1&&atk_pulses==0&&combat_shots==0);
  // Third tick after boe+0x94 transitions to kStateInScope: fires once.
  f.put<uint32_t>(cmd+16,22);fr.tick=22;fr.now_ms=1032;fr.scoped=true;
  assert(rt.prepare(sim,cmd)&&scope_pulses==1&&atk_pulses==1&&combat_shots==1);
 }
 {
  // Standalone auto.knife (trigger.enabled == false): fires once per tick, respects 250ms delay, defers to manual attack.
  Fake f;uintptr_t sim=f.object(f.klass("pse"),128),pawn=f.object(f.klass("Pawn"),128),world=f.object(f.klass("rxc"),128),cmd=f.object(f.klass("rbq"),128);
  f.put<uint64_t>(sim+24,pawn);f.put<uint64_t>(sim+32,world);f.put<uint64_t>(pawn+16,0x10001);
  f.put<uint32_t>(cmd+16,30);f.put<float>(cmd+20,.02f);
  trigger::Config c;c.enabled=false;c.auto_knife.enabled=true;c.auto_knife.delay_ms=20.0f;
  auto_knife::Frame kf;kf.now_ms=2000;kf.epoch=1;kf.local_id=0x10001;kf.tick=30;kf.weapon=72;
  kf.alive=kf.input_active=kf.is_knife=kf.weapon_ready=true;
  kf.target={0x20001,0x120000,0x4444,true,true,true,true,false,false};
  int knife_pulses=0;
  TriggerApi a;a.read=[&](uintptr_t p,void* out,size_t n){return f.rd(p,out,n);};
  a.write=[&](uintptr_t p,const void* b,size_t n){assert(p==cmd+50&&n==1);++knife_pulses;f.put<uint8_t>(p,*static_cast<const uint8_t*>(b));return true;};
  a.evaluate_knife=[&](uintptr_t,uintptr_t,const auto_knife::Config&,auto_knife::Frame& out){out=kf;return true;};
  TriggerRuntime rt(a);rt.publish(c);
  assert(!rt.prepare(sim,cmd)&&knife_pulses==0); // reacting (0ms < 20ms)
  f.put<uint32_t>(cmd+16,31);kf.tick=31;kf.now_ms=2025;
  assert(rt.prepare(sim,cmd)&&knife_pulses==1);  // fires once
  assert(!rt.prepare(sim,cmd)&&knife_pulses==1); // deduplicated on same tick
 }
 puts("trigger runtime: commit identity, command pooling, manual attack, settings race, auto.scope, auto_knife and write readback passed");
}
