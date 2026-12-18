
// ================================================================================
// Release channel: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Second channel: t.me/il2cpp_src (shit src 🧨)
// Telegram bot: t.me/imguisource_bot
// ================================================================================

#include <cassert>
#include <cmath>
#include "core/backtrack.h"
#include "core/aim_control.h"

int main() {
    using namespace aim;

    // 1. dt validation mirrors Nuar sub_252162C / sub_252BC00: [0.0041667, 0.1] s
    assert(!BacktrackTracker::valid_dt(0.004f));
    assert(BacktrackTracker::valid_dt(0.0041667f));
    assert(BacktrackTracker::valid_dt(1.0f / 60.0f));
    assert(BacktrackTracker::valid_dt(0.1f));
    assert(!BacktrackTracker::valid_dt(0.101f));
    assert(!BacktrackTracker::valid_dt(NAN));

    BacktrackTracker bt;
    BacktrackConfig cfg{true, BacktrackConfig::kMaxRecords, BacktrackConfig::kMaxAgeMs};

    // 2. Push 60 records spaced 16 ms apart; ring caps at 50 and age <= 500 ms (~31 records)
    for (int i = 0; i < 60; ++i) {
        bt.push(1, 1000 + uint64_t(i) * 16, 10, 1, {float(i) * 0.1f, 0.0f, 0.0f}, 0.016f, cfg);
    }
    const uint64_t now = 1000 + 59 * 16;
    esp::Vec3 pts[10]{};
    uint8_t offs[10]{};
    const size_t n = bt.collect_history(1, now, 10, 1, cfg, pts, offs, 6);
    assert(n == 6);
    for (size_t i = 0; i < n; ++i) {
        assert(offs[i] == uint8_t(i + 1));
        assert(std::fabs(pts[i].x - float(59 - (i + 1)) * 0.1f) < 1e-4f);
    }

    // 3. find_record returns exact historical pose for offset 1..6 and rejects expired/missing
    esp::Vec3 rec{};
    assert(bt.find_record(1, now, 10, 1, 3, cfg, rec));
    assert(std::fabs(rec.x - float(59 - 3) * 0.1f) < 1e-4f);
    assert(!bt.find_record(1, now, 10, 1, 0, cfg, rec));
    assert(!bt.find_record(1, now + 600, 10, 1, 1, cfg, rec));
    assert(!bt.find_record(2, now, 10, 1, 1, cfg, rec));

    // 4. Generation change clears stale history
    bt.push(2, now + 16, 10, 1, {0.0f, 0.0f, 0.0f}, 0.016f, cfg);
    assert(bt.collect_history(2, now + 16, 10, 1, cfg, pts, offs, 6) == 0);

    // 5. Controller prefers live (backtrack_offset == 0) over historical when cone is equal
    Controller ctrl;
    Config c;
    c.enabled = true;
    c.on_fire = false;
    c.ignore_invulnerable = false;
    c.through_smoke = true;
    c.mode = 2;
    c.fov_degrees = 30.0f;
    c.backtrack = true;
    Frame f;
    f.now_ms = 2000;
    f.generation = 1;
    f.local_alive = true;
    f.input_active = true;
    f.pose.rows[0] = {1, 0, 0};
    f.pose.rows[1] = {0, 1, 0};
    f.pose.rows[2] = {0, 0, 1};
    f.pose.minimum_pitch = -89.f;
    f.pose.maximum_pitch = 89.f;
    f.candidates.push_back({10, {0, 0, 10}, 100, true, true, true, true, false, true, false, 1, false, 0.f, true, 2});
    f.candidates.push_back({10, {0, 0, 10}, 100, true, true, true, true, false, true, false, 1, false, 0.f, true, 0});
    const Decision d = ctrl.update(c, f, 0.016f);
    assert(d.state == State::Ready && d.backtrack_offset == 0);

    return 0;
}
