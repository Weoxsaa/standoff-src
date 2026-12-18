
// ================================================================================
// [METADATA]
// BOT=https://t.me/imguisource_bot
// MAIN_CHANNEL=https://t.me/ImGui_Source_FIXNEY
// EXTRA_CHANNEL=https://t.me/il2cpp_src
// ================================================================================

#include "core/trigger_spread.h"
#include <cassert>
#include <cstdio>
using namespace trigger;
int main() {
  float o = -1;
  assert(spread_angle(2.0f, 3.0f, 1.0f, true, o) && o == 7.0f);
  assert(spread_angle(2.0f, 3.0f, 1.0f, false, o) && o == 6.0f);
  assert(!spread_angle(2.0f, 11.0f, 0.0f, true, o));   // mult > 10
  assert(!spread_angle(2.0f, -1.0f, 0.0f, true, o));   // mult < 0
  assert(!spread_angle(2.0f, 1.0f, 46.0f, true, o));   // |add| > 45
  assert(!spread_angle(20.0f, 3.0f, 0.0f, true, o));   // result > 45
  assert(!spread_angle(-1.0f, 1.0f, 0.0f, true, o));   // result < 0
  assert(weapon_at_rest(0.0f, 1.0f, 1.0f));
  assert(weapon_at_rest(0.0f, 1.009f, 1.0f));          // within 1%
  assert(!weapon_at_rest(0.0f, 1.02f, 1.0f));
  assert(!weapon_at_rest(0.01f, 1.0f, 1.0f));          // moving
  assert(weapon_at_rest(0.0f, 0.0009f, 0.0f));         // abs tolerance 0.001
  assert(weapon_at_rest_ok(0.1f, 10.0f, 0.0f));        // gate disabled
  assert(weapon_at_rest_ok(0.01f, 80.0f, 75.0f));      // above threshold
  assert(!weapon_at_rest_ok(0.01f, 70.0f, 75.0f));     // below threshold
  assert(!weapon_at_rest_ok(0.01f, 100.0f, 100.0f));   // strict 100% rejects recoil_sq > 0.0025
  assert(weapon_at_rest_ok(0.002f, 100.0f, 100.0f));   // strict 100% passes when settled
  std::puts("trigger_spread tests passed"); return 0;
}
