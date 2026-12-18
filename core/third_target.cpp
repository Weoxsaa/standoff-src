
// ================================================================================
// TG Links: bot=t.me/imguisource_bot main=t.me/ImGui_Source_FIXNEY extra=t.me/il2cpp_src
// ================================================================================

#include "third_target.h"
#include <algorithm>
#include <bit>
#include <cmath>

namespace third {
namespace {
bool finite(esp::Vec3 v) {return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
}
bool rank_head(esp::Vec3 eye,esp::Vec3 forward,esp::Vec3 local,esp::Vec3 position,esp::Vec3 head,TargetRank& out) {
    if(!finite(eye)||!finite(forward)||!finite(local)||!finite(position)||!finite(head))return false;
    float dx=head.x-eye.x,dy=head.y-eye.y,dz=head.z-eye.z;
    const float length_squared=std::fma(dz,dz,std::fma(dx,dx,dy*dy));
    if(!std::isfinite(length_squared)||length_squared<=.000001f)return false;
    const float inverse=1.f/std::sqrt(length_squared);
    const float dot=std::fma(forward.z,dz*inverse,std::fma(forward.x,dx*inverse,(dy*inverse)*forward.y));
    const float cone=std::acos(std::clamp(dot,-1.f,1.f))*std::bit_cast<float>(uint32_t(0x42652ee1));
    dx=position.x-local.x;dy=position.y-local.y;dz=position.z-local.z;
    const float distance=std::fma(dz,dz,std::fma(dx,dx,dy*dy));
    if(!std::isfinite(cone)||!std::isfinite(distance))return false;
    out.point=head;out.distance_squared=distance;out.cone=cone;return true;
}
bool target_less(const TargetRank& a,const TargetRank& b) {
    if(a.distance_squared!=b.distance_squared)return a.distance_squared<b.distance_squared;
    if(a.cone!=b.cone)return a.cone<b.cone;
    return a.id<b.id; // point index is always 0 in this profile.
}
bool target_yaw(esp::Vec3 eye,esp::Vec3 head,float& yaw) {
    const float dx=head.x-eye.x,dz=head.z-eye.z;
    if(!std::isfinite(dx)||!std::isfinite(dz)||std::hypot(double(dx),double(dz))<=.0001)return false;
    yaw=float(std::atan2(double(dx),double(dz))*57.29577951308232);return std::isfinite(yaw);
}
} // namespace third
