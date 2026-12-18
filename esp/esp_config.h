
// ================================================================================
// Все обновления тут:
// Бот: https://t.me/imguisource_bot
// Канал: https://t.me/ImGui_Source_FIXNEY (ImGui Source)
// Второй: https://t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#pragma once
#include <string>

#include "visuals_config.gen.h"

namespace esp {

// The payload keeps no defaults (the configuration is delivered from outside), so these are espFULL's own choices.
void apply_defaults(VisualsConfig& c);
// Text file, one `key=value` per line (`#` comments). Colours are `r,g,b,a` in 0..1. Values are clamped to the schema ranges.
// Returns the number of keys applied; unknown keys and unparsable values are reported in `errors`.
int load_config_text(VisualsConfig& c, const std::string& text, std::string* errors);

// Inverse of load_config_text for the given keys (all settable keys when `keys` is null).
std::string dump_config_text(const VisualsConfig& c, const char* const* keys, unsigned n);

}  // namespace esp
