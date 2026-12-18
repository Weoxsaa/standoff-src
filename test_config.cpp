
// ================================================================================
// Source code from @imguisource_bot
// Primary: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Secondary: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#include <cassert>
#include <cstdio>
#include <thread>
#include <atomic>
#include "../src/esp/esp_config.h"
#include "../src/esp/snapshot.h"
int main() {
    esp::VisualsConfig c; esp::apply_defaults(c);
    assert(c.enabled == 1 && c.box_style == 1);
    assert(!c.third_person&&!c.third_person_knife_first_person&&c.third_person_camera_distance==1.6f&&c.third_person_shoulder_offset==0);
    std::string err;
    int n = esp::load_config_text(c, "visuals.box_thickness=9\nvisuals.box_style=3\nvisuals.enemy_box_visible_color=0.1,0.2,0.3,0.4\nvisuals.nope=1\n# c\nvisuals.box=0\n", &err);
    assert(n == 4 && c.box == 0 && c.box_style == 3);
    assert(c.box_thickness <= 4.0f + 1e-6f);               // clamped to schema max (4.0)
    assert(c.enemy_box_visible_color.g > 0.19f && c.enemy_box_visible_color.g < 0.21f);
    assert(err.find("unknown key visuals.nope") != std::string::npos);
    const auto previous = c;
    err.clear();
    assert(esp::load_config_text(c, "visuals.box_thickness=nan\nvisuals.box_style=1oops\nvisuals.enemy_box_visible_color=1,0,inf,1\nvisuals.enemy_box_visible_color=1,0,0,1oops\nvisuals.box=inf\n", &err) == 0);
    assert(c.box == previous.box && c.box_style == previous.box_style && c.box_thickness == previous.box_thickness);
    assert(c.enemy_box_visible_color.g == previous.enemy_box_visible_color.g);
    esp::WorldSnapshot s; s.screen = {1920, 1080}; s.timestamp_ms = 1000;
    assert(esp::snapshot_usable(s, 1500) && !esp::snapshot_usable(s, 1501) && !esp::snapshot_usable(s, 999));
    s.screen = {0, 1080}; assert(!esp::snapshot_usable(s, 1000));
    // The publication boundary is tested independently of any game process.
    esp::SnapshotBuffer buf;
    assert(!buf.latest());
    std::atomic<bool> done{false};
    std::thread producer([&] {
        for (uint32_t n = 1; n <= 1000; ++n) {
            auto scene = std::make_shared<esp::WorldSnapshot>();
            scene->frame_id = n;
            scene->timestamp_ms = 1000 + n;
            scene->screen = {1920,1080};
            scene->players.resize(n % 65);
            for (auto& p : scene->players) p.id = n;
            buf.publish(std::move(scene));
        }
        done.store(true);
    });
    do {
        auto scene = buf.latest();
        if (scene) {
            assert(scene->timestamp_ms == 1000 + scene->frame_id);
            assert(scene->players.size() == scene->frame_id % 65);
            for (const auto& p : scene->players) assert(p.id == scene->frame_id);
        }
    } while (!done.load());
    producer.join();
    auto old = buf.latest();
    assert(old && old->frame_id == 1000);
    auto empty = std::make_shared<esp::WorldSnapshot>();
    empty->screen = {1920,1080};
    empty->timestamp_ms = 2001;
    buf.publish(empty);
    assert(buf.latest()->players.empty() && old->players.size() == 1000 % 65);
    buf.publish(nullptr);
    assert(!buf.latest());
    std::puts("config/snapshot tests passed (1000 concurrent publications, empty and unavailable source)");
}
