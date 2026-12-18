
// ================================================================================
// Все обновления тут:
// Бот: https://t.me/imguisource_bot
// Канал: https://t.me/ImGui_Source_FIXNEY (ImGui Source)
// Второй: https://t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#pragma once
#include "projection.h"
#include <array>
#include <cstdint>
#include <vector>
namespace chams {
struct Projection {std::array<float,16> clip{},inverse{};float width=0,height=0;};
struct Projected {std::array<float,4> clip{};std::array<float,2> screen{};uint8_t valid=0;std::array<uint8_t,3> padding{};};
static_assert(sizeof(Projection)==136&&sizeof(Projected)==28);
struct SkeletonGeometry {std::vector<esp::Vec3> positions;std::vector<std::array<float,4>> colors;std::vector<uint16_t> indices,foreground;};
bool project(const Projection&,esp::Vec3,Projected&);
bool unproject(const Projection&,const Projected&,std::array<float,2>,esp::Vec3&);
// Nuar 0x25C54E4: eight vertices / 36 indices, a one-pixel antialias fringe.
bool skeleton_line(const Projection&,const Projected&,const Projected&,bool foreground,float width,
                   std::array<float,4> from,std::array<float,4> to,SkeletonGeometry&);
bool skeleton_geometry(const Projection&,const std::array<esp::Vec3,19>&,uint32_t mask,
                       std::array<float,4> color,float width,float border,SkeletonGeometry&);
}
