
// ================================================================================
// Source published by: @imguisource_bot
// Follow: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Backup: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#include "anti_aim.h"
#include <cmath>
#include <algorithm>
#include <cstring>
namespace antiaim {
bool rotate(Movement m,float old_yaw,float new_yaw,Movement& out) {
    if(!std::isfinite(m.x)||!std::isfinite(m.y)||!std::isfinite(old_yaw)||!std::isfinite(new_yaw))return false;
    if(old_yaw==new_yaw){out=m;return true;}
    const double r=(double(old_yaw)-double(new_yaw))*.017453292519943295;
    const double s=std::sin(r),c=std::cos(r);
    Movement result{float(std::fma(c,double(m.x),s*double(m.y))),float(std::fma(-s,double(m.x),c*double(m.y)))};
    if(!std::isfinite(result.x)||!std::isfinite(result.y))return false;
    out=result;return true;
}
bool Payload::operator==(const Payload& p) const {
    return clock==p.clock&&has_view==p.has_view&&std::memcmp(&view,&p.view,sizeof view)==0
        &&std::memcmp(&move,&p.move,sizeof move)==0&&actions==p.actions&&has_target==p.has_target&&target==p.target;
}
bool actions_allow(const Payload& p) {
    for(int offset:{50,51,52,53,54,55,56,57,59,62})if(p.actions[size_t(offset-48)])return false;
    uint64_t target=0;std::memcpy(&target,p.target.data(),8);
    return !p.has_target||!target;
}
bool ActionGate::accept(bool actions,Weapon before,Weapon after) {
    bool blocked=state_!=0;
    auto held=[](Weapon w){return w.category==7&&w.state<=5&&((1u<<w.state)&0x32);};
    if(before.valid) {
        if(held(before)){state_=2;blocked=true;}
        else if(before.category==7&&!actions){state_=1;blocked=true;}
        else {state_=0;blocked=false;}
    }
    if(after.valid) {
        if(held(after)){state_=2;blocked=true;}
        else if(after.category==7&&!actions){state_=1;blocked=true;}
        else if(state_==2){state_=0;blocked=true;}
        else if(state_==1){state_=0;blocked=false;}
    }
    return actions&&!blocked;
}
bool PoseLimiter::update(const third::AngleIdentity& id,uint32_t tick,third::Angles current,third::Angles goal,
                         float step,const third::AngleConfig& config,third::Angles& output) {
    (void)config;
    if(!std::isfinite(current.pitch)||!std::isfinite(current.yaw)||!std::isfinite(goal.pitch)||!std::isfinite(goal.yaw)
        ||!std::isfinite(step)||step<=0)return false;
    id_=id;tick_=tick;previous_=goal;valid_=true;output=goal;
    return true;
}

}
