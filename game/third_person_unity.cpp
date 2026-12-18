
// ================================================================================
// Source code from @imguisource_bot
// Primary: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Secondary: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#include "third_person_runtime.h"
#include "third_person_native.h"
#include "unity_api.h"
#include "build_config.h"
#include "platform/log.h"
#include <chrono>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <sys/uio.h>
#include <unistd.h>

namespace game {
ThirdApi make_unity_third_api(uintptr_t base,UnityApi& unity) {
    using Offset=void (*)(void*,esp::Vec3,const void*);
    using Mode=void (*)(void*,uint8_t,const void*);
    using GetRotation=void (*)(void*,ThirdQuaternion*,const void*);
    using SetRotation=void (*)(void*,const ThirdQuaternion*,const void*);
    struct Angles { float pitch,yaw; };
    using SetAngles=void (*)(void*,Angles,const void*);
    using Apply=void (*)(void*,const void*);
    const auto compose=reinterpret_cast<third_native::Compose>(base+build::kValueTransform_Compose);
    const auto cast=reinterpret_cast<third_native::Cast>(base+build::kPhysics_SphereCast);
    const auto offset=reinterpret_cast<Offset>(base+build::kNtp_SetOffset);
    const auto get_rotation=reinterpret_cast<GetRotation>(base+build::kTransform_get_localRotation_Injected);
    const auto set_rotation=reinterpret_cast<SetRotation>(base+build::kTransform_set_localRotation_Injected);
    const auto angles=reinterpret_cast<SetAngles>(base+build::kFlt_SetAngles);
    const auto apply=reinterpret_cast<Apply>(base+build::kFlt_ApplyAngles);
    ThirdApi a;
    a.image_begin=base; a.image_end=base+build::kImageExtent;
    a.log=[](const char* message) { LOGI("%s",message); };
    a.read=platform::read_bytes;
    a.write=[](uintptr_t p,const void* data,size_t n) {
        iovec local{const_cast<void*>(data),n},remote{reinterpret_cast<void*>(p),n};
        return process_vm_writev(getpid(),&local,1,&remote,1,0)==static_cast<ssize_t>(n);
    };
    a.now=[] { return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count()); };
    a.main_camera=[&unity] { return unity.main_camera_managed(); };
    a.compose=[compose](ThirdValueTransform parent,ThirdValueTransform child) { return third_native::compose(compose,parent,child); };
    a.sphere_cast=[cast](esp::Vec3 origin,esp::Vec3 direction,float length) {
        return third_native::sphere_cast(cast,origin,direction,length);
    };
    a.set_offset=[offset](uintptr_t service,esp::Vec3 v) {
        esp::Vec3 old;
        if (!platform::read_bytes(service+56,&old,sizeof old)) return;
        if (std::fabs(old.x-v.x)<=.0001f&&std::fabs(old.y-v.y)<=.0001f&&std::fabs(old.z-v.z)<=.0001f) return;
        offset(reinterpret_cast<void*>(service),v,nullptr);
    };
    a.invoke_mode=[](uintptr_t fn,uintptr_t object,third::Mode value,uintptr_t mi) {
        reinterpret_cast<Mode>(fn)(reinterpret_cast<void*>(object),static_cast<uint8_t>(value),reinterpret_cast<void*>(mi));
    };
    a.get_local_rotation=[get_rotation](uintptr_t native) { ThirdQuaternion q; get_rotation(reinterpret_cast<void*>(native),&q,nullptr); return q; };
    a.set_local_rotation=[set_rotation](uintptr_t native,ThirdQuaternion q) { set_rotation(reinterpret_cast<void*>(native),&q,nullptr); };
    a.set_angles=[angles](uintptr_t flt,float pitch,float yaw) { angles(reinterpret_cast<void*>(flt),{pitch,yaw},nullptr); };
    a.apply_angles=[apply](uintptr_t flt) { apply(reinterpret_cast<void*>(flt),nullptr); };
    const auto frame=reinterpret_cast<third_native::FindFrame>(base+build::kThirdFindFrame);
    a.command_frame=[frame](uintptr_t history,uint32_t tick) {return third_native::find_frame(frame,history,tick);};
    a.minimum_pitch_getter=base+build::kThirdMinimumPitch;a.maximum_pitch_getter=base+build::kThirdMaximumPitch;
    a.distance_getter=base+build::kThirdGunDistance;
    a.pitch_limit=[](uintptr_t function,uintptr_t object,uintptr_t mi) {
        return third_native::float_getter(function,object,mi);
    };
    a.position=[&unity](uintptr_t transform,esp::Vec3& p) {return unity.transform_position(transform,p);};
    const auto world_rotation=reinterpret_cast<GetRotation>(base+build::kTransform_get_rotation_Injected);
    a.get_rotation=[world_rotation](uintptr_t native) {ThirdQuaternion q;world_rotation(reinterpret_cast<void*>(native),&q,nullptr);return q;};
    using Bone=void* (*)(void*,int,const void*);
    const auto bone=reinterpret_cast<Bone>(base+build::kAnimator_GetBoneTransform);
    a.bone_transform=[bone](uintptr_t animator,int index) {return reinterpret_cast<uintptr_t>(bone(reinterpret_cast<void*>(animator),index,nullptr));};
    a.now_ns=[] {return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());};
    using Instance=int32_t (*)(void*,const void*);
    const auto ray=reinterpret_cast<third_native::Ray>(base+build::kThirdRaycast);
    const auto instance=reinterpret_cast<Instance>(base+build::kObject_GetInstanceID);
    a.trace_head=[ray,instance](esp::Vec3 origin,esp::Vec3 point,uintptr_t target,float range)->unsigned {
        const esp::Vec3 delta{point.x-origin.x,point.y-origin.y,point.z-origin.z};
        const float length=std::sqrt(delta.x*delta.x+delta.y*delta.y+delta.z*delta.z);
        if(!std::isfinite(length)||length<=.001f)return 0;
        third_native::Hit hit{};
        if(!third_native::direct_ray(ray,origin,{delta.x/length,delta.y/length,delta.z/length},std::min(length+.05f,range),hit))return 1;
        if(!hit.collider||!std::isfinite(hit.distance)||hit.distance<0||!std::isfinite(hit.point.x)
            ||!std::isfinite(hit.point.y)||!std::isfinite(hit.point.z))return 0;
        net::NetReader memory(platform::read_bytes);net::NetObject pawn;
        if(!memory.net_object(target,pawn))return 0;
        const auto display=pawn.find("uca");uintptr_t array=0;uint64_t count=0;
        if(!display||!memory.read_ptr(display->obj+24,array)||!memory.read_u64(array+24,count)||count>64)return 0;
        for(uint64_t i=0;i<count;++i) {
            uintptr_t record=0,collider=0;int32_t bone_id=-1;
            if(!memory.read_ptr(array+32+8*i,record)||!memory.read_i32(record+32,bone_id)
                ||!memory.read_ptr(record+40,collider))continue;
            if(instance(reinterpret_cast<void*>(collider),nullptr)!=hit.collider)continue;
            return (bone_id==10||bone_id==21||bone_id==22||bone_id==23)?2:1;
        }
        // The original's historical/unmapped-collider fallback needs a complete
        // trace context. Do not claim a wall hit is a valid Head hit without it.
        return 0;
    };
    return a;
}
} // namespace game
