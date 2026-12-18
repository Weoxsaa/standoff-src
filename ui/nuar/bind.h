
// ================================================================================
// [Telegram] Bot: @imguisource_bot | Channel: @ImGui_Source_FIXNEY (ImGui Source) | Second: @il2cpp_src (shit src 🧨)
// ================================================================================

// Connects the menu settings to the renderer's VisualsConfig.
#pragma once
#include "esp/visuals_config.gen.h"
#include "esp/world_fx.h"
#include "store.h"
#include <string_view>

namespace nuar {

// Status describes local rendering only; it never certifies a game data source.
enum class VisualSettingStatus { NotImplemented, Partial, LocalBinding };
VisualSettingStatus visual_setting_status(std::string_view key);
bool visual_setting_is_toggle(std::string_view key);   // a bound on/off switch (not a combo, slider or colour)

void init_store_from_config(Store& s, const esp::VisualsConfig& c, bool import_colors = false);
void apply_to_config(const Store& s, esp::VisualsConfig& c);          // every frame, before drawing
void apply_to_world_fx(const Store& s, esp::WorldFx& f);               // camera / world tabs (screen pass, Unity calls, weather, crosshair)

}  // namespace nuar
