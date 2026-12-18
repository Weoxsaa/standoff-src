
// ================================================================================
// TG Project: @imguisource_bot
// Main: @ImGui_Source_FIXNEY - ImGui Source
// Additional: @il2cpp_src - shit src 🧨
// ================================================================================

#pragma once
#include "core/aim_control.h"
#include "store.h"
#include "model.h"
#include <string_view>

namespace nuar {
enum class AimSettingStatus { Unknown, Bound, Partial, Unavailable };
AimSettingStatus aim_setting_status(std::string_view key);
std::string aim_setting_label(const Model& model, std::string_view key);
std::string aim_status_text(const Model& model, const aim::Config& requested,
    const aim::Config* applied, aim::State state, const std::string& reason);
aim::Config aim_config_from_store(const Store& store);
struct ResolvedAimProfile { Store store; std::string id; };
ResolvedAimProfile resolve_aim_profile(const Store& active, const std::string& active_id,
    const std::vector<std::pair<std::string,std::string>>& snapshots,
    const std::string& weapon, const std::string& category);
}  // namespace nuar
