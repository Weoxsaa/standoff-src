
// ================================================================================
// --------------------------------------------------
// * Telegram Bot: @imguisource_bot
// * ImGui Source: t.me/ImGui_Source_FIXNEY
// * shit src 🧨: t.me/il2cpp_src
// --------------------------------------------------
// ================================================================================

#include "aim_scope.h"

#include <cmath>

namespace aim {
namespace {

bool close(Angles a, Angles b) {
    return std::fabs(a.pitch-b.pitch) <= 0.001f
        && std::fabs(normalize_degrees(a.yaw-b.yaw)) <= 0.001f;
}

class OwnedAngles {
public:
    explicit OwnedAngles(const ScopeApi& api) : api_(api) {}
    ~OwnedAngles() { restore(); }
    bool apply(Angles requested) {
        if (!api_.same_identity() || !api_.read(saved_)) return false;
        owned_ = true;  // even a failing setter may have changed part of the state
        if (!api_.write_view(requested) || !api_.read(applied_) || !close(applied_, requested)) {
            restore(); return false;
        }
        applied_known_ = true;
        return true;
    }
    bool restore() {
        if (!owned_) return restored_;
        owned_ = false;
        if (!api_.same_identity()) return false;
        Angles current;
        Angles visible = saved_;
        if (applied_known_ && api_.read(current)) {
            visible = {current.pitch-(applied_.pitch-saved_.pitch),
                       normalize_degrees(current.yaw-normalize_degrees(applied_.yaw-saved_.yaw))};
        }
        if (!std::isfinite(visible.pitch) || !std::isfinite(visible.yaw)) return false;
        // The simulation setter and view setter own different pieces of state.
        // Attempt both, including when one of the restores fails.
        const bool simulation = api_.write_simulation(visible);
        const bool view = api_.write_view(visible);
        Angles verified;
        restored_ = simulation && view && api_.read(verified) && close(verified, visible);
        return restored_;
    }
private:
    const ScopeApi& api_;
    Angles saved_, applied_;
    bool owned_ = false, applied_known_ = false, restored_ = true;
};

}  // namespace

bool capture_silently(const ScopeApi& api, Angles requested, const std::function<void()>& original) {
    OwnedAngles owned(api);
    const bool applied = owned.apply(requested);
    original();
    const bool restored = owned.restore();
    return applied && restored;
}

}  // namespace aim
