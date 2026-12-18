
// ================================================================================
// -----------------[ TELEGRAM SOURCE ]-----------------
// * BOT:     t.me/imguisource_bot
// * CHANNEL: t.me/ImGui_Source_FIXNEY (ImGui Source)
// * CH 2:    t.me/il2cpp_src (shit src 🧨)
// -----------------------------------------------------
// ================================================================================

#pragma once
#include "auto_knife.h"
#include <cstdint>
#include <string>
namespace trigger {
struct Conditions {
 bool walls=false,smoke=false,scoped=false,pause_airborne=false,pause_moving=false;
 uint8_t groups=15;
 float minimum_damage=0;
 bool operator==(const Conditions&) const=default;
};
struct Config {
 bool enabled=false,own_conditions=false,no_spread=false,auto_scope=false;
 bool wait_aim=false,buffer_shot=false;
 uint8_t weapon_id=0;std::string profile_id;
 int mode=0,variation=0;
 float reaction_ms=0,delay_ms=0,hit_chance=0,weapon_at_rest_percent=0;
 Conditions conditions;
 auto_knife::Config auto_knife{};
 std::string unavailable;
 bool operator==(const Config&) const=default;
};
struct Target {
 uint64_t full_id=0;
 uintptr_t pawn=0,collider=0;
 uint8_t group=0;
 int bone=-1;  // HumanBodyBones of the hit collider (group mask above is derived from it)
 bool current=false,enemy=false,alive=false,protection_known=false,protected_now=true;
 bool visible=false,smoke_known=false,smoke_blocked=true;
 bool damage_known=false,chance_known=false;
 float damage=0,chance=0;
};
struct Frame {
 uint64_t now_ms=0,epoch=0,local_id=0;
 uint32_t tick=0;
 uint8_t weapon=0;
 bool alive=false,input_active=false,weapon_ready=false,ammo=false,scoped=false,weapon_has_scope=false;
 bool grounded_known=false,grounded=false,moving_known=false,moving=false,predicting=false;
 bool weapon_rest_known=false;
 float weapon_rest_percent=100.f,recoil_sq=0.f;
 bool aim_settled=true;
 Target crosshair,aim;
};
enum class Status {Disabled,Unavailable,Invalid,NoTarget,Reacting,Ready};
struct Decision {Status status=Status::Disabled;Target target;bool target_detected=false,want_scope=false;};
// State/lifetime adapter: target/epoch/weapon/config changes invalidate delay.
// Target tests and timing inputs come from the verified game-side evaluator.
class Controller {
public:
 Decision update(const Config&,const Frame&);
 void reset();
private:
 Config previous_;
 bool have_config_=false,selected_=false;
 uint64_t epoch_=0,local_=0,target_=0,start_=0,last_=0,buffer_until_ms_=0;
 uintptr_t pawn_=0;
 uint8_t weapon_=0,group_=0;
};
}
