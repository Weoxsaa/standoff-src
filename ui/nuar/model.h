
// ================================================================================
// Бот с сурсами: @imguisource_bot
// Основной канал (ImGui Source): @ImGui_Source_FIXNEY
// Дополнительный канал (shit src 🧨): @il2cpp_src
// ================================================================================

// Declarative description of the menu: sections (bottom navigation) -> tabs (top) -> two columns of cards -> rows, plus detail pages opened by
// rows with an arrow. Filled in pages.cpp from the real Nuar menu (screenshots of every page of the running app, text from its own resources).
#pragma once
#include <string>
#include <vector>

namespace nuar {

enum class RowT {
    Toggle,        // label + switch (whole row toggles)
    ToggleChev,    // label [value >] + switch; tapping the row opens `detail`
    ToggleColor,   // label [colour] + switch
    ToggleDot,     // label [dot] [>] + switch  (value dot = colour of `color_key`)
    Chev,          // label [value >] (no switch)
    Combo,         // label + drop-down field
    Slider,        // label, value, track
    Segment,       // segmented control
    ColorOnly,     // label + colour swatch
    ToggleColor2,  // label [colour][colour] + switch (hitboxes: visible / hidden)
    IconHeader,    // eye / eye-off column captions above two colour columns
    SubTitle,      // plain dim caption line
    Button,        // full-width button row (label centred); `key` names an action handled by the menu
    Info,          // dim text line (settings page)
    Palette,       // row of accent colour circles (settings page)
    SwatchPick,    // label + the accent swatch (opens a colour picker)
};

struct Row {
    RowT t{};
    std::string label, key, color_key, color_key2, detail, value_key;   // value_key: combo setting shown as the dim value of a ToggleChev/Chev row
    std::vector<std::string> opts;                           // Combo / Segment options (also the value texts for value_key)
    float lo = 0, hi = 1, def = 0, step = 0;                 // Slider range (step 0 = 10^-decimals)
    int decimals = 1;
    std::string unit, zero_text, max_text;                   // value formatting: "5.0°", "Выкл." at lo, "Без лимита" at hi
    bool indent = false;
    bool multi = false;                                      // Combo: options are toggles (bit mask in the value), popup stays open
    bool wide = false;                                       // Combo: wider field (indented rows)
    float h_override = 0.f;                                  // row height in design px (0 = default)
    std::string show_if;                                     // row is shown only while this switch setting is on
};

struct Card {
    std::string title, toggle_key;   // toggle_key: switch in the title line (title is then drawn large, like "ESP", "Аимбот")
    std::vector<Row> rows;
    bool slim = false;               // title-only card with a switch ("Backtrack")
    bool compact = false;            // detail-page cards use a smaller inner padding
    float bottom_pad = -1.f;         // override of the padding below the last row (design px)
};

struct Page { std::vector<Card> col[2]; };
struct Tab { std::string name; Page page; };
struct Section { std::string name, icon; std::vector<Tab> tabs; Page page; bool profile_bar = false; bool skins = false; };
struct Detail { std::string id, title, master_key; Page page; };

struct Model {
    std::vector<Section> sections;
    Page settings;                   // the gear page
    std::vector<Detail> details;
    const Detail* find_detail(const std::string& id) const { for (const auto& d : details) if (d.id == id) return &d; return nullptr; }
};

}  // namespace nuar
