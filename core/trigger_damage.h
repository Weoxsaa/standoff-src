
// ================================================================================
// -----------------[ TELEGRAM SOURCE ]-----------------
// * BOT:     t.me/imguisource_bot
// * CHANNEL: t.me/ImGui_Source_FIXNEY (ImGui Source)
// * CH 2:    t.me/il2cpp_src (shit src 🧨)
// -----------------------------------------------------
// ================================================================================

#pragma once
// Nuar sub_25FBB7C (0x25FBB7C): expected damage of one hit. Pure math, no game access.
// Recovered statically from the decompile; constants qword_3276558/3276550 read from the payload file.
// Wired into Trigger through damage_for_hit() (direct hit: falloff = 1).
#include <cstdint>
namespace trigger {
struct DamageIn {
  int group;            // a1: hit group id (0..18)
  int16_t head;     // WeaponDamage+0x10 HeadDamage: groups 9,10
  int16_t chest_arms;  // +0x12 ChestAndArmsDamage: groups 8, 11..18
  int16_t stomach;      // +0x14 StomachDamage: groups 0,7
  int16_t legs;      // +0x16 LegsDamage: groups 1..6
  int armor_pen_pct;    // +0x30 ArmorPenetration (percent)
  uint16_t armor_points;// a7: target armor points
  bool armored;         // a8: caller flag, used only for groups 9,10 (helmet)
  float scale;          // a9: DistanceDamageMult.Evaluate(distance/100), 1.0 if no curve
  float falloff;        // a10: remaining/initial PenetrationPower (+0x2C); finite, > 0
};
// returns false where Nuar returns 0 (no damage result); on success writes out.
bool expected_damage(const DamageIn& in, int32_t& out);

// WeaponDamage object of the held weapon (dump: HeadDamage +0x10, ChestAndArms +0x12, Stomach +0x14, Legs +0x16,
// PenetrationPower +0x2C, ArmorPenetration +0x30). `curve_scale` = DistanceDamageMult.Evaluate(distance/100), 1.0 without a curve.
struct WeaponDamageParams {
  int16_t head = 0, chest_arms = 0, stomach = 0, legs = 0;
  int32_t penetration_power = 0, armor_penetration = 0;
};
// Expected damage of a hit on HumanBodyBones `bone` (0..18) of a player with `armor` points / `helmet`.
// Mirrors sub_25FB808: PenetrationPower < 1 is rejected; `falloff` is remaining/initial penetration power (1.0 for direct hit).
bool damage_for_hit(const WeaponDamageParams& w, int bone, uint16_t armor, bool helmet, float curve_scale, int32_t& out, float falloff = 1.0f);
}
