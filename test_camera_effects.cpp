
// ================================================================================
// TG Links: bot=t.me/imguisource_bot main=t.me/ImGui_Source_FIXNEY extra=t.me/il2cpp_src
// ================================================================================

#include "core/camera_effects.h"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

struct FakeApi {
    std::map<uint64_t, uint64_t> mem;          // object+offset -> value
    std::map<uint64_t, float> alpha;
    std::map<uint64_t, bool> dead;
    std::map<uint64_t, bool> has_neutral;
    std::vector<std::string> log;
    bool alive(uint64_t o) { return camfx_managed(o) && !dead[o]; }
    static bool camfx_managed(uint64_t p) { return p > 0x100000000ull && (p & 7) == 0; }
    bool read_u64(uint64_t a, uint64_t& out) { auto it = mem.find(a); if (it == mem.end()) return false; out = it->second; return true; }
    float get_alpha(uint64_t g) { return alpha[g]; }
    void set_alpha(uint64_t g, float v) { alpha[g] = v; log.push_back("set " + std::to_string(v)); }
    bool has_state(uint64_t, int layer, int hash) { log.push_back("has"); return layer == 0 && hash == camfx::kNeutralStateHash && has_neutral[1]; }
    void play(uint64_t, int hash, int layer, float t) { log.push_back("play " + std::to_string(hash) + " " + std::to_string(layer) + " " + std::to_string(t)); }
    void update(uint64_t, float dt) { log.push_back("update " + std::to_string(dt)); }
};


struct SwayApi {
    std::map<uint64_t, sway::Vec3> pos, eul;
    std::map<uint64_t, bool> dead;
    std::vector<std::string> log;
    bool alive(uint64_t o) { return o > 0x100000000ull && (o & 7) == 0 && !dead[o]; }
    sway::Vec3 get_position(uint64_t t) { return pos[t]; }
    sway::Vec3 get_euler(uint64_t t) { return eul[t]; }
    void set_position(uint64_t t, sway::Vec3 v) { pos[t] = v; log.push_back("pos"); }
    void set_euler(uint64_t t, sway::Vec3 v) { eul[t] = v; log.push_back("euler"); }
};
static void sway_tests() {
    const uint64_t anim = 0x400000000ull, shaker = 0x400000100ull, yio = 0x400000200ull, tr = 0x400000300ull;
    std::map<uint64_t, uint64_t> mem; std::map<uint64_t, uint8_t> mem8;
    mem8[anim + sway::kAnimIsFirstPerson] = 1; mem[anim + sway::kAnimArmsShaker] = shaker; mem[anim + sway::kAnimArmsCamera] = yio;
    auto r8 = [&](uint64_t a, uint8_t& o) { auto it = mem8.find(a); if (it == mem8.end()) return false; o = it->second; return true; };
    auto r64 = [&](uint64_t a, uint64_t& o) { auto it = mem.find(a); if (it == mem.end()) return false; o = it->second; return true; };
    assert(sway::is_local_arms(anim, shaker, yio, r8, r64));
    assert(!sway::is_local_arms(anim, shaker + 8, yio, r8, r64));        // another shaker (a remote player's arms)
    assert(!sway::is_local_arms(anim, shaker, yio + 8, r8, r64));        // another yio
    assert(!sway::is_local_arms(0, shaker, yio, r8, r64));
    assert(!sway::is_local_arms(anim, 0, yio, r8, r64));
    mem8[anim + sway::kAnimIsFirstPerson] = 0; assert(!sway::is_local_arms(anim, shaker, yio, r8, r64));   // third person: leave the arms alone
    mem8[anim + sway::kAnimIsFirstPerson] = 2; assert(!sway::is_local_arms(anim, shaker, yio, r8, r64));
    {   // pose guard: what the original changed is put back; nothing happens when the arms stopped being local, the Transform died, or values were bad
        SwayApi api; api.pos[tr] = {1, 2, 3}; api.eul[tr] = {4, 5, 6};
        sway::PoseGuard<SwayApi> g; assert(g.capture(tr, api));
        api.pos[tr] = {9, 9, 9}; api.eul[tr] = {8, 8, 8};
        g.restore(tr, true, api);
        assert(api.pos[tr].x == 1 && api.pos[tr].z == 3 && api.eul[tr].y == 5 && api.log.size() == 2);
        api.log.clear(); api.pos[tr] = {7, 7, 7}; g.restore(tr, false, api); assert(api.log.empty() && api.pos[tr].x == 7);
        api.dead[tr] = true; g.restore(tr, true, api); assert(api.log.empty());
        sway::PoseGuard<SwayApi> bad; api.dead[tr] = false; api.pos[tr] = {NAN, 0, 0}; assert(!bad.capture(tr, api)); bad.restore(tr, true, api); assert(api.log.empty());
        sway::PoseGuard<SwayApi> dead; api.dead[tr] = true; assert(!dead.capture(tr, api));
    }
    {   // yio bytes: finite check on both Vec3
        float good[6] = {1, 2, 3, 4, 5, 6}, bad[6] = {1, 2, 3, 4, INFINITY, 6};
        sway::YioPose p;
        assert(p.capture(yio, [&](uint64_t a, void* d, size_t n) { if (a != yio + 16 || n != 24) return false; std::memcpy(d, good, n); return true; }) && p.v[5] == 6);
        assert(!p.capture(yio, [&](uint64_t, void* d, size_t n) { std::memcpy(d, bad, n); return true; }) && !p.valid);
        assert(!p.capture(yio, [&](uint64_t, void*, size_t) { return false; }));
        assert(!p.capture(0x1000, [&](uint64_t, void*, size_t) { return true; }));
    }
}

int main() {
    const uint64_t self = 0x200000000ull, group = 0x200000100ull;
    {   // hide: after the original the group is zeroed and its alpha remembered; before the next original the alpha comes back
        FakeApi api; api.mem[self + camfx::kScopeGroupOffset] = group; api.alpha[group] = 0.75f;
        camfx::ScopeHider<FakeApi> h;
        h.after(self, true, api);
        assert(api.alpha[group] == 0.0f && h.applied() && h.saved() == 0.75f);
        h.before(api);
        assert(api.alpha[group] == 0.75f && !h.applied());
        h.before(api); assert(api.alpha[group] == 0.75f);                 // idempotent
    }
    {   // somebody else changed the alpha in between: it is left alone
        FakeApi api; api.mem[self + camfx::kScopeGroupOffset] = group; api.alpha[group] = 1.0f;
        camfx::ScopeHider<FakeApi> h; h.after(self, true, api);
        api.alpha[group] = 0.4f; h.before(api);
        assert(api.alpha[group] == 0.4f && !h.applied());
    }
    {   // disabled, bad this, missing / dead group, NaN alpha: nothing is touched
        FakeApi api; camfx::ScopeHider<FakeApi> h;
        api.mem[self + camfx::kScopeGroupOffset] = group; api.alpha[group] = 1.0f;
        h.after(self, false, api); assert(api.alpha[group] == 1.0f && !h.applied());
        h.after(0x1000, true, api); assert(!h.applied());
        h.after(0x200000004ull, true, api); assert(!h.applied());          // misaligned
        FakeApi miss; h.after(self, true, miss); assert(!h.applied());
        api.dead[group] = true; h.after(self, true, api); assert(api.alpha[group] == 1.0f && !h.applied());
        api.dead[group] = false; api.alpha[group] = NAN; h.after(self, true, api); assert(!h.applied());
    }
    {   // group destroyed between the two calls: restore is skipped without touching it
        FakeApi api; api.mem[self + camfx::kScopeGroupOffset] = group; api.alpha[group] = 0.5f;
        camfx::ScopeHider<FakeApi> h; h.after(self, true, api);
        api.dead[group] = true; api.log.clear(); h.before(api);
        assert(api.log.empty() && !h.applied());
    }
    {   // shake: Play is skipped only for the published animator while enabled
        assert(camfx::skip_play(0x300000000ull, 0x300000000ull, true));
        assert(!camfx::skip_play(0x300000000ull, 0x300000000ull, false));
        assert(!camfx::skip_play(0x300000008ull, 0x300000000ull, true));
        assert(!camfx::skip_play(0, 0, true));
    }
    {   // shake reset: once per (animator, generation); needs the neutral state; dead animators are refused
        FakeApi api; api.has_neutral[1] = true; const uint64_t anim = 0x300000000ull;
        camfx::ShakeReset<FakeApi> r;
        assert(r.ready(anim, 1, api));
        assert(api.log.size() == 3 && api.log[0] == "has" && api.log[1].rfind("play 1432961145 0", 0) == 0 && api.log[2].rfind("update 0.0", 0) == 0);
        api.log.clear(); assert(r.ready(anim, 1, api) && api.log.empty());         // cached
        assert(r.ready(anim, 2, api) && api.log.size() == 3);                       // new generation
        api.log.clear(); assert(r.ready(anim + 8, 2, api) && api.log.size() == 3);  // new animator
        api.dead[anim + 8] = true; api.log.clear(); assert(!r.ready(anim + 8, 2, api) && api.log.empty());
        FakeApi none; camfx::ShakeReset<FakeApi> r2; assert(!r2.ready(anim, 1, none) && none.log.size() == 1);  // no neutral state: only the probe, nothing played
    }
    sway_tests();
    {   // compute_camera_fov (exact Nuar sub_2626228)
        float out = 0.0f;
        assert(camfx::compute_camera_fov(false, false, 60.0f, 85.0f, out) && std::fabs(out - 60.0f) < 1e-4f);
        assert(camfx::compute_camera_fov(false, true, 15.0f, 85.0f, out) && std::fabs(out - 60.0f) < 1e-4f);  // remove_scope_zoom without custom FOV -> 60
        assert(camfx::compute_camera_fov(true, true, 15.0f, 85.0f, out) && std::fabs(out - 85.0f) < 1e-4f);   // remove_scope_zoom with custom FOV -> wanted
        assert(camfx::compute_camera_fov(true, false, 60.0f, 85.0f, out) && std::fabs(out - 85.0f) < 1e-3f);  // base=60 -> wanted
        assert(camfx::compute_camera_fov(true, false, 20.0f, 85.0f, out) && out > 20.0f && out < 40.0f);      // zoomed base scaled proportionally
        assert(!camfx::compute_camera_fov(true, false, 0.0f, 85.0f, out));
        assert(!camfx::compute_camera_fov(true, false, NAN, 85.0f, out));
        assert(!camfx::compute_camera_fov(true, false, 60.0f, 180.0f, out));
    }
    {   // ViewmodelController (Nuar sub_262EA30): ArmsCamera yio+72 FOV + restore, UpperChest bone 54 + rge.hgiz offset
        struct FakeVmApi {
            std::map<uint64_t, uint8_t> u8;
            std::map<uint64_t, uint64_t> u64;
            std::map<uint64_t, float> f32;
            std::map<uint64_t, viewmodel::ValueTransform> vt;
            std::map<uint64_t, sway::Vec3> pos;
            std::map<uint64_t, bool> dead;
            uint64_t bone = 0;
            int last_bone_idx = -1;
            bool alive(uint64_t o) const { return o > 0x100000000ull && (o & 7) == 0 && !dead.count(o); }
            bool read_u8(uint64_t a, uint8_t& o) const { auto i = u8.find(a); if (i == u8.end()) return false; o = i->second; return true; }
            bool read_u64(uint64_t a, uint64_t& o) const { auto i = u64.find(a); if (i == u64.end()) return false; o = i->second; return true; }
            bool read_f32(uint64_t a, float& o) const { auto i = f32.find(a); if (i == f32.end()) return false; o = i->second; return true; }
            bool write_f32(uint64_t a, float v) { f32[a] = v; return true; }
            bool read_vt(uint64_t a, viewmodel::ValueTransform& o) const { auto i = vt.find(a); if (i == vt.end()) return false; o = i->second; return true; }
            uint64_t get_bone_transform(uint64_t, int32_t idx) { last_bone_idx = idx; return bone; }
            viewmodel::ValueTransform compose(viewmodel::ValueTransform child, viewmodel::ValueTransform parent) const {
                // Simple 90-deg yaw rotation around Y for test: (x,y,z) -> (z, y, -x) + parent.pos
                return {{parent.pos.x + child.pos.z, parent.pos.y + child.pos.y, parent.pos.z - child.pos.x}, parent.rot};
            }
            sway::Vec3 get_position(uint64_t t) const { auto i = pos.find(t); return i == pos.end() ? sway::Vec3{NAN, NAN, NAN} : i->second; }
            void set_position(uint64_t t, sway::Vec3 v) { pos[t] = v; }
        };
        const uint64_t anim = 0x500000000ull, yio = 0x500000100ull, ziy = 0x500000200ull, bind = 0x500000300ull, animator = 0x500000400ull, bone = 0x500000500ull;
        FakeVmApi api;
        api.u8[anim + viewmodel::kAnimIsFirstPerson] = 1;
        api.u64[anim + viewmodel::kAnimArmsCamera] = yio;
        api.f32[yio + viewmodel::kYioFovOffset] = 60.0f;
        api.vt[yio + viewmodel::kYioPoseOffset] = {{10.0f, 2.0f, 3.0f}, {0.0f, 90.0f, 0.0f}};
        api.u64[ziy + viewmodel::kZiyBindingsOffset] = bind;
        api.u64[bind + viewmodel::kBindingsAnimatorOffset] = animator;
        api.bone = bone;
        api.pos[bone] = {10.0f, 1.5f, 3.0f};

        viewmodel::ViewmodelController<FakeVmApi> vm;
        viewmodel::Config cfg;
        // All off: untouched
        assert(!vm.apply(anim, ziy, cfg, api) && api.f32[yio + viewmodel::kYioFovOffset] == 60.0f);
        // Enable FOV + offset
        cfg.fov_enabled = true; cfg.fov_value = 78.0f;
        cfg.x = 0.2f; cfg.y = -0.1f; cfg.z = 0.3f;
        assert(vm.apply(anim, ziy, cfg, api));
        assert(api.f32[yio + viewmodel::kYioFovOffset] == 78.0f && vm.fov_applied() && vm.fov_saved() == 60.0f);
        assert(api.last_bone_idx == viewmodel::kUpperChestBone);
        // composed - parent.pos = (0.3, -0.1, -0.2); added to bone (10, 1.5, 3) -> (10.3, 1.4, 2.8)
        assert(std::fabs(api.pos[bone].x - 10.3f) < 1e-4f && std::fabs(api.pos[bone].y - 1.4f) < 1e-4f && std::fabs(api.pos[bone].z - 2.8f) < 1e-4f);
        // Third person (IsFirstPerson == 0): skipped
        api.u8[anim + viewmodel::kAnimIsFirstPerson] = 0;
        assert(!vm.apply(anim, ziy, cfg, api));
        api.u8[anim + viewmodel::kAnimIsFirstPerson] = 1;
        // Disable FOV: original 60 restored
        cfg.fov_enabled = false; cfg.x = cfg.y = cfg.z = 0.0f;
        assert(vm.apply(anim, ziy, cfg, api));
        assert(api.f32[yio + viewmodel::kYioFovOffset] == 60.0f && !vm.fov_applied());
    }
    // mnx.uoff (registry 85 / sub_2627E1C): skip local recoil kick when no_camera_shake is on.
    {
        std::map<uint64_t, uint64_t> mem;
        const uint64_t mnx = 0x600000000ull, vvh = 0x600000100ull, yio = 0x600000200ull, other_yio = 0x600000300ull;
        mem[mnx + camfx::kMnxViewStateOffset] = vvh;
        mem[vvh + camfx::kVvhMainYioOffset] = yio;
        auto rd = [&](uint64_t a, uint64_t& o) { auto i = mem.find(a); if (i == mem.end()) return false; o = i->second; return true; };
        assert(camfx::skip_recoil_kick(mnx, yio, true, rd));
        assert(!camfx::skip_recoil_kick(mnx, yio, false, rd));
        assert(!camfx::skip_recoil_kick(mnx, other_yio, true, rd));
    }
    // CameraRecoilCancel (sub_2627404 + sub_26218F4): subtract applied recoil offset from camera euler, restore on disable if untouched.
    {
        struct FakeCancelApi {
            std::map<uint64_t, uint64_t> u64;
            std::map<uint64_t, std::array<float, 3>> vec3;
            std::map<uint64_t, std::array<float, 3>> euler;
            bool alive(uint64_t o) const { return o > 0x100000000ull && (o & 7) == 0; }
            bool read_u64(uint64_t a, uint64_t& o) const { auto i = u64.find(a); if (i == u64.end()) return false; o = i->second; return true; }
            bool read_vec3(uint64_t a, float o[3]) const { auto i = vec3.find(a); if (i == vec3.end()) return false; o[0] = i->second[0]; o[1] = i->second[1]; o[2] = i->second[2]; return true; }
            bool get_euler(uint64_t t, float o[3]) const { auto i = euler.find(t); if (i == euler.end()) return false; o[0] = i->second[0]; o[1] = i->second[1]; o[2] = i->second[2]; return true; }
            void set_euler(uint64_t t, const float v[3]) { euler[t] = {v[0], v[1], v[2]}; }
        };
        const uint64_t spr = 0x700000000ull, yio = 0x700000100ull, qawl = 0x700000200ull;
        FakeCancelApi api;
        api.u64[spr + camfx::kSprTransformOffset] = qawl;
        api.vec3[yio + camfx::kYioEulerOffset] = {10.0f, 45.0f, 0.0f};
        api.euler[qawl] = {10.0f, 45.0f, 0.0f};

        camfx::CameraRecoilCancel<FakeCancelApi> cancel;
        camfx::RecoilCameraOffset off{yio, 2.5f, -1.0f, true};
        assert(cancel.apply(spr, yio, true, off, api) && cancel.applied());
        assert(std::fabs(api.euler[qawl][0] - 7.5f) < 1e-4f && std::fabs(api.euler[qawl][1] - 46.0f) < 1e-4f);
        // Disable no_shake: restores yio.wnvc.euler (10, 45, 0) since Transform was not modified externally
        assert(!cancel.apply(spr, yio, false, off, api) && !cancel.applied());
        assert(std::fabs(api.euler[qawl][0] - 10.0f) < 1e-4f && std::fabs(api.euler[qawl][1] - 45.0f) < 1e-4f);
        // Re-apply, then game modifies Transform externally -> restore must NOT clobber the game's new euler
        assert(cancel.apply(spr, yio, true, off, api));
        api.euler[qawl] = {20.0f, 90.0f, 0.0f};
        assert(!cancel.apply(spr, yio, false, off, api));
        assert(std::fabs(api.euler[qawl][0] - 20.0f) < 1e-4f && std::fabs(api.euler[qawl][1] - 90.0f) < 1e-4f);
    }
    std::puts("camera effects tests passed (scope alpha restore, shake skip/reset/mnx.uoff/recoil_cancel, weapon sway, compute_camera_fov, viewmodel)");
}
