
// ================================================================================
// Оригинал опубликован в @imguisource_bot
// TG: ImGui Source - @ImGui_Source_FIXNEY
// TG: shit src 🧨 - @il2cpp_src
// ================================================================================

// Scope-overlay hiding and camera-shake removal hooks (Nuar: installer sub_262A580, handlers sub_2622B0C / sub_2628350 / sub_2628260).
//   SniperScopeComponent.alfg, CollimatorSightComponent.alfg   -> hide the scope CanvasGroup after the game's update      (hide_scope)
//   zah.LateTick + Animator.Play(int)                          -> skip the shake animator's Play while zah ticks           (no_camera_shake)
//   rjd.umdj / rjd.umed (local PlayerAnimationData from main.cpp's lqg.hmij hook) -> put the arms pose back after the game's sway    (no_weapon_sway)
// Non-fatal: a failure leaves the rest of espFULL untouched. Nothing here has been run in the game yet.
#pragma once
#include <cstdint>

namespace game {
struct CameraEffectsConfig { bool hide_scope = false; bool no_camera_shake = false; bool no_weapon_sway = false; };
struct ViewmodelConfig { float x = 0.0f, y = 0.0f, z = 0.0f; bool fov_enabled = false; float fov_value = 45.0f; };
bool install_camera_effects(uintptr_t unity_base);        // false (and logs why) when a hook could not be installed
void publish_camera_effects(const CameraEffectsConfig&);  // render thread -> game thread, lock-free
void publish_viewmodel(const ViewmodelConfig&);           // render thread -> game thread, lock-free (Nuar sub_26395A0 -> 2E411D0..E4)
void observe_local_animation(uintptr_t lqg);              // from the single lqg.hmij hook: remembers the local PlayerAnimationData (lqg+0xA0)
void observe_local_ziy(uintptr_t ziy);                    // from apr.ouni / PlayerReader: remembers local pawn's ziy component
void observe_main_yio(uintptr_t yio);                     // from ntp.ordq: remembers local main camera yio (used by mnx.uoff hook)
void publish_camera_recoil_offset(uintptr_t yio, float pitch, float yaw, bool active); // from AimRuntime (Nuar sub_256A920 -> g_camera_recoil_offset)
void apply_camera_recoil_offset(uintptr_t spr, uintptr_t yio); // from ntp.ordq after original: Nuar sub_2627404 + sub_26218F4
void apply_viewmodel();                                   // from ntp.ordq before original: Nuar sub_262EA30 (arms FOV + bone 54 offset)
bool local_scoped_for_camera(uintptr_t main_yio, bool boe_scoped); // Nuar sub_26234A8 check combined with boe.AimState
}  // namespace game
