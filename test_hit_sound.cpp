
// ================================================================================
// Источник: @imguisource_bot | ImGui Source: @ImGui_Source_FIXNEY | shit src 🧨: @il2cpp_src
// ================================================================================

#include "core/hit_sound.h"
#include "esp/esp_config.h"
#include "ui/nuar/bind.h"
#include "ui/nuar/model.h"

namespace nuar { void build_model(Model&, Store&); }

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace hitsound;

namespace {

bool has_energy(PcmView v) {
    if (!v.data || v.size < 1000) return false;
    int32_t peak = 0;
    double sum_sq = 0.0;
    for (size_t i = 0; i < v.size; ++i) {
        const int32_t s = v.data[i];
        peak = std::max(peak, s < 0 ? -s : s);
        sum_sq += double(s) * double(s);
    }
    const double rms = std::sqrt(sum_sq / double(v.size));
    return peak > 5000 && rms > 200.0;
}

}  // namespace

int main() {
    assert(kSampleRate == 44100);
    assert(kPresetCount == 15);
    assert(kComboCount == 16);

    assert(normalize_mode(-5) == 0);
    assert(normalize_mode(0) == 0);
    assert(normalize_mode(16) == 0);
    assert(normalize_mode(99) == 0);
    for (int id = 1; id <= kPresetCount; ++id) assert(normalize_mode(id) == id);

    assert(!pcm_view(0).data && pcm_view(0).size == 0);
    assert(!pcm_view(16).data && pcm_view(16).size == 0);
    assert(generate_pcm(0).empty());
    assert(generate_pcm(-1).empty());
    assert(generate_pcm(16).empty());

    const char* expected_names[15] = {
        "hit", "xp", "applepay", "oof", "oof2",
        "error", "hitmarker", "hit2", "headshot", "osu",
        "discord", "sonic", "ping", "coin", "cash",
    };
    const size_t expected_samples[15] = {
        7349, 18489, 38704, 13978, 13723,
        35798, 7363, 16411, 71944, 6188,
        13401, 35898, 59217, 40794, 66737,
    };

    for (int id = 1; id <= kPresetCount; ++id) {
        assert(std::strcmp(preset_name(id), expected_names[id - 1]) == 0);
        const PcmView view = pcm_view(id);
        assert(view.size == expected_samples[id - 1]);
        assert(has_energy(view));
        const auto vec = generate_pcm(id);
        assert(vec.size() == view.size);
        assert(std::memcmp(vec.data(), view.data, view.size * sizeof(int16_t)) == 0);
    }

    // Verify Nuar UI combo <-> config bijection matches off_2A6FDF8 & qword_87CA48.
    assert(std::strcmp(combo_label(0), "Без звука") == 0);
    assert(std::strcmp(combo_label(4), "hitmarker") == 0);
    assert(std::strcmp(combo_label(12), "oof") == 0);
    assert(std::strcmp(combo_label(15), "headshot") == 0);
    for (int i = 0; i < kComboCount; ++i) {
        const int cfg = combo_to_cfg(i);
        assert(cfg >= 0 && cfg <= kPresetCount);
        assert(cfg_to_combo(cfg) == i);
    }
    assert(combo_to_cfg(4) == 7);   // hitmarker
    assert(combo_to_cfg(12) == 4);  // oof
    assert(combo_to_cfg(15) == 9);  // headshot
    assert(combo_to_cfg(-1) == 0);
    assert(combo_to_cfg(16) == 0);
    assert(cfg_to_combo(-1) == 0);
    assert(cfg_to_combo(16) == 0);

    // Round-trip every hitsound through UI Store <-> VisualsConfig binding and verify menu options.
    nuar::Model m;
    nuar::Store store;
    nuar::build_model(m, store);
    bool found_combo = false;
    for (const auto& sec : m.sections) {
        for (const auto& tab : sec.tabs) {
            for (const auto& card : tab.page.col[1]) {
                for (const auto& row : card.rows) {
                    if (row.key != "cmb.sound") continue;
                    found_combo = true;
                    assert(int(row.opts.size()) == kComboCount);
                    for (int i = 0; i < kComboCount; ++i) assert(row.opts[size_t(i)] == combo_label(i));
                }
            }
        }
    }
    assert(found_combo);

    for (int id = 0; id <= kPresetCount; ++id) {
        esp::VisualsConfig cfg{};
        esp::apply_defaults(cfg);
        cfg.hit_sound = id;
        nuar::init_store_from_config(store, cfg, false);
        const auto* v = store.find("cmb.sound");
        assert(v && int(std::lround(v->v[0])) == cfg_to_combo(id));
        esp::VisualsConfig out{};
        esp::apply_defaults(out);
        nuar::apply_to_config(store, out);
        assert(out.hit_sound == id);
    }

    std::puts("hit sound tests passed");
    return 0;
}
