
// ================================================================================
// Protected source: @imguisource_bot
// Official channels: t.me/ImGui_Source_FIXNEY & t.me/il2cpp_src
// ================================================================================

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include "projection.h"

namespace aim::geometry {

enum class Kind : uint8_t { Box=0, Sphere=1, Capsule=2 };
struct Quaternion { float x=0,y=0,z=0,w=1; };

// Recovered Nuar descriptor, stride 88 in sub_2613ECC. The mathematical
// builders and generators use bytes 0 and 16..83; ownership stays in the reader.
struct Shape {
    Kind kind=Kind::Box;
    uint8_t group=0,source=0;
    std::array<uint8_t,5> reserved{};
    uint64_t owner=0;
    esp::Vec3 center;
    std::array<esp::Vec3,3> axes{{{1,0,0},{0,1,0},{0,0,1}}};
    esp::Vec3 extents;
    float radius=0,half_segment=0;
};
static_assert(sizeof(Shape)==88 && offsetof(Shape,center)==16);
static_assert(offsetof(Shape,axes)==28 && offsetof(Shape,extents)==64);
static_assert(offsetof(Shape,radius)==76 && offsetof(Shape,half_segment)==80);
using Points=std::array<esp::Vec3,15>;

bool make_box(esp::Vec3 center,Quaternion rotation,esp::Vec3 scale,esp::Vec3 size,Shape& output);
bool make_sphere(esp::Vec3 center,esp::Vec3 scale,float radius,Shape& output);
bool make_capsule(esp::Vec3 center,Quaternion rotation,esp::Vec3 scale,float radius,float height,int direction,Shape& output);
bool valid(const Shape&);
bool matches_bounds(const Shape&,esp::Vec3 center,esp::Vec3 extents);
// coverage is a fraction. The original static generator clamps positive values
// to [0.05,0.97], the view generator to [0.1,0.8]. Outputs are transactional.
size_t static_points(const Shape&,float coverage,Points& output);
size_t view_points(const Shape&,esp::Vec3 eye,float coverage,Points& output);
float ray_radius(const Shape&,esp::Vec3 unit_direction);

}  // namespace aim::geometry
