
// ================================================================================
// Package distributed via @imguisource_bot
// Channel ImGui Source: @ImGui_Source_FIXNEY
// Channel shit src 🧨: @il2cpp_src
// ================================================================================

#include "hit_sound.h"

#include "hit_sound_data.gen.h"

namespace hitsound {

static_assert(kSampleRate == data::kSampleRate);
static_assert(kPresetCount == data::kPresetCount);
static_assert(kComboCount == data::kComboCount);

int combo_to_cfg(int combo_index) {
    if (combo_index < 0 || combo_index >= kComboCount) return 0;
    return data::kComboToCfg[combo_index];
}

int cfg_to_combo(int32_t raw_mode) {
    const int mode = normalize_mode(raw_mode);
    return data::kCfgToCombo[mode];
}

const char* combo_label(int combo_index) {
    if (combo_index < 0 || combo_index >= kComboCount) return "Без звука";
    return data::kComboLabels[combo_index];
}

const char* preset_name(int32_t raw_mode) {
    const int mode = normalize_mode(raw_mode);
    if (mode == 0) return "none";
    return data::kPresets[mode - 1].name;
}

PcmView pcm_view(int32_t raw_mode) {
    const int mode = normalize_mode(raw_mode);
    if (mode == 0) return {};
    const auto& p = data::kPresets[mode - 1];
    return {data::kAllSamples + p.offset, size_t(p.count)};
}

std::vector<int16_t> generate_pcm(int32_t raw_mode) {
    const PcmView view = pcm_view(raw_mode);
    if (!view.data || view.size == 0) return {};
    return {view.data, view.data + view.size};
}

}  // namespace hitsound
