
// ================================================================================
// Наш телеграм бот: t.me/imguisource_bot
// Наш канал ImGui Source: t.me/ImGui_Source_FIXNEY
// Второй канал shit src 🧨: t.me/il2cpp_src
// ================================================================================

#include "game/anti_aim_runtime.h"
#include "fake_mem.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <unordered_map>
using game::AntiAimRuntime;
struct Fixture {
    Fake f;uintptr_t pawn,sim,state,world,command,history,klass;uint64_t full_id=0;uint32_t tick=20;
    std::unordered_map<uintptr_t,uintptr_t> handles;uintptr_t next_handle=1;int guarded=0;
    bool corrupt_clone=false,ignore_command_writes=false;
    std::function<void(uintptr_t)> on_read;
    third::AngleConfig config;std::unique_ptr<AntiAimRuntime> runtime;
    uintptr_t obj(const char* name,size_t n=256){return f.object(f.klass(name),n);}
    bool write(uintptr_t p,const void* bytes,size_t n){auto it=f.seg.upper_bound(p);if(it==f.seg.begin())return false;--it;if(p+n>it->first+it->second.size())return false;std::memcpy(it->second.data()+p-it->first,bytes,n);return true;}
    Fixture(){
        world=obj("rxc");state=obj("otz");sim=obj("pse");history=obj("mpj");
        auto hp=obj("efo"),boe=obj("ojc");f.put<uint16_t>(hp+16,100);
        pawn=f.net_object(f.klass("Pawn"),5,1,1,{hp,boe});f.rd(pawn+16,&full_id,8);
        f.put<uint64_t>(sim+24,pawn);f.put<uint64_t>(sim+32,world);f.put<uint64_t>(sim+56,state);
        klass=f.klass("rbq");command=f.object(klass,256);f.put<uint32_t>(command+16,tick);f.put<float>(command+20,.05f);
        f.put<uint8_t>(command+28,1);f.put<third::Angles>(command+32,{10,20});f.put<antiaim::Movement>(command+40,{1,0});
        game::AntiAimApi api;api.read=[&](uintptr_t p,void* out,size_t n){if(on_read)on_read(p);return f.rd(p,out,n);};
        api.write=[&](uintptr_t p,const void* out,size_t n){return ignore_command_writes||write(p,out,n);};
        api.clone=[&](uintptr_t source){uint8_t bytes[128];if(!f.rd(source,bytes,sizeof bytes))return uintptr_t(0);auto p=f.alloc(256);write(p,bytes,sizeof bytes);if(corrupt_clone)f.put<uint8_t>(p+50,1);return p;};
        api.retain=[&](uintptr_t p){auto h=next_handle++;handles[h]=p;return h;};
        api.release=[&](uintptr_t h){assert(handles.erase(h)==1);};
        api.preserve_pose=[&](uintptr_t s,const std::function<void()>& original){assert(s==sim);++guarded;try{original();}catch(...){--guarded;throw;}--guarded;return true;};
        runtime=std::make_unique<AntiAimRuntime>(std::move(api));config.enabled=true;config.yaw=1;runtime->publish(config);
    }
    third::AngleIdentity identity(){return {sim,pawn,world,state,full_id,1};}
    bool prepare(){runtime->on_command(command,pawn);return runtime->prepare(identity(),command,history,tick,{10,200},1);}
    uintptr_t serialized(uintptr_t c=0){uintptr_t p=0;runtime->serialize(c?c:command,[&](uintptr_t x){p=x;});return p;}
    template<class T>T get(uintptr_t p){T v{};assert(f.rd(p,&v,sizeof v));return v;}
    ~Fixture(){runtime.reset();assert(handles.empty());}
};
int main(){
    { // An altered clone must never replace a valid original on resend.
        Fixture x;assert(x.prepare());const auto clone=x.serialized();assert(clone!=x.command);
        x.f.put<uint8_t>(clone+50,1);assert(x.serialized()==x.command);
    }

    {Fixture x;x.corrupt_clone=true;assert(!x.prepare());assert(x.serialized()==x.command);assert(x.handles.empty());}
    {Fixture x;x.ignore_command_writes=true;assert(!x.prepare());assert(x.serialized()==x.command);assert(x.handles.empty());}
    {Fixture x;x.f.put<third::Angles>(x.command+32,{NAN,20});assert(!x.prepare());}
    {Fixture x;x.f.put<uint8_t>(x.command+64,2);assert(!x.prepare());}
    for(float step:{0.f,-.01f,NAN}){Fixture x;x.f.put<float>(x.command+20,step);assert(!x.prepare());}
    { // Span serialization must reject a modified clone, too.
        Fixture x;assert(x.prepare());const auto clone=x.serialized();x.f.put<float>(clone+40,NAN);
        auto pointers=x.f.array_of({x.command});
        x.runtime->serialize_span({pointers+32,1,0},[&](game::ThirdObjectSpan s){assert(s.data==pointers+32);});
        assert(x.prepare());assert(x.serialized()!=x.command&&x.serialized()!=clone);
    }
    { // A new rotation-state object cannot reuse the old identity's clone.
        Fixture x;assert(x.prepare());const auto old=x.serialized();x.state=x.obj("otz");x.f.put<uint64_t>(x.sim+56,x.state);
        assert(x.prepare());assert(x.serialized()!=x.command&&x.serialized()!=old);
    }
    { // One settings generation across an entire batch, even when the menu changes mid-read.
        Fixture x;assert(x.prepare());const auto clone=x.serialized();auto alias=x.f.object(x.klass,256);
        x.runtime->copy(alias,x.command,[&](uintptr_t p){uint8_t bytes[128];assert(x.f.rd(p,bytes,128));x.write(alias,bytes,128);});
        auto pointers=x.f.array_of({x.command,alias});bool changed=false;
        x.on_read=[&](uintptr_t p){if(p==alias+16&&!changed){changed=true;x.config.enabled=false;x.runtime->publish(x.config);}};
        x.runtime->serialize_span({pointers+32,2,0},[&](game::ThirdObjectSpan s){
            assert(changed);assert(s.count==2);auto data=reinterpret_cast<const uintptr_t*>(s.data);assert(data[0]==clone&&data[1]==clone);
        });
        assert(x.serialized()==x.command&&x.serialized(alias)==alias); // next invocation observes disabled
    }
    {
        antiaim::PoseLimiter limiter;third::AngleConfig c;c.enabled=true;c.pitch=5;c.yaw=1;c.smooth=false;
        third::AngleIdentity id{1,2,3,4,5,6};third::Angles result;
        assert(limiter.update(id,1,{0,0},{80,180},.01f,c,result));
        assert(std::fabs(result.pitch-80)<.001f&&std::fabs(result.yaw-180)<.001f);
        c.smooth=true;
        assert(limiter.update(id,2,{0,0},{10,20},.01f,c,result));
        assert(std::fabs(result.pitch-10)<.001f&&std::fabs(result.yaw-20)<.001f);
        assert(!limiter.update(id,3,{0,0},{NAN,20},.01f,c,result));
    }
    {
        Fixture x;assert(x.prepare());const auto clone=x.serialized();assert(clone!=x.command);
        x.runtime->prediction([&]{
            assert(x.runtime->predicting());assert(!x.prepare());assert(x.serialized()==x.command);
            x.runtime->prediction([&]{assert(x.runtime->predicting());});assert(x.runtime->predicting());
        });
        assert(!x.runtime->predicting());assert(x.serialized()==clone);
        try{x.runtime->prediction([&]{throw std::runtime_error("prediction");});assert(false);}catch(const std::runtime_error&){}
        assert(!x.runtime->predicting());
    }

    {
        Fixture x;assert(x.prepare());const auto clone=x.serialized();assert(clone!=x.command);
        auto view=x.get<third::Angles>(clone+32);assert(view.pitch==10&&view.yaw==200);
        assert(x.get<third::Angles>(x.command+32).yaw==20);
        const auto move=x.get<antiaim::Movement>(clone+40);assert(std::abs(move.x+1)<.00001f&&std::abs(move.y)<.00001f);
        assert(x.serialized()==clone); // resends reuse the exact immutable clone
        auto alias=x.f.object(x.klass,256);
        x.runtime->copy(alias,x.command,[&](uintptr_t p){uint8_t data[128];assert(x.f.rd(p,data,128));x.write(alias,data,128);});
        assert(x.serialized(alias)==clone);
        x.f.put<uint8_t>(alias+50,1);assert(x.serialized(alias)==alias); // changed action invalidates alias
        auto pointers=x.f.array_of({x.command,alias});
        x.runtime->serialize_span({pointers+32,2,0},[&](game::ThirdObjectSpan s){assert(s.count==2);assert(reinterpret_cast<const uintptr_t*>(s.data)[0]==clone);assert(reinterpret_cast<const uintptr_t*>(s.data)[1]==alias);});
        x.config.enabled=false;x.runtime->publish(x.config);assert(x.serialized()==x.command);
        x.config.enabled=true;x.config.offset=45;x.runtime->publish(x.config);assert(x.serialized()==x.command);
        x.runtime->consume(x.history,x.command);assert(x.handles.empty());
    }
    { // An A -> disabled -> A settings cycle must not reactivate an old record.
        Fixture x;assert(x.prepare());const auto clone=x.serialized();assert(clone!=x.command);
        auto alias=x.f.object(x.klass,256);
        x.runtime->copy(alias,x.command,[&](uintptr_t p){uint8_t bytes[128];assert(x.f.rd(p,bytes,128));x.write(alias,bytes,128);});
        x.runtime->copy(alias,alias,[&](uintptr_t p){assert(p==alias);});assert(x.serialized(alias)==clone);
        x.config.enabled=false;x.runtime->publish(x.config);x.config.enabled=true;x.runtime->publish(x.config);
        assert(x.serialized()==x.command&&x.serialized(alias)==alias);
        assert(x.prepare());assert(x.serialized()!=x.command);assert(x.serialized(alias)==alias);
    }
    for(int offset:{50,51,52,53,54,55,56,57,59,62}){Fixture x;x.f.put<uint8_t>(x.command+offset,1);assert(!x.prepare());assert(x.serialized()==x.command);}
    {Fixture x;x.f.put<uint8_t>(x.command+64,1);x.f.put<uint64_t>(x.command+68,123);assert(!x.prepare());}
    {Fixture x;assert(x.prepare());x.f.put<uint32_t>(x.command+16,21);assert(x.serialized()==x.command);}
    {Fixture x;assert(x.prepare());x.f.put<uint64_t>(x.pawn+16,123);assert(x.serialized()==x.command);}
    {Fixture x;assert(x.prepare());x.runtime->reset();assert(x.handles.empty());assert(x.serialized()==x.command);}
    {
        Fixture x;assert(x.prepare());x.serialized();auto angle=x.obj("qas"),nav=x.obj("nks"),snapshot=x.obj("tky"),list=x.obj("List");
        x.f.put<third::Angles>(angle+16,{10,200});x.f.put<esp::Vec3>(nav+40,{1,2,3});
        x.f.put<uint64_t>(snapshot+16,x.full_id);x.f.put<uint64_t>(snapshot+32,list);
        x.f.put<uint64_t>(list+16,x.f.array_of({angle,nav}));x.f.put<int32_t>(list+24,2);
        auto cvt=x.obj("mee");x.f.put<uint64_t>(cvt+24,x.pawn);x.f.put<uint64_t>(cvt+32,x.world);
        auto check=[&]{assert(x.guarded==1);const auto a=x.runtime->replay_angles(x.sim,angle),n=x.runtime->replay_navigation(cvt,nav);
            assert(a!=angle&&n!=nav);assert(x.get<third::Angles>(a+16).yaw==20);
            const auto v=x.get<esp::Vec3>(n+40);assert(std::abs(v.x+1)<.00001&&v.y==2&&std::abs(v.z+3)<.00001);
            assert(x.get<third::Angles>(angle+16).yaw==200);assert(x.get<esp::Vec3>(nav+40).x==1);
        };
        x.runtime->replay(x.history,x.full_id,x.command,snapshot,check);
        assert(x.runtime->replay_angles(x.sim,angle)==angle);assert(x.runtime->replay_navigation(cvt,nav)==nav);
        x.config.enabled=false;x.runtime->publish(x.config); // outstanding sent commands still need prediction correction
        x.runtime->replay(x.history,x.full_id,x.command,snapshot,check);
        try{x.runtime->replay(x.history,x.full_id,x.command,snapshot,[&]{check();throw std::runtime_error("test");});assert(false);}catch(const std::runtime_error&){}
        assert(x.guarded==0&&x.runtime->replay_angles(x.sim,angle)==angle);
        x.f.put<uint64_t>(snapshot+16,1);
        x.runtime->replay(x.history,x.full_id,x.command,snapshot,[&]{assert(x.guarded==0&&x.runtime->replay_angles(x.sim,angle)==angle);});
        assert(x.runtime->stats().replayed==2);
    }
    std::puts("anti aim: immutable clones, wire aliases/resends, actions, identity, replay compensation and lifetime passed");
}
