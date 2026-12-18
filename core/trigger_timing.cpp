
// ================================================================================
// ##################################################
// # Bot: t.me/imguisource_bot
// # Main: t.me/ImGui_Source_FIXNEY (ImGui Source)
// # Two: t.me/il2cpp_src (shit src 🧨)
// ##################################################
// ================================================================================

#include "trigger_timing.h"
#include <algorithm>
namespace trigger {
uint32_t reaction_delay(int32_t milliseconds,int32_t variation,uint64_t epoch,uint64_t pawn,
                        uint32_t weapon,uint64_t sequence,uint32_t channel,int32_t limit) {
    if(milliseconds<1)return 0;
    float multiplier=1.f;
    if(variation>=1) {
        const float amount=variation==1?.15f:.35f;
        uint64_t value=(pawn^(epoch<<32)^sequence^(uint64_t(weapon)<<17))^(0x9e3779b97f4a7c15ull*channel);
        value=(value^(value>>30))*0xbf58476d1ce4e5b9ull;
        value=(value^(value>>27))*0x94d049bb133111ebull;
        const float uniform=float(value>>40)/16777000.f;
        multiplier=((uniform*2.f-1.f)*amount)+1.f;
    }
    const float rounded=float(milliseconds)*multiplier+.5f;
    // ARM64 FCVTZS saturates; avoid undefined C++ float-to-int conversion.
    const int32_t result=rounded>=2147483648.f?INT32_MAX:int32_t(rounded);
    return uint32_t(std::max(0,std::min(result,limit)));
}
}
