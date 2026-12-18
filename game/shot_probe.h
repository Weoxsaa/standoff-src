
// ================================================================================
// Source provider: @imguisource_bot
// Channel: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Channel: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

// Shot probe: hooks ahl.hsht (shot ray fill) and uyb.hotl (per-tick WeaponContext Navigation/Accuracy/Recoil update).
//  * learns whether hotl runs between our capture-time spread prediction and the real shot; when it does, the prediction
//    copy is advanced with the same hotl call (otherwise in-air accuracy, which lerps fast, is one tick stale);
//  * compares the real shot ray with the predicted one (dbg log), so No Spread errors are visible in the log;
//  * keeps the first-person WeaponContext.HitTransform so third person can shoot from it.
#pragma once
#include <cstdint>
#include "core/projection.h"

namespace game::shot_probe {

bool install(uintptr_t base);
bool installed();

void set_third_person(bool active);
bool third_person();

// Thread-local markers used by AimRuntime::capture.
struct PredictGuard { PredictGuard(); ~PredictGuard(); };   // our own hsht/hotl calls: pass through, never recorded
void begin_capture(uintptr_t local_ctx);                   // local_ctx = boe + 48
void end_capture();
void set_expected(const esp::Vec3& dir, const float predicted_acc[3]);

// Advance a copied WeaponContext by the hotl call the game will make before the shot (only when learned to be needed).
bool advance_copy(void* ctx_copy, uintptr_t local_ctx);

// The local player (NetObjectId raw), its WeaponContext address (boe + 48), the first-person HitTransform (0 = unknown) and No Spread.
// The real local shot then gets the ray of a context copy with AccuracyContext zeroed (No Spread) and, in third person,
// the first-person HitTransform. The game's own context is never written.
void set_local(uint64_t net_id, uintptr_t ctx, uintptr_t first_person_hit, bool no_spread);

}  // namespace game::shot_probe
