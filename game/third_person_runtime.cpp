
// ================================================================================
// [TG] @imguisource_bot -> @ImGui_Source_FIXNEY (ImGui Source) -> @il2cpp_src (shit src 🧨)
// ================================================================================

#include "third_person_runtime.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace game {
namespace {
bool finite(esp::Vec3 v) { return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z); }
bool finite(ThirdQuaternion q) { return std::isfinite(q.x)&&std::isfinite(q.y)&&std::isfinite(q.z)&&std::isfinite(q.w); }
}
void ThirdPersonRuntime::publish(const third::Config& config,const third::AngleConfig& angles) {
    std::atomic_store(&settings_,std::make_shared<const Settings>(Settings{config,third::normalize(angles)}));
}
std::shared_ptr<const ThirdPersonRuntime::Settings> ThirdPersonRuntime::sync_settings() {
    auto settings=std::atomic_load(&settings_);
    snapshots_.configure(settings?settings->angles:third::AngleConfig{});
    if(!third::angle_gate(snapshots_.config()))pose_limiter_.reset();
    return settings;
}
void ThirdPersonRuntime::status(const char* message) {
    if (status_&&std::strcmp(status_,message)==0) return;
    status_=message;
    if (api_.log) api_.log(message);
}
void ThirdPersonRuntime::invalidate_scene() {
    const std::lock_guard lock(clock_mutex_);
    epoch_=uint32_t(epoch_+1);if(!epoch_)epoch_=1;
    if(api_.reset_angles)api_.reset_angles();
    camera_initialized_=false;initialized_camera_context_={};
    snapshots_.reset();pose_limiter_.reset();command_={};pitch_={};clocks_={};clock_next_=0;previous_target_=0;last_simulation_=0;
}
void ThirdPersonRuntime::on_local(uintptr_t apr,float) {
    {const std::lock_guard lock(clock_mutex_);game_thread_=std::this_thread::get_id();}
    sync_settings();uintptr_t world=0,pawn=0;uint64_t id=0;
    const bool valid=memory_.read_ptr(apr+24,pawn)&&memory_.read_ptr(apr+32,world)&&memory_.read_u64(pawn+16,id);
    if(apr!=local_||!valid||world!=local_world_||pawn!=local_pawn_||id!=local_id_) {
        clear();invalidate_scene();
    }
    local_=apr;local_world_=world;local_pawn_=pawn;local_id_=id;local_ms_=api_.now();
    pitch_={};
    if(valid&&memory_.read_ptr(apr+56,pitch_.config)&&memory_.read_ptr(apr+72,pitch_.head)
        &&memory_.read_ptr(apr+80,pitch_.body)) {pitch_.stamp=local_ms_;pitch_.epoch=epoch_;}
}
void ThirdPersonRuntime::on_command(uintptr_t system,uintptr_t command) {
    sync_settings();uintptr_t input=0,own_input=0;std::string cls;uint8_t has=0;
    Command next;
    if(!local_||!memory_.read_ptr(system+16,input)||!memory_.read_ptr(local_+48,own_input)||input!=own_input
        ||!memory_.class_name(command,cls)||cls!="rbq")return;
    next.valid=memory_.read_u8(command+28,has)&&has==1
        &&memory_.read_bytes(command+32,&next.view,sizeof next.view)&&std::isfinite(next.view.pitch)&&std::isfinite(next.view.yaw);
    if(!memory_.read_bytes(command+16,&next.tick,sizeof next.tick))return;
    next.apr=local_;next.world=local_world_;next.pawn=local_pawn_;next.id=local_id_;next.epoch=epoch_;next.pointer=command;
    command_=next;
    if(api_.observe_command)api_.observe_command(command,local_pawn_);
}
void ThirdPersonRuntime::on_frame(uintptr_t history,uintptr_t command) {
    std::string cls;ClockRecord record;uintptr_t saved=0;
    if(!api_.command_frame||!memory_.class_name(history,cls)||cls!="mpj"
        ||!memory_.class_name(command,cls)||cls!="rbq"||!memory_.read_bytes(command+16,&record.tick,4))return;
    const auto frame=api_.command_frame(history,record.tick);
    if(!frame||!memory_.class_name(frame,cls)||cls!="dom"||!memory_.read_ptr(frame+32,saved)||saved!=command
        ||!memory_.read_f32(frame+20,record.time)||!memory_.read_f32(frame+24,record.step)
        ||!std::isfinite(record.time)||record.time<0||!std::isfinite(record.step)||record.step<=0)return;
    record.command=command;record.history=history;bool game_thread=false;
    {
        const std::lock_guard lock(clock_mutex_);record.epoch=epoch_;
        clocks_[clock_next_++%clocks_.size()]=record;
        game_thread=game_thread_==std::this_thread::get_id();
    }
    // A record may be committed after flt.azbg. Use its exact command history
    // without synthesizing time, and never enter while Silent owns a scope.
    if(game_thread&&!capture_depth_&&last_simulation_&&command_.pointer==command)
        capture(last_simulation_,[]{});
}
bool ThirdPersonRuntime::finalize_command() {
    // kjn.bvdw is an input observation: this build fills tick/view later.
    // Accept only the exact owned pointer committed to an hhs history record.
    const std::lock_guard lock(clock_mutex_);
    for(size_t i=0;i<clocks_.size();++i) {
        const auto& record=clocks_[(clock_next_+clocks_.size()-1-i)%clocks_.size()];
        if(record.command!=command_.pointer||record.epoch!=epoch_)continue;
        uint32_t tick=0;uint8_t has=0;third::Angles view;
        if(!memory_.read_bytes(command_.pointer+16,&tick,4)||tick!=record.tick
            ||!memory_.read_u8(command_.pointer+28,has)||has!=1
            ||!memory_.read_bytes(command_.pointer+32,&view,8)||!std::isfinite(view.pitch)||!std::isfinite(view.yaw))return false;
        command_.tick=tick;command_.view=view;command_.valid=true;return true;
    }
    return false;
}
bool ThirdPersonRuntime::frame_clock(double& time,float& step,uintptr_t& history) const {
    const std::lock_guard lock(clock_mutex_);
    for(size_t i=0;i<clocks_.size();++i) {
        const auto& record=clocks_[(clock_next_+clocks_.size()-1-i)%clocks_.size()];
        if(record.command==command_.pointer&&record.tick==command_.tick&&record.epoch==epoch_) {
            time=double(record.time);step=record.step;history=record.history;return true;
        }
    }
    return false;
}
bool ThirdPersonRuntime::pitch_limits(uintptr_t simulation,float& lo,float& hi) const {
    const uint64_t now=api_.now();uintptr_t p=0,klass=0,mi_lo=0,mi_hi=0;uint64_t get_lo=0,get_hi=0;
    if(!pitch_.stamp||!now||!pitch_.epoch||pitch_.epoch!=epoch_||now<pitch_.stamp||now-pitch_.stamp>250
        ||!api_.pitch_limit||!api_.minimum_pitch_getter||!api_.maximum_pitch_getter
        ||!memory_.read_ptr(simulation+80,p)||p!=pitch_.head||!memory_.read_ptr(simulation+88,p)||p!=pitch_.body
        ||!memory_.read_ptr(local_+56,p)||p!=pitch_.config||!memory_.read_ptr(p,klass)
        ||!memory_.read_u64(klass+504,get_lo)||get_lo!=api_.minimum_pitch_getter
        ||!memory_.read_u64(klass+520,get_hi)||get_hi!=api_.maximum_pitch_getter
        ||!memory_.read_ptr(klass+512,mi_lo)||!memory_.read_ptr(klass+528,mi_hi))return false;
    lo=api_.pitch_limit(get_lo,pitch_.config,mi_lo);hi=api_.pitch_limit(get_hi,pitch_.config,mi_hi);
    return std::isfinite(lo)&&std::isfinite(hi)&&lo>=-180&&hi<=180&&lo<hi;
}
bool ThirdPersonRuntime::select_target(uintptr_t simulation,float& yaw) {
    if(!api_.position||!api_.get_rotation||!api_.get_local_rotation||!api_.bone_transform||!api_.trace_head||!api_.now_ns)return false;
    uintptr_t head=0,body=0,hn=0,bn=0;esp::Vec3 eye,local_position;
    if(!memory_.read_ptr(simulation+80,head)||!memory_.read_ptr(simulation+88,body)
        ||!memory_.read_ptr(head+16,hn)||!memory_.read_ptr(body+16,bn)||!api_.position(head,eye))return false;
    const auto q=api_.get_rotation(hn);
    if(!finite(q)||!finite(api_.get_local_rotation(hn))||!finite(api_.get_local_rotation(bn)))return false;
    esp::Vec3 forward{2.f*(q.w*q.y+q.x*q.z),2.f*(q.y*q.z-q.x*q.w),1.f-2.f*(q.y*q.y+q.x*q.x)};
    const float length=std::sqrt(forward.x*forward.x+forward.y*forward.y+forward.z*forward.z);
    if(!finite(forward)||!std::isfinite(length)||length<=.000001f)return false;
    forward={forward.x/length,forward.y/length,forward.z/length};
    net::NetObject local;
    if(!memory_.net_object(local_pawn_,local))return false;
    const auto local_pos=local.find("dcx");
    if(!local_pos||!memory_.read_bytes(local_pos->obj+16,&local_position,sizeof local_position)||!finite(local_position))return false;
    const auto boe=local.find("ojc");uintptr_t weapon=0,parameters=0,klass=0,mi=0;uint64_t fn=0;
    uint8_t weapon_state=0;
    if(!boe||!api_.pitch_limit||!api_.distance_getter||!memory_.read_ptr(boe->obj+128,weapon)
        ||!memory_.read_ptr(weapon+96,parameters)||!memory_.read_ptr(parameters,klass)
        ||!memory_.read_u64(klass+408+22*16,fn)||fn!=api_.distance_getter
        ||!memory_.read_ptr(klass+408+22*16+8,mi)||!memory_.read_u8(boe->obj+136,weapon_state))return false;
    const float range=api_.pitch_limit(fn,parameters,mi);
    if(!std::isfinite(range)||range<0||range>1000)return false;
    std::vector<uintptr_t> actors,objects;
    if(!memory_.latest_actors(local_world_,actors)||!memory_.all_objects(local_world_,objects))return false;
    std::array<uint8_t,256> teams{};uint8_t owner=local.id.owner;
    for(size_t i=0;i<std::min<size_t>(actors.size(),64);++i) {
        uint8_t actor=0,team=0;const uintptr_t state=memory_.actor_prop(actors[i],"lcn");
        if(state&&memory_.read_u8(actors[i]+memory_.layout().kvu_id,actor)&&memory_.read_u8(state+16,team))teams[actor]=team;
    }
    if(!teams[owner])return false;
    std::vector<third::TargetRank> candidates;
    // Match one current pawn per actor. Older respawn instances and non-player
    // objects must not consume skeleton/raycast work or compete as extra targets.
    std::array<uintptr_t,256> pawns{};std::array<uint16_t,256> instances{};
    for(uintptr_t object:objects) {
        net::NetId id;
        if(object==local_pawn_||!memory_.net_id(object,id)||!id.consistent()||id.type!=1||!id.owner
            ||!teams[id.owner]||teams[id.owner]==teams[owner])continue;
        if(!pawns[id.owner]||int16_t(id.instance-instances[id.owner])>0) {
            pawns[id.owner]=object;instances[id.owner]=id.instance;
        }
    }
    for(uintptr_t object:pawns) {
        net::NetObject pawn;
        if(!object||!memory_.net_object(object,pawn)||pawn.id.type!=1||!pawn.id.owner
            ||!teams[pawn.id.owner]||teams[pawn.id.owner]==teams[owner])continue;
        const auto health=pawn.find("efo"),display=pawn.find("uca"),position=pawn.find("dcx"),protection=pawn.find("whi");
        uint16_t hp=0;uint8_t excluded=0;uintptr_t animator=0;esp::Vec3 pos,point;
        if(!health||!display||!position||!memory_.read_u16(health->obj+16,hp)||!hp||hp>10000
            ||(protection&&(!memory_.read_u8(protection->obj+16,excluded)||excluded))
            ||!memory_.read_bytes(position->obj+16,&pos,sizeof pos)||!memory_.read_ptr(display->obj+40,animator))continue;
        const auto bone=api_.bone_transform(animator,10);
        third::TargetRank rank;rank.pawn=object;
        if(!bone||!api_.position(bone,point)||!memory_.read_u64(object+16,rank.id)
            ||!third::rank_head(eye,forward,local_position,pos,point,rank))continue;
        candidates.push_back(rank);
    }
    std::sort(candidates.begin(),candidates.end(),third::target_less);
    const auto start=api_.now_ns();
    for(const auto& candidate:candidates) {
        const auto now=api_.now_ns();if(now<start||now-start>=3000000)break;
        const auto dx=candidate.point.x-eye.x,dy=candidate.point.y-eye.y,dz=candidate.point.z-eye.z;
        if(std::sqrt(dx*dx+dy*dy+dz*dz)>range||api_.trace_head(eye,candidate.point,candidate.pawn,range)!=2)continue;
        uint64_t id=0,own_id=0;uintptr_t current=0;uint8_t current_state=0;
        if(!memory_.read_u64(candidate.pawn+16,id)||id!=candidate.id
            ||!memory_.read_ptr(local_+24,current)||current!=local_pawn_
            ||!memory_.read_ptr(local_+32,current)||current!=local_world_
            ||!memory_.read_u64(local_pawn_+16,own_id)||own_id!=local_id_
            ||!memory_.read_ptr(boe->obj+128,current)||current!=weapon
            ||!memory_.read_u8(boe->obj+136,current_state)||current_state!=weapon_state)return false;
        previous_target_=id;
        return third::target_yaw(eye,candidate.point,yaw);
    }
    previous_target_=0;return false;
}
bool ThirdPersonRuntime::simulation_identity(uintptr_t simulation,third::AngleIdentity& id) const {
    std::string cls;uintptr_t pawn=0,world=0;net::NetId net;
    if(!local_||!memory_.class_name(simulation,cls)||cls!="pse"
        ||!memory_.read_ptr(local_+24,pawn)||pawn!=local_pawn_||!memory_.read_ptr(local_+32,world)||world!=local_world_
        ||!memory_.read_ptr(simulation+24,id.pawn)||id.pawn!=pawn
        ||!memory_.read_ptr(simulation+32,id.world)||id.world!=world
        ||!memory_.read_u64(pawn+16,id.net_id)||id.net_id!=local_id_
        ||!memory_.net_id(pawn,net)||!net.consistent()||!memory_.read_ptr(simulation+56,id.rotation_state)) return false;
    id.simulation=simulation;id.epoch=epoch_;return true;
}
bool ThirdPersonRuntime::same_simulation(const third::AngleIdentity& expected) const {
    third::AngleIdentity current;
    // Like 251BCC4, completion checks saved identities rather than a second epoch.
    return simulation_identity(expected.simulation,current)&&current.simulation==expected.simulation
        &&current.pawn==expected.pawn&&current.world==expected.world&&current.net_id==expected.net_id;
}
void ThirdPersonRuntime::capture(uintptr_t simulation,const std::function<void()>& original) {
    sync_settings();third::AngleIdentity id;
    if(!simulation_identity(simulation,id)) {original();return;}
    last_simulation_=simulation;++capture_depth_;
    const bool entered=snapshots_.enter(simulation,epoch_);
    auto leave=[&] {if(!same_simulation(id))snapshots_.invalidate();snapshots_.leave();--capture_depth_;};
    auto produce=[&] {
    if(!finalize_command())return false;
    if(entered&&id.epoch==epoch_&&same_simulation(id)&&command_.valid&&command_.epoch==epoch_&&command_.apr==local_&&command_.id==id.net_id) {
        third::AngleFrame frame;frame.current=command_.view;frame.base_yaw=command_.view.yaw;
        uintptr_t history=0;
        if(!frame_clock(frame.time_seconds,frame.tick_seconds,history))return false;
        if(snapshots_.config().yaw&&snapshots_.config().base)select_target(simulation,frame.base_yaw);
        frame.seed=third::snapshot_seed(snapshots_.revision(),id.net_id,uint32_t(epoch_));
        frame.pitch_allowed=pitch_limits(simulation,frame.minimum_pitch,frame.maximum_pitch);
        third::Angles angles;
        if(third::snapshot_angles(snapshots_.config(),frame,angles)) {
            third::Angles limited;
            if(!pose_limiter_.update(id,command_.tick,frame.current,angles,frame.tick_seconds,snapshots_.config(),limited))return false;
            angles=limited;
            if(api_.prepare_angles&&!api_.prepare_angles(id,command_.pointer,history,command_.tick,angles,snapshots_.revision())){pose_limiter_.reset();snapshots_.discard();return false;}
            return snapshots_.publish(id,angles);
        }
    }
    return false;
    };
    // Keep callbacks inside the same exception-safe scope. If kvj committed the
    // record in original(), retry only after Aim/Silent have restored state.
    try {const bool published=produce();original();sync_settings();if(!published)produce();}
    catch(...) {leave();throw;}
    leave();
}
bool ThirdPersonRuntime::context(uintptr_t service,Context& c,bool& knife,bool& alive) const {
    const uint64_t now=api_.now(); std::string name;
    if (!local_ || now<local_ms_ || now-local_ms_>500 || !memory_.class_name(local_,name)||name!="rxm"
        || !memory_.class_name(service,name)||name!="eys") return false;
    c.apr=local_; c.service=service;
    net::NetObject pawn;
    if (!memory_.read_ptr(local_+0x20,c.world) || !memory_.read_ptr(local_+0x18,c.pawn)
        || !memory_.class_name(c.world,name)||(name!="rxc"&&name!="zvf")
        || !memory_.net_object(c.pawn,pawn) || !pawn.id.consistent() || pawn.id.type!=1 || !pawn.id.owner
        || !memory_.read_ptr(service+0x10,c.yio) || !memory_.class_name(c.yio,name)||name!="gbj"
        || !memory_.read_ptr(service+0x18,c.root)||!memory_.class_name(c.root,name)||name!="Transform"
        || !memory_.read_ptr(c.root+0x10,c.native_root)
        || !memory_.read_ptr(service+0x20,c.camera)||c.camera!=api_.main_camera()
        || !memory_.class_name(c.camera,name)||name!="Camera"||!memory_.read_ptr(c.camera+0x10,c.native_camera)) return false;
    // Fail closed on direct aliasing: the display root must not be the logical
    // eye/body that Aim and Silent use. Pointer values are checked each frame.
    if (!memory_.read_ptr(local_+72,c.logical_head)||!memory_.read_ptr(local_+80,c.logical_body)
        || !memory_.read_ptr(c.logical_head+16,c.native_head)||!memory_.read_ptr(c.logical_body+16,c.native_body)
        || c.root==c.logical_head||c.root==c.logical_body
        || c.native_root==c.native_head||c.native_root==c.native_body) return false;
    const auto hp=pawn.find("efo"),weapon=pawn.find("ojc"),model=pawn.find("uca");
    if (!hp||!weapon||!model) return false;
    c.health=hp->obj; c.weapon=weapon->obj; c.model=model->obj;
    if(!memory_.read_u64(c.pawn+16,c.id))return false;
    if (!memory_.read_ptr(c.model+48,c.bindings)||!memory_.class_name(c.bindings,name)||name!="CharacterBindings") return false;
    uint16_t health=0; uint8_t slot=0;
    if (!memory_.read_u16(c.health+16,health)||health>10000||!memory_.read_u8(c.weapon+24,slot)) return false;
    alive=health>0; knife=slot==3;
    return true;
}
bool ThirdPersonRuntime::same_context(const Context& expected) const {
    Context fresh; bool knife=false,alive=false;
    return context(expected.service,fresh,knife,alive)&&fresh==expected;
}
bool ThirdPersonRuntime::dispatch_mode(uintptr_t object,third::Mode mode) {
    // Same RPM interface slot as xbk.vfux. Resolve only declared interface
    // offsets, never guess a concrete renderer type or call a payload address.
    uintptr_t klass=0,offsets=0;
    uint16_t count=0;
    if (!memory_.read_ptr(object,klass)||!memory_.read_u16(klass+0x4a,count)||count>256
        || !count||!memory_.read_ptr(klass+0x178,offsets)) return false;
    for (uint16_t i=0;i<count;++i) {
        uintptr_t iface=0; uint64_t text=0; int32_t slot=0; std::string name;
        if (!memory_.read_ptr(offsets+16*i,iface)||!memory_.read_u64(iface+0x28,text)
            || !memory_.read_cstr(text,name)||name!="rpm") continue;
        if (!memory_.read_i32(offsets+16*i+8,slot)||slot<0||slot>=512) return false;
        const uintptr_t entry=klass+0x198+16*(slot+1);
        uint64_t fn=0,mi=0;
        if (!memory_.read_u64(entry,fn)||!memory_.read_u64(entry+8,mi)
            || fn<api_.image_begin||fn>=api_.image_end||(fn&3)||!api_.invoke_mode) return false;
        api_.invoke_mode(fn,object,mode,mi);
        return true;
    }
    return false;
}
bool ThirdPersonRuntime::model_mode(const Context& c,third::Mode mode) {
    if (!same_context(c)) return false;
    std::vector<uintptr_t> objects;
    if (!memory_.all_objects(c.world,objects)) return false;
    bool pawn_applied=false;
    const uint8_t owner=uint8_t(c.id>>24);
    for (uintptr_t object:objects) {
        net::NetId id;
        if (!memory_.net_id(object,id)||!id.consistent()||id.owner!=owner) continue;
        const bool applied=dispatch_mode(object,mode);
        if (object==c.pawn) pawn_applied=applied;
    }
    return pawn_applied;
}
esp::Vec3 ThirdPersonRuntime::collide(const Context& c,esp::Vec3 offset) const {
    ThirdValueTransform base;
    if (!api_.compose||!api_.sphere_cast||!memory_.read_bytes(c.yio+16,&base,sizeof base)
        || !finite(base.position)||!finite(base.euler)) return offset;
    const auto end=api_.compose(base,{offset,{}});
    const esp::Vec3 delta{end.position.x-base.position.x,end.position.y-base.position.y,end.position.z-base.position.z};
    const float length=std::sqrt(delta.x*delta.x+delta.y*delta.y+delta.z*delta.z);
    if (!finite(delta)||!std::isfinite(length)||length<=.0001f) return offset;
    const esp::Vec3 direction{delta.x/length,delta.y/length,delta.z/length};
    return third::shorten(offset,length,api_.sphere_cast(base.position,direction,length));
}
void ThirdPersonRuntime::clear() {
    if (modified_ && same_context(context_)) {
        model_mode(context_,third::Mode::First);
        api_.set_offset(context_.service,{});
    }
    controller_.reset(); context_={}; modified_=false; models_ms_=0; mode_=third::Mode::First; third_models_.store(false,std::memory_order_relaxed);
    active_.store(false,std::memory_order_relaxed);
}
void ThirdPersonRuntime::on_camera(uintptr_t service) {
    // Other ntp instances (replay/spectator) must not clear a live local camera.
    uintptr_t cam=0;
    if (!memory_.read_ptr(service+32,cam)||cam!=api_.main_camera()) return;
    Context fresh; bool knife=false,alive=false;
    if (!context(service,fresh,knife,alive)||!alive) { clear();invalidate_scene();status("third person: no current living local camera context"); return; }
    if (!(context_==fresh)) { clear(); context_=fresh; }
    const auto config=sync_settings();
    if (!config||!config->camera.enabled) {
        // A newly loaded module may inherit another instance's third-person
        // models/offset. Establish a clean local first-person state once.
        if(!camera_initialized_||!(initialized_camera_context_==fresh)) {
            if(!model_mode(fresh,third::Mode::First))return;
            api_.set_offset(service,{});camera_initialized_=true;initialized_camera_context_=fresh;
        }
        clear();status("third person: disabled");return;
    }
    const uint64_t now=api_.now();
    const auto result=controller_.tick(config->camera,knife,now,[&](esp::Vec3 v){return collide(fresh,v);});
    if (!modified_||mode_!=result.mode||now<models_ms_||now-models_ms_>=250) {
        if (!model_mode(fresh,result.mode)) { clear(); status("third person: local RPM model dispatch unavailable"); return; }
        modified_=true; mode_=result.mode; models_ms_=now; third_models_.store(mode_!=third::Mode::First,std::memory_order_relaxed);
    }
    camera_initialized_=true;initialized_camera_context_=fresh;
    api_.set_offset(service,result.offset); // ntp.iedl clears this field every frame.
    active_.store(result.active,std::memory_order_relaxed);
    status(result.mode==third::Mode::First ? "third person: first person (knife)"
        : result.blending ? "third person: transition"
        : result.active ? "third person: active" : "third person: camera blocked");
}
void ThirdPersonRuntime::animate(uintptr_t lqg,const std::function<void()>& original) {
    // Scope the display angles around the existing skin animation callback.
    // Restore references, quaternions, otz and both YIO Euler values even when
    // the callback throws. A respawn never writes through an old cached graph.
    struct Saved {
        uintptr_t state=0,vvh=0,head=0,body=0,hn=0,bn=0,hy=0,by=0;
        uint8_t angles[32]{}; esp::Vec3 he,be; ThirdQuaternion h,b;
    } s;
    sync_settings();
    const auto snapshot=snapshots_.latest(); // strong owner spans original(), disable and restore
    const uintptr_t simulation=snapshot?snapshot->identity.simulation:0;
    uintptr_t state=0,pawn=0,world=0;
    auto ptr=[&](uintptr_t at,uintptr_t& p){return memory_.read_ptr(at,p);};
    bool apply=active()&&snapshot&&!animating_&&snapshot->identity.epoch==epoch_&&same_simulation(snapshot->identity)
        &&api_.get_local_rotation&&api_.set_local_rotation&&api_.set_angles&&api_.apply_angles&&api_.write
        &&ptr(simulation+24,pawn)&&ptr(simulation+32,world)
        &&ptr(simulation+56,s.state)&&s.state==snapshot->identity.rotation_state&&ptr(lqg+120,state)&&state==s.state
        &&ptr(simulation+72,s.vvh)&&ptr(simulation+80,s.head)&&ptr(simulation+88,s.body)
        &&ptr(s.head+16,s.hn)&&ptr(s.body+16,s.bn)&&ptr(s.vvh+16,s.by)&&ptr(s.vvh+24,s.hy)
        &&memory_.read_bytes(s.state+16,s.angles,32)&&memory_.read_bytes(s.hy+28,&s.he,12)&&memory_.read_bytes(s.by+28,&s.be,12);
    if (apply) {
        s.h=api_.get_local_rotation(s.hn);s.b=api_.get_local_rotation(s.bn);
        if(!finite(s.h)||!finite(s.b)) {snapshots_.invalidate();apply=false;}
    }
    auto restore=[&] {
        if (!apply) return;
        uintptr_t p=0;
        bool restored=true;
        if (same_simulation(snapshot->identity)&&ptr(simulation+24,p)&&p==pawn&&ptr(simulation+32,p)&&p==world) {
            if (ptr(simulation+56,p)&&p==s.state) restored&=api_.write(s.state+16,s.angles,32);else restored=false;
            if (ptr(simulation+80,p)&&p==s.head&&ptr(s.head+16,p)&&p==s.hn) api_.set_local_rotation(s.hn,s.h);
            else restored=false;
            if (ptr(simulation+88,p)&&p==s.body&&ptr(s.body+16,p)&&p==s.bn) api_.set_local_rotation(s.bn,s.b);
            else restored=false;
            if (ptr(simulation+72,p)&&p==s.vvh) {
                if (ptr(s.vvh+24,p)&&p==s.hy) restored&=api_.write(s.hy+28,&s.he,12);else restored=false;
                if (ptr(s.vvh+16,p)&&p==s.by) restored&=api_.write(s.by+28,&s.be,12);else restored=false;
            }else restored=false;
        }else restored=false;
        if(!restored) snapshots_.invalidate();
        animating_=false;
    };
    if (apply) { animating_=true;api_.set_angles(simulation,snapshot->angles.pitch,snapshot->angles.yaw);api_.apply_angles(simulation); }
    try { original(); } catch (...) { restore(); throw; }
    restore();
}
bool ThirdPersonRuntime::preserve_pose(uintptr_t simulation,const std::function<void()>& original) {
    // Scope the display angles around the existing skin animation callback.
    // Restore references, quaternions, otz and both YIO Euler values even when
    // the callback throws. A respawn never writes through an old cached graph.
    struct Saved {
        uintptr_t state=0,vvh=0,head=0,body=0,hn=0,bn=0,hy=0,by=0;
        uint8_t angles[32]{}; esp::Vec3 he,be; ThirdQuaternion h,b;
    } s;
    third::AngleIdentity id;
    if(!simulation_identity(simulation,id))return false;
    uintptr_t pawn=0,world=0;
    auto ptr=[&](uintptr_t at,uintptr_t& p){return memory_.read_ptr(at,p);};
    bool apply=same_simulation(id)
        &&api_.get_local_rotation&&api_.set_local_rotation&&api_.set_angles&&api_.apply_angles&&api_.write
        &&ptr(simulation+24,pawn)&&ptr(simulation+32,world)
        &&ptr(simulation+56,s.state)&&s.state==id.rotation_state
        &&ptr(simulation+72,s.vvh)&&ptr(simulation+80,s.head)&&ptr(simulation+88,s.body)
        &&ptr(s.head+16,s.hn)&&ptr(s.body+16,s.bn)&&ptr(s.vvh+16,s.by)&&ptr(s.vvh+24,s.hy)
        &&memory_.read_bytes(s.state+16,s.angles,32)&&memory_.read_bytes(s.hy+28,&s.he,12)&&memory_.read_bytes(s.by+28,&s.be,12);
    if (apply) {
        s.h=api_.get_local_rotation(s.hn);s.b=api_.get_local_rotation(s.bn);
        if(!finite(s.h)||!finite(s.b)) {snapshots_.invalidate();apply=false;}
    }
    if(!apply)return false;
    auto restore=[&] {
        if (!apply) return;
        uintptr_t p=0;
        bool restored=true;
        if (same_simulation(id)&&ptr(simulation+24,p)&&p==pawn&&ptr(simulation+32,p)&&p==world) {
            if (ptr(simulation+56,p)&&p==s.state) restored&=api_.write(s.state+16,s.angles,32);else restored=false;
            if (ptr(simulation+80,p)&&p==s.head&&ptr(s.head+16,p)&&p==s.hn) api_.set_local_rotation(s.hn,s.h);
            else restored=false;
            if (ptr(simulation+88,p)&&p==s.body&&ptr(s.body+16,p)&&p==s.bn) api_.set_local_rotation(s.bn,s.b);
            else restored=false;
            if (ptr(simulation+72,p)&&p==s.vvh) {
                if (ptr(s.vvh+24,p)&&p==s.hy) restored&=api_.write(s.hy+28,&s.he,12);else restored=false;
                if (ptr(s.vvh+16,p)&&p==s.by) restored&=api_.write(s.by+28,&s.be,12);else restored=false;
            }else restored=false;
        }else restored=false;
        if(!restored) snapshots_.invalidate();

    };
    try { original(); } catch (...) { restore(); throw; }
    restore();return true;
}
} // namespace game
