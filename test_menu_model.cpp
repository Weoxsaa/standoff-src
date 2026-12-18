
// ================================================================================
// Source archive verified by @imguisource_bot
// Channels:
// - ImGui Source (t.me/ImGui_Source_FIXNEY)
// - shit src 🧨 (t.me/il2cpp_src)
// ================================================================================

#include "ui/nuar/model.h"
#include "ui/nuar/store.h"
#include <cassert>
#include <cstdio>

namespace nuar { void build_model(Model&, Store&); }

int main() {
    nuar::Model model;
    nuar::Store store;
    nuar::build_model(model, store);
    size_t rows = 0;
    auto check_page = [&](const nuar::Page& page) {
        for (const auto& col : page.col) for (const auto& card : col) {
            if (!card.toggle_key.empty()) assert(store.find(card.toggle_key));
            for (const auto& row : card.rows) {
                ++rows;
                if (!row.key.empty() && row.t != nuar::RowT::Button) assert(store.find(row.key));
                if (!row.color_key.empty()) assert(store.find(row.color_key));
                if (!row.color_key2.empty()) assert(store.find(row.color_key2));
            }
        }
    };
    for (const auto& section : model.sections) {
        check_page(section.page);
        for (const auto& tab : section.tabs) check_page(tab.page);
    }
    for (const auto& detail : model.details) check_page(detail.page);
    check_page(model.settings);
    nuar::Store restored = store;
    assert(restored.load(store.dump()) == static_cast<int>(store.defaults().size()));
    std::printf("menu model: %zu sections, %zu details, %zu rows, %zu settings\n", model.sections.size(), model.details.size(), rows, store.defaults().size());
}
