
// ================================================================================
// TG Links: bot=t.me/imguisource_bot main=t.me/ImGui_Source_FIXNEY extra=t.me/il2cpp_src
// ================================================================================

// Installs the ubg.vhzb detour that swaps weapon skins through the WeaponMeta registry (see weapon_meta.h).
// Non-fatal: a failure leaves the rest of espFULL untouched.
#pragma once
#include <cstdint>
#include <functional>

#include "skin_override.h"

namespace game {
// `owner`: WeaponMetaData.OwnerId of the LOCAL player (0..255) forced by the user, or -1 = derive it from the local player object
//   (set_skin_local_player + wm::local_owner, docs/NUAR_SKINCHANGER.md D). When neither is available nothing is swapped.
// `debug`: log every distinct (owner, weapon, meta id, skin id) seen by the detour, and the swapper's counters once in a while.
// Returns false (and logs why) when the hook is not installed.
// `mode`: which snapshot lists are swapped, 0 = only the local player's ubg system (default), 1 = registry-entry owner, 2 = everything (diagnostics); see skin_hook.cpp.
bool install_skin_hook(uintptr_t unity_base, SkinOverride* table, int owner, bool debug, int mode = 0);
// Called from the apr.ouni detour with the local player's object (fires only for the local player).
void set_skin_local_player(uintptr_t apr);
// Observe-only diagnostics (control file espfull.observe): log what the game's weapon object, the registry and the animation data hold, change nothing.
void set_skin_observe(bool on);
// Shares the single lqg.hmij hook with Third Person; calls original exactly once.
void skin_animation(void* self,const std::function<void()>& original);
}
