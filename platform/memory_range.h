
// ================================================================================
// Get latest sources from @imguisource_bot
// Join ImGui Source: t.me/ImGui_Source_FIXNEY
// Join shit src 🧨: t.me/il2cpp_src
// ================================================================================

#pragma once
#include <cstddef>
#include <cstdint>
#include <limits>
namespace platform {
inline bool valid_memory_range(uintptr_t at,size_t length) {
    return at>=0x1000&&length&&length<=size_t(std::numeric_limits<std::ptrdiff_t>::max())
        &&length<=std::numeric_limits<uintptr_t>::max()-at;
}
}
