
// ================================================================================
// ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
// Telegram Bot: t.me/imguisource_bot
// ImGui Source: t.me/ImGui_Source_FIXNEY
// shit src 🧨: t.me/il2cpp_src
// ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
// ================================================================================

#pragma once
#include "third_person_runtime.h"
#include "build_config.h"
#include <cstddef>
#include <limits>

namespace game::third_native {
struct Hit { esp::Vec3 point,normal; uint32_t face; float distance; esp::Vec2 uv; int32_t collider; };
static_assert(sizeof(ThirdValueTransform)==24 && sizeof(ThirdQuaternion)==16);
static_assert(sizeof(Hit)==44 && offsetof(Hit,distance)==28);
using Compose=ThirdValueTransform (*)(const ThirdValueTransform*,const ThirdValueTransform*,const void*);
using Cast=bool (*)(esp::Vec3,float,esp::Vec3,Hit*,float,int32_t,int32_t,const void*);
using Ray=bool (*)(esp::Vec3,esp::Vec3,Hit*,float,int32_t,int32_t,const void*);
using FloatGetter=float (*)(void*,const void*);
using FindFrame=void* (*)(void*,uint32_t,const void*);
inline float float_getter(uintptr_t function,uintptr_t object,uintptr_t mi) {
    return reinterpret_cast<FloatGetter>(function)(reinterpret_cast<void*>(object),reinterpret_cast<void*>(mi));
}
inline uintptr_t find_frame(FindFrame function,uintptr_t history,uint32_t tick) {
    return reinterpret_cast<uintptr_t>(function(reinterpret_cast<void*>(history),tick,nullptr));
}
inline bool direct_ray(Ray function,esp::Vec3 origin,esp::Vec3 direction,float length,Hit& hit) {
    return function(origin,direction,&hit,length,81936,0,nullptr);
}
// Production ABI wrappers are also cross-compiled and executed in Unicorn.
inline ThirdValueTransform compose(Compose function,ThirdValueTransform parent,ThirdValueTransform child) {
    // rge.hgiz: LOCAL in X0, BASE in X1, MethodInfo in X2; 24-byte return in X8.
    return function(&child,&parent,nullptr);
}
inline float sphere_cast(Cast function,esp::Vec3 origin,esp::Vec3 direction,float length) {
    Hit hit{};
    // S0-S2 origin, S3 radius, S4-S6 direction, S7 distance.
    return function(origin,.2f,direction,&hit,length,static_cast<int32_t>(build::kThirdCollisionMask),1,nullptr)
        ? hit.distance : std::numeric_limits<float>::quiet_NaN();
}
} // namespace game::third_native
