
// ================================================================================
// Source published by: @imguisource_bot
// Follow: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Backup: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#pragma once
#include <cstdint>
#include "projection.h"

namespace third {
// Original selector profile: Head only, 360 degrees, distance priority,
// unlimited range, no forced previous-target retention.
struct TargetRank {
    uintptr_t pawn=0;
    uint64_t id=0;
    esp::Vec3 point;
    float distance_squared=0,cone=0;
};
bool rank_head(esp::Vec3 eye,esp::Vec3 forward,esp::Vec3 local_position,
               esp::Vec3 position,esp::Vec3 head,TargetRank&);
bool target_less(const TargetRank&,const TargetRank&);
bool target_yaw(esp::Vec3 eye,esp::Vec3 head,float& yaw);
} // namespace third
