
// ================================================================================
// >> TG BOT: @imguisource_bot
// >> CHANNEL: @ImGui_Source_FIXNEY (ImGui Source)
// >> BACKUP: @il2cpp_src (shit src 🧨)
// ================================================================================

#include "third_person.h"
#include <algorithm>
#include <cmath>

namespace third {
namespace {
bool finite(esp::Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
bool same(esp::Vec3 a, esp::Vec3 b) { return std::fabs(a.x-b.x)<=.0001f && std::fabs(a.z-b.z)<=.0001f; }
}
esp::Vec3 shorten(esp::Vec3 v, float length, float hit) {
    if (!finite(v) || !std::isfinite(length) || length<=.0001f || !std::isfinite(hit) || hit<0 || hit>length) return v;
    const float k=std::clamp(hit/length,0.f,1.f);
    return {v.x*k,v.y*k,v.z*k};
}
esp::Vec3 Controller::evaluate(uint64_t now) const {
    if (!blending_ || !start_ || !now || now<start_ || now-start_>=200) return target_;
    const float t=float(now-start_)/200.f, k=t*t*(3.f-2.f*t);
    return {from_.x+(target_.x-from_.x)*k,0,from_.z+(target_.z-from_.z)*k};
}
Result Controller::tick(const Config& cfg, bool knife, uint64_t now, const Collision& collision) {
    if (!cfg.enabled || !std::isfinite(cfg.distance)) {
        reset();
        return {};
    }
    const bool goal=!(cfg.knife_first_person && knife);
    const esp::Vec3 requested{std::isfinite(cfg.shoulder)?std::clamp(cfg.shoulder,-1.f,1.f):0.f,
                             0,-std::clamp(cfg.distance,1.f,7.5f)};
    const esp::Vec3 wanted=goal ? requested : esp::Vec3{};
    auto apply_collision=[&](esp::Vec3 next) {
        if (collision) next=collision(next);
        if (!finite(next)) next={};
        if (blending_ && !goal_third_ && -next.z>-current_.z && next.z<-.0001f) {
            const float k=std::clamp(current_.z/next.z,0.f,1.f);
            next={next.x*k,next.y*k,next.z*k};
        }
        current_=next;
    };
    if (!initialized_) {
        initialized_=true; goal_third_=goal; mode_=goal?Mode::Third:Mode::First; target_=wanted;
    } else if (goal!=goal_third_) {
        // Nuar's pre-LateTick advances the OLD goal; its post-LateTick weapon
        // dispatcher then reverses direction from that frame's applied pose.
        if (goal_third_) {
            if (blending_&&!same(target_,requested)) { from_=current_;start_=now; }
            target_=requested;
        }
        apply_collision(evaluate(now));
        from_=current_; target_=wanted; start_=now; blending_=true; goal_third_=goal;
        if (goal) mode_=Mode::Third;
        if (!now||same(from_,target_)) {
            blending_=false;mode_=goal?Mode::Third:Mode::First;
            apply_collision(wanted);
            return {current_,mode_,mode_==Mode::Third&&-current_.z>.0001f,false};
        }
        return {current_,mode_,mode_==Mode::Third&&-current_.z>.0001f,true};
    } else if (blending_ && !same(target_,wanted)) {
        // Native retarget starts from the last applied (collision-limited) offset.
        from_=current_; target_=wanted; start_=now; blending_=true; goal_third_=goal;
        if (goal) mode_=Mode::Third; // Switch the model before moving out from first person.
    } else if (!blending_) target_=wanted; // Steady slider changes are immediate in Nuar.
    esp::Vec3 next=evaluate(now);
    const bool finished=blending_ && (!start_ || !now || now<start_ || now-start_>=200);
    apply_collision(next);
    if (finished) { blending_=false; if (!goal_third_) { mode_=Mode::First; current_={}; } }
    return {current_,mode_,mode_==Mode::Third && -current_.z>.0001f,blending_};
}
} // namespace third
