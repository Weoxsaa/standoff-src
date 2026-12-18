
// ================================================================================
// Bot: @imguisource_bot
// Channel #1: @ImGui_Source_FIXNEY | ImGui Source
// Channel #2: @il2cpp_src | shit src 🧨
// ================================================================================

#include "core/trigger_chance.h"
#include <cassert>
#include <initializer_list>
#include <cstdio>
using namespace trigger;
int main() {
  // Unity.Mathematics.Random.CreateFromIndex(index).state, transcribed independently from the library source.
  auto ref = [](uint32_t idx) { uint32_t n = idx + 62; n = (n ^ 61u) ^ (n >> 16); n *= 9; n ^= n >> 4; n *= 0x27d4eb2du; n ^= n >> 15;
    uint32_t s = n; uint32_t t = s; (void)t; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; };
  for (uint32_t i : {0u, 1u, 2u, 77u, 1000u, 123456u, 0xfffffff0u}) assert(hit_random_state(i) == ref(i));
  assert(hit_random_state(0) != hit_random_state(1) && hit_random_state(5) != 0);
  assert(chance_total_rays(1) == 64 && chance_total_rays(8) == 64 && chance_total_rays(5) == 60 && chance_total_rays(16) == 64
      && chance_total_rays(0) == 0 && chance_total_rays(17) == 0);
  assert(chance_decision(48, 64, 64, 75.0f) == Chance::Pass);     // exactly at the threshold passes
  assert(chance_decision(47, 64, 64, 75.0f) == Chance::Fail);
  assert(chance_decision(0, 64, 64, 0.0f) == Chance::Skip);
  assert(chance_decision(5, 64, 60, 50.0f) == Chance::Invalid);   // total mismatch
  assert(chance_decision(5, 3, 3, 50.0f) == Chance::Invalid);     // too few rays
  assert(chance_decision(65, 64, 64, 50.0f) == Chance::Invalid);
  assert(chance_decision(10, 64, 64, 101.0f) == Chance::Invalid && chance_decision(10, 64, 64, -1.0f) == Chance::Invalid);
  const auto w = wilson_percent(64, 64);   // all hits: upper bound 100, lower ~94.3
  assert(w.high == 100.0 && w.low > 94.0 && w.low < 95.0);
  const auto z = wilson_percent(0, 64); assert(z.low == 0.0 && z.high > 5.0 && z.high < 6.0);
  const auto h = wilson_percent(32, 64); assert(h.low < 50.0 && h.high > 50.0 && h.high - h.low > 20.0);
  std::puts("trigger_chance tests passed"); return 0;
}
