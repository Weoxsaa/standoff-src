
// ================================================================================
// [Telegram] Bot: @imguisource_bot | Channel: @ImGui_Source_FIXNEY (ImGui Source) | Second: @il2cpp_src (shit src 🧨)
// ================================================================================

// Animation primitives of Nuar's UI, ported from its decompiled code (deobf/named.c; addresses are payload RVAs of libq7m4t8k2.so, build 308).
// No ImGui here: pure functions, host-tested in tests/test_anim.cpp.
#pragma once
#include <algorithm>
#include <cmath>

namespace nuar::anim {

inline float clamp01(float x) { return std::min(std::max(x, 0.f), 1.f); }
inline float ease_out_cubic(float t) { const float u = 1.f - clamp01(t); return 1.f - u * u * u; }   // sub_279D86C: 1 - (1 - t)^3
inline float smoothstep(float t) { t = clamp01(t); return t * t * (3.f - 2.f * t); }                  // sub_2794AC4: t * t * (3 - 2 t)

// "Sheet" (detail page / pop-up that slides up), sub_2794AC4 - called for the feature detail pages (36 call sites in the Visuals page builder 0x27A0FC0, more in 0x27A8588 ...):
//   p runs 0 -> 1 when opening and 1 -> 0 when closing, in 0.24 s, the frame time is clamped to 0.0667 s;
//   alpha  = min(p * 3.5, 1)                    (fast fade-in, done at p = 0.286)
//   slide  = 28 px (scaled) * (1 - smoothstep(clamp((p - 0.2) / 0.8)))   (the first 20% of p do not move the sheet)
inline constexpr float kSheetSeconds = 0.24f, kSheetMaxDt = 0.0667f, kSheetSlidePx = 28.f;
inline float sheet_step(float dt) { return std::min(std::max(dt, 0.f), kSheetMaxDt) / kSheetSeconds; }
inline float sheet_alpha(float p) { return std::min(p * 3.5f, 1.f); }
inline float sheet_slide(float p) { return 1.f - smoothstep((p - 0.2f) / 0.8f); }                    // 1 -> 0: fraction of kSheetSlidePx still to travel

// Keyed tween of the widget store, sub_279D86C (32-byte slots, key = id, hash, kind):
//   a new target restarts the tween from the current value; duration 0.18 s (kind 3: 0.2 s; kind 0 and rising: 0.045 s);
//   value = start + (target - start) * ease_out_cubic(elapsed / duration); within 0.001 of the target it snaps; "reduced motion" (store flag +8) sets it at once.
struct Tween {
    float value = 0.f, target = 0.f, start = 0.f, elapsed = 0.f;
    bool settled = true;
    float update(float want, float dt, int kind = 1, bool reduced_motion = false) {
        if (want != target) { target = want; start = value; elapsed = 0.f; settled = false; }
        if (reduced_motion) { value = start = target = want; elapsed = 0.f; settled = true; return value; }
        if (std::fabs(want - value) <= 0.001f) { value = want; settled = true; return value; }
        float dur = kind == 3 ? 0.2f : 0.18f;
        if (want > value && kind == 0) dur = 0.045f;
        elapsed = std::min(elapsed + std::max(dt, 0.f), dur);
        value = start + (want - start) * ease_out_cubic(elapsed / dur);
        if (std::fabs(want - value) <= 0.001f) { value = want; settled = true; }
        return value;
    }
};

}  // namespace nuar::anim
