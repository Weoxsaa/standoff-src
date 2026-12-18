
// ================================================================================
// TG Bot: t.me/imguisource_bot
// Main Channel (ImGui Source): t.me/ImGui_Source_FIXNEY
// Reserve Channel (shit src 🧨): t.me/il2cpp_src
// ================================================================================

#include "third_bind.h"
#include <algorithm>
#include <cmath>
namespace nuar {
third::AngleConfig third_angles_from_store(const Store& s) {
    auto f=[&](const char* key,float fallback) {const float v=s.f(key,fallback);return std::isfinite(v)?v:fallback;};
    auto i=[&](const char* key,int hi,int fallback=0) {return int(std::round(std::clamp(f(key,float(fallback)),0.f,float(hi))));};
    third::AngleConfig c;
    c.smooth=false;c.yaw_rate=360.f;c.pitch_rate=180.f;
    c.enabled=f("msc.aa",0)>=.5f;c.pitch=i("msc.aa_pitch",5);
    // Existing 0/1/2 presets retain back/jitter/spin; new option 3 is unchanged.
    const int yaw=i("msc.aa_yaw.type",3);c.yaw=yaw==3?0:yaw+1;
    c.base=i("msc.aa_yaw.base",1);c.jitter=i("msc.aa_yaw.jitter",1);
    c.custom_pitch=f("msc.aa_pitch.angle",0);c.offset=f("msc.aa_yaw.off",0);
    c.spin_speed=f("msc.aa_yaw.speed",180);c.range=f("msc.aa_yaw.range",60);
    c.interval_ms=int(std::clamp(f("msc.aa_yaw.interval",100),20.f,500.f));return third::normalize(c);
}
} // namespace nuar
