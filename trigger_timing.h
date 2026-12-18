
// ================================================================================
// Origin: @imguisource_bot
// Community:
//  - ImGui Source: @ImGui_Source_FIXNEY
//  - shit src 🧨: @il2cpp_src
// ================================================================================

#pragma once
#include <cstdint>
namespace trigger {
// Nuar 0x255874C: seeded delay; channel=8 and limit=675 in 0x2588DC0.
uint32_t reaction_delay(int32_t milliseconds,int32_t variation,uint64_t epoch,uint64_t pawn,
                        uint32_t weapon,uint64_t sequence,uint32_t channel,int32_t limit);
}
