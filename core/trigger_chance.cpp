
// ================================================================================
// Release channel: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Second channel: t.me/il2cpp_src (shit src 🧨)
// Telegram bot: t.me/imguisource_bot
// ================================================================================

#include "core/trigger_chance.h"
#include <cmath>
namespace trigger {
uint32_t hit_random_state(uint32_t tick) {
  uint32_t n = tick + 62u;
  n = (n ^ 61u) ^ (n >> 16);
  n *= 9u;
  n ^= n >> 4;
  n *= 0x27d4eb2du;
  n ^= n >> 15;
  n ^= n << 13; n ^= n >> 17; n ^= n << 5;   // Random(uint seed): state = seed; NextState()
  return n;
}
Wilson wilson_percent(uint32_t hits, uint32_t total) {
  Wilson w;
  if (!total || hits > total) return w;
  const double z2 = 3.84145882, z = 1.95996398, n = double(total), p = double(hits) / n;
  const double d = z2 / n + 1.0, c = (p + z2 / (n + n)) / d;
  const double h = z / d * std::sqrt(z2 / (n * 4.0 * n) + p * (1.0 - p) / n);
  w.low = (c - h) * 100.0; w.high = (c + h) * 100.0;
  if (hits == 0) w.low = 0;
  if (hits == total) w.high = 100.0;
  return w;
}
Chance chance_decision(uint32_t hits, uint32_t total, uint32_t expected_total, float threshold) {
  if (!std::isfinite(threshold) || threshold < 0.0f || threshold > 100.0f) return Chance::Invalid;
  if (threshold == 0.0f) return Chance::Skip;
  if (total < 4 || total > 64 || total != expected_total || hits > total) return Chance::Invalid;
  return double(hits) * 100.0 >= double(total) * double(threshold) ? Chance::Pass : Chance::Fail;
}
uint32_t chance_total_rays(uint32_t bullets) { return bullets >= 1 && bullets <= 16 ? bullets * (64u / bullets) : 0; }
}
