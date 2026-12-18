
// ================================================================================
// Source provider: @imguisource_bot
// Channel: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Channel: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#include "ui/nuar/anim.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace nuar::anim;
static bool near(float a, float b, float e = 1e-4f) { return std::fabs(a - b) <= e; }
int main() {
    assert(near(ease_out_cubic(0.f), 0.f) && near(ease_out_cubic(1.f), 1.f) && near(ease_out_cubic(0.5f), 0.875f) && near(ease_out_cubic(2.f), 1.f));
    assert(near(smoothstep(0.f), 0.f) && near(smoothstep(0.5f), 0.5f) && near(smoothstep(1.f), 1.f) && near(smoothstep(-1.f), 0.f));
    // sheet: the step is clamped to 0.0667 s, so a long frame advances 0.0667 / 0.24 at most
    assert(near(sheet_step(1.f), 0.0667f / 0.24f) && near(sheet_step(0.01f), 0.01f / 0.24f) && sheet_step(-1.f) == 0.f);
    // alpha ramps up in the first 28.6% of the progress, the slide starts only after the first 20%
    assert(near(sheet_alpha(0.f), 0.f) && near(sheet_alpha(0.1f), 0.35f) && near(sheet_alpha(0.3f), 1.f) && near(sheet_alpha(1.f), 1.f));
    assert(near(sheet_slide(0.f), 1.f) && near(sheet_slide(0.2f), 1.f) && near(sheet_slide(0.6f), 0.5f) && near(sheet_slide(1.f), 0.f));
    // opening at 60 fps takes 15 frames (0.24 s / 0.016667)
    { float p = 0.f; int n = 0; while (p < 1.f && n < 100) { p = std::min(1.f, p + sheet_step(1.f / 60.f)); ++n; } assert(n == 15); }
    // tween: default 0.18 s ease-out cubic
    { Tween t; float v = 0; for (int i = 0; i < 9; ++i) v = t.update(1.f, 0.02f); assert(near(v, 1.f) && t.settled);   // 9 * 0.02 = 0.18 s
      Tween u; assert(near(u.update(1.f, 0.09f), 0.875f, 1e-3f)); }
    // kind 0 rises in 0.045 s but falls in 0.18 s; kind 3 lasts 0.2 s
    { Tween r; assert(near(r.update(1.f, 0.045f, 0), 1.f) && r.settled);
      Tween f; f.value = f.target = f.start = 1.f; assert(near(f.update(0.f, 0.045f, 0), 1.f - ease_out_cubic(0.25f), 1e-3f));
      Tween k; assert(!near(k.update(1.f, 0.15f, 3), 1.f, 1e-3f) && near(k.update(1.f, 0.05f, 3), 1.f)); }   // 0.15 s of 0.2 s: not there yet
    // a new target restarts from the current value (no jump), reduced motion is instant
    { Tween t; t.update(1.f, 0.09f); const float mid = t.value; t.update(0.f, 0.0f); assert(near(t.value, mid) && near(t.start, mid) && t.elapsed == 0.f);
      Tween m; assert(near(m.update(1.f, 0.f, 1, true), 1.f) && m.settled); }
    std::puts("anim tests passed");
}
