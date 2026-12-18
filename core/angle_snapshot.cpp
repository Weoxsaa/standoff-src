
// ================================================================================
// /// ========================================= ///
// /// Bot: @imguisource_bot
// /// ImGui Source: @ImGui_Source_FIXNEY
// /// shit src 🧨: @il2cpp_src
// /// ========================================= ///
// ================================================================================

#include "angle_snapshot.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace third {
AngleConfig normalize(AngleConfig c) {
    c.pitch=std::clamp(c.pitch,0,5);c.yaw=std::clamp(c.yaw,0,3);
    c.base=c.base>0;c.jitter=c.jitter>0;
    auto bounded=[](float x,float lo,float hi,float fallback) {return std::isfinite(x)?std::clamp(x,lo,hi):fallback;};
    c.custom_pitch=bounded(c.custom_pitch,-180,180,0);c.offset=bounded(c.offset,-180,180,0);
    c.spin_speed=bounded(c.spin_speed,-1080,1080,180);c.range=bounded(c.range,0,180,60);
    c.interval_ms=std::clamp(c.interval_ms,20,500);
    c.yaw_rate=bounded(c.yaw_rate,15,360,120);c.pitch_rate=bounded(c.pitch_rate,10,180,60);
    return c;
}
bool angle_gate(const AngleConfig& c) { return c.enabled&&(c.pitch!=0||c.yaw!=0); }
namespace {
float wrap(double value) {
    double x=std::fmod(value,360.);if(x<0)x+=360.;
    const float out=float(x);return out>=360?0:out;
}
}
bool snapshot_angles(const AngleConfig& c,const AngleFrame& f,Angles& result) {
    if (!angle_gate(c)||!std::isfinite(f.current.pitch)||!std::isfinite(f.current.yaw)||!std::isfinite(f.base_yaw)
        || !std::isfinite(f.time_seconds)||f.time_seconds<0||!std::isfinite(f.tick_seconds)||f.tick_seconds<=0) return false;
    const double interval=std::fmax(std::round(double(c.interval_ms)*.001/f.tick_seconds),1.)*f.tick_seconds;
    const double bucket_d=std::floor(f.time_seconds/interval);
    if (!std::isfinite(bucket_d)||bucket_d<0||bucket_d>=18446744073709551616.) return false;
    const auto bucket=static_cast<uint64_t>(bucket_d);
    Angles out=f.current;
    if (c.pitch) {
        if (!f.pitch_allowed||!std::isfinite(f.minimum_pitch)||!std::isfinite(f.maximum_pitch)
            || f.minimum_pitch< -180||f.maximum_pitch>180||f.minimum_pitch>=f.maximum_pitch) return false;
        float pitch=0;
        switch(c.pitch) {
        case 1:pitch=f.minimum_pitch;break;
        case 2:pitch=f.maximum_pitch;break;
        case 3:pitch=0;break;
        case 4: {
            uint64_t x=f.seed^bucket;x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;
            const float k=float(double((0x94d049bb133111ebULL*(x^(x>>27)))>>40)/16777215.);
            // Original 251DA80 is FMADD S0,S1,S0,S5 (one float rounding).
            pitch=std::fma(f.maximum_pitch-f.minimum_pitch,k,f.minimum_pitch);break;
        }
        case 5:pitch=c.custom_pitch;break;
        default:return false;
        }
        out.pitch=wrap(std::clamp(pitch,f.minimum_pitch,f.maximum_pitch));
    }
    if (c.yaw) {
        double yaw=double(f.base_yaw)+c.offset;
        switch(c.yaw) {
        case 1:yaw+=180.;break;
        case 2:yaw+=180.+(c.jitter?(bucket&1?double(c.range):0.):double(c.range)*(bucket&1?.5:-.5));break;
        case 3:yaw+=std::fmod(f.time_seconds*c.spin_speed,360.);break;
        default:return false;
        }
        out.yaw=wrap(yaw);
    }
    if (!std::isfinite(out.pitch)||!std::isfinite(out.yaw)) return false;
    result=out;return true;
}
void AngleSnapshots::configure(AngleConfig config) {
    config=normalize(config);
    if (!(config_==config)) { config_=config;++revision_;latest_.reset(); }
    if (!angle_gate(config_)) latest_.reset();
}
void AngleSnapshots::ready(bool value) { ready_=value;if(!value)latest_.reset(); }
bool AngleSnapshots::enter(uintptr_t simulation,uint64_t epoch) {
    if(depth_==stack_.size()) {++overflow_;return false;}
    stack_[depth_++]=current_;current_=simulation;
    if(identity_!=simulation||epoch_!=epoch) {identity_=simulation;epoch_=epoch;invalid_=false;latest_.reset();}
    return true;
}
void AngleSnapshots::leave() {
    if(overflow_) {--overflow_;return;}
    if(!depth_) {current_=0;return;}
    current_=stack_[--depth_];stack_[depth_]=0;
}
void AngleSnapshots::reset() {latest_.reset();identity_=0;epoch_=0;invalid_=false;}
bool AngleSnapshots::publish(const AngleIdentity& id,Angles angles) {
    if(!ready_||invalid_||!angle_gate(config_)||!id.simulation||current_!=id.simulation||identity_!=id.simulation
        || id.epoch!=epoch_||!std::isfinite(angles.pitch)||!std::isfinite(angles.yaw)) return false;
    latest_=std::make_shared<const AngleSnapshot>(AngleSnapshot{id,angles,revision_});return true;
}
std::shared_ptr<const AngleSnapshot> AngleSnapshots::latest() const {
    if(!ready_||invalid_||!angle_gate(config_))return {};
    return latest_;
}
} // namespace third
