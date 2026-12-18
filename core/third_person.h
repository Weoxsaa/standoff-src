
// ================================================================================
// Bot: @imguisource_bot
// Channel #1: @ImGui_Source_FIXNEY | ImGui Source
// Channel #2: @il2cpp_src | shit src 🧨
// ================================================================================

#pragma once
#include <cstdint>
#include <functional>
#include "projection.h"

namespace third {
struct Config {
    bool enabled = false, knife_first_person = false;
    float distance = 1.6f, shoulder = 0;
};
enum class Mode : uint8_t { Third = 0, First = 1 };
struct Result {
    esp::Vec3 offset;
    Mode mode = Mode::First;
    bool active = false, blending = false;
};
// Original Nuar 26FD8B4: hit distance is measured along the entire diagonal.
esp::Vec3 shorten(esp::Vec3 offset, float length, float hit_distance);
class Controller {
public:
    using Collision = std::function<esp::Vec3(esp::Vec3)>;
    Result tick(const Config&, bool knife, uint64_t now_ms, const Collision&);
    void reset() { *this = Controller{}; }
private:
    esp::Vec3 evaluate(uint64_t now) const;
    bool initialized_ = false, goal_third_ = false, blending_ = false;
    Mode mode_ = Mode::First;
    uint64_t start_ = 0;
    esp::Vec3 from_, target_, current_;
};
} // namespace third
