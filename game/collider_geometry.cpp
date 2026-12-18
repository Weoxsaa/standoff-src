
// ================================================================================
// Telegram community:
// Bot: @imguisource_bot
// ImGui Source: @ImGui_Source_FIXNEY
// shit src 🧨: @il2cpp_src
// ================================================================================

#include "collider_geometry.h"
#include "build_config.h"
#include <cmath>
#include <limits>

namespace game::hitbox {

ColliderGeometry::ColliderGeometry(uintptr_t base)
    :transform_(reinterpret_cast<Transform>(base+build::kComponent_get_transform_Injected)),
     scale_(reinterpret_cast<Vector>(base+build::kTransform_get_lossyScale_Injected)),
     box_center_(reinterpret_cast<Vector>(base+build::kBoxCollider_get_center_Injected)),
     box_size_(reinterpret_cast<Vector>(base+build::kBoxCollider_get_size_Injected)),
     sphere_center_(reinterpret_cast<Vector>(base+build::kSphereCollider_get_center_Injected)),
     capsule_center_(reinterpret_cast<Vector>(base+build::kCapsuleCollider_get_center_Injected)),
     rotation_(reinterpret_cast<Rotation>(base+build::kTransform_get_rotation_Injected)),
     point_(reinterpret_cast<TransformPoint>(base+build::kTransform_TransformPoint_Injected)),
     sphere_radius_(reinterpret_cast<Scalar>(base+build::kSphereCollider_get_radius_Injected)),
     capsule_radius_(reinterpret_cast<Scalar>(base+build::kCapsuleCollider_get_radius_Injected)),
     capsule_height_(reinterpret_cast<Scalar>(base+build::kCapsuleCollider_get_height_Injected)),
     capsule_direction_(reinterpret_cast<Integer>(base+build::kCapsuleCollider_get_direction_Injected)) {}

bool ColliderGeometry::read(const net::NetReader& memory,const Reference& ref,aim::geometry::Shape& output) const {
    uintptr_t native=0;
    std::string kind;
    if (!memory.read_ptr(ref.collider+build::kUnityObject_CachedPtr,native) || native!=ref.native
        || !memory.class_name(ref.collider,kind)) return false;
    Vector center_getter=kind=="BoxCollider" ? box_center_ : kind=="SphereCollider" ? sphere_center_ : kind=="CapsuleCollider" ? capsule_center_ : nullptr;
    if (!center_getter) return false;
    void* collider=reinterpret_cast<void*>(native);
    void* transform=transform_(collider,nullptr);
    const auto address=reinterpret_cast<uintptr_t>(transform);
    uint64_t word=0;
    if (address<0x10000 || address>=0x0000800000000000ull || (address&7) || !memory.read_u64(address,word)) return false;
    const float nan=std::numeric_limits<float>::quiet_NaN();
    esp::Vec3 local{nan,nan,nan},center{nan,nan,nan},scale{nan,nan,nan};
    center_getter(collider,&local,nullptr);
    if (!std::isfinite(local.x) || !std::isfinite(local.y) || !std::isfinite(local.z)) return false;
    point_(transform,&local,&center,nullptr);
    scale_(transform,&scale,nullptr);
    aim::geometry::Shape next;
    bool ok=false;
    if (kind=="SphereCollider") {
        ok=aim::geometry::make_sphere(center,scale,sphere_radius_(collider,nullptr),next);
    } else {
        aim::geometry::Quaternion rotation{nan,nan,nan,nan};
        rotation_(transform,&rotation,nullptr);
        if (kind=="BoxCollider") {
            esp::Vec3 size{nan,nan,nan}; box_size_(collider,&size,nullptr);
            ok=aim::geometry::make_box(center,rotation,scale,size,next);
        } else {
            const float radius=capsule_radius_(collider,nullptr),height=capsule_height_(collider,nullptr);
            const int direction=capsule_direction_(collider,nullptr);
            ok=aim::geometry::make_capsule(center,rotation,scale,radius,height,direction,next);
        }
    }
    if (!ok || transform_(collider,nullptr)!=transform
        || !memory.read_ptr(ref.collider+build::kUnityObject_CachedPtr,native) || native!=ref.native) return false;
    output=next; return true;
}

}  // namespace game::hitbox
