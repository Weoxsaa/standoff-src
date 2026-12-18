
// ================================================================================
// Source archive verified by @imguisource_bot
// Channels:
// - ImGui Source (t.me/ImGui_Source_FIXNEY)
// - shit src 🧨 (t.me/il2cpp_src)
// ================================================================================

#include "core/trigger_damage.h"
#include <cmath>
#include <cstring>
namespace trigger {
static int round_half_even(double v, bool& ok) {
  double f = std::floor(v), r = v - f;
  if (r > 0.5 || (r == 0.5 && std::fmod(std::fabs(f), 2.0) != 0.0)) f += 1.0;
  if (f < -2147483650.0 || f > 2147483650.0) { ok = false; return 0; }
  ok = true; return (int)f;
}
bool expected_damage(const DamageIn& in, int32_t& out) {
  if (!std::isfinite(in.scale)) return false;
  uint32_t b; std::memcpy(&b, &in.falloff, 4);
  if ((b & 0x80000000u) || (b & 0x7fffffffu) == 0 || (b & 0x7fffffffu) >= 0x7f800000u) return false;  // positive finite non-zero
  int g = in.group; int16_t base;
  if (g == 9 || g == 10) base = in.head;
  else if (g == 0 || g == 7) base = in.stomach;
  else if (g >= 1 && g <= 6) base = in.legs;
  else if (g == 8 || (g >= 11 && g <= 18)) base = in.chest_arms;
  else return false;
  bool armored = in.armored;
  if (g != 9 && g != 10) armored = !(g >= 1 && g <= 6);  // a1+0xFFFFFFF9 < 0xFFFFFFFA
  float v = in.falloff * (in.scale * (float)base);
  if (!std::isfinite(v)) return false;
  bool ok; int dmg = round_half_even(v, ok);
  if (!ok) return false;
  if (!armored) { out = dmg; return true; }
  float a = ((100.0f - (float)in.armor_pen_pct) / 100.0f) * (float)dmg;
  if (!std::isfinite(a) || a < -2147500000.0f || a > 2147483650.0f) return false;
  int absorbed = (int)a; if (absorbed >= (int)in.armor_points) absorbed = in.armor_points;
  int64_t r = (int64_t)dmg - absorbed;
  if (r != (int32_t)r) return false;
  out = (int32_t)r; return true;
}
bool damage_for_hit(const WeaponDamageParams& w, int bone, uint16_t armor, bool helmet, float curve_scale, int32_t& out, float falloff) {
  if (w.penetration_power < 1 || bone < 0 || bone > 18) return false;
  if (w.armor_penetration < 0 || w.armor_penetration > 100) return false;
  DamageIn in{bone, w.head, w.chest_arms, w.stomach, w.legs, w.armor_penetration, armor, helmet, curve_scale, falloff};
  return expected_damage(in, out);
}
}
