
// ================================================================================
// Find more on @imguisource_bot | @ImGui_Source_FIXNEY | @il2cpp_src
// ================================================================================

#pragma once

#include <functional>
#include "core/projection.h"
#include "core/aim_geometry.h"
#include "net_world.h"

namespace game::hitbox {

struct Bounds { esp::Vec3 center, extents; };
static_assert(sizeof(Bounds)==24);

// Values recovered from payload 0x84D71C and sub_2613ECC's fingers branch.
enum Group : uint8_t { Head=1, Torso=2, Arms=4, Legs=8 };
uint8_t bone_group(int bone);
uint8_t mode_groups(int menu_mode);

struct Reference {
    uintptr_t owner=0, array=0, record=0, collider=0, native=0;
    uint32_t slot=0;
    int bone=-1;
    bool mannequin=false;
    bool operator==(const Reference&) const = default;
};

// Typed native calls are supplied by AimRuntime. Tests supply deterministic
// geometry and memory, without loading or pretending to execute Unity.
struct Api {
    std::function<uintptr_t(uintptr_t owner, bool mannequin)> array;
    std::function<bool(uintptr_t native)> enabled;
    std::function<bool(uintptr_t native, Bounds&)> bounds;
    std::function<bool(uintptr_t native, const esp::Vec3&, esp::Vec3&)> closest;
    std::function<bool(const Reference&,aim::geometry::Shape&)> shape{};
};

// Output is transactional. A valid array can contain no supported colliders.
bool collect(const net::NetReader&, const net::NetObject&, const Api&, int menu_mode,
             std::vector<Reference>& output);
bool current(const net::NetReader&, const net::NetObject&, const Reference&);
bool choose_point(const net::NetReader&, const net::NetObject&, const Api&, const Reference&,
                  esp::Vec3 eye, esp::Vec3 forward, bool center_only, esp::Vec3& output);
// For multipoint, returns the recovered pool after shape/bounds validation.
// Call contains_point on an eligible sample before using it for game output.
bool sample_points(const net::NetReader&,const net::NetObject&,const Api&,const Reference&,
                   esp::Vec3 eye,esp::Vec3 forward,bool center_only,float coverage_percent,std::vector<esp::Vec3>& output);
// Reacquire the selected sample on the same live collider instead of reusing
// a world point from the previous player update. Never substitutes another collider.
bool refresh_point(const net::NetReader&,const net::NetObject&,const Api&,const Reference&,
                   uint32_t point_id,esp::Vec3 eye,esp::Vec3 forward,bool center_only,
                   float coverage_percent,esp::Vec3& output);
bool contains_point(const net::NetReader&, const net::NetObject&, const Api&,
                    const Reference&, esp::Vec3 point);

}  // namespace game::hitbox
