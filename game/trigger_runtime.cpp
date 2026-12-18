
// ================================================================================
// Verified source from @imguisource_bot
// Main chat/ch: @ImGui_Source_FIXNEY (ImGui Source)
// Reserve: @il2cpp_src (shit src 🧨)
// ================================================================================

#include "trigger_runtime.h"
#include "build_config.h"
#include <array>
#include <chrono>
#include <cmath>
#ifdef __ANDROID__
#include "platform/log.h"
#else
#define LOGI(...) ((void)0)
#endif
namespace game {
namespace {
bool trg_dbg_tick(uint64_t period_ms=800){
 static uint64_t last=0;
 const uint64_t t=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
 if(t-last<period_ms)return false;last=t;return true;
}
}
bool TriggerRuntime::prepare(uintptr_t simulation,uintptr_t command) {
 try{return prepare_impl(simulation,command);}catch(...){controller_.reset();knife_controller_.reset();auto_scope_.reset();status_=trigger::Status::Invalid;return false;}
}
bool TriggerRuntime::prepare_impl(uintptr_t simulation,uintptr_t command) {
 const auto config=std::atomic_load(&config_);
 if(!config||(!config->enabled&&!config->auto_knife.enabled)){controller_.reset();knife_controller_.reset();auto_scope_.reset();status_=trigger::Status::Disabled;return false;}
 if(!config->unavailable.empty()){controller_.reset();knife_controller_.reset();auto_scope_.reset();status_=trigger::Status::Unavailable;return false;}
 if(!api_.write||(config->enabled&&(!api_.evaluate||!api_.current))){controller_.reset();knife_controller_.reset();auto_scope_.reset();status_=trigger::Status::Unavailable;return false;}
 uintptr_t pawn=0,world=0;uint64_t full_id=0;
 std::string name;std::array<uint8_t,60> before{},after{};
 uint32_t tick=0;float step=0;
 const auto invalid=[&]{controller_.reset();knife_controller_.reset();auto_scope_.reset();status_=trigger::Status::Invalid;return false;};
 if(!memory_.class_name(simulation,name)||name!="pse"||!memory_.read_ptr(simulation+24,pawn)
    ||!memory_.read_ptr(simulation+32,world)||!memory_.read_u64(pawn+16,full_id)||!full_id
    ||!memory_.class_name(command,name)||name!="rbq"||!memory_.read_bytes(command+16,before.data(),before.size())
    ||!memory_.read_bytes(command+16,&tick,4)||!memory_.read_bytes(command+20,&step,4)
    ||!tick||!std::isfinite(step)||step<=0||before[34]>1)return invalid();
 // The user owns manual fire; the trigger neither suppresses nor rewrites it.
 if(before[34]){controller_.reset();knife_controller_.reset();return false;}
 if(config->auto_knife.enabled&&api_.evaluate_knife){
  auto_knife::Frame kframe{};
  if(api_.evaluate_knife(simulation,command,config->auto_knife,kframe)&&kframe.tick==tick&&kframe.local_id==full_id&&kframe.is_knife){
   controller_.reset();
   const auto kdec=knife_controller_.update(config->auto_knife,kframe);
   status_=kdec.attack?trigger::Status::Ready:(kdec.status==auto_knife::Status::Reacting?trigger::Status::Reacting:(kdec.status==auto_knife::Status::Invalid?trigger::Status::Invalid:trigger::Status::NoTarget));
   if(!kdec.attack)return false;
   if(last_command_==command&&last_tick_==tick&&last_epoch_==kframe.epoch&&last_local_==kframe.local_id)return false;
   if(std::atomic_load(&config_)!=config||!memory_.read_bytes(command+16,after.data(),after.size())||before!=after)return invalid();
   uintptr_t kp=0,kw=0;uint64_t kid=0;
   if(!memory_.class_name(simulation,name)||name!="pse"||!memory_.read_ptr(simulation+24,kp)||kp!=pawn
      ||!memory_.read_ptr(simulation+32,kw)||kw!=world||!memory_.read_u64(pawn+16,kid)||kid!=full_id
      ||!memory_.class_name(command,name)||name!="rbq")return invalid();
   const uint8_t attack=1;
   if(!api_.write(command+build::kXws_Attack,&attack,1))return invalid();
   uint8_t check=0;
   if(!memory_.read_u8(command+build::kXws_Attack,check)||check!=1)return invalid();
   last_command_=command;last_tick_=tick;last_epoch_=kframe.epoch;last_local_=kframe.local_id;
   return true;
  }
  knife_controller_.reset();
 } else {
  knife_controller_.reset();
 }
 if(!config->enabled){controller_.reset();auto_scope_.reset();status_=trigger::Status::Disabled;return false;}
 trigger::Frame frame;
 if(!api_.evaluate(simulation,command,*config,frame)||frame.tick!=tick||frame.local_id!=full_id)return invalid();
 const auto decision=controller_.update(*config,frame);status_=decision.status;
 if(trg_dbg_tick()){
  const auto& c=frame.crosshair;
  LOGI("dbg: trigger status=%d(0=off,1=unavail,2=invalid,3=notarget,4=react,5=ready) mode=%d spread=%d weapon=%u cfgw=%u alive=%d input=%d ammo=%d ready=%d predicting=%d scoped=%d rest_known=%d recoil_sq=%.4f rest%%=%.1f "
       "| xhair pawn=%p group=%u visible=%d prot_known=%d prot=%d smoke_known=%d smoke_blk=%d dmg_known=%d dmg=%.1f chance_known=%d chance=%.1f | aim pawn=%p | cond groups=%u walls=%d smoke=%d mindmg=%.0f hitchance=%.0f rest_cfg=%.0f",
       int(decision.status),config->mode,int(config->no_spread),unsigned(frame.weapon),unsigned(config->weapon_id),int(frame.alive),int(frame.input_active),int(frame.ammo),int(frame.weapon_ready),
       int(frame.predicting),int(frame.scoped),int(frame.weapon_rest_known),frame.recoil_sq,frame.weapon_rest_percent,
       reinterpret_cast<void*>(c.pawn),unsigned(c.group),int(c.visible),int(c.protection_known),int(c.protected_now),int(c.smoke_known),int(c.smoke_blocked),int(c.damage_known),c.damage,int(c.chance_known),c.chance,
       reinterpret_cast<void*>(frame.aim.pawn),unsigned(config->conditions.groups),int(config->conditions.walls),int(config->conditions.smoke),config->conditions.minimum_damage,config->hit_chance,config->weapon_at_rest_percent);
 }
 auto_scope::Input scope_in{};
 scope_in.now_ms=frame.now_ms;
 scope_in.generation=frame.epoch;
 scope_in.tick=tick;
 scope_in.weapon_id=frame.weapon;
 scope_in.enabled=config->auto_scope;
 scope_in.alive=frame.alive;
 scope_in.input_active=frame.input_active;
 scope_in.weapon_has_scope=frame.weapon_has_scope;
 scope_in.weapon_ready=frame.weapon_ready;
 scope_in.ammo_available=frame.ammo;
 scope_in.currently_scoped=frame.scoped;
 scope_in.target_active=decision.target_detected;
 scope_in.manual_aim_pressed=before[build::kXws_Aim-16]!=0;
 scope_in.manual_scope_pressed=before[build::kXws_ScopeToggle-16]!=0;
 const auto scope_out=auto_scope_.step(scope_in);
 if(scope_out.request_scope&&!before[build::kXws_ScopeToggle-16]){
  if(std::atomic_load(&config_)==config){
   uintptr_t p=0,w=0;uint64_t id=0;
   if(memory_.class_name(simulation,name)&&name=="pse"&&memory_.read_ptr(simulation+24,p)&&p==pawn
      &&memory_.read_ptr(simulation+32,w)&&w==world&&memory_.read_u64(pawn+16,id)&&id==full_id
      &&memory_.class_name(command,name)&&name=="rbq"){
    const uint8_t one=1;
    api_.write(command+build::kXws_ScopeToggle,&one,1);
    api_.write(command+build::kXws_ScopedState,&one,1);
   }
  }
 }
 if(scope_out.hold_shot||decision.status!=trigger::Status::Ready){
  if(api_.report_combat)api_.report_combat(frame.now_ms,decision.target_detected,false,frame.weapon_ready);
  return false;
 }
 if(last_command_==command&&last_tick_==tick&&last_epoch_==frame.epoch&&last_local_==frame.local_id){
  if(api_.report_combat)api_.report_combat(frame.now_ms,decision.target_detected,false,frame.weapon_ready);
  return false;
 }
 if(std::atomic_load(&config_)!=config||!api_.current(simulation,command,*config,frame,decision.target)
    ||std::atomic_load(&config_)!=config
    ||!memory_.read_bytes(command+16,after.data(),after.size())||before!=after)return invalid();
 uintptr_t p=0,w=0;uint64_t id=0;
 if(!memory_.class_name(simulation,name)||name!="pse"||!memory_.read_ptr(simulation+24,p)||p!=pawn
    ||!memory_.read_ptr(simulation+32,w)||w!=world||!memory_.read_u64(pawn+16,id)||id!=full_id
    ||!memory_.class_name(command,name)||name!="rbq")return invalid();
 const uint8_t attack=1;
 if(!api_.write(command+build::kXws_Attack,&attack,1))return invalid();
 uint8_t check=0;
 if(!memory_.read_u8(command+build::kXws_Attack,check)||check!=1)return invalid();
 if(api_.report_combat)api_.report_combat(frame.now_ms,decision.target_detected,true,frame.weapon_ready);
 last_command_=command;last_tick_=tick;last_epoch_=frame.epoch;last_local_=frame.local_id;return true;
}
}
