
// ================================================================================
// Оригинал опубликован в @imguisource_bot
// TG: ImGui Source - @ImGui_Source_FIXNEY
// TG: shit src 🧨 - @il2cpp_src
// ================================================================================

#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace third {
struct AngleConfig {
    bool enabled=false;
    int pitch=0,yaw=0,base=0,jitter=0;
    float custom_pitch=0,offset=0,spin_speed=180,range=60;
    int interval_ms=100;
    bool smooth=false;
    float yaw_rate=120,pitch_rate=60;
    bool operator==(const AngleConfig&) const = default;
};
AngleConfig normalize(AngleConfig);
bool angle_gate(const AngleConfig&);
struct Angles { float pitch=0,yaw=0; };
struct AngleFrame {
    Angles current;
    float base_yaw=0,minimum_pitch=-89,maximum_pitch=89,tick_seconds=0;
    double time_seconds=0;
    uint64_t seed=0;
    bool pitch_allowed=true;
};
bool snapshot_angles(const AngleConfig&,const AngleFrame&,Angles&);
constexpr uint64_t snapshot_seed(uint64_t revision,uint64_t full_id,uint32_t epoch) {
    return revision^full_id^(uint64_t(epoch)<<32);
}
struct AngleIdentity {
    uintptr_t simulation=0,pawn=0,world=0,rotation_state=0;
    uint64_t net_id=0,epoch=0;
    bool operator==(const AngleIdentity&) const = default;
};
struct AngleSnapshot {
    AngleIdentity identity;
    Angles angles;
    uint64_t revision=0;
};
// Game-thread channel. A caller retains its shared owner across an animation
// callback even if configure()/ready(false) drops the published owner meanwhile.
class AngleSnapshots {
public:
    void configure(AngleConfig);
    const AngleConfig& config() const { return config_; }
    uint64_t revision() const { return revision_; }
    void ready(bool);
    bool enter(uintptr_t simulation,uint64_t epoch);
    void leave();
    void reset();
    void discard() {latest_.reset();}
    void invalidate() { invalid_=true;latest_.reset(); }
    bool invalid() const { return invalid_; }
    bool publish(const AngleIdentity&,Angles);
    std::shared_ptr<const AngleSnapshot> latest() const;
    size_t depth() const { return depth_; }
    uintptr_t current() const { return current_; }
private:
    AngleConfig config_;
    std::array<uintptr_t,8> stack_{};
    size_t depth_=0,overflow_=0;
    uintptr_t current_=0,identity_=0;
    uint64_t epoch_=0,revision_=0;
    bool ready_=false,invalid_=false;
    std::shared_ptr<const AngleSnapshot> latest_;
};
} // namespace third
