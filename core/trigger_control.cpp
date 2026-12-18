
// ================================================================================
// ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
// Telegram Bot: t.me/imguisource_bot
// ImGui Source: t.me/ImGui_Source_FIXNEY
// shit src 🧨: t.me/il2cpp_src
// ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
// ================================================================================

#include "trigger_control.h"
#include "trigger_spread.h"
#include "trigger_timing.h"
#include <algorithm>
#include <cmath>
namespace trigger {
void Controller::reset(){selected_=false;epoch_=local_=target_=start_=last_=buffer_until_ms_=0;pawn_=0;weapon_=group_=0;}
Decision Controller::update(const Config& c,const Frame& f) {
 Decision d;
 if(!have_config_||!(previous_==c)){reset();previous_=c;have_config_=true;}
 if(!c.enabled){reset();return d;}
 if(!c.unavailable.empty()){reset();d.status=Status::Unavailable;return d;}
 const auto& q=c.conditions;
 const bool waiting_for_scope=!f.scoped&&(q.scoped||(c.auto_scope&&f.weapon_has_scope));
 const bool scope_blocks_without_auto=q.scoped&&!f.scoped&&!(c.auto_scope&&f.weapon_has_scope);
 if(c.mode<0||c.mode>2||c.variation<0||c.variation>2
   ||!std::isfinite(c.reaction_ms)||c.reaction_ms<0||c.reaction_ms>500
   ||!std::isfinite(c.delay_ms)||c.delay_ms<0||c.delay_ms>500
   ||!std::isfinite(c.hit_chance)||c.hit_chance<0||c.hit_chance>100
   ||!std::isfinite(c.weapon_at_rest_percent)||c.weapon_at_rest_percent<0||c.weapon_at_rest_percent>100
   ||!std::isfinite(q.minimum_damage)||q.minimum_damage<0||q.minimum_damage>200
   ||!q.groups||(q.groups&~15)||!f.epoch||!f.local_id||!f.weapon
   ||(c.weapon_id&&c.weapon_id!=f.weapon)||!f.alive||!f.input_active||!f.ammo||f.predicting
   ||(!f.weapon_ready&&!(c.buffer_shot&&selected_&&f.now_ms<=buffer_until_ms_))
   ||scope_blocks_without_auto||(q.pause_airborne&&(!f.grounded_known||!f.grounded))
   ||(q.pause_moving&&(!f.moving_known||f.moving))
   ||(c.weapon_at_rest_percent>0&&(!f.weapon_rest_known||!weapon_at_rest_ok(f.recoil_sq,f.weapon_rest_percent,c.weapon_at_rest_percent)))
   ||(selected_&&f.now_ms<last_)) {reset();d.status=Status::Invalid;return d;}
 const auto eligible=[&](const Target& t){return t.full_id&&t.full_id!=f.local_id&&t.pawn&&t.current
   &&t.enemy&&t.alive&&t.protection_known&&!t.protected_now&&(t.group&q.groups)
   &&(q.walls||t.visible)&&(q.smoke||(t.smoke_known&&!t.smoke_blocked))
   &&(q.minimum_damage==0||(t.damage_known&&std::isfinite(t.damage)&&t.damage>=q.minimum_damage))
   &&(c.hit_chance==0||(t.chance_known&&std::isfinite(t.chance)&&t.chance>=c.hit_chance&&t.chance<=100));};
 const Target* t=nullptr;
 if((c.mode==0||c.mode==2)&&eligible(f.crosshair))t=&f.crosshair;
 if(!t&&(c.mode==1||c.mode==2)&&eligible(f.aim))t=&f.aim;
 if(!t){reset();d.status=Status::NoTarget;return d;}
 d.target_detected=true;
 if(c.auto_scope&&f.weapon_has_scope&&!f.scoped)d.want_scope=true;
 if(!selected_||epoch_!=f.epoch||local_!=f.local_id||target_!=t->full_id||pawn_!=t->pawn
   ||weapon_!=f.weapon||group_!=t->group) {
  epoch_=f.epoch;local_=f.local_id;target_=t->full_id;pawn_=t->pawn;weapon_=f.weapon;group_=t->group;
  start_=f.now_ms;selected_=true;
 }
 last_=f.now_ms;d.target=*t;
 if(c.buffer_shot&&f.weapon_ready)buffer_until_ms_=f.now_ms+96u;
 if(!f.weapon_ready){d.status=Status::Reacting;return d;}
 if(waiting_for_scope||(c.wait_aim&&!f.aim_settled)){d.status=Status::Reacting;return d;}
 const int32_t delay_input=int32_t(std::max(c.reaction_ms,c.delay_ms)+.5f);
 const auto delay=reaction_delay(delay_input,c.variation,f.epoch,t->full_id,f.weapon,start_,8,675);
 d.status=f.now_ms-start_>=delay?Status::Ready:Status::Reacting;return d;
}
}
