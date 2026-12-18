
// ================================================================================
// Все обновления тут:
// Бот: https://t.me/imguisource_bot
// Канал: https://t.me/ImGui_Source_FIXNEY (ImGui Source)
// Второй: https://t.me/il2cpp_src (shit src 🧨)
// ================================================================================

// Colour helpers. col_mul_alpha is a straight port of payload RVA 0x2692EC4; lerp4 of 0x2692FA0; snap helpers of 0x2693244/0x2693264.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

#include "imgui.h"
#include "visuals_config.gen.h"

namespace esp {

// ImU32 is ABGR (alpha in the top byte), same as the payload's.
inline ImU32 to_u32(float r, float g, float b, float a) {
    auto c = [](float v) { return uint32_t((std::isfinite(v) ? std::clamp(v, 0.0f, 1.0f) : 0.0f) * 255.0f + 0.5f); };
    return (c(a) << 24) | (c(b) << 16) | (c(g) << 8) | c(r);
}
inline ImU32 to_u32(const ColorCfg& c) { return to_u32(c.r, c.g, c.b, c.a); }

// 0x2692EC4: alpha := clamp(alpha * k, 0, 255); non-finite or negative k counts as 0, k > 1 is clamped to 1 first.
inline ImU32 col_mul_alpha(ImU32 col, float k) {
    if (!std::isfinite(k) || k < 0.0f) k = 0.0f;
    if (k > 1.0f) k = 1.0f;
    const float a = std::clamp(k * float(col >> 24), 0.0f, 255.0f);
    return (uint32_t(a) << 24) | (col & 0x00FFFFFFu);
}
inline float alpha01(ImU32 col) { return float(col >> 24) / 255.0f; }  // 0x2692E80

inline float lerp_clamped(float a, float b, float t) { return a + (b - a) * std::clamp(t, 0.0f, 1.0f); }  // 0x2692FA0 (per component)
inline float snap_px(float v) { return std::round(v); }                    // 0x2693264
inline float snap_px_min1(float v) { return std::max(std::round(v), 1.0f); }  // 0x2693244

}  // namespace esp
