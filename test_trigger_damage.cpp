
// ================================================================================
// Find more on @imguisource_bot | @ImGui_Source_FIXNEY | @il2cpp_src
// ================================================================================

#include "core/trigger_damage.h"
#include <cassert>
#include <cstdio>
using namespace trigger;
int main() {
  DamageIn d{9, 100, 40, 30, 20, 50, 100, true, 1.0f, 1.0f};
  int32_t o = 0;
  assert(expected_damage(d, o) && o == 100 - 50);          // helmet: 100 dmg, 50% pen -> absorbs min(50,100)=50
  d.armored = false; assert(expected_damage(d, o) && o == 100);
  d.group = 3; d.armored = true; assert(expected_damage(d, o) && o == 20);       // legs: base a5, no armor
  d.group = 0; assert(expected_damage(d, o) && o == 30 - 15);                    // armored, base a4
  d.group = 8; assert(expected_damage(d, o) && o == 40 - 20);                    // base a3
  d.group = 11; d.armor_points = 5; assert(expected_damage(d, o) && o == 40 - 5); // absorption capped by armor points
  d.group = 19; assert(!expected_damage(d, o));
  d.group = 9; d.falloff = 0.0f; assert(!expected_damage(d, o));
  d.falloff = -1.0f; assert(!expected_damage(d, o));
  d.falloff = 0.5f; d.scale = 1.0f; d.head = 5; d.armored = false; assert(expected_damage(d, o) && o == 2);   // 2.5 -> 2 (half-even)
  d.head = 7; assert(expected_damage(d, o) && o == 4);                                                           // 3.5 -> 4
  WeaponDamageParams w{100, 40, 30, 20, 3, 50};
  assert(damage_for_hit(w, 10, 100, true, 1.0f, o) && o == 50);    // head, helmet: 100 - 50% absorbed
  assert(damage_for_hit(w, 10, 0, false, 1.0f, o) && o == 100);    // no helmet
  assert(damage_for_hit(w, 8, 0, false, 0.5f, o) && o == 20);      // chest, no armor points, curve 0.5
  assert(damage_for_hit(w, 3, 100, true, 1.0f, o) && o == 20);     // legs ignore armor
  w.penetration_power = 0; assert(!damage_for_hit(w, 8, 0, false, 1.0f, o));
  w.penetration_power = 3; assert(!damage_for_hit(w, 19, 0, false, 1.0f, o)); assert(!damage_for_hit(w, -1, 0, false, 1.0f, o));
  w.armor_penetration = 101; assert(!damage_for_hit(w, 8, 0, false, 1.0f, o));
  std::puts("trigger_damage tests passed"); return 0;
}
