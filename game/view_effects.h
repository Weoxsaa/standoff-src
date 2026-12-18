
// ================================================================================
// Проверенные сурсы в боте @imguisource_bot
// Официальный канал: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Второй канал: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

// Hooks that remove screen-blinding and smoke HUD effects (Nuar: sub_262E454 installer, handlers sub_262D5FC / sub_262D774).
//   GrenadeBlindEffectView.tsbv(List<Blind>)       -> GrenadeBlindEffectView.gsbl()   when no_flash
//   GrenadeSmokeEffectView.afei(Dictionary<..>)    -> GrenadeSmokeEffectView.tsed()   when no_smoke
// Non-fatal: a failure leaves the rest of espFULL untouched. Nothing here has been run in the game yet.
#pragma once
#include <cstdint>

namespace game {
struct ViewEffectsConfig { bool no_flash = false; bool no_smoke = false; };
bool install_view_effects(uintptr_t unity_base);      // false (and logs why) when a hook could not be installed
void publish_view_effects(const ViewEffectsConfig&);  // render thread -> game thread, lock-free
void tick_view_effects();                             // game thread: restores hidden smoke GameObjects when no_smoke turns off
}  // namespace game
