
// ================================================================================
// Find more on @imguisource_bot | @ImGui_Source_FIXNEY | @il2cpp_src
// ================================================================================

#include "game/visibility.h"
#include <cassert>
#include <cstdio>
using namespace game;
using esp::Vec3;
int main() {
    int calls = 0;
    const Vec3 eye{0, 1.6f, 0}, feet{0, 0, 20}, head{0, 1.6f, 20};
    // open space: the first ray (head) is free
    { calls = 0; BlockedFn open = [&](const Vec3&, const Vec3&) { ++calls; return false; }; assert(target_visible(eye, feet, head, open) && calls == 1); }
    // a wall at z=10 blocks everything
    BlockedFn wall = [&](const Vec3& a, const Vec3& b) { ++calls; return (a.z < 10 && b.z > 10); };
    { calls = 0; assert(!target_visible(eye, feet, head, wall) && calls == 3); }
    // low cover: blocks only rays that pass below y=1.0 at z=10 -> head is seen
    BlockedFn cover = [&](const Vec3& a, const Vec3& b) { const float t = (10 - a.z) / (b.z - a.z); return b.z > 10 && a.z < 10 && (a.y + (b.y - a.y) * t) < 1.0f; };
    assert(target_visible(eye, feet, head, cover));
    // the ray stops 0.45 m before the point: it never reaches the target's own position
    { Vec3 lastb{}; BlockedFn rec = [&](const Vec3&, const Vec3& b) { lastb = b; return false; }; target_visible(eye, feet, head, rec); assert(std::fabs(lastb.z - (20 - kBackoff)) < 0.01f); }
    // a target next to the eye is visible without any ray; a degenerate (zero) distance is not
    { calls = 0; BlockedFn f = [&](const Vec3&, const Vec3&) { ++calls; return true; }; assert(target_visible(eye, {0, 0, 0.2f}, {0, 1.6f, 0.2f}, f) && calls == 0); assert(!point_visible(eye, eye, f)); }
    // cache: ray at most every 50 ms, a visible sample is held 150 ms
    { VisibilityCache c; calls = 0; bool block = false;
      BlockedFn f = [&](const Vec3&, const Vec3&) { ++calls; return block; };
      assert(c.query(7, 1000, eye, feet, head, f) && calls == 1);
      block = true;
      assert(c.query(7, 1020, eye, feet, head, f) && calls == 1);        // inside the period: cached
      assert(c.query(7, 1060, eye, feet, head, f) && calls == 4);        // re-tested (3 rays, all blocked) but the hold keeps it visible
      assert(!c.query(7, 1200, eye, feet, head, f) && calls == 7);       // hold (150 ms after 1000) is over
      std::unordered_map<uint64_t, bool> keep{{9, true}}; c.retain_only(keep); assert(c.entries.empty()); }
    std::puts("visibility tests passed");
}
