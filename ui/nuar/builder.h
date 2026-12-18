
// ================================================================================
// Telegram:
// - Bot: https://t.me/imguisource_bot
// - ImGui Source: https://t.me/ImGui_Source_FIXNEY
// - shit src 🧨: https://t.me/il2cpp_src
// ================================================================================

// Small construction helpers for the declarative menu model (each constructor registers the setting's default in the store).
#pragma once
#include "model.h"
#include "store.h"
#include <algorithm>

namespace nuar {

struct Pg {
    Model& m;
    Store& s;
    // --- row constructors (each registers the default value in the store) ---
    Row tg(const char* label, const char* key, bool def = false, const char* show_if = "", bool indent = false) {
        Row r; r.t = RowT::Toggle; r.label = label; r.key = key; r.show_if = show_if; r.indent = indent; s.def_range(key, def ? 1.f : 0.f, 0.f, 1.f, true); return r;
    }
    Row tgc(const char* label, const char* key, const char* detail, const char* value_key = "", bool def = false) {
        Row r; r.t = RowT::ToggleChev; r.label = label; r.key = key; r.detail = detail; r.value_key = value_key; s.def_range(key, def ? 1.f : 0.f, 0.f, 1.f, true); return r;
    }
    Row tgcol(const char* label, const char* key, const char* ckey, float cr, float cg, float cb, float ca = 1.f, bool def = false) {
        Row r; r.t = RowT::ToggleColor; r.label = label; r.key = key; r.color_key = ckey; s.def_range(key, def ? 1.f : 0.f, 0.f, 1.f, true); s.def_color(ckey, cr, cg, cb, ca); return r;
    }
    Row tgdot(const char* label, const char* key, const char* ckey, const char* detail, float cr, float cg, float cb, bool def = false) {
        Row r; r.t = RowT::ToggleDot; r.label = label; r.key = key; r.color_key = ckey; r.detail = detail; s.def_range(key, def ? 1.f : 0.f, 0.f, 1.f, true); s.def_color(ckey, cr, cg, cb, 1.f); return r;
    }
    Row chev(const char* label, const char* detail, const char* value_key = "") { Row r; r.t = RowT::Chev; r.label = label; r.detail = detail; r.value_key = value_key; return r; }
    Row cmb(const char* label, const char* key, std::vector<std::string> opts, int def = 0, const char* show_if = "", bool indent = false) {
        Row r; r.t = RowT::Combo; r.label = label; r.key = key; r.opts = std::move(opts); r.show_if = show_if; r.indent = indent; s.def_range(key, float(def), 0.f, float(std::max(0, int(r.opts.size()) - 1)), true); return r;
    }
    Row sld(const char* label, const char* key, float lo, float hi, float def, int dec = 1, const char* unit = "", const char* zero = "", const char* mx = "", const char* show_if = "", bool indent = false) {
        Row r; r.t = RowT::Slider; r.label = label; r.key = key; r.lo = lo; r.hi = hi; r.decimals = dec; r.unit = unit; r.zero_text = zero; r.max_text = mx; r.show_if = show_if; r.indent = indent; s.def_range(key, def, lo, hi); return r;
    }
    Row seg(const char* key, std::vector<std::string> opts, int def = 0) { Row r; r.t = RowT::Segment; r.key = key; r.opts = std::move(opts); s.def_range(key, float(def), 0.f, float(std::max(0, int(r.opts.size()) - 1)), true); return r; }
    Row colr(const char* label, const char* ckey, float cr, float cg, float cb, float ca = 1.f) { Row r; r.t = RowT::ColorOnly; r.label = label; r.color_key = ckey; s.def_color(ckey, cr, cg, cb, ca); return r; }
    Card card(const char* title, std::vector<Row> rows, const char* toggle_key = "", bool def = false) {
        Card c; c.title = title; c.rows = std::move(rows); c.toggle_key = toggle_key; if (*toggle_key) s.def_range(toggle_key, def ? 1.f : 0.f, 0.f, 1.f, true); return c;
    }
    Card slim(const char* title, const char* toggle_key) { Card c; c.title = title; c.toggle_key = toggle_key; c.slim = true; s.def_range(toggle_key, 0.f, 0.f, 1.f, true); return c; }
    Row tgcol2(const char* label, const char* key, const char* ck1, const char* ck2, float r1, float g1, float b1, float r2, float g2, float b2, bool def = false) {
        Row r; r.t = RowT::ToggleColor2; r.label = label; r.key = key; r.color_key = ck1; r.color_key2 = ck2; s.def_range(key, def ? 1.f : 0.f, 0.f, 1.f, true); s.def_color(ck1, r1, g1, b1); s.def_color(ck2, r2, g2, b2); return r;
    }
    Row icons() { Row r; r.t = RowT::IconHeader; return r; }
    Row grad(const char* label, const char* ck1, const char* ck2, float r1, float g1, float b1, float r2, float g2, float b2) {
        Row r; r.t = RowT::ColorOnly; r.label = label; r.color_key = ck1; r.color_key2 = ck2; s.def_color(ck1, r1, g1, b1); s.def_color(ck2, r2, g2, b2); return r;
    }
    Row mcmb(const char* label, const char* key, std::vector<std::string> opts, int defmask, bool indent = false, bool wide = false) {
        Row r = cmb(label, key, std::move(opts), defmask, "", indent); r.multi = true; r.wide = wide; s.def_range(key, float(defmask), 0.f, float((1u << std::min<size_t>(23, r.opts.size())) - 1u), true); return r;
    }
    Row btn(const char* label, const char* key) { Row r; r.t = RowT::Button; r.label = label; r.key = key; return r; }
    Row info(const char* label, float h = 0.f) { Row r; r.t = RowT::Info; r.label = label; r.h_override = h; return r; }
    Row palette(const char* ckey) { Row r; r.t = RowT::Palette; r.color_key = ckey; return r; }
    Row swpick(const char* label, const char* ckey, float cr, float cg, float cb) { Row r; r.t = RowT::SwatchPick; r.label = label; r.color_key = ckey; s.def_color(ckey, cr, cg, cb, 1.f); return r; }
    Card plain(std::vector<Row> rows) { Card c; c.rows = std::move(rows); return c; }
};

}  // namespace nuar
