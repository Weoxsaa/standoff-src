
// ================================================================================
// Origin: @imguisource_bot
// Community:
//  - ImGui Source: @ImGui_Source_FIXNEY
//  - shit src 🧨: @il2cpp_src
// ================================================================================

#include "anti_aim_runtime.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
namespace game {
thread_local AntiAimRuntime::Replay* AntiAimRuntime::replay_=nullptr;
thread_local unsigned AntiAimRuntime::prediction_depth_=0;
void AntiAimRuntime::prediction(const std::function<void()>& original) {
    ++prediction_depth_;
    try{original();}catch(...){--prediction_depth_;throw;}
    --prediction_depth_;
}
void AntiAimRuntime::publish(const third::AngleConfig& config) {
    const auto next=third::normalize(config);const auto previous=std::atomic_load(&config_);
    if(previous&&*previous==next)return;
    std::atomic_store(&config_,std::make_shared<const third::AngleConfig>(next));
    if(api_.log){char text[160];std::snprintf(text,sizeof text,"anti aim: menu enabled=%d pitch=%d yaw=%d base=%d",next.enabled,next.pitch,next.yaw,next.base);api_.log(text);}
}
AntiAimRuntime::Owner AntiAimRuntime::retain(uintptr_t object) {
    if(!object||!api_.retain||!api_.release)return {};
    const auto handle=api_.retain(object);
    if(!handle)return {};
    auto root=std::make_shared<Root>();root->object=object;root->handle=handle;root->free=api_.release;return root;
}
AntiAimRuntime::Owner AntiAimRuntime::clone(uintptr_t object) {
    if(!api_.clone)return {};
    const auto result=api_.clone(object);uintptr_t klass=0,other=0;
    if(!result||result==object||!memory_.read_ptr(object,klass)||!memory_.read_ptr(result,other)||klass!=other)return {};
    return retain(result);
}
bool AntiAimRuntime::payload(uintptr_t command,antiaim::Payload& p) const {
    std::string cls;
    return memory_.class_name(command,cls)&&cls=="rbq"
        &&memory_.read_bytes(command+16,p.clock.data(),8)&&memory_.read_u8(command+28,p.has_view)
        &&memory_.read_bytes(command+32,&p.view,8)&&memory_.read_bytes(command+40,&p.move,8)
        &&memory_.read_bytes(command+48,p.actions.data(),15)&&memory_.read_u8(command+64,p.has_target)
        &&memory_.read_bytes(command+68,p.target.data(),8);
}
bool AntiAimRuntime::identity(const third::AngleIdentity& id) const {
    uintptr_t pawn=0,world=0,state=0;uint64_t full_id=0;std::string cls;
    return memory_.class_name(id.simulation,cls)&&cls=="pse"&&memory_.read_ptr(id.simulation+24,pawn)&&pawn==id.pawn
        &&memory_.read_ptr(id.simulation+32,world)&&world==id.world&&memory_.read_u64(pawn+16,full_id)&&full_id==id.net_id
        &&memory_.read_ptr(id.simulation+56,state)&&state==id.rotation_state;
}
antiaim::Weapon AntiAimRuntime::weapon(uintptr_t pawn) const {
    antiaim::Weapon result;net::NetObject object;uintptr_t current=0,parameters=0,klass=0,mi=0;uint64_t getter=0;
    if(!memory_.net_object(pawn,object))return result;
    const auto state=object.find("ojc");uint8_t id=0;
    if(!state||!memory_.read_ptr(state->obj+128,current)
        ||!memory_.read_u8(current+16,id)||!id||!memory_.read_u8(state->obj+136,result.state)||result.state>5
        ||!memory_.read_ptr(current+96,parameters)||!memory_.read_ptr(parameters,klass)||!api_.category
        ||!memory_.read_u64(klass+408+5*16,getter)||getter!=api_.category_getter
        ||!memory_.read_ptr(klass+408+5*16+8,mi))return result;
    result.category=api_.category(getter,parameters,mi);result.valid=result.category>=1&&result.category<=9;
    return result;
}
void AntiAimRuntime::on_command(uintptr_t command,uintptr_t pawn) {
    if(predicting())return;
    Before value;value.command=command;value.pawn=pawn;value.weapon=weapon(pawn);
    memory_.read_bytes(command+16,&value.tick,4);
    bool report_now=false;
    {const std::lock_guard lock(mutex_);before_=value;report_now=(++stats_.commands%120)==0;}
    if(report_now)report();
}
void AntiAimRuntime::reset() {
    const std::lock_guard lock(mutex_);
    aliases_.clear();records_.clear();epoch_=net_id_=0;world_=simulation_=0;newest_tick_=0;before_={};gate_.reset();
}
AntiAimRuntime::Stats AntiAimRuntime::stats() const {const std::lock_guard lock(mutex_);return stats_;}
void AntiAimRuntime::report() {
    const auto s=stats();if(!api_.log)return;
    char message[200];std::snprintf(message,sizeof message,"anti aim: commands=%llu prepared=%llu serialized=%llu aliases=%llu replay=%llu rejected=%llu",
        (unsigned long long)s.commands,(unsigned long long)s.prepared,(unsigned long long)s.serialized,(unsigned long long)s.copied,
        (unsigned long long)s.replayed,(unsigned long long)s.rejected);api_.log(message);
}
bool AntiAimRuntime::prepare(const third::AngleIdentity& id,uintptr_t command,uintptr_t history,uint32_t tick,
                            third::Angles angles,uint64_t revision) {
    if(predicting())return false;
    const auto config=std::atomic_load(&config_);antiaim::Payload p;
    if(!config||!third::angle_gate(*config)||!payload(command,p)||p.has_view!=1||!identity(id)
        ||p.has_target>1||!std::isfinite(p.view.pitch)||!std::isfinite(p.view.yaw)
        ||std::memcmp(p.clock.data(),&tick,4)||!std::isfinite(angles.pitch)||!std::isfinite(angles.yaw))return false;
    float step=0;std::memcpy(&step,p.clock.data()+4,4);
    if(!std::isfinite(step)||step<=0)return false;
    const auto after=weapon(id.pawn);
    antiaim::Movement move=p.move;
    if(config->yaw&&!antiaim::rotate(p.move,p.view.yaw,angles.yaw,move))return false;
    if(!std::isfinite(move.x)||!std::isfinite(move.y))return false;
    {
        const std::lock_guard lock(mutex_);
        if(epoch_!=id.epoch||net_id_!=id.net_id||world_!=id.world||simulation_!=id.simulation) {
            aliases_.clear();records_.clear();gate_.reset();
            epoch_=id.epoch;net_id_=id.net_id;world_=id.world;simulation_=id.simulation;
        }
        if(auto it=records_.find(command);it!=records_.end()) {
            antiaim::Payload wire;
            if(it->second->id==id&&it->second->payload==p&&it->second->settings==config
                &&payload(it->second->modified->object,wire)&&wire==it->second->wire)return true;
            records_.erase(it);
        }
        const auto before=(before_.command==command&&before_.pawn==id.pawn&&(!before_.tick||before_.tick==tick))?before_.weapon:antiaim::Weapon{};
        if(!gate_.accept(antiaim::actions_allow(p),before,after)) {++stats_.rejected;return false;}
        newest_tick_=tick;
        // Bound native/managed ownership; old ticks cannot survive pool reuse.
        for(auto it=records_.begin();it!=records_.end();) {
            const int32_t age=int32_t(tick-it->second->tick);
            if(age>256||age<0)it=records_.erase(it);else ++it;
        }
        for(auto it=aliases_.begin();it!=aliases_.end();) {
            const auto& r=it->second.record;
            const auto current=records_.find(r->original->object);
            if(current==records_.end()||current->second!=r)it=aliases_.erase(it);else ++it;
        }
        if(records_.size()>=512){++stats_.rejected;return false;}
    }
    auto record=std::make_shared<Record>();
    record->original=retain(command);record->modified=clone(command);record->simulation=retain(id.simulation);record->pawn=retain(id.pawn);
    if(!record->original||!record->modified||!record->simulation||!record->pawn||!api_.write)return false;
    record->id=id;record->payload=p;record->history=history;record->tick=tick;record->revision=revision;record->config=*config;record->settings=config;
    antiaim::Payload clone_before;
    if(!payload(record->modified->object,clone_before)||!(clone_before==p))return false;
    record->wire=p;record->wire.view=angles;record->wire.move=move;
    if(!api_.write(record->modified->object+32,&angles,8)
        ||(config->yaw&&!api_.write(record->modified->object+40,&move,8)))return false;
    antiaim::Payload check;
    if(!payload(record->modified->object,check)||!(record->wire==check)
        ||!payload(command,check)||!(p==check)||!identity(id))return false;
    {
        const std::lock_guard lock(mutex_);const auto current=std::atomic_load(&config_);
        if(epoch_!=id.epoch||net_id_!=id.net_id||current!=config)return false;
        records_[command]=std::move(record);++stats_.prepared;
    }
    if(stats().prepared%120==0)report();return true;
}
AntiAimRuntime::RecordOwner AntiAimRuntime::lookup(uintptr_t command,bool sending) {
    const std::lock_guard lock(mutex_);RecordOwner result;antiaim::Payload expected;
    if(auto it=records_.find(command);it!=records_.end()){result=it->second;expected=result->payload;}
    else if(auto it=aliases_.find(command);it!=aliases_.end()){result=it->second.record;expected=it->second.payload;}
    if(!result)return {};
    const auto primary=records_.find(result->original->object);
    if(primary==records_.end()||primary->second!=result||result->id.epoch!=epoch_||result->id.net_id!=net_id_||!identity(result->id))return {};
    antiaim::Payload actual,original,wire;
    if(!payload(command,actual)||!(actual==expected)||!payload(result->original->object,original)||!(original==result->payload)
        ||!payload(result->modified->object,wire)||!(wire==result->wire))return {};
    if(sending) {
        const auto c=std::atomic_load(&config_);
        if(!c||!third::angle_gate(*c)||c!=result->settings)return {};
    }
    return result;
}
void AntiAimRuntime::serialize(uintptr_t command,const std::function<void(uintptr_t)>& original) {
    if(predicting()){original(command);return;}
    const auto record=lookup(command,true);
    original(record?record->modified->object:command);
    if(record){record->sent.store(true);const std::lock_guard lock(mutex_);++stats_.serialized;}
}
void AntiAimRuntime::serialize_span(ThirdObjectSpan span,const std::function<void(ThirdObjectSpan)>& original) {
    if(predicting()){original(span);return;}
    if(span.count<=0||span.count>4096||!span.data){original(span);return;}
    const auto settings=std::atomic_load(&config_);
    if(!settings||!third::angle_gate(*settings)){original(span);return;}
    std::vector<uintptr_t> commands(size_t(span.count));std::vector<RecordOwner> owners;
    if(!memory_.read_bytes(span.data,commands.data(),commands.size()*sizeof(uintptr_t))){original(span);return;}
    // One menu generation per batch; a publish during traversal takes effect on the next call.
    for(auto& command:commands)if(auto record=lookup(command,false);record&&record->settings==settings) {
        command=record->modified->object;owners.push_back(std::move(record));
    }
    if(owners.empty()){original(span);return;}
    original({reinterpret_cast<uintptr_t>(commands.data()),span.count,0});
    const std::lock_guard lock(mutex_);for(const auto& record:owners){record->sent.store(true);++stats_.serialized;}
}
void AntiAimRuntime::copy(uintptr_t destination,uintptr_t source,const std::function<void(uintptr_t)>& original) {
    if(destination==source){original(source);return;}
    const auto record=predicting()?RecordOwner{}:lookup(source,false);
    {const std::lock_guard lock(mutex_);aliases_.erase(destination);}
    original(source); // originals and copy aliases retain the real local view
    if(!record||source==destination||destination==record->modified->object)return;
    antiaim::Payload p;uintptr_t a=0,b=0;
    if(!payload(destination,p)||!(p==record->payload)||!memory_.read_ptr(destination,a)||!memory_.read_ptr(source,b)||a!=b)return;
    auto owner=retain(destination);if(!owner)return;
    const std::lock_guard lock(mutex_);
    const auto current=records_.find(record->original->object);
    if(record->id.epoch==epoch_&&current!=records_.end()&&current->second==record&&aliases_.size()<1024) {
        aliases_[destination]={std::move(owner),record,p};++stats_.copied;
    }
}
void AntiAimRuntime::resync(uintptr_t command) {
    if(predicting())return;
    RecordOwner record;
    {const std::lock_guard lock(mutex_);const auto it=records_.find(command);if(it==records_.end())return;record=it->second;}
    antiaim::Payload now;
    if(!payload(command,now)||now==record->payload)return;
    // Only the movement and action bytes may have been edited; everything else must still be what prepare() saw.
    if(now.clock!=record->payload.clock||now.has_view!=record->payload.has_view||std::memcmp(&now.view,&record->payload.view,sizeof now.view)
        ||now.has_target!=record->payload.has_target||now.target!=record->payload.target)return;
    antiaim::Movement move=now.move;
    if(record->config.yaw&&!antiaim::rotate(now.move,now.view.yaw,record->wire.view.yaw,move))return;
    if(!api_.write(record->modified->object+40,&move,8)||!api_.write(record->modified->object+48,now.actions.data(),now.actions.size()))return;
    antiaim::Payload wire;
    if(!payload(record->modified->object,wire))return;
    const std::lock_guard lock(mutex_);
    record->payload=now;record->wire=wire;
    for(auto& a:aliases_)if(a.second.record==record)a.second.payload=now;
}
void AntiAimRuntime::consume(uintptr_t history,uintptr_t command) {
    const std::lock_guard lock(mutex_);
    auto it=records_.find(command);if(it==records_.end()||it->second->history!=history)return;
    const auto owner=it->second;records_.erase(it);
    for(auto a=aliases_.begin();a!=aliases_.end();)if(a->second.record==owner)a=aliases_.erase(a);else ++a;
}
void AntiAimRuntime::replay(uintptr_t history,uint64_t pawn_id,uintptr_t command,uintptr_t snapshot,const std::function<void()>& original) {
    auto record=lookup(command,false);uint64_t id=0;uintptr_t list=0,array=0;int32_t count=0;uint64_t length=0;
    if(!record||!record->sent.load()||record->history!=history||record->id.net_id!=pawn_id
        ||!memory_.read_u64(snapshot+16,id)||id!=pawn_id||!memory_.read_ptr(snapshot+32,list)
        ||!memory_.read_i32(list+24,count)||count<=0||count>4096||!memory_.read_ptr(list+16,array)
        ||!memory_.read_u64(array+24,length)||length<uint64_t(count)){original();return;}
    Replay scope;scope.owner=this;scope.record=record;
    for(int i=0;i<count;++i) {
        uintptr_t component=0;std::string cls;
        if(!memory_.read_ptr(array+32+8*i,component)||!memory_.class_name(component,cls))continue;
        if(cls=="qas")scope.angles_source=component;
        else if(cls=="nks")scope.navigation_source=component;
    }
    third::Angles received;
    if(!scope.angles_source||!memory_.read_bytes(scope.angles_source+16,&received,8)
        ||!std::isfinite(received.pitch)||!std::isfinite(received.yaw)){original();return;}
    auto angles=clone(scope.angles_source);
    if(!angles||!api_.write(angles->object+16,&record->payload.view,8)){original();return;}
    scope.angles_copy=angles->object;scope.roots.push_back(std::move(angles));
    if(std::fabs(std::remainder(double(received.yaw-record->payload.view.yaw),360.))>.0001) {
        esp::Vec3 velocity;antiaim::Movement rotated;
        if(!scope.navigation_source||!memory_.read_bytes(scope.navigation_source+40,&velocity,12)
            ||!std::isfinite(velocity.y)||!antiaim::rotate({velocity.x,velocity.z},received.yaw,record->payload.view.yaw,rotated)) {original();return;}
        auto navigation=clone(scope.navigation_source);velocity.x=rotated.x;velocity.z=rotated.y;
        if(!navigation||!api_.write(navigation->object+40,&velocity,12)){original();return;}
        scope.navigation_copy=navigation->object;scope.roots.push_back(std::move(navigation));
    }
    auto* previous=replay_;replay_=&scope;
    const auto run=[&]{original();};
    try {
        if(!api_.preserve_pose||!api_.preserve_pose(record->id.simulation,run)){replay_=previous;original();return;}
    } catch(...) {replay_=previous;throw;}
    replay_=previous;
    const std::lock_guard lock(mutex_);++stats_.replayed;
}
uintptr_t AntiAimRuntime::replay_angles(uintptr_t simulation,uintptr_t snapshot) {
    auto* scope=replay_;
    return scope&&scope->owner==this&&scope->record->id.simulation==simulation&&snapshot==scope->angles_source
        &&identity(scope->record->id)?scope->angles_copy:snapshot;
}
uintptr_t AntiAimRuntime::replay_navigation(uintptr_t simulation,uintptr_t snapshot) {
    auto* scope=replay_;uintptr_t pawn=0,world=0;uint64_t id=0;
    return scope&&scope->owner==this&&scope->navigation_copy&&snapshot==scope->navigation_source&&identity(scope->record->id)
        &&memory_.read_ptr(simulation+24,pawn)&&memory_.read_ptr(simulation+32,world)&&world==scope->record->id.world
        &&memory_.read_u64(pawn+16,id)&&id==scope->record->id.net_id?scope->navigation_copy:snapshot;
}
}
