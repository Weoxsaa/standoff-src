
// ================================================================================
// Exclusive release:
// TG Bot: t.me/imguisource_bot
// TG 1: t.me/ImGui_Source_FIXNEY (ImGui Source)
// TG 2: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#include "core/third_person.h"
#include "game/third_person_runtime.h"
#include "fake_mem.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>

using esp::Vec3;
static void near(float a,float b) { assert(std::fabs(a-b)<.0002f); }
static void near(Vec3 a,Vec3 b) { near(a.x,b.x);near(a.y,b.y);near(a.z,b.z); }
static void controller_tests() {
    third::Controller c;
    third::Config cfg{true,true,4,.5f};
    auto tick=[&](bool knife,uint64_t t) { return c.tick(cfg,knife,t,{}); };
    auto r=tick(false,1000); near(r.offset,{.5f,0,-4}); assert(r.active&&r.mode==third::Mode::Third);
    r=tick(true,1100); near(r.offset,{.5f,0,-4}); assert(r.blending);
    const float samples[]={1.f,.84375f,.5f,.15625f,0.f};
    for (int i=0;i<5;++i) {
        r=tick(true,1100+50*i); near(r.offset,{.5f*samples[i],0,-4*samples[i]});
        assert((i==4)==(r.mode==third::Mode::First));
    }
    r=tick(false,1400); near(r.offset,{}); assert(r.mode==third::Mode::Third);
    r=tick(false,1450); near(r.offset,{.078125f,0,-.625f});
    cfg.distance=6; cfg.shoulder=-.5f;
    r=tick(false,1500); near(r.offset,{.078125f,0,-.625f}); // retarget from last rendered offset
    r=tick(false,1600); near(r.offset,{-.2109375f,0,-3.3125f});
    r=tick(false,1700); near(r.offset,{-.5f,0,-6});
    cfg.distance=7.5; cfg.shoulder=1; r=tick(false,1800); near(r.offset,{1,0,-7.5f}); assert(!r.blending);
    tick(true,1900);
    r=c.tick(cfg,true,1950,[](Vec3 v){return third::shorten(v,std::sqrt(v.x*v.x+v.z*v.z),.25f);});
    const float depth=-r.offset.z;
    r=tick(true,2000); assert(-r.offset.z<=depth+.0001f); // receding wall cannot push the return outward
    cfg.enabled=false; r=tick(false,2001); near(r.offset,{}); assert(!r.active&&r.mode==third::Mode::First&&!r.blending);
    cfg.enabled=true; cfg.knife_first_person=false; r=tick(true,2100); assert(r.active);
    for (float hit:{-1.f,INFINITY,NAN,5.f}) near(third::shorten({1,0,-3},4,hit),{1,0,-3});
    near(third::shorten({1,0,-3},4,2),{.5f,0,-1.5f});
    near(third::shorten({1,0,-3},4,0),{});
    cfg.distance=NAN; r=tick(false,2200); assert(!r.active); near(r.offset,{});
    cfg.distance=100;cfg.shoulder=NAN;r=tick(false,2300);near(r.offset,{0,0,-7.5f});
    tick(true,2400); cfg.knife_first_person=true; tick(true,2500); r=tick(true,0); assert(!r.blending&&r.mode==third::Mode::First);
    c.reset();cfg={true,true,4,.5f};tick(false,1000);r=tick(true,0);near(r.offset,{});assert(!r.blending&&r.mode==third::Mode::First);
    c.reset();c.tick(cfg,false,1000,[](Vec3){return Vec3{};});
    r=c.tick(cfg,true,1100,[](Vec3){return Vec3{};});assert(!r.blending&&r.mode==third::Mode::First);
}
struct Fixture {
    Fake f;
    uintptr_t apr=0,world=0,pawn=0,other=0,enemy=0,cam=0,root=0,yio=0,service=0,hp=0,boe=0,ziy=0;
    uintptr_t flt=0,lqg=0,otz=0,vvh=0,head=0,body=0,hy=0,by=0,gkb=0;
    uintptr_t command=0,system=0,history=0,frame=0,limits=0;
    bool clock_available=true;
    third::Angles wanted{17,205};
    uint64_t now=1000;
    Vec3 offset,origin,direction;
    float length=0,hit=NAN;
    unsigned casts=0,angle_writes=0,restores=0;
    bool rotate=false;
    std::vector<std::pair<uintptr_t,third::Mode>> modes;
    uintptr_t obj(const char* name,size_t n=0x100) { return f.object(f.klass(name),n); }
    uintptr_t model_class() {
        const auto old=f.klass("uym"),k=f.alloc(0x300),iface=f.klass("rpm"),offsets=f.alloc(16);
        uint64_t name=0;assert(f.rd(old+40,&name,8));f.put(k+40,name);
        f.put<uint16_t>(k+0x4a,1);f.put<uint64_t>(k+0x178,offsets);
        f.put<uint64_t>(offsets,iface);f.put<int32_t>(offsets+8,0);
        f.put<uint64_t>(k+0x1a8,0x800100);f.put<uint64_t>(k+0x1b0,0);
        return k;
    }
    Fixture() {
        apr=obj("rxm");world=obj("rxc");cam=obj("Camera");root=obj("Transform");yio=obj("gbj");service=obj("eys");
        hp=obj("efo");boe=obj("ojc");ziy=obj("uca");const auto bindings=obj("CharacterBindings");
        f.put<uint16_t>(hp+16,100);f.put<uint8_t>(boe+24,1);f.put<uint64_t>(ziy+48,bindings);
        const auto k=model_class();
        pawn=f.net_object(k,5,1,1,{hp,boe,ziy}); other=f.net_object(k,5,2,2,{});enemy=f.net_object(k,6,1,3,{});
        f.put<uint32_t>(pawn+16,0x05010001);f.put<uint32_t>(other+16,0x05020002);f.put<uint32_t>(enemy+16,0x06010003);
        const auto manager=obj("ymu"),registry=obj("pgg");gkb=obj("gkb");
        f.put<uint64_t>(world+64,manager);f.put<uint64_t>(manager+48,registry);f.put<uint64_t>(registry+24,gkb);
        f.put<uint64_t>(gkb+16,f.array_of({pawn,other,enemy}));f.put<int32_t>(gkb+24,3);
        f.put<uint64_t>(apr+24,pawn);f.put<uint64_t>(apr+32,world);
        f.put<uint64_t>(service+16,yio);f.put<uint64_t>(service+24,root);f.put<uint64_t>(service+32,cam);
        f.put<uint64_t>(cam+16,0x600000);f.put<uint64_t>(root+16,0x600100);
        f.put<game::ThirdValueTransform>(yio+16,{{10,20,30},{0,90,0}});
        head=obj("Transform");body=obj("Transform");f.put<uint64_t>(head+16,0x600200);f.put<uint64_t>(body+16,0x600300);
        f.put<uint64_t>(apr+72,head);f.put<uint64_t>(apr+80,body);
        flt=obj("pse");lqg=obj("cgr");otz=obj("otz");vvh=obj("lbd");hy=obj("gbj");by=obj("gbj");
        f.put<uint64_t>(flt+24,pawn);f.put<uint64_t>(flt+32,world);f.put<uint64_t>(flt+56,otz);
        f.put<uint64_t>(flt+72,vvh);f.put<uint64_t>(flt+80,head);f.put<uint64_t>(flt+88,body);
        f.put<uint64_t>(vvh+16,by);f.put<uint64_t>(vvh+24,hy);f.put<uint64_t>(lqg+120,otz);
        f.put<float>(otz+16,123);f.put<Vec3>(hy+28,{1,2,3});f.put<Vec3>(by+28,{4,5,6});
        const auto input=obj("Input");limits=obj("AimConfiguration");system=obj("elf");command=obj("rbq");
        f.put<uint64_t>(apr+48,input);f.put<uint64_t>(system+16,input);f.put<uint64_t>(apr+56,limits);
        f.put<float>(limits+24,-80);f.put<float>(limits+28,80);
        f.put<uint32_t>(command+16,20);f.put<uint8_t>(command+28,1);f.put<third::Angles>(command+32,{10,0});
        const auto limit_class=f.alloc(0x230),mi=f.alloc(16);uint64_t name=0,old_class=0;
        assert(f.rd(limits,&old_class,8)&&f.rd(old_class+40,&name,8));
        f.put<uint64_t>(limit_class+40,name);f.put<uint64_t>(limits,limit_class);
        f.put<uint64_t>(limit_class+504,0x800200);f.put<uint64_t>(limit_class+512,mi);
        f.put<uint64_t>(limit_class+520,0x800300);f.put<uint64_t>(limit_class+528,mi);
        history=obj("mpj");frame=obj("dom");f.put<uint64_t>(frame+32,command);
        f.put<float>(frame+20,7.125f);f.put<float>(frame+24,.05f);
    }
    bool write(uintptr_t a,const void* p,size_t n) {
        auto it=f.seg.upper_bound(a);if(it==f.seg.begin())return false;--it;
        if(a+n>it->first+it->second.size())return false;
        std::memcpy(it->second.data()+a-it->first,p,n);return true;
    }
    game::ThirdApi api() {
        game::ThirdApi a;
        a.read=[&](uintptr_t p,void* d,size_t n){return f.rd(p,d,n);};
        a.write=[&](uintptr_t p,const void* d,size_t n){return write(p,d,n);};
        a.now=[&]{return now;};a.main_camera=[&]{return cam;};a.image_begin=0x800000;a.image_end=0x900000;
        a.set_offset=[&](uintptr_t p,Vec3 v){assert(p==service);offset=v;};
        a.invoke_mode=[&](uintptr_t fn,uintptr_t p,third::Mode m,uintptr_t mi){assert(fn==0x800100&&mi==0);modes.emplace_back(p,m);};
        a.compose=[&](game::ThirdValueTransform b,game::ThirdValueTransform c){
            if(rotate)c.position={c.position.z,c.position.y,-c.position.x};
            return game::ThirdValueTransform{{b.position.x+c.position.x,b.position.y+c.position.y,b.position.z+c.position.z},{}};
        };
        a.sphere_cast=[&](Vec3 o,Vec3 d,float l){++casts;origin=o;direction=d;length=l;return hit;};
        a.get_local_rotation=[](uintptr_t){return game::ThirdQuaternion{};};
        a.set_local_rotation=[&](uintptr_t,game::ThirdQuaternion){++restores;};
        a.set_angles=[&](uintptr_t p,float pitch,float yaw){assert(p==flt);near(pitch,wanted.pitch);near(yaw,wanted.yaw);++angle_writes;f.put<float>(otz+16,777);};
        a.apply_angles=[&](uintptr_t p){assert(p==flt);f.put<Vec3>(hy+28,{7,8,9});f.put<Vec3>(by+28,{10,11,12});};
        a.command_frame=[&](uintptr_t h,uint32_t tick)->uintptr_t {
            uint32_t current=0;assert(h==history);assert(f.rd(command+16,&current,4));
            return clock_available&&tick==current?frame:0;
        };
        a.minimum_pitch_getter=0x800200;a.maximum_pitch_getter=0x800300;
        a.pitch_limit=[&](uintptr_t fn,uintptr_t object,uintptr_t mi) {
            assert(object==limits&&mi);float out=0;
            assert(f.rd(limits+(fn==0x800200?24:28),&out,4));return out;
        };
        return a;
    }
};
static void runtime_tests() {
    Fixture f;game::ThirdPersonRuntime runtime(f.api());
    runtime.publish({true,true,4,.5f});runtime.on_local(f.apr);runtime.on_camera(f.service);
    assert(runtime.active());near(f.offset,{.5f,0,-4});assert(f.modes.size()==2); // every local object, no enemy
    assert(f.modes[0].first==f.pawn&&f.modes[1].first==f.other);
    near(f.origin,{10,20,30});near(f.length,std::sqrt(16.25f));
    f.rotate=true;f.hit=f.length/2;runtime.on_camera(f.service);near(f.offset,{.25f,0,-2});near(f.direction.x,-4/std::sqrt(16.25f));
    f.hit=NAN;f.f.put<uint8_t>(f.boe+24,3);f.now=1100;runtime.on_camera(f.service);
    f.now=1200;runtime.on_camera(f.service);near(f.offset,{.25f,0,-2});
    f.now=1300;runtime.on_camera(f.service);assert(!runtime.active());near(f.offset,{});assert(f.modes.back().second==third::Mode::First);
    f.f.put<uint8_t>(f.boe+24,1);f.now=1400;runtime.on_local(f.apr);runtime.on_camera(f.service);
    f.now=1600;runtime.on_camera(f.service);assert(runtime.active());
    int unchanged=0;runtime.animate(f.lqg,[&]{++unchanged;});assert(unchanged==1&&f.angle_writes==0);
    third::AngleConfig ac;ac.enabled=true;ac.pitch=5;ac.custom_pitch=17;ac.yaw=1;ac.offset=25;
    runtime.publish({true,true,4,.5f},ac);runtime.on_local(f.apr,.05f);runtime.on_command(f.system,f.command);runtime.on_frame(f.history,f.command);
    runtime.capture(f.flt,[]{});
    int calls=0;
    runtime.animate(f.lqg,[&]{++calls;float v=0;assert(f.f.rd(f.otz+16,&v,4));near(v,777);});
    float v=0;assert(f.f.rd(f.otz+16,&v,4));near(v,123);Vec3 e;assert(f.f.rd(f.hy+28,&e,12));near(e,{1,2,3});
    assert(f.f.rd(f.by+28,&e,12));near(e,{4,5,6});assert(calls==1&&f.restores==2&&f.angle_writes==1);
    try {runtime.animate(f.lqg,[]{throw std::runtime_error("test");});assert(false);}catch(const std::runtime_error&){}
    assert(f.f.rd(f.otz+16,&v,4));near(v,123);assert(f.restores==4);
    // Disabling while the callback is in flight drops the global publication,
    // but the scoped owner still restores the original state afterwards.
    runtime.animate(f.lqg,[&]{runtime.publish({});runtime.on_camera(f.service);});
    assert(f.f.rd(f.otz+16,&v,4));near(v,123);assert(!runtime.active()&&f.restores==6);
    runtime.publish({true,false,4,.5f},ac);runtime.on_camera(f.service);
    runtime.on_command(f.system,f.command);runtime.on_frame(f.history,f.command);runtime.capture(f.flt,[]{});
    // Foreign animation state executes the game without any scoped mutation.
    f.f.put<uint64_t>(f.lqg+120,0);runtime.animate(f.lqg,[&]{++calls;});assert(f.angle_writes==3&&calls==2);
    runtime.publish({});runtime.on_camera(f.service);assert(!runtime.active());near(f.offset,{});assert(f.modes.back().second==third::Mode::First);
    runtime.publish({true,false,4,0});runtime.on_camera(f.service);assert(runtime.active());
    f.f.put<uint16_t>(f.hp+16,0);runtime.on_camera(f.service);assert(!runtime.active());near(f.offset,{});assert(f.modes.back().second==third::Mode::First);
    // Destruction/reuse must not dispatch model functions through stale graphs.
    f.f.put<uint16_t>(f.hp+16,100);runtime.on_camera(f.service);const auto before=f.modes.size();
    f.f.put<uint64_t>(f.ziy+48,0);runtime.on_camera(f.service);assert(!runtime.active()&&f.modes.size()==before);
    // Malformed interface table never reaches an indirect call.
    Fixture bad;game::ThirdPersonRuntime guarded(bad.api());guarded.publish({true,false,4,0});guarded.on_local(bad.apr);
    uint64_t klass=0;assert(bad.f.rd(bad.pawn,&klass,8));bad.f.put<uint16_t>(klass+0x4a,65535);
    guarded.on_camera(bad.service);assert(!guarded.active()&&bad.modes.empty());
    // An unexpected display/logical transform alias cannot move Aim's eye.
    Fixture alias;game::ThirdPersonRuntime isolated(alias.api());isolated.publish({true,false,4,0});isolated.on_local(alias.apr);
    alias.f.put<uint64_t>(alias.service+24,alias.head);isolated.on_camera(alias.service);
    assert(!isolated.active()&&alias.modes.empty()&&alias.casts==0);
}
static void snapshot_guards() {
    auto prepare=[](Fixture& f,game::ThirdPersonRuntime& runtime) {
        third::AngleConfig ac;ac.enabled=true;ac.pitch=5;ac.custom_pitch=17;ac.yaw=1;ac.offset=25;
        runtime.publish({true,false,4,0},ac);runtime.on_local(f.apr,.05f);runtime.on_camera(f.service);
        runtime.on_command(f.system,f.command);runtime.on_frame(f.history,f.command);runtime.capture(f.flt,[]{});
    };
    {
        Fixture f;game::ThirdPersonRuntime runtime(f.api());prepare(f,runtime);
        runtime.animate(f.lqg,[&]{f.f.put<uint32_t>(f.pawn+16,0x05010002);});
        float v=0;assert(f.f.rd(f.otz+16,&v,4));near(v,777);assert(f.restores==0);
        runtime.animate(f.lqg,[]{});assert(f.angle_writes==1); // invalidated, old snapshot cannot be reused
    }
    {
        Fixture f;game::ThirdPersonRuntime runtime(f.api());prepare(f,runtime);
        runtime.animate(f.lqg,[&]{f.f.put<uint64_t>(f.head+16,0x600500);});
        float v=0;assert(f.f.rd(f.otz+16,&v,4));near(v,123);assert(f.restores==1); // only unchanged body restored
        f.f.put<uint64_t>(f.head+16,0x600200);runtime.capture(f.flt,[]{});runtime.animate(f.lqg,[]{});
        assert(f.angle_writes==1); // a transient reference replacement does not clear invalidation
    }
    {
        Fixture f;game::ThirdPersonRuntime runtime(f.api());prepare(f,runtime);
        f.f.put<uint8_t>(f.command+28,0);runtime.on_command(f.system,f.command);runtime.animate(f.lqg,[]{});
        assert(f.angle_writes==1); // existing snapshot retained, no camera-pose fallback
    }
    {
        Fixture f;game::ThirdPersonRuntime runtime(f.api());
        third::AngleConfig ac;ac.enabled=true;ac.pitch=5;ac.custom_pitch=17;ac.yaw=1;ac.offset=25;
        runtime.publish({true,false,4,0},ac);runtime.on_local(f.apr,.05f);runtime.on_camera(f.service);
        f.f.put<uint8_t>(f.command+28,0);runtime.on_command(f.system,f.command);runtime.capture(f.flt,[]{});runtime.animate(f.lqg,[]{});
        assert(f.angle_writes==0); // no prior publication means no animation override
    }
    {
        Fixture f;game::ThirdPersonRuntime runtime(f.api());prepare(f,runtime);
        third::AngleConfig ac;ac.enabled=true;ac.pitch=5;ac.custom_pitch=42;ac.yaw=0;
        runtime.publish({true,false,4,0},ac);runtime.animate(f.lqg,[]{});assert(f.angle_writes==0);
        f.wanted={42,0};runtime.capture(f.flt,[]{});runtime.animate(f.lqg,[]{});assert(f.angle_writes==1);
        // The config revision clears publication before the new capture.
    }
    {
        Fixture f;auto api=f.api();bool corrupt=true;
        api.get_local_rotation=[&](uintptr_t){return corrupt?game::ThirdQuaternion{NAN,0,0,1}:game::ThirdQuaternion{};};
        game::ThirdPersonRuntime runtime(api);prepare(f,runtime);runtime.animate(f.lqg,[]{});assert(f.angle_writes==0);
        corrupt=false;runtime.capture(f.flt,[]{});runtime.animate(f.lqg,[]{});assert(f.angle_writes==0);
    }
}
static void source_guards() {
    auto prepare=[](Fixture& f,game::ThirdPersonRuntime& r,third::AngleConfig ac) {
        r.publish({true,false,4,0},ac);r.on_local(f.apr,123.f);r.on_camera(f.service);
        r.on_command(f.system,f.command);
    };
    third::AngleConfig ac;ac.enabled=true;ac.pitch=5;ac.custom_pitch=17;ac.yaw=1;ac.offset=25;
    for(unsigned age:{250u,251u}) {
        Fixture f;game::ThirdPersonRuntime r(f.api());prepare(f,r,ac);f.now+=age;
        r.on_frame(f.history,f.command);
        r.capture(f.flt,[]{});r.animate(f.lqg,[]{});assert(f.angle_writes==(age==250?1u:0u));
    }
    for(int failure=0;failure<5;++failure) {
        Fixture f;game::ThirdPersonRuntime r(f.api());prepare(f,r,ac);
        if(failure==0)f.clock_available=false;
        if(failure==1)f.f.put<uint64_t>(f.frame+32,f.system);
        if(failure==2)f.f.put<float>(f.frame+24,0);
        if(failure==3)f.f.put<float>(f.frame+20,NAN);
        if(failure==4) {uint64_t k=0;assert(f.f.rd(f.limits,&k,8));f.f.put<uint64_t>(k+504,0x800210);}
        r.on_frame(f.history,f.command);
        unsigned calls=0;r.capture(f.flt,[&]{++calls;});r.animate(f.lqg,[]{});
        assert(calls==1&&f.angle_writes==0);
    }
    {
        Fixture f;ac.pitch=0;ac.yaw=3;ac.offset=0;ac.spin_speed=180;
        f.f.put<float>(f.frame+20,.25f);f.wanted={10,45};game::ThirdPersonRuntime r(f.api());prepare(f,r,ac);
        r.on_frame(f.history,f.command);
        r.capture(f.flt,[]{});r.animate(f.lqg,[]{});assert(f.angle_writes==1); // hhs time, not tick * 123
    }
    {
        Fixture f;ac.pitch=4;ac.yaw=0;ac.offset=0;
        third::AngleFrame frame;frame.current={10,0};frame.base_yaw=0;frame.minimum_pitch=-80;frame.maximum_pitch=80;
        frame.time_seconds=7.125;frame.tick_seconds=.05f;uint64_t id=0;assert(f.f.rd(f.pawn+16,&id,8));
        frame.seed=third::snapshot_seed(1,id,1);assert(third::snapshot_angles(ac,frame,f.wanted));
        game::ThirdPersonRuntime r(f.api());prepare(f,r,ac);r.on_frame(f.history,f.command);r.capture(f.flt,[]{});r.animate(f.lqg,[]{});
        assert(f.angle_writes==1);
    }
    {
        Fixture f;ac.pitch=0;ac.yaw=1;ac.offset=25;f.clock_available=false;
        game::ThirdPersonRuntime r(f.api());prepare(f,r,ac);
        // The exact history record becomes available inside the original call.
        r.capture(f.flt,[&]{f.clock_available=true;r.on_frame(f.history,f.command);});
        f.wanted={10,205};r.animate(f.lqg,[]{});assert(f.angle_writes==1);
    }
    {
        Fixture f;ac.pitch=5;ac.custom_pitch=17;ac.yaw=1;ac.offset=25;
        auto api=f.api();const auto getter=api.pitch_limit;const auto main_thread=std::this_thread::get_id();
        api.pitch_limit=[&](uintptr_t fn,uintptr_t object,uintptr_t mi) {assert(std::this_thread::get_id()==main_thread);return getter(fn,object,mi);};
        game::ThirdPersonRuntime r(api);prepare(f,r,ac);r.capture(f.flt,[]{});
        std::thread worker([&]{r.on_frame(f.history,f.command);});worker.join();
        r.animate(f.lqg,[]{});assert(f.angle_writes==0); // worker only hands off plain clock data
        r.capture(f.flt,[]{});r.animate(f.lqg,[]{});assert(f.angle_writes==1);
    }
}
static void independent_target() {
    for(unsigned trace_code:{2u,1u,0u}) {
        Fixture f;const auto local_pos=f.obj("dcx"),enemy_pos=f.obj("dcx"),enemy_hp=f.obj("efo"),enemy_display=f.obj("uca");
        f.f.put<Vec3>(local_pos+16,{0,0,0});f.f.put<Vec3>(enemy_pos+16,{1,0,10});f.f.put<uint16_t>(enemy_hp+16,100);
        uint64_t k=0;assert(f.f.rd(f.pawn,&k,8));
        f.pawn=f.f.net_object(k,5,1,1,{f.hp,f.boe,f.ziy,local_pos});
        f.enemy=f.f.net_object(k,6,1,3,{enemy_hp,enemy_display,enemy_pos});
        f.f.put<uint32_t>(f.pawn+16,0x05010001);f.f.put<uint32_t>(f.enemy+16,0x06010003);
        f.f.put<uint64_t>(f.apr+24,f.pawn);f.f.put<uint64_t>(f.flt+24,f.pawn);
        f.f.put<uint64_t>(f.gkb+16,f.f.array_of({f.pawn,f.enemy}));f.f.put<int32_t>(f.gkb+24,2);
        auto actor=[&](uint8_t owner,uint8_t team) {
            const auto a=f.obj("kvu"),l=f.obj("lcn"),list=f.obj("List");
            f.f.put<uint8_t>(a+0x13,owner);f.f.put<uint8_t>(l+16,team);
            f.f.put<uint64_t>(a+40,list);f.f.put<uint64_t>(list+16,f.f.array_of({l}));f.f.put<int32_t>(list+24,1);return a;
        };
        const auto snapshot=f.obj("wst"),zit=f.obj("zit"),foc=f.obj("foc"),ring=f.obj("cwk");
        f.f.put<uint32_t>(snapshot+24,10);f.f.put<uint64_t>(snapshot+40,zit);
        f.f.put<uint64_t>(zit+16,f.f.array_of({actor(5,1),actor(6,2)}));f.f.put<int32_t>(zit+24,2);
        f.f.put<uint64_t>(ring+24,f.f.array_of({snapshot}));f.f.put<uint64_t>(foc+16,ring);f.f.put<uint64_t>(f.world+48,foc);
        const auto animator=f.obj("Animator"),bone=f.obj("Transform"),weapon=f.obj("ewd");
        f.f.put<uint64_t>(enemy_display+40,animator);f.f.put<uint64_t>(f.boe+128,weapon);
        const auto gun_class=f.f.alloc(0x400),gun=f.f.object(gun_class,0x100),mi=f.f.alloc(16);
        f.f.put<uint64_t>(weapon+96,gun);f.f.put<uint64_t>(gun_class+760,0x800400);f.f.put<uint64_t>(gun_class+768,mi);
        auto api=f.api();const auto getter=api.pitch_limit;api.distance_getter=0x800400;
        api.pitch_limit=[&](uintptr_t fn,uintptr_t object,uintptr_t method) {return fn==0x800400?1000.f:getter(fn,object,method);};
        api.position=[&](uintptr_t tf,Vec3& p) {if(tf==f.head)p={0,1.6f,0};else if(tf==bone)p={1,1.6f,10};else return false;return true;};
        api.get_rotation=[](uintptr_t){return game::ThirdQuaternion{};};
        api.bone_transform=[&](uintptr_t a,int index) {assert(a==animator&&index==10);return bone;};
        api.now_ns=[] {return uint64_t(1000000000);};unsigned traced=0;
        api.trace_head=[&](Vec3,Vec3,uintptr_t target,float range) {assert(target==f.enemy&&range==1000);++traced;return trace_code;};
        third::AngleConfig ac;ac.enabled=true;ac.yaw=1;ac.base=1;
        f.wanted={10,trace_code==2?float(180+std::atan2(1.,10.)*57.29577951308232):180};
        game::ThirdPersonRuntime r(api);r.publish({true,false,4,0},ac);r.on_local(f.apr);r.on_camera(f.service);
        r.on_command(f.system,f.command);r.on_frame(f.history,f.command);r.capture(f.flt,[]{});r.animate(f.lqg,[]{});
        assert(traced==1&&f.angle_writes==1); // independent of Aim settings/feedback
    }
}
static void late_command_fields() {
    Fixture f;auto api=f.api();unsigned observed=0,prepared=0;
    api.observe_command=[&](uintptr_t command,uintptr_t pawn){assert(command==f.command&&pawn==f.pawn);++observed;};
    api.prepare_angles=[&](const third::AngleIdentity&,uintptr_t command,uintptr_t history,uint32_t tick,third::Angles angles,uint64_t){
        assert(command==f.command&&history==f.history&&tick==20);near(angles.yaw,180);++prepared;return true;};
    third::AngleConfig ac;ac.enabled=true;ac.yaw=1;
    game::ThirdPersonRuntime r(api);r.publish({true,false,4,0},ac);r.on_local(f.apr);
    f.f.put<uint8_t>(f.command+28,0);f.f.put<uint32_t>(f.command+16,0);
    r.on_command(f.system,f.command);r.capture(f.flt,[]{});
    f.f.put<uint8_t>(f.command+28,1);f.f.put<uint32_t>(f.command+16,20);f.f.put<third::Angles>(f.command+32,{10,0});
    r.on_frame(f.history,f.command);assert(observed==1&&prepared==1);
}
static void replay_pose_guard() {
    Fixture f;game::ThirdPersonRuntime r(f.api());r.on_local(f.apr);
    uint8_t before[32];assert(f.f.rd(f.otz+16,before,32));unsigned calls=0;
    assert(r.preserve_pose(f.flt,[&]{++calls;f.f.put<float>(f.otz+16,999);f.f.put<Vec3>(f.hy+28,{90,90,90});}));
    uint8_t after[32];assert(f.f.rd(f.otz+16,after,32));assert(!std::memcmp(before,after,32));
    Vec3 e;assert(f.f.rd(f.hy+28,&e,12));near(e,{1,2,3});assert(calls==1);
    try{r.preserve_pose(f.flt,[&]{++calls;f.f.put<float>(f.otz+16,999);throw std::runtime_error("test");});assert(false);}catch(const std::runtime_error&){}
    assert(f.f.rd(f.otz+16,after,32));assert(!std::memcmp(before,after,32));
    f.f.put<uint64_t>(f.flt+80,0);assert(!r.preserve_pose(f.flt,[&]{++calls;}));assert(calls==2);
}
static void inherited_camera_cleanup() {
    Fixture f;game::ThirdPersonRuntime runtime(f.api());runtime.on_local(f.apr);
    runtime.publish({false,false,4,0});runtime.on_camera(f.service);
    assert(!f.modes.empty());for(const auto& mode:f.modes)assert(mode.second==third::Mode::First);
    const auto n=f.modes.size();runtime.on_camera(f.service);assert(f.modes.size()==n);
}
int main() {controller_tests();runtime_tests();snapshot_guards();source_guards();independent_target();replay_pose_guard();late_command_fields();inherited_camera_cleanup();std::puts("third person: camera, exact command clock, limits TTL, independent targets and scoped restoration passed");}
