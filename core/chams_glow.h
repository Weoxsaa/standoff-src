
// ================================================================================
// Сурс взят из бота @imguisource_bot
// Подпишись на ImGui Source: t.me/ImGui_Source_FIXNEY
// Подпишись на shit src 🧨: t.me/il2cpp_src
// ================================================================================

#pragma once
#include <array>
namespace chams {
struct GlowKernel {float center=1;std::array<std::array<float,4>,8> pairs{};};
static_assert(sizeof(GlowKernel)==132);
// Nuar 0x25A4FEC. Fractional radius uses smooth tail weights and paired bilinear taps.
GlowKernel glow_kernel(float radius);
}
