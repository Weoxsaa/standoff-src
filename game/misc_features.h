
// ================================================================================
// Powered by @imguisource_bot | Channels: @ImGui_Source_FIXNEY, @il2cpp_src
// ================================================================================

// Runtime hooks for Nuar Misc features: Fake Ping (pje.gvez), Fake Name (tbs.vfkd), Autoaccept (td.OnStart/td.kwu).
#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace game {

struct MiscFeaturesConfig {
    bool autoaccept = false;
    bool fake_ping_enabled = false;
    int fake_ping_mode = 0;
    uint32_t fake_ping_ms = 0;
    bool fake_name_enabled = false;
    bool fake_name_color_on = false;
    std::array<float, 4> fake_name_color{0.8f, 0.2f, 1.0f, 1.0f};
    std::string fake_name_text = "@NuarDLC";
};

bool install_misc_features(uintptr_t unity_base);
void publish_misc_features(const MiscFeaturesConfig&);

}  // namespace game
