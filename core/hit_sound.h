
// ================================================================================
// Telegram community:
// Bot: @imguisource_bot
// ImGui Source: @ImGui_Source_FIXNEY
// shit src 🧨: @il2cpp_src
// ================================================================================

// Extracted Nuar 1.1.0 44.1 kHz mono PCM hitsound presets (0 = off, 1..15 = Nuar asset IDs 7..21).
// Pure C++ (no Android / Unity deps) so host tests verify preset bounds, names, energy, and UI mapping.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace hitsound {

inline constexpr int kSampleRate = 44100;
inline constexpr int kPresetCount = 15;
inline constexpr int kComboCount = 16;

struct PcmView {
    const int16_t* data = nullptr;
    size_t size = 0;
};

// Matches Nuar sub_271A0F4 (0x271a0f4): modes 1..15 select presets, 0 or out-of-range disables playback.
inline int normalize_mode(int32_t raw_mode) {
    return (raw_mode > 0 && raw_mode <= kPresetCount) ? int(raw_mode) : 0;
}

int combo_to_cfg(int combo_index);
int cfg_to_combo(int32_t raw_mode);
const char* combo_label(int combo_index);
const char* preset_name(int32_t raw_mode);
PcmView pcm_view(int32_t raw_mode);
std::vector<int16_t> generate_pcm(int32_t raw_mode);

}  // namespace hitsound
