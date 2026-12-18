
// ================================================================================
// Exclusive release:
// TG Bot: t.me/imguisource_bot
// TG 1: t.me/ImGui_Source_FIXNEY (ImGui Source)
// TG 2: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#pragma once

#include <functional>
#include "aim_math.h"

namespace aim {

struct ScopeApi {
    std::function<bool()> same_identity;
    std::function<bool(Angles&)> read;
    std::function<bool(Angles)> write_view;
    std::function<bool(Angles)> write_simulation;
};

// Reconstructs the scoped angle ownership in 0x257550C / 0x25758B4 /
// 0x2576360. The callback is called exactly once, including setup failures.
// A false result means setup or restoration failed. Exceptions from the
// callback are rethrown after attempting to restore the owned change.
bool capture_silently(const ScopeApi& api, Angles requested,
                      const std::function<void()>& original);

}  // namespace aim
