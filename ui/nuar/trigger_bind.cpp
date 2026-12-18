
// ================================================================================
// Do not re-upload without credits:
// Bot: @imguisource_bot
// ImGui Source: @ImGui_Source_FIXNEY
// shit src 🧨: @il2cpp_src
// ================================================================================

#include "trigger_bind.h"
#include <algorithm>
#include <cmath>
namespace nuar {
trigger::Config trigger_from_store(const Store& s){
 trigger::Config c;c.enabled=s.b("trigger.enabled");c.own_conditions=s.b("trigger.cond");c.no_spread=s.b("aim.spread");c.auto_scope=s.b("auto.scope");
 c.wait_aim=s.b("aim.wait_aim");c.buffer_shot=s.b("aim.buffer");
 c.auto_knife.enabled=s.b("auto.knife");
 if(const auto* dm=s.find("trigger.delay_ms");dm&&std::isfinite(dm->v[0]))c.delay_ms=std::clamp(dm->v[0],0.f,500.f);
 if(const auto* wr=s.find("trigger.weapon_at_rest_percent");wr&&std::isfinite(wr->v[0]))c.weapon_at_rest_percent=std::clamp(wr->v[0],0.f,100.f);
 if(const auto* kd=s.find("auto.knife.delay");kd&&std::isfinite(kd->v[0]))c.auto_knife.delay_ms=std::clamp(kd->v[0],0.f,250.f);
 const auto option=[&](const char* key,int hi){float v=s.f(key);if(!std::isfinite(v)||v<0||v>hi||std::floor(v)!=v){c.unavailable=key;return 0;}return int(v);};
 c.mode=option("trigger.mode",2);c.reaction_ms=s.f("trigger.reaction");c.hit_chance=s.f("trigger.chance");
 const char* prefix=c.own_conditions?"trigger.":"aim.";
 auto key=[&](const char* part){return std::string(prefix)+part;};
 c.conditions.walls=s.b(key("walls"));c.conditions.smoke=s.b(key("smoke"));
 c.conditions.scoped=s.b(key(c.own_conditions?"scoped":"only_scoped"));
 c.conditions.minimum_damage=s.f(key("min_damage"));
 float hb=s.f(key("hitbox"));if(!std::isfinite(hb)||hb<0||hb>(c.own_conditions?2:3)||std::floor(hb)!=hb)c.unavailable=key("hitbox");
 else c.conditions.groups=hb==0?1:hb==1?2:(!c.own_conditions&&hb==2?14:15);
 const float pause=s.f(key("pause"));c.conditions.pause_airborne=pause==1;c.conditions.pause_moving=pause==2;
 if(!std::isfinite(pause)||pause<0||pause>(c.own_conditions?1:2)||std::floor(pause)!=pause)c.unavailable=key("pause");
 // Wall penetration (SurfaceCaster::bfem + PenetrationConfiguration::hser), minimum damage (trigger_damage) and hit chance (trigger_chance + the game's own spread code) are evaluated against the live weapon.
 // When PenetrationConfiguration has not been captured yet, wall shots fail closed instead of inventing penetration.
 return c;
}
const char* trigger_status(trigger::Status s){switch(s){
 case trigger::Status::Disabled:return "Trigger — выключен";
 case trigger::Status::Unavailable:return "Trigger — условия пока недоступны";
 case trigger::Status::Invalid:return "Trigger — ожидание подтверждения данных";
 case trigger::Status::NoTarget:return "Trigger — нет цели";
 case trigger::Status::Reacting:return "Trigger — реакция";
 case trigger::Status::Ready:return "Trigger — выстрел разрешён";
 }return "Trigger — ожидание";}
}
