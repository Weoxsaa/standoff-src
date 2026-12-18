
// ================================================================================
// Bot: @imguisource_bot | TG: @ImGui_Source_FIXNEY & @il2cpp_src
// ================================================================================

#include "core/view_effects.h"
#include <cassert>
#include <cstdio>
#include <map>
using namespace view;
int main() {
  std::map<uint64_t, uint64_t> mem;
  auto rd = [&](uint64_t a, uint64_t& v) { auto it = mem.find(a); if (it == mem.end()) return false; v = it->second; return true; };
  assert(!managed_pointer(0) && !managed_pointer(0x100000000ull) && managed_pointer(0x100000008ull) && !managed_pointer(0x100000004ull) && !managed_pointer(0x100000001ull));
  const uint64_t self = 0x7000001000ull, pool = 0x7000002000ull;
  mem[self + 16] = 0xdeadbeef0ull;            // native handle set
  mem[self + 144] = pool;                     // blind pool
  mem[self + 128] = pool;                     // smoke pool
  assert(unity_alive(self, rd));
  assert(should_hide(Effect::Blind, true, self, rd) && should_hide(Effect::Smoke, true, self, rd));
  assert(!should_hide(Effect::Blind, false, self, rd) && !should_hide(Effect::Smoke, false, self, rd));
  mem[self + 16] = 0;                          // destroyed Unity object: never touch it
  assert(!unity_alive(self, rd) && !should_hide(Effect::Blind, true, self, rd));
  mem[self + 16] = 1;
  mem[self + 144] = 0;                         // pool not created yet: let the original run
  assert(!should_hide(Effect::Blind, true, self, rd) && should_hide(Effect::Smoke, true, self, rd));
  mem[self + 128] = 0x7000002004ull;           // misaligned pointer
  assert(!should_hide(Effect::Smoke, true, self, rd));
  assert(!should_hide(Effect::Blind, true, 0x7000009000ull, rd));   // unreadable object: fail closed
  assert(!should_hide(Effect::Blind, true, 0x10, rd));              // not a managed pointer

  // World smoke particle hider (ufb.bkaq, WeaponId == 92)
  {
    struct FakeSmokeApi {
      std::map<uint64_t, uint64_t> comp_to_go;
      std::map<uint64_t, bool> active;
      std::map<uint64_t, bool> dead;
      bool alive(uint64_t o) const { return o > 0x100000000ull && (o & 7) == 0 && !dead.count(o); }
      uint64_t get_game_object(uint64_t c) const { auto i = comp_to_go.find(c); return i == comp_to_go.end() ? 0 : i->second; }
      bool get_active_self(uint64_t go) const { auto i = active.find(go); return i != active.end() && i->second; }
      void set_active(uint64_t go, bool v) { active[go] = v; }
    };
    FakeSmokeApi api;
    const uint64_t ps1 = 0x800000100ull, go1 = 0x800000200ull;
    const uint64_t ps2 = 0x800000300ull, go2 = 0x800000400ull;
    api.comp_to_go[ps1] = go1; api.active[go1] = true;
    api.comp_to_go[ps2] = go2; api.active[go2] = true;

    SmokeWorldHider<FakeSmokeApi> hider;
    // Non-smoke grenade (e.g. flash 91) ignored
    assert(!hider.on_spawn(91, ps1, true, api) && api.active[go1] && hider.tracked() == 0);
    // Smoke disabled -> ignored
    assert(!hider.on_spawn(92, ps1, false, api) && api.active[go1] && hider.tracked() == 0);
    // Smoke enabled -> hides go1 and tracks it; repeat call deduplicates
    assert(hider.on_spawn(92, ps1, true, api) && !api.active[go1] && hider.tracked() == 1);
    assert(hider.on_spawn(92, ps1, true, api) && hider.tracked() == 1);
    assert(hider.on_spawn(92, ps2, true, api) && !api.active[go2] && hider.tracked() == 2);
    // go2 dies before restore; only live go1 should be restored
    api.dead[go2] = true;
    assert(hider.restore_all(api) == 1 && api.active[go1] && !api.active[go2] && hider.tracked() == 0);
  }
  std::puts("view_effects tests passed (HUD blind/smoke + world SmokeWorldHider)"); return 0;
}
