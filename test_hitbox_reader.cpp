
// ================================================================================
// Do not re-upload without credits:
// Bot: @imguisource_bot
// ImGui Source: @ImGui_Source_FIXNEY
// shit src 🧨: @il2cpp_src
// ================================================================================

#include "game/hitbox_reader.h"
#include "fake_mem.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

int main() {
    using namespace game;
    using namespace game::hitbox;
    assert(bone_group(0)==Torso && bone_group(7)==Torso && bone_group(54)==Torso);
    assert(bone_group(9)==Head && bone_group(10)==Head && bone_group(23)==Head);
    assert(bone_group(11)==Arms && bone_group(24)==Arms && bone_group(53)==Arms);
    assert(bone_group(1)==Legs && bone_group(20)==Legs && !bone_group(-1) && !bone_group(55));
    assert(mode_groups(0)==Head && mode_groups(1)==Torso && mode_groups(2)==14 && mode_groups(3)==15);
    assert(!mode_groups(-1) && !mode_groups(4));
    Fake memory;
    const auto owner=memory.object(memory.klass("uca"),0x60);
    const auto go=memory.object(memory.klass("GameObject"),0x20);
    memory.put<uintptr_t>(go+0x10,memory.alloc(0x20));
    memory.put<uintptr_t>(owner+0x10,go);
    auto make_record=[&](int bone,const char* collider_class) {
        const auto record=memory.object(memory.klass("HitBoxCollider"),0x40);
        const auto collider=memory.object(memory.klass(collider_class),0x20);
        memory.put<int32_t>(record+0x20,bone);
        memory.put<uintptr_t>(record+0x28,collider);
        memory.put<uintptr_t>(collider+0x10,memory.alloc(0x40));
        return record;
    };
    const auto head=make_record(10,"BoxCollider"), torso=make_record(8,"CapsuleCollider"), leg=make_record(1,"SphereCollider");
    const auto finger=make_record(30,"BoxCollider"), unsupported=make_record(10,"MeshCollider");
    const auto array=memory.array_of({head,0,torso,leg,finger,unsupported});
    memory.put<uintptr_t>(owner+0x18,array);
    net::NetObject object; object.comps.push_back({owner,"uca"});
    net::NetReader reader([&](uintptr_t address,void* out,size_t count) { return memory.rd(address,out,count); });
    bool enabled=true,corrupt_bounds=false,corrupt_point=false,change_during_call=false;
    Bounds geometry{{1,2,10},{0.5f,0.5f,0.5f}};
    Api api{
        [&](uintptr_t actual,bool mannequin) { assert(actual==owner && !mannequin); return array; },
        [&](uintptr_t) { return enabled; },
        [&](uintptr_t,Bounds& out) { out=geometry; if(corrupt_bounds) out.extents.x=NAN; return true; },
        [&](uintptr_t,const esp::Vec3& query,esp::Vec3& out) {
            // Host AABB fixture only. Production delegates this to Unity.
            out={std::clamp(query.x,geometry.center.x-geometry.extents.x,geometry.center.x+geometry.extents.x),
                 std::clamp(query.y,geometry.center.y-geometry.extents.y,geometry.center.y+geometry.extents.y),
                 std::clamp(query.z,geometry.center.z-geometry.extents.z,geometry.center.z+geometry.extents.z)};
            if(corrupt_point) out.x=INFINITY;
            if(change_during_call) memory.put<uintptr_t>(owner+0x18,0);
            return true;
        }
    };
    std::vector<Reference> refs;
    assert(collect(reader,object,api,0,refs) && refs.size()==1 && refs[0].record==head);
    const auto ref=refs[0];
    esp::Vec3 point{77,88,99};
    assert(choose_point(reader,object,api,ref,{0,0,0},{0,0,1},true,point));
    assert(point.x==1 && point.y==2 && point.z==10);
    assert(choose_point(reader,object,api,ref,{0,0,0},{0,0,1},false,point));
    assert(point.x==0.5f && point.y==1.5f && point.z==10);
    assert(contains_point(reader,object,api,ref,point));
    geometry.center.x+=2; // The armed point is stale when the collider moves.
    assert(!contains_point(reader,object,api,ref,point));
    esp::Vec3 refreshed{77,88,99};
    assert(refresh_point(reader,object,api,ref,ref.slot*32+1,{},{0,0,1},false,0,refreshed));
    assert(refreshed.x==2.5f && contains_point(reader,object,api,ref,refreshed));
    for (uint32_t wrong : {0u,ref.slot*32+2,(ref.slot+1)*32+1}) {
        refreshed={77,88,99};
        assert(!refresh_point(reader,object,api,ref,wrong,{},{0,0,1},false,0,refreshed));
        assert(refreshed.x==77 && refreshed.y==88 && refreshed.z==99);
    }
    geometry.center.x-=2;
    for (const esp::Vec3 center : {esp::Vec3{10,2,0},esp::Vec3{1,2,-10}}) {
        // Side/rear colliders remain available before the controller applies
        // Screen or 360 filtering; they must not inherit a forward-only gate.
        const auto previous=geometry;
        geometry.center=center;
        esp::Vec3 side_or_rear;
        assert(refresh_point(reader,object,api,ref,ref.slot*32+1,{},{0,0,1},false,0,side_or_rear));
        assert(contains_point(reader,object,api,ref,side_or_rear));
        geometry=previous;
    }
    assert(collect(reader,object,api,1,refs) && refs.size()==1 && refs[0].record==torso);
    assert(collect(reader,object,api,2,refs) && refs.size()==3);
    assert(collect(reader,object,api,3,refs) && refs.size()==4);
    enabled=false;
    assert(collect(reader,object,api,0,refs) && refs.empty());
    assert(!choose_point(reader,object,api,ref,{},{0,0,1},true,point));
    enabled=true;
    for(int failure=0;failure<4;++failure) {
        corrupt_bounds=failure==0; corrupt_point=failure==1;
        const auto native=ref.native;
        if(failure==2) memory.put<uintptr_t>(ref.collider+0x10,0);
        if(failure==3) memory.put<int32_t>(ref.record+0x20,8);
        point={77,88,99};
        assert(!choose_point(reader,object,api,ref,{},{0,0,1},true,point));
        assert(point.x==77 && point.y==88 && point.z==99);
        memory.put<uintptr_t>(ref.collider+0x10,native);
        memory.put<int32_t>(ref.record+0x20,10);
    }
    corrupt_bounds=corrupt_point=false;
    {
        api.shape=[&](const Reference&,aim::geometry::Shape& output) {
            return aim::geometry::make_box(geometry.center,{}, {1,1,1},
                {geometry.extents.x*2,geometry.extents.y*2,geometry.extents.z*2},output);
        };
        std::vector<esp::Vec3> samples,center_on;
        assert(sample_points(reader,object,api,ref,{},{0,0,1},false,0,samples) && samples.size()==1);
        assert(sample_points(reader,object,api,ref,{},{0,0,1},false,100,samples));
        assert(samples.size()>15 && samples.size()<=31);
        for(const auto& sample:samples) assert(contains_point(reader,object,api,ref,sample));
        for(size_t i=0;i<samples.size();++i) {
            esp::Vec3 refreshed;
            assert(refresh_point(reader,object,api,ref,ref.slot*32+uint32_t(i)+1,{},{0,0,1},false,100,refreshed));
            assert(refreshed.x==samples[i].x && refreshed.y==samples[i].y && refreshed.z==samples[i].z);
        }
        assert(sample_points(reader,object,api,ref,{},{0,0,1},true,100,center_on));
        assert(samples.size()==center_on.size());
        for(size_t i=0;i<samples.size();++i) {
            assert(samples[i].x==center_on[i].x && samples[i].y==center_on[i].y && samples[i].z==center_on[i].z);
            for(size_t j=0;j<i;++j) {
                const float x=samples[i].x-samples[j].x,y=samples[i].y-samples[j].y,z=samples[i].z-samples[j].z;
                assert(x*x+y*y+z*z>=0.00000001f);
            }
        }
        for(float invalid:{-1.f,101.f,NAN,INFINITY}) {
            assert(!sample_points(reader,object,api,ref,{},{0,0,1},false,invalid,samples));
            assert(samples.size()==center_on.size());
        }
        const auto shape_api=api.shape;
        api.shape={};
        assert(!sample_points(reader,object,api,ref,{},{0,0,1},false,80,samples));
        assert(sample_points(reader,object,api,ref,{},{0,0,1},true,0,samples) && samples.size()==1);
        api.shape=[&](const Reference& input,aim::geometry::Shape& output) {
            if (!shape_api(input,output)) return false;
            output.center.x+=1; return true;
        };
        assert(!sample_points(reader,object,api,ref,{},{0,0,1},false,80,samples) && samples.size()==1);
        api.shape=[&](const Reference& input,aim::geometry::Shape& output) {
            if (!shape_api(input,output)) return false;
            memory.put<uintptr_t>(owner+0x18,0); return true;
        };
        assert(!sample_points(reader,object,api,ref,{},{0,0,1},false,80,samples) && samples.size()==1);
        memory.put<uintptr_t>(owner+0x18,array);
        api.shape=shape_api;
    }
    point={77,88,99};
    assert(!choose_point(reader,object,api,ref,{},{0,0,2},false,point));
    change_during_call=true;
    assert(!choose_point(reader,object,api,ref,{},{0,0,1},true,point));
    assert(point.x==77);
    change_during_call=false;
    memory.put<uintptr_t>(owner+0x18,array);
    memory.put<uint64_t>(array+0x18,1000000);
    refs={ref};
    assert(!collect(reader,object,api,0,refs) && refs.size()==1 && refs[0]==ref);
    memory.put<uint64_t>(array+0x18,6);
    const auto wrong_owner=memory.object(memory.klass("uca"),0x60);
    object.comps[0].obj=wrong_owner;
    assert(!current(reader,object,ref));
    object.comps[0].obj=owner;
    // Training wraps the same contract with its distinct rvj array getter.
    const auto mannequin=memory.object(memory.klass("cxj"),0x70);
    memory.put<uintptr_t>(mannequin+0x50,array);
    object.comps={{mannequin,"cxj"}};
    api.array=[&](uintptr_t actual,bool training) { assert(actual==mannequin && training); return array; };
    assert(collect(reader,object,api,0,refs) && refs.size()==1 && refs[0].mannequin);
    assert(choose_point(reader,object,api,refs[0],{},{0,0,1},true,point));
    std::puts("hitbox reader tests passed (groups, real layouts, transactional reads, geometry callbacks, stale references and training wrapper)");
}
