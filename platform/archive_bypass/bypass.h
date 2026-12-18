
// ================================================================================
// Телеграм экосистема:
// - Бот: t.me/imguisource_bot
// - Канал 1: t.me/ImGui_Source_FIXNEY (ImGui Source)
// - Канал 2: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#pragma once
#include <cstdint>
#include <cstdio>
namespace bypass {
inline constexpr int injection_delay_ms = 5000;
inline constexpr int unity_wait_timeout_ms = 90000;
inline constexpr int injector_start_timeout_ms = 120000;
class DelayGate {
public:
    bool observe(std::int64_t now, std::uintptr_t image) {
        if (!image || now < 0) {
            image_ = 0;
            since_ = last_ = -1;
            return false;
        }
        if (image != image_ || now < last_) {
            image_ = image;
            since_ = now;
        }
        last_ = now;
        return now - since_ >= injection_delay_ms;
    }
private:
    std::uintptr_t image_ = 0;
    std::int64_t since_ = -1, last_ = -1;
};
bool install(std::uintptr_t unity_base,std::uint64_t image_extent);
void report(std::FILE* output);
}
