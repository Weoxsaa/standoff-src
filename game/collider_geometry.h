
// ================================================================================
// Проверенные сурсы в боте @imguisource_bot
// Официальный канал: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Второй канал: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#pragma once
#include "hitbox_reader.h"
#include "core/aim_geometry.h"

namespace game::hitbox {

// Read-only Unity calls, owned by AimRuntime's game thread. Native entry points
// are admitted only after the build hash and prologues have been verified.
class ColliderGeometry {
public:
    explicit ColliderGeometry(uintptr_t module_base);
    bool read(const net::NetReader&,const Reference&,aim::geometry::Shape&) const;
private:
    using Transform=void* (*)(void*,const void*);
    using Vector=void (*)(void*,esp::Vec3*,const void*);
    using Rotation=void (*)(void*,aim::geometry::Quaternion*,const void*);
    using TransformPoint=void (*)(void*,const esp::Vec3*,esp::Vec3*,const void*);
    using Scalar=float (*)(void*,const void*);
    using Integer=int (*)(void*,const void*);
    Transform transform_;
    Vector scale_,box_center_,box_size_,sphere_center_,capsule_center_;
    Rotation rotation_;
    TransformPoint point_;
    Scalar sphere_radius_,capsule_radius_,capsule_height_;
    Integer capsule_direction_;
};

}  // namespace game::hitbox
