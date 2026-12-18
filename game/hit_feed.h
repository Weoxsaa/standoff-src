
// ================================================================================
// Find more on @imguisource_bot | @ImGui_Source_FIXNEY | @il2cpp_src
// ================================================================================

// Hit feedback source: hooks byn.hnav(this, DamageData&) (RVA 0xA489654, Nuar registry row 176, handler sub_25E3938) and records every damage
// event whose Producer is the local player. The events feed the hit marker, the damage text and the hit log (esp/draw_hits.cpp).
#pragma once
#include <cstdint>

#include "../core/hit_feed.h"

namespace game {

bool install_hit_feed(uintptr_t unity_base);
hitfeed::Store& hit_store();
// Actor id (OwnerId) of the local player; 0 = unknown, then no event is recorded. Called by the producer every frame.
void set_hit_local_owner(uint8_t owner);

}  // namespace game
