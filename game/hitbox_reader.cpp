
// ================================================================================
// Source archive verified by @imguisource_bot
// Channels:
// - ImGui Source (t.me/ImGui_Source_FIXNEY)
// - shit src 🧨 (t.me/il2cpp_src)
// ================================================================================

#include "hitbox_reader.h"
#include "build_config.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace game::hitbox {
namespace {
constexpr uint32_t max_colliders=64;
constexpr float epsilon=0.005f;
bool finite(esp::Vec3 p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z)
        && std::fabs(p.x)<=1000000 && std::fabs(p.y)<=1000000 && std::fabs(p.z)<=1000000;
}
bool bounds_valid(const Bounds& b) {
    return finite(b.center) && finite(b.extents)
        && b.extents.x>0 && b.extents.y>0 && b.extents.z>0
        && b.extents.x<=128 && b.extents.y<=128 && b.extents.z<=128;
}
bool in_bounds(const Bounds& b, esp::Vec3 p) {
    return finite(p) && std::fabs(p.x-b.center.x)<=b.extents.x+epsilon
        && std::fabs(p.y-b.center.y)<=b.extents.y+epsilon
        && std::fabs(p.z-b.center.z)<=b.extents.z+epsilon;
}
bool near(esp::Vec3 a, esp::Vec3 b) {
    const float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;
    return x*x+y*y+z*z<=epsilon*epsilon;
}
bool supported_collider(const net::NetReader& memory, uintptr_t object) {
    std::string name;
    return memory.class_name(object,name) && (name=="BoxCollider" || name=="SphereCollider" || name=="CapsuleCollider");
}
}

uint8_t bone_group(int bone) {
    static constexpr uint8_t groups[]={2,8,8,8,8,8,8,2,2,1,1,4,4,4,4,4,4,4,4,8,8,1,1,1};
    if (bone>=0 && bone<int(std::size(groups))) return groups[bone];
    if (bone>=24 && bone<54) return Arms;
    return bone==54 ? Torso : 0;
}

uint8_t mode_groups(int mode) {
    // The port maps the menu's four choices onto Nuar's actual hit groups.
    // Torso includes pelvis/spine; "Body" excludes the head, "Nearest" allows all.
    switch(mode) {
        case 0: return Head;
        case 1: return Torso;
        case 2: return Torso|Arms|Legs;
        case 3: return Head|Torso|Arms|Legs;
        default: return 0;
    }
}

bool current(const net::NetReader& memory, const net::NetObject& object, const Reference& ref) {
    const auto* owner=object.find(ref.mannequin ? "cxj" : "uca");
    uintptr_t array=0,record=0,collider=0,native=0;
    uint64_t count=0;
    int32_t bone=-1;
    std::string name;
    return owner && owner->obj==ref.owner && ref.slot<max_colliders && bone_group(ref.bone)
        && memory.read_ptr(ref.owner+(ref.mannequin ? build::kRvj_HitboxArray : build::kZiy_HitboxArray),array) && array==ref.array
        && memory.read_u64(array+0x18,count) && count>ref.slot && count<=max_colliders
        && memory.read_ptr(array+0x20+8*ref.slot,record) && record==ref.record
        && memory.class_name(record,name) && name=="HitBoxCollider"
        && memory.read_i32(record+build::kHitbox_Bone,bone) && bone==ref.bone
        && memory.read_ptr(record+build::kHitbox_Collider,collider) && collider==ref.collider
        && supported_collider(memory,collider)
        && memory.read_ptr(collider+build::kUnityObject_CachedPtr,native) && native==ref.native;
}

bool collect(const net::NetReader& memory, const net::NetObject& object, const Api& api, int mode,
             std::vector<Reference>& output) {
    if (!api.array || !api.enabled || !mode_groups(mode)) return false;
    const auto* owner=object.find("cxj");
    const bool mannequin=owner!=nullptr;
    if (!owner) owner=object.find("uca");
    if (!owner) return false;
    if (!mannequin) {
        uintptr_t game_object=0,native=0;
        if (!memory.read_ptr(owner->obj+build::kZiy_GameObject,game_object)
            || !memory.read_ptr(game_object+build::kUnityObject_CachedPtr,native)) return false;
    }
    const uintptr_t array=api.array(owner->obj,mannequin);
    uintptr_t stored=0;
    uint64_t count=0;
    std::array<uintptr_t,max_colliders> records{};
    if (!memory.read_ptr(owner->obj+(mannequin ? build::kRvj_HitboxArray : build::kZiy_HitboxArray),stored)
        || stored!=array || !memory.read_u64(array+0x18,count) || count>max_colliders
        || (count && !memory.read_bytes(array+0x20,records.data(),size_t(count)*sizeof(uintptr_t)))) return false;
    std::vector<Reference> next;
    for (uint32_t slot=0;slot<count;++slot) {
        const auto record=records[slot];
        if (!record) continue;
        std::string name;
        Reference ref{owner->obj,array,record,0,0,slot,-1,mannequin};
        if (!memory.class_name(record,name) || name!="HitBoxCollider"
            || !memory.read_i32(record+build::kHitbox_Bone,ref.bone)) return false;
        if (!(bone_group(ref.bone)&mode_groups(mode))) continue;
        if (!memory.read_ptr(record+build::kHitbox_Collider,ref.collider)
            || !supported_collider(memory,ref.collider)
            || !memory.read_ptr(ref.collider+build::kUnityObject_CachedPtr,ref.native)) continue;
        if (current(memory,object,ref) && api.enabled(ref.native) && current(memory,object,ref)) next.push_back(ref);
    }
    uintptr_t after=0; uint64_t after_count=0;
    if (!memory.read_ptr(owner->obj+(mannequin ? build::kRvj_HitboxArray : build::kZiy_HitboxArray),after)
        || after!=array || !memory.read_u64(array+0x18,after_count) || after_count!=count) return false;
    output=std::move(next);
    return true;
}

bool choose_point(const net::NetReader& memory, const net::NetObject& object, const Api& api, const Reference& ref,
                  esp::Vec3 eye, esp::Vec3 forward, bool center_only, esp::Vec3& output) {
    if (!api.enabled || !api.bounds || !api.closest || !current(memory,object,ref) || !api.enabled(ref.native)) return false;
    Bounds bounds;
    if (!api.bounds(ref.native,bounds) || !bounds_valid(bounds)) return false;
    esp::Vec3 query=bounds.center;
    if (!center_only) {
        const float norm=forward.x*forward.x+forward.y*forward.y+forward.z*forward.z;
        if (!finite(eye) || !finite(forward) || std::fabs(norm-1)>0.001f) return false;
        const float depth=(query.x-eye.x)*forward.x+(query.y-eye.y)*forward.y+(query.z-eye.z)*forward.z;
        // A collider behind the eye remains selectable in the 360 degree mode.
        query={eye.x+forward.x*depth,eye.y+forward.y*depth,eye.z+forward.z*depth};
    }
    esp::Vec3 point,inside;
    if (!finite(query) || !api.closest(ref.native,query,point) || !in_bounds(bounds,point)
        || (center_only && !near(point,bounds.center))
        || !api.closest(ref.native,point,inside) || !finite(inside) || !near(point,inside)
        || !current(memory,object,ref) || !api.enabled(ref.native)) return false;
    output=point;
    return true;
}

bool contains_point(const net::NetReader& memory, const net::NetObject& object, const Api& api,
                    const Reference& ref, esp::Vec3 point) {
    if (!finite(point) || !api.enabled || !api.bounds || !api.closest || !current(memory,object,ref)
        || !api.enabled(ref.native)) return false;
    Bounds bounds; esp::Vec3 inside;
    return api.bounds(ref.native,bounds) && bounds_valid(bounds) && in_bounds(bounds,point)
        && api.closest(ref.native,point,inside) && finite(inside) && near(inside,point)
        && current(memory,object,ref) && api.enabled(ref.native);
}

bool sample_points(const net::NetReader& memory,const net::NetObject& object,const Api& api,const Reference& ref,
                   esp::Vec3 eye,esp::Vec3 forward,bool center_only,float coverage,std::vector<esp::Vec3>& output) {
    if (!std::isfinite(coverage) || coverage<0 || coverage>100) return false;
    if (coverage==0) {
        esp::Vec3 point;
        if (!choose_point(memory,object,api,ref,eye,forward,center_only,point)) return false;
        output={point}; return true;
    }
    if (!api.shape || !api.bounds || !api.enabled || !current(memory,object,ref) || !api.enabled(ref.native)) return false;
    aim::geometry::Shape shape;
    Bounds bounds;
    if (!api.shape(ref,shape) || !api.bounds(ref.native,bounds) || !bounds_valid(bounds)
        || !aim::geometry::matches_bounds(shape,bounds.center,bounds.extents)) return false;
    aim::geometry::Points generated;
    std::vector<esp::Vec3> next;
    const float fraction=std::clamp(coverage,1.f,100.f)*0.01f;
    const auto append=[&](size_t count) {
        for(size_t i=0;i<count && next.size()<31;++i) {
            const auto point=generated[i];
            if (!in_bounds(bounds,point)) continue;
            const bool duplicate=std::any_of(next.begin(),next.end(),[&](esp::Vec3 p) {
                const float x=p.x-point.x,y=p.y-point.y,z=p.z-point.z;
                return (y*y+x*x)+z*z<0.00000001f;
            });
            if (!duplicate) next.push_back(point);
        }
    };
    append(aim::geometry::static_points(shape,fraction,generated));
    append(aim::geometry::view_points(shape,eye,fraction,generated));
    if (next.empty() || !current(memory,object,ref) || !api.enabled(ref.native)) return false;
    output=std::move(next); return true;
}

bool refresh_point(const net::NetReader& memory,const net::NetObject& object,const Api& api,const Reference& ref,
                   uint32_t point_id,esp::Vec3 eye,esp::Vec3 forward,bool center_only,float coverage,esp::Vec3& output) {
    if (ref.slot>=max_colliders || !point_id || (point_id-1)/32!=ref.slot) return false;
    const uint32_t index=(point_id-1)%32;
    std::vector<esp::Vec3> samples;
    if (!sample_points(memory,object,api,ref,eye,forward,center_only,coverage,samples)
        || index>=samples.size() || !contains_point(memory,object,api,ref,samples[index])) return false;
    output=samples[index];
    return true;
}

}  // namespace game::hitbox
