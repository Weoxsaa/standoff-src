
// ================================================================================
// +------------------------------------------------+
// | TG Bot: @imguisource_bot                       |
// | ImGui Source: @ImGui_Source_FIXNEY                        |
// | shit src 🧨: @il2cpp_src                        |
// +------------------------------------------------+
// ================================================================================

#include "menu.h"
#include "bind.h"
#include "catalog_selection.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "../fonts/nuar_fonts.h"
#include "platform/log.h"
#include "imgui_internal.h"

#include "menu_internal.h"

namespace nuar {
using namespace nuar::ui;

namespace ui {
namespace {
struct Rgb { float r, g, b; };
Rgb unpack(unsigned c) { return {float((c >> 16) & 255), float((c >> 8) & 255), float(c & 255)}; }
unsigned pack(Rgb c) { auto q = [](float v) { return unsigned(std::clamp(v, 0.f, 255.f) + 0.5f); }; return (q(c.r) << 16) | (q(c.g) << 8) | q(c.b); }
unsigned mix(unsigned a, unsigned b, float t) { const Rgb x = unpack(a), y = unpack(b); return pack({x.r + (y.r - x.r) * t, x.g + (y.g - x.g) * t, x.b + (y.b - x.b) * t}); }
unsigned hsv(float h, float s, float v) {   // h in degrees
    h = std::fmod(h + 360.f, 360.f) / 60.f;
    const int i = int(h); const float f = h - float(i), p = v * (1.f - s), q = v * (1.f - s * f), t = v * (1.f - s * (1.f - f));
    float r = v, g = t, b = p;
    switch (i % 6) { case 0: r = v; g = t; b = p; break; case 1: r = q; g = v; b = p; break; case 2: r = p; g = v; b = t; break; case 3: r = p; g = q; b = v; break; case 4: r = t; g = p; b = v; break; default: r = v; g = p; b = q; break; }
    return pack({r * 255.f, g * 255.f, b * 255.f});
}
void to_hsv(unsigned c, float& h, float& s, float& v) {
    const Rgb x = unpack(c); const float r = x.r / 255.f, g = x.g / 255.f, b = x.b / 255.f, mx = std::max({r, g, b}), mn = std::min({r, g, b}), d = mx - mn;
    v = mx; s = mx > 0.f ? d / mx : 0.f;
    if (d <= 0.f) h = 0.f; else if (mx == r) h = 60.f * std::fmod((g - b) / d, 6.f); else if (mx == g) h = 60.f * ((b - r) / d + 2.f); else h = 60.f * ((r - g) / d + 4.f);
    if (h < 0.f) h += 360.f;
}
}  // namespace

// Colours were measured on the dark and the light theme of the running app (blue accent, and red for the derived tints).
void set_theme(bool light_theme, unsigned a) {
    col::light = light_theme;
    float h, s, v; to_hsv(a, h, s, v);
    if (!light_theme) {
        col::window = 0x0d0d0e; col::header = 0x0a0a0b; col::card = 0x151517; col::text = 0xf7f7f8; col::bright = 0xe9e9eb; col::dim = 0xa3a4a8;
        col::accent = a; col::accent_text = hsv(h, s * 0.83f, 1.f); col::toggle_off = 0x28282b; col::knob_off = 0xa3a4a8; col::knob_on = hsv(h, s < 0.2f ? 0.f : 1.f, 0.21f);
        col::track = 0x3a3a3e; col::field = 0x101012; col::seg_sel = hsv(h, s < 0.2f ? 0.f : 0.85f, 0.19f); col::seg_unsel = 0x1d1d20;
        col::scrollbar = hsv(h, s * 0.88f, std::max(0.45f, v * 0.74f)); col::border = 0x18181a; col::button = 0x1b1b1e; col::popup = 0x131315; col::outline = 0x1c1c1f;
        col::glow = hsv(h, s < 0.2f ? 0.f : 0.61f, 0.23f); col::field_border = 0;
    } else {
        const unsigned al = mix(a, 0x000000, 0.2f);
        col::window = 0xf0f2f5; col::header = 0xe7eaee; col::card = 0xffffff; col::text = 0x12171d; col::bright = 0x232930; col::dim = 0x535c67;
        col::accent = al; col::accent_text = al; col::toggle_off = 0xf5f7f9; col::knob_off = 0x535c67; col::knob_on = mix(0xffffff, al, 0.17f);
        col::track = 0xd3d8de; col::field = 0xf8f9fb; col::seg_sel = mix(0xffffff, al, 0.17f); col::seg_unsel = 0xe8ebef;
        col::scrollbar = mix(al, 0xf0f2f5, 0.35f); col::border = 0xb9c0c9; col::button = 0xe8ebef; col::popup = 0xffffff; col::outline = 0xcdd5e1;
        col::glow = mix(0xe7eaee, al, 0.08f); col::field_border = 0xcdd5e1;
    }
}
}  // namespace ui

Menu::Menu(const std::string& skins_pak_path, const std::string& data_dir) : skins_path_(skins_pak_path), data_dir_(data_dir) {
    build_model(model_, store_);
    tab_.assign(model_.sections.size(), 0);
    store_.def_range("ui.scale", 1.f, 0.5f, 1.6f);
    store_.def_range("ui.pos_x", 0.5f, 0.f, 1.f);   // window centre, fraction of the screen (Nuar: default 0.5 / 0.5, "reset menu settings" restores it)
    store_.def_range("ui.pos_y", 0.5f, 0.f, 1.f);
    store_.def("skin.cat", 0.f);
    store_.def("skin.rar", 0.f);
    if (!skins_pak_path.empty()) skins_.load(skins_pak_path);
    if (skins_.loaded()) for (const auto& w : skins_.weapons()) if (!w.skins.empty()) store_.def_range("skin.sel." + w.name, -1.f, -1.f, float(w.skins.size()-1), true, true);
    const auto slash = skins_pak_path.find_last_of('/');
    const std::string metadata_path = (slash == std::string::npos ? std::string{} : skins_pak_path.substr(0,slash+1)) + "skin_definitions.tsv";
    if (skins_.loaded()) catalog_profiles_.load_metadata(cfgs_.read_file(metadata_path));
    catalog_profiles_.refresh(skins_.weapons(),store_);
}

void Menu::attach_fonts() {
    ImGuiIO& io = ImGui::GetIO();
    ImFontConfig c;
    c.FontDataOwnedByAtlas = false;
    reg_ = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(fonts::k_manrope_regular), int(fonts::k_manrope_regular_size), 0.f, &c);
    semi_ = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(fonts::k_manrope_semibold), int(fonts::k_manrope_semibold_size), 0.f, &c);
    logo_ = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(fonts::k_gochi_hand), int(fonts::k_gochi_hand_size), 0.f, &c);
    LOGI("nuar fonts: regular=%p semibold=%p logo=%p", static_cast<void*>(reg_), static_cast<void*>(semi_), static_cast<void*>(logo_));
}

std::string Menu::page_key() const {
    if (mode_ == Mode::Configs) return "cfg:" + cfg_open_;
    if (mode_ == Mode::Settings) return "settings";
    if (!stack_.empty()) return "d:" + stack_.back();
    const Section& s = model_.sections[size_t(section_)];
    if (s.skins) return "skins" + std::to_string(skins_weapon_);
    return "s" + std::to_string(section_) + (s.tabs.empty() ? "" : "t" + std::to_string(tab_[size_t(section_)]));
}

float& Menu::scroll_ref() {
    const std::string k = page_key();
    for (auto& p : scroll_) if (p.first == k) return p.second;
    scroll_.emplace_back(k, 0.f);
    return scroll_.back().second;
}

std::string Menu::value_text(const Row& r) const {
    if (r.value_key.empty()) return {};
    // value_key names a Combo-like setting; its options are looked up in the detail page that the row opens
    const Detail* d = r.detail.empty() ? nullptr : model_.find_detail(r.detail);
    if (!d) return {};
    for (int c = 0; c < 2; ++c) for (const Card& card : d->page.col[c]) for (const Row& rr : card.rows)
        if (rr.key == r.value_key && !rr.opts.empty()) {
            const int i = std::clamp(int(store_.f(rr.key) + 0.5f), 0, int(rr.opts.size()) - 1);
            return rr.opts[size_t(i)];
        }
    return {};
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// rows
// ---------------------------------------------------------------------------------------------------------------------------------------------
float Menu::draw_row(Frame& f, const Row& r, float x, float y, float w) {
    const float u = f.u;
    ImDrawList* dl = f.dl;
    const float ix0 = x + row_padl_ * u + (r.indent ? 26.f * u * col::round_k : 0.f), ix1 = x + w - row_padr_ * u;
    const float lab = 38.5f * u * kEm, small = 33.f * u * kEm;
    ImGuiStorage* st = ImGui::GetStateStorage();
    auto text_at = [&](ImFont* fo, float sz, ImVec2 p, ImU32 c, const char* t, bool right = false, bool vcenter = true) {
        const ImVec2 ts = fo->CalcTextSizeA(sz, FLT_MAX, 0.f, t);
        dl->AddText(fo, sz, {right ? p.x - ts.x : p.x, vcenter ? p.y - ts.y * 0.5f : p.y}, c, t);
        return ts;
    };
    auto visible = [&](float h) { return y + h >= f.vmin.y && y <= f.vmax.y; };
    const bool center_inactive=r.key=="aim.hb_center" && store_.f("aim.multipoint")>0;
    const bool parent_disabled=(ImGui::GetCurrentContext()->CurrentItemFlags&ImGuiItemFlags_Disabled)!=0;
    const int row_vtx=dl->VtxBuffer.Size;
    if (center_inactive) ImGui::BeginDisabled();
    ImGui::PushID(r.key.empty() ? r.label.c_str() : r.key.c_str());

    auto toggle = [&](const std::string& key, float cx_right, float cy, bool hit_whole_row, float row_h) {
        const float tw = 117.f * u, th = 62.f * u;
        const ImVec2 tmin{cx_right - tw, cy - th * 0.5f};
        bool on = store_.b(key);
        const ImGuiID id = ImGui::GetID("##tg");
        float& a = *st->GetFloatRef(id, on ? 1.f : 0.f);
        a = lerp(a, on ? 1.f : 0.f, std::min(1.f, f.io->DeltaTime * 16.f));
        if (std::fabs(a - (on ? 1.f : 0.f)) < 0.01f) a = on ? 1.f : 0.f;
        auto mix = [&](unsigned c0, unsigned c1) { const int r0 = (c0 >> 16) & 255, g0 = (c0 >> 8) & 255, b0 = c0 & 255, r1 = (c1 >> 16) & 255, g1 = (c1 >> 8) & 255, b1 = c1 & 255;
            return IM_COL32(int(lerp(float(r0), float(r1), a)), int(lerp(float(g0), float(g1), a)), int(lerp(float(b0), float(b1), a)), 255); };
        dl->AddRectFilled(tmin, {tmin.x + tw, tmin.y + th}, mix(col::toggle_off, col::accent), th * 0.5f);
        if (col::light && a < 0.5f) dl->AddRect(tmin, {tmin.x + tw, tmin.y + th}, rgb(col::field_border), th * 0.5f, 0, 1.5f);
        const float kd = 50.f * u, kx = lerp(tmin.x + 6.f * u + kd * 0.5f, tmin.x + tw - 6.f * u - kd * 0.5f, a);
        dl->AddCircleFilled({kx, cy}, kd * 0.5f, mix(col::knob_off, col::knob_on), 24);
        ImVec2 hmin = tmin, hsz{tw, th};
        if (hit_whole_row) { hmin = {x, cy - row_h * 0.5f}; hsz = {w, row_h}; }
        ImGui::SetCursorScreenPos(hmin);
        if (ImGui::InvisibleButton("##tgb", hsz)) { Value* v = store_.find(key); if (v) v->v[0] = on ? 0.f : 1.f; }
        return on;
    };
    auto swatch = [&](const std::string& ckey, float right, float cy) {
        const float sw = 111.f * u, sh = 56.f * u;
        Value* v = store_.find(ckey);
        const ImVec2 mn{right - sw, cy - sh * 0.5f};
        if (v) {
            const ImU32 c = IM_COL32(int(v->v[0] * 255), int(v->v[1] * 255), int(v->v[2] * 255), 255);
            if (v->v[3] < 0.99f) {   // checker under translucent colours
                const float cs = sh / 4.f;
                for (int iy = 0; iy < 4; ++iy) for (int ix = 0; ix < int(sw / cs) + 1; ++ix)
                    dl->AddRectFilled({mn.x + ix * cs, mn.y + iy * cs}, {std::min(mn.x + (ix + 1) * cs, mn.x + sw), mn.y + (iy + 1) * cs}, ((ix + iy) & 1) ? rgb(0x5a5a5e) : rgb(0x8e8e92));
            }
            dl->AddRectFilled(mn, {mn.x + sw, mn.y + sh}, IM_COL32(int(v->v[0] * 255), int(v->v[1] * 255), int(v->v[2] * 255), int(v->v[3] * 255)), 9.f * u);
            (void)c;
            if (col::light) dl->AddRect(mn, {mn.x + sw, mn.y + sh}, rgb(col::field_border), 9.f * u, 0, 1.5f);
        }
        ImGui::SetCursorScreenPos(mn);
        if (ImGui::InvisibleButton("##sw", {sw, sh})) ImGui::OpenPopup("##picker");
        if (ImGui::BeginPopup("##picker", ImGuiWindowFlags_NoMove)) {
            if (v) ImGui::ColorPicker4("##cp", v->v.data(), ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_NoInputs);
            ImGui::EndPopup();
        }
    };

    auto swatch_plain = [&](const std::string& ckey, float right, float cy, const char* sid) {
        const float sw = 111.f * u, sh = 56.f * u;
        Value* v = store_.find(ckey);
        const ImVec2 mn{right - sw, cy - sh * 0.5f};
        if (v) dl->AddRectFilled(mn, {mn.x + sw, mn.y + sh}, IM_COL32(int(v->v[0] * 255), int(v->v[1] * 255), int(v->v[2] * 255), int(v->v[3] * 255)), 9.f * u);
        if (v && col::light) dl->AddRect(mn, {mn.x + sw, mn.y + sh}, rgb(col::field_border), 9.f * u, 0, 1.5f);
        ImGui::SetCursorScreenPos(mn);
        if (ImGui::InvisibleButton(sid, {sw, sh})) ImGui::OpenPopup(sid);
        if (ImGui::BeginPopup(sid, ImGuiWindowFlags_NoMove)) {
            if (v) ImGui::ColorPicker4("##cp", v->v.data(), ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_NoInputs);
            ImGui::EndPopup();
        }
    };
    float h = 118.f * u;
    switch (r.t) {
    case RowT::ToggleColor2: {
        const float cy = y + h * 0.5f;
        if (!visible(h)) break;
        const bool on = toggle(r.key, ix1, cy, false, h);
        (void)on;
        text_at(reg_, lab, {ix0, cy}, rgb(store_.b(r.key) ? col::text : col::dim), r.label.c_str());
        const float tl = ix1 - 117.f * u;
        swatch_plain(r.color_key2, tl - 24.f * u, cy, "##sw2");
        swatch_plain(r.color_key, tl - 24.f * u - 107.f * u - 18.f * u, cy, "##sw1");
        break;
    }
    case RowT::IconHeader: {
        h = 76.f * u;
        if (!visible(h)) break;
        const float tl = ix1 - 117.f * u, c2 = tl - 24.f * u - 53.f * u, c1 = c2 - 107.f * u - 18.f * u, cy = y + h * 0.5f + 6.f * u;
        icon_eye(dl, {c1, cy}, 14.f * u, rgb(col::dim), 2.6f * u);
        icon_eye(dl, {c2, cy}, 14.f * u, rgb(col::dim), 2.6f * u);
        dl->AddLine({c2 - 15.f * u, cy + 13.f * u}, {c2 + 15.f * u, cy - 13.f * u}, rgb(col::dim), 2.6f * u);
        break;
    }
    case RowT::Toggle: case RowT::ToggleChev: case RowT::ToggleColor: case RowT::ToggleDot: {
        const float cy = y + h * 0.5f;
        if (!visible(h)) break;
        const bool whole = (r.t == RowT::Toggle);
        // open the detail page when the row (not the switch) is tapped
        if (r.t == RowT::ToggleChev || r.t == RowT::ToggleDot) {
            ImGui::SetCursorScreenPos({x, y});
            if (ImGui::InvisibleButton("##row", {w - 117.f * u - 41.f * u, h}) && model_.find_detail(r.detail)) stack_.push_back(r.detail);
        }
        const bool on = toggle(r.key, ix1, cy, whole, h);
        text_at(reg_, lab, {ix0, cy}, rgb(on ? col::text : col::dim), r.label.c_str());
        const float tl = ix1 - 117.f * u;
        if (r.t == RowT::ToggleChev || r.t == RowT::ToggleDot) {
            const float ccx = tl - 46.f * u;
            icon_chevron_r(dl, {ccx, cy}, 13.f * u, rgb(col::dim), 3.f * u);
            float rx = ccx - 30.f * u;
            if (r.t == RowT::ToggleDot) {
                if (Value* v = store_.find(r.color_key)) dl->AddCircleFilled({ccx - 44.f * u, cy}, 9.f * u, IM_COL32(int(v->v[0] * 255), int(v->v[1] * 255), int(v->v[2] * 255), 255), 16);
            } else {
                const std::string vt = value_text(r);
                if (!vt.empty()) text_at(reg_, small, {rx, cy}, rgb(col::dim), vt.c_str(), true);
            }
        } else if (r.t == RowT::ToggleColor) {
            swatch(r.color_key, tl - 24.f * u, cy);
        }
        break;
    }
    case RowT::Chev: {
        const float cy = y + h * 0.5f;
        if (!visible(h)) break;
        ImGui::SetCursorScreenPos({x, y});
        if (ImGui::InvisibleButton("##row", {w, h}) && model_.find_detail(r.detail)) stack_.push_back(r.detail);
        text_at(reg_, lab, {ix0, cy}, rgb(col::text), r.label.c_str());
        icon_chevron_r(dl, {ix1 - 8.f * u, cy}, 13.f * u, rgb(col::dim), 3.f * u);
        const std::string vt = value_text(r);
        if (!vt.empty()) text_at(reg_, small, {ix1 - 8.f * u - 34.f * u, cy}, rgb(col::dim), vt.c_str(), true);
        break;
    }
    case RowT::ColorOnly: {
        const float cy = y + h * 0.5f;
        if (!visible(h)) break;
        text_at(reg_, lab, {ix0, cy}, rgb(col::text), r.label.c_str());
        if (!r.color_key2.empty()) {   // gradient between two colours (health bar)
            Value* a = store_.find(r.color_key); Value* b = store_.find(r.color_key2);
            const float sw = 111.f * u, sh = 56.f * u;
            if (a && b) dl->AddRectFilledMultiColor({ix1 - sw, cy - sh * 0.5f}, {ix1, cy + sh * 0.5f}, IM_COL32(int(a->v[0] * 255), int(a->v[1] * 255), int(a->v[2] * 255), 255), IM_COL32(int(b->v[0] * 255), int(b->v[1] * 255), int(b->v[2] * 255), 255), IM_COL32(int(b->v[0] * 255), int(b->v[1] * 255), int(b->v[2] * 255), 255), IM_COL32(int(a->v[0] * 255), int(a->v[1] * 255), int(a->v[2] * 255), 255));
            swatch_plain(r.color_key, ix1 - sw * 0.5f, cy, "##swg");
        } else swatch(r.color_key, ix1, cy);
        break;
    }
    case RowT::Combo: {
        const float cy = y + h * 0.5f, fw = (r.wide ? 471.f : 447.f) * u, fh = 76.f * u;
        if (!visible(h)) break;
        text_at(reg_, lab, {ix0, cy}, rgb(col::text), r.label.c_str());
        const ImVec2 mn{ix1 - fw, cy - fh * 0.5f};
        dl->AddRectFilled(mn, {mn.x + fw, mn.y + fh}, rgb(col::field), 14.f * u * col::round_k);
        if (col::field_border) dl->AddRect(mn, {mn.x + fw, mn.y + fh}, rgb(col::field_border), 14.f * u * col::round_k, 0, 1.5f);
        Value* v = store_.find(r.key);
        const int n = int(r.opts.size());
        const int cur = v && n ? std::clamp(int(v->v[0] + 0.5f), 0, n - 1) : 0;
        std::string txt = n ? r.opts[size_t(cur)] : "";
        if (r.multi) {   // joined names of the switched-on options
            const int mask = v ? int(v->v[0] + 0.5f) : 0;
            txt.clear();
            for (int i = 0; i < n; ++i) if (mask & (1 << i)) { if (!txt.empty()) txt += ", "; txt += r.opts[size_t(i)]; }
            if (txt.empty()) txt = "Не выбрано";
        }
        // clip the text to the field
        dl->PushClipRect({mn.x, mn.y}, {mn.x + fw - 50.f * u, mn.y + fh}, true);
        text_at(reg_, lab, {mn.x + 20.f * u, cy}, rgb(col::bright), txt.c_str());
        dl->PopClipRect();
        icon_chevron_d(dl, {mn.x + fw - 34.f * u, cy}, 12.f * u, rgb(col::dim), 3.f * u);
        ImGui::SetCursorScreenPos(mn);
        if (ImGui::InvisibleButton("##cb", {fw, fh})) { combo_.open = true; combo_.anim = 0.f; combo_.scroll = 0.f; combo_.drag = false; combo_.dragged = false; combo_.multi = r.multi; combo_.key = r.key; combo_.opts = r.opts; combo_.fmin = mn; combo_.fmax = {mn.x + fw, mn.y + fh}; combo_.x0 = x + row_padl_ * u - 7.f * u; combo_.x1 = x + w - row_padr_ * u + 3.f * u; }
        break;
    }
    case RowT::Slider: {
        h = 105.f * u;
        if (!visible(h)) break;
        Value* v = store_.find(r.key);
        const float lo = r.lo, hi = r.hi;
        float val = v ? std::clamp(v->v[0], lo, hi) : lo;
        const float ty = y + 77.f * u, tx0 = ix0, tx1 = ix1;
        ImGui::SetCursorScreenPos({x + 10.f * u, y + 6.f * u});
        ImGui::InvisibleButton("##sl", {w - 20.f * u, h - 6.f * u});
        const bool active = ImGui::IsItemActive();
        const float step = r.step > 0 ? r.step : std::pow(10.f, -float(r.decimals));
        if (active && v) {
            const float t = std::clamp((f.io->MousePos.x - tx0) / std::max(1.f, tx1 - tx0), 0.f, 1.f);
            float nv = lo + (hi - lo) * t;
            nv = std::round(nv / step) * step;
            v->v[0] = std::clamp(nv, lo, hi);
            val = v->v[0];
        }
        const float t = hi > lo ? (val - lo) / (hi - lo) : 0.f;
        text_at(reg_, lab, {ix0, y + 32.f * u}, rgb(col::bright), r.label.c_str());
        char b[64];
        if (!r.zero_text.empty() && val <= lo + 1e-6f) std::snprintf(b, sizeof b, "%s", r.zero_text.c_str());
        else if (!r.max_text.empty() && val >= hi - 1e-6f) std::snprintf(b, sizeof b, "%s", r.max_text.c_str());
        else std::snprintf(b, sizeof b, "%.*f%s", r.decimals, double(val), r.unit.c_str());
        text_at(reg_, lab, {ix1, y + 32.f * u}, rgb(col::bright), b, true);
        dl->AddRectFilled({tx0, ty - 2.f * u}, {tx1, ty + 2.f * u}, rgb(col::track), 2.f * u);
        const float kx = tx0 + (tx1 - tx0) * t;
        if (t > 0.f) dl->AddRectFilled({tx0, ty - 2.f * u}, {kx, ty + 2.f * u}, rgb(col::accent), 2.f * u);
        if (col::light) { dl->AddCircleFilled({kx, ty}, 14.f * u, rgb(col::accent), 20); dl->AddCircle({kx, ty}, 14.f * u, IM_COL32(255, 255, 255, 255), 20, 2.f * u); }
        else dl->AddCircleFilled({kx, ty}, 13.f * u, IM_COL32(255, 255, 255, 255), 20);
        break;
    }
    case RowT::Segment: {
        h = 94.f * u;
        if (!visible(h)) break;
        const int n = int(r.opts.size());
        if (!n) break;
        const float sh = 74.f * u, cy = y + 40.f * u, tw = (ix1 - ix0) / float(n);
        dl->AddRectFilled({ix0, cy - sh * 0.5f}, {ix1, cy + sh * 0.5f}, rgb(col::seg_unsel), 12.f * u * col::round_k);
        if (col::field_border) dl->AddRect({ix0, cy - sh * 0.5f}, {ix1, cy + sh * 0.5f}, rgb(col::field_border), 12.f * u * col::round_k, 0, 1.5f);
        Value* v = store_.find(r.key);
        const int cur = v ? std::clamp(int(v->v[0] + 0.5f), 0, n - 1) : 0;
        for (int i = 0; i < n; ++i) {
            const ImVec2 mn{ix0 + tw * float(i), cy - sh * 0.5f};
            ImGui::PushID(i);
            ImGui::SetCursorScreenPos(mn);
            if (ImGui::InvisibleButton("##sg", {tw, sh}) && v) v->v[0] = float(i);
            ImGui::PopID();
            if (i == cur) dl->AddRectFilled(mn, {mn.x + tw, mn.y + sh}, rgb(col::seg_sel), 12.f * u * col::round_k);
            if (col::field_border && i > 0) dl->AddLine({mn.x, mn.y + 4.f * u}, {mn.x, mn.y + sh - 4.f * u}, rgb(col::field_border), 1.5f);
            const ImVec2 ts = reg_->CalcTextSizeA(lab, FLT_MAX, 0.f, r.opts[size_t(i)].c_str());
            dl->AddText(reg_, lab, {mn.x + (tw - ts.x) * 0.5f, cy - ts.y * 0.5f}, rgb(i == cur ? col::bright : col::dim), r.opts[size_t(i)].c_str());
        }
        break;
    }
    case RowT::Button: {
        h = (r.h_override > 0.f ? r.h_override : 89.f) * u;
        if (!visible(h)) break;
        std::string label = r.label;
        if (r.key == "ui.scale") { char b[40]; std::snprintf(b, sizeof b, "Масштаб  %.2f\xC3\x97", double(store_.f("ui.scale", 1.f))); label = b; }
        if (button(f, {ix0, y + 5.f * u}, {ix1, y + 82.f * u}, "##btn", label.c_str(), 0)) {
            if (r.key == "ui.scale") {
                static const float steps[] = {0.8f, 0.9f, 1.f, 1.1f, 1.25f, 1.4f};
                const float cur = store_.f("ui.scale", 1.f);
                int idx = 0; for (int i = 0; i < 6; ++i) if (std::fabs(steps[i] - cur) < 0.03f) idx = i;
                if (Value* v = store_.find("ui.scale")) v->v[0] = steps[(idx + 1) % 6];
            } else if (r.key == "ui.reset") { store_.reset_prefix("ui."); toast("Настройки меню сброшены"); }
        }
        break;
    }
    case RowT::Info: {
        h = (r.h_override > 0.f ? r.h_override : 87.f) * u;
        if (visible(h)) text_at(reg_, lab, {ix0, y + std::min(h * 0.5f, 45.f * u)}, rgb(col::dim), r.label.c_str());
        break;
    }
    case RowT::Palette: {
        h = 119.f * u;
        if (!visible(h)) break;
        static const unsigned pal[7] = {0x4a8fff, 0x9473ff, 0xf561b3, 0xff5c5c, 0xff9e40, 0x4dcc80, 0xe8e9ec};
        Value* v = store_.find(r.color_key);
        const float cy = y + 57.f * u, x0 = ix0 + 54.f * u, x1 = ix1 - 55.f * u;
        int sel = -1;
        if (v) for (int i = 0; i < 7; ++i) {
            const float rr = float((pal[i] >> 16) & 255) / 255.f, gg = float((pal[i] >> 8) & 255) / 255.f, bb = float(pal[i] & 255) / 255.f;
            if (std::fabs(v->v[0] - rr) < 0.012f && std::fabs(v->v[1] - gg) < 0.012f && std::fabs(v->v[2] - bb) < 0.012f) sel = i;
        }
        for (int i = 0; i < 7; ++i) {
            const float cx = x0 + (x1 - x0) * float(i) / 6.f;
            dl->AddCircleFilled({cx, cy}, 25.f * u, rgb(pal[i]), 28);
            if (i == sel) { dl->AddCircle({cx, cy}, 30.5f * u, rgb(col::light ? 0x12171d : 0xffffff), 36, 3.f * u); }
            ImGui::PushID(i);
            ImGui::SetCursorScreenPos({cx - 40.f * u, cy - 40.f * u});
            if (ImGui::InvisibleButton("##pal", {80.f * u, 80.f * u}) && v) { v->v = {float((pal[i] >> 16) & 255) / 255.f, float((pal[i] >> 8) & 255) / 255.f, float(pal[i] & 255) / 255.f, 1.f}; }
            ImGui::PopID();
        }
        break;
    }
    case RowT::SwatchPick: {
        const float cy = y + h * 0.5f;
        if (!visible(h)) break;
        text_at(reg_, lab, {ix0, cy}, rgb(col::text), r.label.c_str());
        const float sw = 111.f * u, sh = 56.f * u;
        dl->AddRectFilled({ix1 - sw - 6.f * u, cy - sh * 0.5f - 6.f * u}, {ix1 + 6.f * u, cy + sh * 0.5f + 6.f * u}, rgb(col::field), 12.f * u);
        dl->AddRect({ix1 - sw - 6.f * u, cy - sh * 0.5f - 6.f * u}, {ix1 + 6.f * u, cy + sh * 0.5f + 6.f * u}, rgb(col::light ? col::field_border : col::outline), 12.f * u, 0, 1.5f);
        swatch(r.color_key, ix1, cy);
        break;
    }
    case RowT::SubTitle: h = 70.f * u; if (visible(h)) text_at(reg_, small, {ix0, y + h * 0.5f}, rgb(col::dim), r.label.c_str()); break;
    }
    ImGui::PopID();
    if (center_inactive) {
        ImGui::EndDisabled();
        fade_vertices(dl,row_vtx,0.45f);
        if (!parent_disabled && visible(h) && ImGui::IsWindowHovered() && ImGui::IsMouseClicked(0)
            && ImGui::IsMouseHoveringRect({x,y},{x+w,y+h},true))
            toast("Центр применяется при выключенном мультипоинте");
    }
    return h;
}

float Menu::draw_card(Frame& f, const Card& c, float x, float y, float w) {
    const float u = f.u;
    ImDrawList* dl = f.dl;
    row_padl_ = !stack_.empty() ? 33.f : 41.f;
    row_padr_ = !stack_.empty() ? 38.f : 41.f;
    const bool big_title = !c.toggle_key.empty() && !c.slim;
    const float title_h = (big_title ? 126.f : 106.f) * u, bottom = (c.bottom_pad >= 0.f ? c.bottom_pad : (big_title ? 5.f : 24.f)) * u;
    float h = title_h + bottom;
    if (!c.slim || true) { /* computed below */ }
    float rows_h = 0.f;
    // first pass: height (rows know their own heights; cheap)
    for (const Row& r : c.rows) {
        if (!r.show_if.empty() && !store_.b(r.show_if)) continue;
        switch (r.t) { case RowT::Slider: rows_h += 105.f * u; break; case RowT::Segment: rows_h += 94.f * u; break; case RowT::SubTitle: rows_h += 70.f * u; break;
            case RowT::Button: rows_h += (r.h_override > 0.f ? r.h_override : 89.f) * u; break; case RowT::Info: rows_h += (r.h_override > 0.f ? r.h_override : 87.f) * u; break; case RowT::Palette: rows_h += 119.f * u; break; default: rows_h += 118.f * u; }
    }
    const bool visuals = mode_ == Mode::Main && model_.sections[size_t(section_)].name == "Visuals";
    const bool combat = mode_ == Mode::Main && section_ == 0;
    const auto marker = [&](const std::string& key) -> const char* {
        if (key.empty()) return "";
        if (combat) {
            const auto status = aim_setting_status(key);
            return status == AimSettingStatus::Unavailable ? "* " : status == AimSettingStatus::Partial ? "~ " : "";
        }
        const auto status = visual_setting_status(key);
        return status == VisualSettingStatus::NotImplemented ? "* " : status == VisualSettingStatus::Partial ? "~ " : "";
    };
    const std::string title = (visuals || combat ? marker(c.toggle_key) : "") + c.title;
    const bool has_title = !c.title.empty();
    h = (has_title ? title_h : 18.f * u) + rows_h + bottom;
    if (c.rows.empty()) h = title_h + 0.f * u + bottom - 0.f;
    const bool vis = y + h >= f.vmin.y && y <= f.vmax.y;
    if (vis) {
        dl->AddRectFilled({x, y}, {x + w, y + h}, rgb(col::card), 22.f * u * col::round_k);
        ImGui::PushID(c.title.c_str());
        if (has_title) {
            const ImVec2 ts = semi_->CalcTextSizeA(43.f * u * kEm, FLT_MAX, 0.f, title.c_str());
            dl->AddText(semi_, 43.f * u * kEm, {x + row_padl_ * u, y + (big_title ? 67.f : 58.f) * u - ts.y * 0.5f}, rgb(col::text), title.c_str());
            if (!c.toggle_key.empty()) {
                const float tw = 117.f * u, th = 62.f * u, cy = y + (big_title ? 67.f : 58.f) * u, right = x + w - row_padr_ * u;
                const bool on = store_.b(c.toggle_key);
                ImGuiStorage* st = ImGui::GetStateStorage();
                const ImGuiID id = ImGui::GetID("##tt");
                float& a = *st->GetFloatRef(id, on ? 1.f : 0.f);
                a = lerp(a, on ? 1.f : 0.f, std::min(1.f, f.io->DeltaTime * 16.f));
                auto mix = [&](unsigned c0, unsigned c1) { const int r0 = (c0 >> 16) & 255, g0 = (c0 >> 8) & 255, b0 = c0 & 255, r1 = (c1 >> 16) & 255, g1 = (c1 >> 8) & 255, b1 = c1 & 255;
                    return IM_COL32(int(lerp(float(r0), float(r1), a)), int(lerp(float(g0), float(g1), a)), int(lerp(float(b0), float(b1), a)), 255); };
                const ImVec2 tmin{right - tw, cy - th * 0.5f};
                dl->AddRectFilled(tmin, {tmin.x + tw, tmin.y + th}, mix(col::toggle_off, col::accent), th * 0.5f);
                const float kd = 50.f * u, kx = lerp(tmin.x + 6.f * u + kd * 0.5f, tmin.x + tw - 6.f * u - kd * 0.5f, a);
                dl->AddCircleFilled({kx, cy}, kd * 0.5f, mix(col::knob_off, col::knob_on), 24);
                ImGui::SetCursorScreenPos({x, y});
                if (ImGui::InvisibleButton("##tth", {w, title_h})) { if (Value* v = store_.find(c.toggle_key)) v->v[0] = on ? 0.f : 1.f; }
            }
        }
    }
    float ry = y + (has_title ? title_h : 18.f * u);
    for (const Row& r : c.rows) {
        if (!r.show_if.empty() && !store_.b(r.show_if)) continue;
        if (!visuals && !combat) { ry += draw_row(f, r, x, ry, w); continue; }
        const char* mark = "";
        for (const auto* key : {&r.key, &r.color_key, &r.color_key2, &r.value_key}) {
            const char* m = marker(*key);
            if (*m == '*') { mark = m; break; }
            if (*m == '~') mark = m;
        }
        if (!*mark) { ry += draw_row(f, r, x, ry, w); continue; }
        Row marked = r;
        if (r.t == RowT::Segment) for (auto& opt : marked.opts) opt = mark + opt;
        else marked.label = mark + marked.label;
        ry += draw_row(f, marked, x, ry, w);
    }
    if (vis) ImGui::PopID();
    return h;
}

void Menu::draw_combo_popup(Frame& f) {
    if (!combo_.open) return;
    const float u = f.u;
    ImDrawList* dl = f.dl;
    const int vtx0 = dl->VtxBuffer.Size;
    combo_.anim = std::min(1.f, combo_.anim + f.io->DeltaTime / 0.15f);
    // dim the page under the panel
    dl->AddRectFilled(f.vmin, f.vmax, col::light ? IM_COL32(240, 242, 245, 175) : IM_COL32(0, 0, 0, 150));
    ImGui::SetCursorScreenPos(f.vmin);
    ImGui::SetNextItemAllowOverlap();   // the option buttons below must win the hover over this full-area button
    if (ImGui::InvisibleButton("##modal", {f.vmax.x - f.vmin.x, f.vmax.y - f.vmin.y})) combo_.open = false;
    const int n = int(combo_.opts.size());
    const float ih = 102.f * u, gap = 11.f * u, padv = 11.f * u;
    const float full_h = padv * 2.f + std::max(0, n) * (ih + gap) - (n > 0 ? gap : 0.f);
    const float min_top = f.vmin.y + 39.f * u, max_bot = f.vmax.y - 10.f * u;
    const float max_vis_h = std::max(ih + padv * 2.f, max_bot - min_top);
    const float h = std::min(full_h, max_vis_h);
    float top = combo_.fmax.y + 6.f * u;
    if (top + h > max_bot) {
        const float above = combo_.fmin.y - 6.f * u - h;
        top = (above >= min_top) ? above : std::clamp(max_bot - h, min_top, max_bot);
    }
    top = std::max(top, min_top);
    const float x0 = combo_.x0, x1 = combo_.x1;
    const float max_scroll = std::max(0.f, full_h - h);
    if (max_scroll > 0.f) {
        const bool in_panel = ImGui::IsMouseHoveringRect({x0, top}, {x1, top + h}, false);
        if (in_panel && f.io->MouseWheel != 0.f) combo_.scroll -= f.io->MouseWheel * (ih + gap);
        if (ImGui::IsMouseClicked(0) && in_panel) { combo_.drag = true; combo_.dragged = false; combo_.drag_start = f.io->MousePos; }
        if (combo_.drag) {
            if (!ImGui::IsMouseDown(0)) combo_.drag = false;
            else {
                if (std::fabs(f.io->MousePos.y - combo_.drag_start.y) > 14.f * u) combo_.dragged = true;
                if (combo_.dragged) combo_.scroll -= f.io->MouseDelta.y;
            }
        }
        combo_.scroll = std::clamp(combo_.scroll, 0.f, max_scroll);
    } else {
        combo_.scroll = 0.f; combo_.drag = false; combo_.dragged = false;
    }

    dl->AddRectFilled({x0, top}, {x1, top + h}, rgb(col::popup), 14.f * u * col::round_k);
    dl->AddRect({x0, top}, {x1, top + h}, rgb(col::light ? col::outline : 0x2a2a2e), 14.f * u * col::round_k, 0, 1.5f);
    Value* v = store_.find(combo_.key);
    const int cur = v ? std::clamp(int(v->v[0] + 0.5f), 0, std::max(0, n - 1)) : 0;
    const int mask = v ? int(v->v[0] + 0.5f) : 0;
    const float rpad = (max_scroll > 0.f ? 32.f : 13.f) * u;

    dl->PushClipRect({x0, top + 1.f}, {x1, top + h - 1.f}, true);
    ImGui::PushClipRect({x0, top + 1.f}, {x1, top + h - 1.f}, true);
    for (int i = 0; i < n; ++i) {
        const ImVec2 mn{x0 + 13.f * u, top + padv + float(i) * (ih + gap) - combo_.scroll};
        const ImVec2 mx{x1 - rpad, mn.y + ih};
        if (mx.y < top || mn.y > top + h) continue;
        ImGui::PushID(i);
        ImGui::SetCursorScreenPos(mn);
        const bool hit = ImGui::InvisibleButton("##opt", {mx.x - mn.x, ih});
        const bool act = ImGui::IsItemActive() && !combo_.dragged;
        ImGui::PopID();
        if (hit && !combo_.dragged) {
            if (v && combo_.multi) v->v[0] = float(mask ^ (1 << i));
            else { if (v) v->v[0] = float(i); combo_.open = false; }
        }
        const bool selected = combo_.multi ? ((mask >> i) & 1) != 0 : i == cur;
        if (selected) { dl->AddRectFilled(mn, mx, rgb(col::seg_sel), 8.f * u); dl->AddRectFilled(mn, {mn.x + 4.f * u, mx.y}, rgb(col::accent), 2.f * u); }
        else if (act) dl->AddRectFilled(mn, mx, rgb(col::seg_unsel), 8.f * u);
        const ImVec2 ts = reg_->CalcTextSizeA(38.5f * u * kEm, FLT_MAX, 0.f, combo_.opts[size_t(i)].c_str());
        dl->AddText(reg_, 38.5f * u * kEm, {mn.x + 34.f * u, mn.y + (ih - ts.y) * 0.5f}, rgb(col::bright), combo_.opts[size_t(i)].c_str());
    }
    ImGui::PopClipRect();
    dl->PopClipRect();
    if (max_scroll > 0.f) {
        const float th = std::max(50.f * u, h * h / full_h);
        const float ty = top + 10.f * u + (h - 20.f * u - th) * (combo_.scroll / max_scroll);
        dl->AddRectFilled({x1 - 20.f * u, ty}, {x1 - 10.f * u, ty + th}, rgb(col::scrollbar), 5.f * u);
    }
    fade_vertices(dl, vtx0, ease_out(combo_.anim));
}

void Menu::draw_page(Frame& f, const Page& p, float top_extra) {
    const float u = f.u;
    const float margin = 43.f * u, gap = 42.f * u;
    const float cw = (f.wmax.x - f.wmin.x - 2.f * margin - gap) / 2.f;
    float colh[2] = {0.f, 0.f};
    for (int c = 0; c < 2; ++c) {
        const float x = f.wmin.x + margin + float(c) * (cw + gap);
        float y = f.vmin.y + 33.f * u + top_extra - f.scroll;
        for (const Card& card : p.col[c]) {
            const float h = draw_card(f, card, x, y, cw);
            y += h + 41.f * u;
        }
        colh[c] = y - (f.vmin.y - f.scroll);
    }
    f.content_h = std::max(colh[0], colh[1]);
}

void Menu::draw_skins(Frame& f) {
    const float u = f.u;
    ImDrawList* dl = f.dl;
    auto X = [&](float dx) { return f.wmin.x + dx * u; };
    auto Y = [&](float dy) { return f.wmin.y + dy * u; };
    auto text = [&](ImFont* fo, float px, ImVec2 p, ImU32 c, const char* t, bool right = false) {
        const ImVec2 ts = fo->CalcTextSizeA(px * u * kEm, FLT_MAX, 0.f, t);
        dl->AddText(fo, px * u * kEm, {right ? p.x - ts.x : p.x, p.y - ts.y * 0.5f}, c, t);
        return ts;
    };
    if (!skins_.loaded()) {
        const char* msg = "Каталог скинов не найден (espfull_skins.pak)";
        const ImVec2 ts = reg_->CalcTextSizeA(38.f * u * kEm, FLT_MAX, 0.f, msg);
        dl->AddText(reg_, 38.f * u * kEm, {(f.wmin.x + f.wmax.x - ts.x) * 0.5f, (f.vmin.y + f.vmax.y) * 0.5f}, rgb(col::dim), msg);
        f.content_h = 0.f;
        return;
    }
    const auto& W = skins_.weapons();
    skins_.begin_frame(f.now);
    const bool catalog = skins_weapon_ < 0 || skins_weapon_ >= int(W.size());
    const float grid_top = catalog ? Y(240) : Y(330);
    const float scroll = f.scroll;
    float grid_h = 0.f;

    // ---- scrolling grid ----
    dl->PushClipRect({f.wmin.x, grid_top}, {f.wmax.x - 36.f * u, f.vmax.y}, true);
    ImGui::PushClipRect({f.wmin.x, grid_top}, {f.wmax.x - 36.f * u, f.vmax.y}, true);
    if (catalog) {
        const float cw = 853.f, ch = 176.f, pitch = 198.f, top0 = 248.f, x0[2] = {43.f, 921.f};
        size_t shown = 0;
        for (size_t i = 0; i < W.size(); ++i) {
            if (!group_matches(W[i], catalog_group_)) continue;
            const int cx = int(shown % 2), r = int(shown / 2); ++shown;
            const float x = X(x0[cx]), y = Y(top0 + float(r) * pitch) - scroll, w = cw * u, h = ch * u;
            grid_h = std::max(grid_h, (top0 + float(r) * pitch + ch) * u);
            if (y + h < grid_top || y > f.vmax.y) continue;
            const bool sel = int(i) == last_skin_weapon_;
            dl->AddRectFilled({x, y}, {x + w, y + h}, rgb(sel ? col::seg_sel : 0x121214), 14.f * u);
            if (sel) dl->AddRect({x, y}, {x + w, y + h}, rgb(col::accent), 14.f * u, 0, 3.f * u);
            int iw = 0, ih = 0;
            const GLuint tex = skins_.texture(W[i].icon_off, W[i].icon_len, &iw, &ih);
            if (tex && iw > 0) {
                const float maxw = 250.f * u, maxh = 130.f * u, sc = std::min(maxw / float(iw), maxh / float(ih));
                const float dw = float(iw) * sc, dh = float(ih) * sc, cxm = x + 160.f * u, cym = y + h * 0.5f;
                dl->AddImage(ImTextureRef(ImTextureID(tex)), {cxm - dw * 0.5f, cym - dh * 0.5f}, {cxm + dw * 0.5f, cym + dh * 0.5f});
            }
            text(semi_, 40.f, {x + 313.f * u, y + h * 0.5f}, rgb(col::text), W[i].name.c_str());
            icon_chevron_r(dl, {x + w - 47.f * u, y + h * 0.5f}, 11.f * u, rgb(col::dim), 3.f * u);
            ImGui::PushID(int(i));
            ImGui::SetCursorScreenPos({x, y});
            if (ImGui::InvisibleButton("##w", {w, h})) { skins_weapon_ = int(i); last_skin_weapon_ = int(i); catalog_query_.clear(); catalog_variant_ = CatalogVariant::All; scroll_ref() = 0.f; }
            ImGui::PopID();
        }
    } else {
        const WeaponEntry& we = W[size_t(skins_weapon_)];
        const float cw = 560.f, ch = 215.f, pitch = 237.f, top0 = 346.f, x0[3] = {43.f, 630.f, 1216.f};
        const Value* selv = store_.find("skin.sel." + we.name);
        const SkinEntry* sel = selv ? SkinData::selected(we, selv->v[0]) : nullptr;
        int k = 0;
        for (size_t j = 0; j < we.skins.size(); ++j) {
            const SkinEntry& sk = we.skins[j];
            if (!card_matches(sk, catalog_query_, catalog_variant_)) continue;
            const int cx = k % 3, r = k / 3; ++k;
            const float x = X(x0[cx]), y = Y(top0 + float(r) * pitch) - scroll, w = cw * u, h = ch * u;
            grid_h = std::max(grid_h, (top0 + float(r) * pitch + ch) * u);
            if (y + h < grid_top || y > f.vmax.y) continue;
            const bool is_sel = &sk == sel;
            const ImU32 bg = is_sel ? rgb(col::seg_sel) : IM_COL32(sk.bg[0], sk.bg[1], sk.bg[2], 255);
            dl->AddRectFilled({x, y}, {x + w, y + h}, bg, 12.f * u);
            if (sk.bar[0] + sk.bar[1] + sk.bar[2] > 60 && !is_sel) dl->AddRectFilled({x, y}, {x + w, y + 3.5f * u}, IM_COL32(sk.bar[0], sk.bar[1], sk.bar[2], 255), 2.f * u, ImDrawFlags_RoundCornersTop);
            if (is_sel) dl->AddRect({x, y}, {x + w, y + h}, rgb(col::accent), 12.f * u, 0, 3.f * u);
            int iw = 0, ih = 0;
            const GLuint tex = skins_.texture(sk.jpg_off, sk.jpg_len, &iw, &ih);
            if (tex && iw > 0) dl->AddImage(ImTextureRef(ImTextureID(tex)), {x + 90.f * u, y + 6.f * u}, {x + 470.f * u, y + 150.f * u});
            text(reg_, 38.5f, {x + 24.f * u, y + 178.f * u}, rgb(col::text), sk.name.c_str());
            if (sk.st) {
                dl->AddRectFilled({x + 41.f * u, y + 25.f * u}, {x + 91.f * u, y + 60.f * u}, IM_COL32(245, 190, 40, 255), 5.f * u);
                const ImVec2 ts = semi_->CalcTextSizeA(25.f * u * kEm, FLT_MAX, 0.f, "ST");
                dl->AddText(semi_, 25.f * u * kEm, {x + 66.f * u - ts.x * 0.5f, y + 42.5f * u - ts.y * 0.5f}, IM_COL32(40, 28, 0, 255), "ST");
            }
            if (is_sel) {
                const ImVec2 c{x + w - 47.f * u, y + 39.f * u};
                dl->AddCircleFilled(c, 23.f * u, rgb(col::accent), 28);
                dl->AddPolyline(std::array<ImVec2, 3>{{{c.x - 9.f * u, c.y + 1.f * u}, {c.x - 2.f * u, c.y + 8.f * u}, {c.x + 10.f * u, c.y - 7.f * u}}}.data(), 3, rgb(0xffffff), 0, 3.6f * u);
            }
            ImGui::PushID(int(j));
            ImGui::SetCursorScreenPos({x, y});
            if (ImGui::InvisibleButton("##s", {w, h})) {
                const auto result = catalog_profiles_.choose(W,we,j,store_);
                toast(std::string(catalog_preview_message(result)) + ". Не экипировано в игре.");
            }
            ImGui::PopID();
        }
        if (!k) text(reg_, 38.f, {X(43), Y(375)}, rgb(col::dim), "Ничего не найдено");
    }
    {   // fade at the grid edges
        const ImU32 solid = rgb(col::window, 1.f), clear = rgb(col::window, 0.f);
        dl->AddRectFilledMultiColor({f.wmin.x, grid_top}, {f.wmax.x - 36.f * u, grid_top + 24.f * u}, solid, solid, clear, clear);
        dl->AddRectFilledMultiColor({f.wmin.x, f.vmax.y - 58.f * u}, {f.wmax.x - 36.f * u, f.vmax.y}, clear, clear, solid, solid);
    }
    ImGui::PopClipRect();
    dl->PopClipRect();
    f.content_h = std::max(0.f, grid_h - (f.vmin.y - f.wmin.y));

    // ---- fixed header ----
    dl->AddRectFilled({f.wmin.x, f.vmin.y}, {f.wmax.x - 36.f * u, grid_top - 1.f}, rgb(col::window));
    if (catalog) {
        text(reg_, 32.f, {X(43), Y(190)}, rgb(col::text), "Локальный каталог (не игра)");
        const ImVec2 pmn{X(900),Y(150)}, pmx{X(1307),Y(227)};
        dl->AddRectFilled(pmn,pmx,rgb(col::field),14.f*u);
        const std::string profile = "Профиль " + std::to_string(catalog_profiles_.active()+1);
        text(reg_, 34.f, {pmn.x+20.f*u,(pmn.y+pmx.y)*0.5f},rgb(col::bright),profile.c_str());
        ImGui::SetCursorScreenPos(pmn);
        if(ImGui::InvisibleButton("##catalog_profile",{pmx.x-pmn.x,pmx.y-pmn.y})) {
            catalog_profiles_.switch_to((catalog_profiles_.active()+1)%CatalogProfiles::count,W,store_);
            toast("Локальный профиль изменён");
        }
        const ImVec2 mn{X(1344), Y(150)}, mx{X(1777), Y(227)};
        dl->AddRectFilled(mn, mx, rgb(col::field), 14.f * u);
        const char* groups[] = {"Все", "Оружие", "Перчатки", "Агенты"};
        text(reg_, 38.5f, {mn.x + 20.f * u, (mn.y + mx.y) * 0.5f}, rgb(col::bright), groups[int(catalog_group_)]);
        icon_chevron_d(dl, {mx.x - 34.f * u, (mn.y + mx.y) * 0.5f}, 12.f * u, rgb(col::dim), 3.f * u);
        ImGui::SetCursorScreenPos(mn);
        if (ImGui::InvisibleButton("##catalog_filter", {mx.x-mn.x, mx.y-mn.y})) { catalog_group_ = CatalogGroup((int(catalog_group_)+1)%4); scroll_ref() = 0.f; }
    } else {
        const WeaponEntry& we = W[size_t(skins_weapon_)];
        const ImVec2 bmn{X(43), Y(153)}, bmx{X(268), Y(225)};
        dl->AddRectFilled(bmn, bmx, rgb(0x101012), 14.f * u);
        { const ImVec2 c{bmn.x + 36.f * u, (bmn.y + bmx.y) * 0.5f}; const float s2 = 9.f * u; dl->AddPolyline(std::array<ImVec2, 3>{{{c.x + s2 * 0.3f, c.y - s2 * 0.6f}, {c.x - s2 * 0.3f, c.y}, {c.x + s2 * 0.3f, c.y + s2 * 0.6f}}}.data(), 3, rgb(col::dim), 0, 2.8f * u); }
        text(reg_, 38.5f, {bmn.x + 78.f * u, (bmn.y + bmx.y) * 0.5f}, rgb(col::text), "Назад");
        ImGui::SetCursorScreenPos(bmn);
        if (ImGui::InvisibleButton("##skback", {bmx.x - bmn.x, bmx.y - bmn.y})) skins_weapon_ = -1;
        text(semi_, 43.f, {X(294), Y(189)}, rgb(col::text), we.name.c_str());
        if (we.name == "Перчатки") {
            float pat = std::clamp(store_.f("skn.gloves_pattern", 0.f), 0.f, 1.f);
            const ImVec2 pmn{X(1333), Y(153)}, pmx{X(1777), Y(225)};
            dl->AddRectFilled(pmn, pmx, rgb(0x101012), 14.f * u);
            char pbuf[48];
            std::snprintf(pbuf, sizeof pbuf, "Паттерн: %.2f", pat);
            text(reg_, 34.f, {pmn.x + 20.f * u, (pmn.y + pmx.y) * 0.5f}, rgb(col::bright), pbuf);
            ImGui::SetCursorScreenPos(pmn);
            if (ImGui::InvisibleButton("##gloves_pattern", {pmx.x - pmn.x, pmx.y - pmn.y})) {
                pat = (pat >= 0.99f) ? 0.f : std::min(1.f, std::round((pat + 0.1f) * 100.f) / 100.f);
                store_.def("skn.gloves_pattern", 0.f).v[0] = pat;
            }
        } else {
            text(reg_, 30.f, {X(1777), Y(176)}, rgb(col::dim), catalog_preview_message(catalog_profiles_.status(we,store_)), true);
        }
        const ImVec2 smn{X(43), Y(248)}, smx{X(1307), Y(324)};
        dl->AddRectFilled(smn, smx, rgb(0x101012), 14.f * u);
        dl->AddCircle({smn.x + 36.f * u, (smn.y + smx.y) * 0.5f - 2.f * u}, 10.f * u, rgb(col::dim), 16, 2.6f * u);
        dl->AddLine({smn.x + 44.f * u, (smn.y + smx.y) * 0.5f + 6.f * u}, {smn.x + 52.f * u, (smn.y + smx.y) * 0.5f + 14.f * u}, rgb(col::dim), 2.6f * u);
        dl->PushClipRect(smn, smx, true);
        text(reg_, 40.f, {smn.x + 90.f * u, (smn.y + smx.y) * 0.5f}, rgb(col::dim), catalog_query_.empty() ? "Поиск" : catalog_query_.c_str());
        dl->PopClipRect();
        ImGui::SetCursorScreenPos(smn);
        if (ImGui::InvisibleButton("##catalog_search", {smx.x-smn.x, smx.y-smn.y})) { dlg_ = Dlg::CatalogSearch; dlg_text_ = catalog_query_; kb_open_ = true; dlg_anim_ = 0.f; }
        const ImVec2 rmn{X(1333), Y(248)}, rmx{X(1777), Y(324)};
        dl->AddRectFilled(rmn, rmx, rgb(0x101012), 14.f * u);
        const char* variants[] = {"Все", "Обычные", "StatTrak"};
        text(reg_, 38.5f, {rmn.x + 20.f * u, (rmn.y + rmx.y) * 0.5f}, rgb(col::bright), variants[int(catalog_variant_)]);
        icon_chevron_d(dl, {rmx.x - 34.f * u, (rmn.y + rmx.y) * 0.5f}, 12.f * u, rgb(col::dim), 3.f * u);
        ImGui::SetCursorScreenPos(rmn);
        if (ImGui::InvisibleButton("##variant_filter", {rmx.x-rmn.x, rmx.y-rmn.y})) { catalog_variant_ = CatalogVariant((int(catalog_variant_)+1)%3); scroll_ref() = 0.f; }
    }
}

void Menu::draw_header(Frame& f) {
    const float u = f.u;
    ImDrawList* dl = f.dl;
    const float hh = 124.f * u;
    const ImVec2 a = f.wmin, b{f.wmax.x, f.wmin.y + hh};
    dl->AddRectFilled(a, b, rgb(col::header), 26.f * u * col::round_k, ImDrawFlags_RoundCornersTop);
    dl->AddRectFilled(a, {a.x + 52.f * u, b.y}, rgb(col::glow), 26.f * u * col::round_k, ImDrawFlags_RoundCornersTopLeft);
    dl->AddRectFilledMultiColor({a.x + 26.f * u, a.y + 1.f}, {a.x + (b.x - a.x) * 0.30f, b.y}, rgb(col::glow), rgb(col::header), rgb(col::header), rgb(col::glow));
    dl->AddLine({a.x, b.y}, {b.x, b.y}, rgb(col::border), 1.f);
    const float cy = a.y + hh * 0.5f + 2.f * u;
    logo_n(dl, {a.x + 42.f * u, cy - 26.f * u}, 52.f * u);
    const ImVec2 ts = logo_->CalcTextSizeA(70.f * u * kEm, FLT_MAX, 0.f, "nuar");
    dl->AddText(logo_, 70.f * u * kEm, {a.x + 108.f * u, cy - ts.y * 0.5f - 2.f * u}, rgb(col::light ? 0x12171d : 0xffffff), "nuar");

    // tabs (only on the main pages)
    const Section& sec = model_.sections[size_t(section_)];
    float tx = a.x + 331.f * u;
    if (mode_ == Mode::Main) for (size_t i = 0; i < sec.tabs.size(); ++i) {
        const bool act = int(i) == tab_[size_t(section_)];
        const ImVec2 t = reg_->CalcTextSizeA(39.1f * u * kEm, FLT_MAX, 0.f, sec.tabs[i].name.c_str());
        ImFont* fo = act ? semi_ : reg_;
        const float tfs = (act ? 38.f : 39.1f) * u * kEm;
        const ImVec2 t2 = fo->CalcTextSizeA(tfs, FLT_MAX, 0.f, sec.tabs[i].name.c_str());
        dl->AddText(fo, tfs, {tx, cy - t2.y * 0.5f}, rgb(act ? col::accent_text : col::dim), sec.tabs[i].name.c_str());
        if (act) dl->AddRectFilled({tx, a.y + hh - 5.f * u}, {tx + t2.x, a.y + hh - 1.f * u}, rgb(col::accent), 2.f * u);
        ImGui::PushID(int(i));
        ImGui::SetCursorScreenPos({tx - 14.f * u, a.y});
        if (ImGui::InvisibleButton("##tab", {t.x + 28.f * u, hh})) { tab_[size_t(section_)] = int(i); stack_.clear(); combo_.open = false; menu_popup_ = profile_popup_ = false; }
        ImGui::PopID();
        tx += t.x + 58.f * u;
    }
    // right icons: eye (players tab only), save (configs), gear (interface settings)
    const bool players = mode_ == Mode::Main && section_ == 1 && tab_[1] <= 1;   // eye (ESP preview) is shown on Игроки and Модели
    float ix = f.wmax.x - 102.f * u;
    auto icon_btn = [&](const char* id, auto&& draw, bool& hit) {
        ImGui::SetCursorScreenPos({ix - 40.f * u, cy - 40.f * u});
        hit = ImGui::InvisibleButton(id, {80.f * u, 80.f * u});
        draw({ix, cy});
        ix -= 117.f * u;
    };
    bool gear = false, save = false, eye = false;
    icon_btn("##gear", [&](ImVec2 c) { icon_gear(dl, c, 21.f * u, rgb(mode_ == Mode::Settings ? col::accent : col::bright), 3.f * u); }, gear);
    icon_btn("##save", [&](ImVec2 c) { icon_save(dl, c, 19.f * u, rgb(mode_ == Mode::Configs ? col::accent : col::bright), 3.f * u); }, save);
    if (players) icon_btn("##eye", [&](ImVec2 c) { icon_eye(dl, c, 22.f * u, rgb(eye_on_ ? col::accent : col::bright), 3.f * u); }, eye);
    if (mode_ == Mode::Configs) {   // "Обновить" with the divider, left of the save icon
        const float rx = f.wmax.x - 524.f * u;
        const ImVec2 t = reg_->CalcTextSizeA(31.7f * u * kEm, FLT_MAX, 0.f, "Обновить");
        icon_refresh(dl, {rx, cy}, 14.f * u, rgb(col::bright), 2.8f * u);
        dl->AddText(reg_, 31.7f * u * kEm, {rx + 40.f * u, cy - t.y * 0.5f}, rgb(col::dim), "Обновить");
        dl->AddLine({f.wmax.x - 288.f * u, cy - 24.f * u}, {f.wmax.x - 288.f * u, cy + 24.f * u}, rgb(col::outline), 1.5f);
        ImGui::SetCursorScreenPos({rx - 24.f * u, cy - 40.f * u});
        if (ImGui::InvisibleButton("##refresh", {250.f * u, 80.f * u})) cfg_dirty_ = true;
    }
    if (save) { mode_ = mode_ == Mode::Configs ? Mode::Main : Mode::Configs; cfg_open_.clear(); cfg_dirty_ = true; stack_.clear(); combo_.open = false; menu_popup_ = profile_popup_ = false; dlg_ = Dlg::None; kb_open_ = false; }
    if (gear) { mode_ = mode_ == Mode::Settings ? Mode::Main : Mode::Settings; cfg_open_.clear(); stack_.clear(); combo_.open = false; menu_popup_ = profile_popup_ = false; dlg_ = Dlg::None; kb_open_ = false; }
    if (eye) toast("Предпросмотр недоступен; игровые функции не проверены");
}

void Menu::draw_nav(Frame& f) {
    const float u = f.u;
    ImDrawList* dl = f.dl;
    const float nh = 125.f * u;
    const ImVec2 a{f.wmin.x, f.wmax.y - nh}, b = f.wmax;
    dl->AddRectFilled(a, b, rgb(col::header), 26.f * u * col::round_k, ImDrawFlags_RoundCornersBottom);
    dl->AddLine(a, {b.x, a.y}, rgb(col::border), 1.f);
    const float x0 = f.wmin.x + 43.f * u, cw = (f.wmax.x - f.wmin.x - 86.f * u) / 4.f;
    for (size_t i = 0; i < model_.sections.size(); ++i) {
        const bool act = int(i) == section_ && mode_ == Mode::Main;
        const ImVec2 c{x0 + cw * (float(i) + 0.5f), a.y + nh * 0.5f + 2.f * u};
        const ImU32 colr = rgb(act ? col::accent : col::dim);
        const char* nm = model_.sections[i].name.c_str();
        const ImVec2 ts = reg_->CalcTextSizeA(40.4f * u * kEm, FLT_MAX, 0.f, nm);
        const float total = 40.f * u + 34.f * u + ts.x, sx = c.x - total * 0.5f;
        const ImVec2 ic{sx + 20.f * u, c.y};
        const std::string& icn = model_.sections[i].icon;
        if (icn == "aim") icon_aim(dl, ic, 20.f * u, colr, 3.f * u);
        else if (icn == "eye") icon_eye(dl, ic, 22.f * u, colr, 3.f * u);
        else if (icn == "sliders") icon_sliders(dl, ic, 20.f * u, colr, 3.f * u);
        else icon_sword(dl, ic, 20.f * u, colr, 3.f * u);
        dl->AddText(reg_, 40.4f * u * kEm, {sx + 74.f * u, c.y - ts.y * 0.5f}, colr, nm);
        if (act) dl->AddRectFilled({c.x - 70.f * u, a.y + 1.f * u}, {c.x + 70.f * u, a.y + 5.f * u}, rgb(col::accent), 2.f * u);
        ImGui::PushID(int(i));
        ImGui::SetCursorScreenPos({x0 + cw * float(i), a.y});
        if (ImGui::InvisibleButton("##nav", {cw, nh})) { section_ = int(i); mode_ = Mode::Main; cfg_open_.clear(); dlg_ = Dlg::None; kb_open_ = false; menu_popup_ = profile_popup_ = false; stack_.clear(); combo_.open = false; if (model_.sections[size_t(section_)].skins) skins_weapon_ = -1; }
        ImGui::PopID();
    }
}

void Menu::draw_opener(Frame& f) {   // the watermark pill in the top-left corner (as in Nuar): tapping it opens/closes the menu
    const float u = f.u;
    const int open_mode = int(store_.f("ui.open") + 0.5f);   // 0 bar + watermark, 1 bar, 2 watermark
    const bool pill_on = open_mode == 2 || (open_mode == 0 && store_.b("ui.wm.on"));
    if (!pill_on) return;
    const int mask = int(store_.f("ui.wm.content", 15.f) + 0.5f);
    const float alpha = std::clamp(store_.f("ui.wm.alpha", 95.f) / 100.f, 0.2f, 1.f);
    const ImVec2 mn{28.f * u, 28.f * u};
    // measure
    const char* site = "espFULL"; const char* ver = "1.1.0";
    const ImVec2 wmk = logo_->CalcTextSizeA(48.f * u * kEm, FLT_MAX, 0.f, "nuar"), ssz = reg_->CalcTextSizeA(31.f * u * kEm, FLT_MAX, 0.f, site), vsz = reg_->CalcTextSizeA(31.f * u * kEm, FLT_MAX, 0.f, ver);
    float wd = 24.f * u;
    const float logo_w = 34.f * u, gap = 12.f * u;
    if (mask & 1) wd += logo_w + gap;
    if (mask & 2) wd += wmk.x + 22.f * u;
    if ((mask & 1) || (mask & 2)) { if (mask & 12) wd += 20.f * u; }
    if (mask & 4) wd += ssz.x + 26.f * u;
    if (mask & 8) wd += 24.f * u + vsz.x + 14.f * u;
    wd = std::max(wd + 6.f * u, 90.f * u);
    const ImVec2 sz{wd, 68.f * u};
    ImGui::SetNextWindowPos(mn);
    ImGui::SetNextWindowSize(sz);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
    ImGui::Begin("##nuar_pill", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const int v0 = dl->VtxBuffer.Size;
    dl->AddRectFilled(mn, {mn.x + sz.x, mn.y + sz.y}, rgb(col::light ? 0xf4f6f9 : 0x0d0d0e, 0.92f), 20.f * u * col::round_k);
    dl->AddRect(mn, {mn.x + sz.x, mn.y + sz.y}, rgb(col::light ? col::outline : 0x232326), 20.f * u * col::round_k, 0, 1.5f);
    float x = mn.x + 24.f * u;
    const float cy = mn.y + sz.y * 0.5f;
    if (mask & 1) { logo_n(dl, {x, mn.y + 17.f * u}, logo_w); x += logo_w + gap; }
    if (mask & 2) { dl->AddText(logo_, 48.f * u * kEm, {x, cy - wmk.y * 0.5f - 2.f * u}, rgb(col::light ? 0x12171d : 0xffffff), "nuar"); x += wmk.x + 22.f * u; }
    if (((mask & 1) || (mask & 2)) && (mask & 12)) { dl->AddLine({x - 8.f * u, mn.y + 16.f * u}, {x - 8.f * u, mn.y + sz.y - 16.f * u}, rgb(col::light ? col::outline : 0x2a2a2e), 1.5f); x += 12.f * u; }
    if (mask & 4) { dl->AddText(reg_, 31.f * u * kEm, {x, cy - ssz.y * 0.5f}, rgb(col::dim), site); x += ssz.x + 26.f * u; }
    if (mask & 8) { icon_branch(dl, {x + 8.f * u, cy}, 14.f * u, rgb(col::accent), 2.4f * u); dl->AddText(reg_, 31.f * u * kEm, {x + 28.f * u, cy - vsz.y * 0.5f}, rgb(col::dim), ver); }
    fade_vertices(dl, v0, alpha);
    ImGui::SetCursorScreenPos(mn);
    if (ImGui::InvisibleButton("##pill", sz)) set_open(!open_);
    ImGui::End();
    ImGui::PopStyleVar(2);
}

void Menu::draw_bar_opener(Frame& f) {   // "Полоска": the thin bar at the bottom edge of the screen
    const int open_mode = int(store_.f("ui.open") + 0.5f);
    if (open_mode == 2) return;
    const float u = f.u;
    const ImVec2 sz{300.f * u, 70.f * u}, mn{(f.display.x - sz.x) * 0.5f, f.display.y - sz.y};
    ImGui::SetNextWindowPos(mn);
    ImGui::SetNextWindowSize(sz);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
    ImGui::Begin("##nuar_bar", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGui::SetCursorScreenPos(mn);
    const bool hit = ImGui::InvisibleButton("##barbtn", sz);
    const float bw = 80.f * u, bh = 8.f * u, by = f.display.y - 24.f * u;
    dl->AddRectFilled({f.display.x * 0.5f - bw * 0.5f, by - bh * 0.5f}, {f.display.x * 0.5f + bw * 0.5f, by + bh * 0.5f}, IM_COL32(255, 255, 255, ImGui::IsItemActive() ? 255 : 215), bh * 0.5f);
    if (hit) set_open(!open_);
    ImGui::End();
    ImGui::PopStyleVar(2);
}

void Menu::draw_window(Frame& f) {
    const float u = f.u;
    const float sc = std::clamp(store_.f("ui.scale", 1.f), 0.5f, 1.6f);
    const float w = std::min(f.display.x * 0.65f * sc, f.display.x - 8.f), h = std::min(f.display.y * 0.836f * sc, f.display.y - 8.f);
    const float hdr = 124.f * u;   // header height (the draggable part)
    // placement from the stored centre; at least 30% of the width and the whole header stay on screen
    auto place = [&] {
        const float cx = std::clamp(store_.f("ui.pos_x", 0.5f), 0.f, 1.f) * f.display.x, cy = std::clamp(store_.f("ui.pos_y", 0.5f), 0.f, 1.f) * f.display.y;
        f.wmin = {std::clamp(cx - w * 0.5f, std::min(0.f, f.display.x - w) - w * 0.7f, f.display.x - w * 0.3f), std::clamp(cy - h * 0.5f, std::min(0.f, f.display.y - h), std::max(0.f, f.display.y - hdr))};
        f.wmax = {f.wmin.x + w, f.wmin.y + h};
    };
    place();
    {   // drag by the header: a press that moves further than the threshold becomes a window drag (and cancels the tab/icon press under the finger)
        const bool blocked = combo_.open || menu_popup_ || profile_popup_ || dlg_ != Dlg::None || kb_open_;
        const float thr = 14.f * u;
        if (ImGui::IsMouseClicked(0) && !blocked && ImGui::IsMouseHoveringRect(f.wmin, {f.wmax.x, f.wmin.y + hdr}, false)) {
            win_drag_ = true; win_drag_on_ = false; win_drag_start_ = f.io->MousePos;
            win_drag_origin_ = {store_.f("ui.pos_x", 0.5f), store_.f("ui.pos_y", 0.5f)};
        }
        if (win_drag_) {
            if (!ImGui::IsMouseDown(0)) win_drag_ = false;
            else {
                const float dx = f.io->MousePos.x - win_drag_start_.x, dy = f.io->MousePos.y - win_drag_start_.y;
                if (!win_drag_on_ && std::max(std::fabs(dx), std::fabs(dy)) > thr) { win_drag_on_ = true; ImGui::ClearActiveID(); }
                if (win_drag_on_) {
                    if (Value* px = store_.find("ui.pos_x")) px->v[0] = std::clamp(win_drag_origin_.x + dx / f.display.x, 0.f, 1.f);
                    if (Value* py = store_.find("ui.pos_y")) py->v[0] = std::clamp(win_drag_origin_.y + dy / f.display.y, 0.f, 1.f);
                    place();
                }
            }
        }
    }
    ImGui::SetNextWindowPos(f.wmin);
    ImGui::SetNextWindowSize({w, h});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
    ImGui::Begin("##nuar_menu", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing);
    f.dl = ImGui::GetWindowDrawList();
    const int win_vtx0 = f.dl->VtxBuffer.Size;
    f.dl->AddRectFilled(f.wmin, f.wmax, rgb(col::window), 26.f * u * col::round_k);
    f.dl->AddRect(f.wmin, f.wmax, rgb(col::outline), 26.f * u * col::round_k, 0, 1.5f);

    const Section& sec = model_.sections[size_t(section_)];
    float top_extra = 0.f;
    const float hh = 124.f * u, nh = 125.f * u;
    f.vmin = {f.wmin.x, f.wmin.y + hh + 1.f};
    f.vmax = {f.wmax.x, f.wmax.y - nh - 1.f};

    // content (clipped, scrolled)
    float& sc_ref = scroll_ref();
    f.scroll = sc_ref;
    ImGui::PushClipRect(f.vmin, f.vmax, true);
    f.dl->PushClipRect(f.vmin, f.vmax, true);
    const Page* page = &sec.page;
    if (!sec.tabs.empty()) page = &sec.tabs[size_t(tab_[size_t(section_)])].page;
    std::string detail_title, master;
    const bool main = mode_ == Mode::Main;
    if (!main) {} else if (sec.skins) {} else if (!stack_.empty()) {
        if (const Detail* d = model_.find_detail(stack_.back())) {
            page = &d->page; detail_title = d->title; master = d->master_key;
            if (sec.name == "Visuals" && !master.empty() && visual_setting_status(master) == VisualSettingStatus::NotImplemented) detail_title = "* " + detail_title;
            if (section_ == 0 && aim_setting_status(master) == AimSettingStatus::Unavailable) detail_title = "* " + detail_title;
        }
        top_extra = 118.f * u;
    } else if (sec.profile_bar) top_extra = 114.f * u;
    const int page_vtx0 = f.dl->VtxBuffer.Size;
    // while a pop-up or dialog is open the widgets under it must not take the hover (ImGui gives it to the first of overlapping items)
    const bool modal = combo_.open || (main && (menu_popup_ || profile_popup_)) || dlg_ != Dlg::None;
    if (modal) ImGui::BeginDisabled();
    if (mode_ == Mode::Configs) draw_configs(f);
    else if (mode_ == Mode::Settings) draw_page(f, model_.settings, 0.f);
    else if (sec.skins) draw_skins(f);
    else {
        const bool visuals = sec.name == "Visuals";
        const bool combat = section_ == 0;
        draw_page(f, *page, top_extra + (combat ? 182.f * u : visuals ? 72.f * u : 0.f));
        if (visuals) {
            const float x = f.wmin.x + 43.f * u;
            const float y = f.vmin.y + 33.f * u + top_extra - f.scroll;
            f.dl->AddText(reg_, 32.f * u * kEm, {x, y}, rgb(col::dim), "* Нет реализации   ~ Частично   |   В игре не проверено");
        }
        if (combat) {
            const float x = f.wmin.x + 43.f * u;
            const float y = f.vmin.y + 33.f * u + top_extra - f.scroll;
            std::string profile = aim_runtime_profile_;
            if (profile == "general") profile = "Общий";
            else if (profile.rfind("cat:",0) == 0) profile = profile.substr(4);
            else if (profile.rfind("w:",0) == 0) profile = profile.substr(2);
            const std::string active = "Профиль в игре — " + (profile.empty() ? "ожидание оружия" : profile)
                + (aim_runtime_profile_.empty() || aim_runtime_profile_ == profile_id_ ? "" : " (редактируется другой)");
            f.dl->AddText(reg_, 30.f * u * kEm, {x,y}, rgb(col::dim), "* Нет реализации   ~ Частично   |   В игре не проверено");
            f.dl->AddText(reg_, 30.f * u * kEm, {x,y+53.f*u}, rgb(col::dim), active.c_str());
            if (!aim_runtime_profile_.empty() && aim_runtime_profile_ != profile_id_) {
                ImGui::SetCursorScreenPos({x,y+53.f*u});
                if (ImGui::InvisibleButton("##active_aim_profile", {f.wmax.x-x-43.f*u, 48.f*u}))
                    select_profile(aim_runtime_profile_);
            }
            f.dl->AddText(reg_, 30.f * u * kEm, {x,y+106.f*u}, rgb(col::accent_text), aim_runtime_status_.c_str());
        }
    }
    // detail sub-header / profile bar (drawn on top of the scrolled area, they scroll with it)
    if (main) {
        const float yy = f.vmin.y + 33.f * u - f.scroll;
        if (!stack_.empty()) {
            const float cy = yy + 56.f * u;
            icon_arrow_l(f.dl, {f.wmin.x + 100.f * u, cy}, 19.f * u, rgb(col::bright), 3.f * u);
            const ImVec2 ts = semi_->CalcTextSizeA(43.f * u * kEm, FLT_MAX, 0.f, detail_title.c_str());
            f.dl->AddText(semi_, 43.f * u * kEm, {f.wmin.x + 160.f * u, cy - ts.y * 0.5f}, rgb(col::text), detail_title.c_str());
            ImGui::SetCursorScreenPos({f.wmin.x + 60.f * u, cy - 45.f * u});
            if (ImGui::InvisibleButton("##back", {420.f * u, 90.f * u})) stack_.pop_back();
            if (!master.empty()) {
                const float tw = 117.f * u, th = 62.f * u, right = f.wmax.x - 70.f * u;
                const bool on = store_.b(master);
                ImGuiStorage* st = ImGui::GetStateStorage();
                const ImGuiID id = ImGui::GetID("##master");
                float& a = *st->GetFloatRef(id, on ? 1.f : 0.f);
                a = lerp(a, on ? 1.f : 0.f, std::min(1.f, f.io->DeltaTime * 16.f));
                auto mix = [&](unsigned c0, unsigned c1) { const int r0 = (c0 >> 16) & 255, g0 = (c0 >> 8) & 255, b0 = c0 & 255, r1 = (c1 >> 16) & 255, g1 = (c1 >> 8) & 255, b1 = c1 & 255;
                    return IM_COL32(int(lerp(float(r0), float(r1), a)), int(lerp(float(g0), float(g1), a)), int(lerp(float(b0), float(b1), a)), 255); };
                const ImVec2 tmin{right - tw, cy - th * 0.5f};
                f.dl->AddRectFilled(tmin, {tmin.x + tw, tmin.y + th}, mix(col::toggle_off, col::accent), th * 0.5f);
                if (col::light && a < 0.5f) f.dl->AddRect(tmin, {tmin.x + tw, tmin.y + th}, rgb(col::field_border), th * 0.5f, 0, 1.5f);
                const float kd = 50.f * u, kx = lerp(tmin.x + 6.f * u + kd * 0.5f, tmin.x + tw - 6.f * u - kd * 0.5f, a);
                f.dl->AddCircleFilled({kx, cy}, kd * 0.5f, mix(col::knob_off, col::knob_on), 24);
                ImGui::SetCursorScreenPos(tmin);
                if (ImGui::InvisibleButton("##masterb", {tw, th})) { if (Value* v = store_.find(master)) v->v[0] = on ? 0.f : 1.f; }
            }
        } else if (sec.profile_bar) {
            const float x0 = f.wmin.x + 43.f * u, x1 = f.wmax.x - 43.f * u - 131.f * u, cy = yy + 40.f * u, hgt = 78.f * u;
            f.dl->AddRectFilled({x0, cy - hgt * 0.5f}, {x1, cy + hgt * 0.5f}, rgb(col::field), 14.f * u * col::round_k);
            if (col::field_border) f.dl->AddRect({x0, cy - hgt * 0.5f}, {x1, cy + hgt * 0.5f}, rgb(col::field_border), 14.f * u * col::round_k, 0, 1.5f);
            std::string t = "Общий профиль";
            if (profile_id_.rfind("cat:", 0) == 0) t = profile_id_.substr(4); else if (profile_id_.rfind("w:", 0) == 0) t = profile_id_.substr(2);
            const ImVec2 ts = reg_->CalcTextSizeA(38.56f * u * kEm, FLT_MAX, 0.f, t.c_str());
            f.dl->AddText(reg_, 38.56f * u * kEm, {x0 + 20.f * u, cy - ts.y * 0.5f}, rgb(col::bright), t.c_str());
            icon_chevron_d(f.dl, {x1 - 36.f * u, cy}, 10.f * u, rgb(col::dim), 2.6f * u);
            f.dl->AddRectFilled({x1 + 42.f * u, cy - hgt * 0.5f}, {x1 + 131.f * u, cy + hgt * 0.5f}, rgb(col::field), 14.f * u * col::round_k);
            if (col::field_border) f.dl->AddRect({x1 + 42.f * u, cy - hgt * 0.5f}, {x1 + 131.f * u, cy + hgt * 0.5f}, rgb(col::field_border), 14.f * u * col::round_k, 0, 1.5f);
            for (int i = 0; i < 3; ++i) f.dl->AddCircleFilled({x1 + 66.f * u + 22.f * u * float(i), cy}, 4.f * u, rgb(col::bright), 10);
            ImGui::SetCursorScreenPos({x0, cy - hgt * 0.5f});
            if (ImGui::InvisibleButton("##profile", {x1 - x0, hgt})) { profile_popup_ = true; popup_anim_ = 0.f; }
            ImGui::SetCursorScreenPos({x1 + 42.f * u, cy - hgt * 0.5f});
            if (ImGui::InvisibleButton("##dots", {89.f * u, hgt})) { menu_popup_ = true; popup_anim_ = 0.f; }
        }
    }
    if (modal) ImGui::EndDisabled();
    draw_combo_popup(f);
    if (main && menu_popup_) draw_menu_popup(f);
    if (main && profile_popup_) draw_profile_popup(f);
    {   // content fades into the window background at both edges of the scrolled view (as in the original)
        const ImU32 solid = rgb(col::window, 1.f), clear = rgb(col::window, 0.f);
        const float ft = 30.f * u, fb = 58.f * u;
        f.dl->AddRectFilledMultiColor({f.vmin.x, f.vmin.y}, {f.vmax.x - 40.f * u, f.vmin.y + ft}, solid, solid, clear, clear);
        f.dl->AddRectFilledMultiColor({f.vmin.x, f.vmax.y - fb}, {f.vmax.x - 40.f * u, f.vmax.y}, clear, clear, solid, solid);
    }
    if (page_sheet_) {   // detail pages open like Nuar's sheets: fast fade-in and a 28 px slide up (anim.h, sub_2794AC4)
        shift_vertices(f.dl, page_vtx0, 0.f, anim::kSheetSlidePx * u * anim::sheet_slide(page_anim_));
        fade_vertices(f.dl, page_vtx0, anim::sheet_alpha(page_anim_));
    } else fade_vertices(f.dl, page_vtx0, ease_out(page_anim_));
    f.dl->PopClipRect();
    ImGui::PopClipRect();
    draw_dialog(f);

    // touch scrolling of the content view (finger drags the page; a mostly vertical drag cancels the press under the finger)
    {
        const float thr = 14.f * u;
        const bool in_view = ImGui::IsMouseHoveringRect(f.vmin, f.vmax, false);
        if (ImGui::IsMouseClicked(0) && in_view && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) { drag_ = Drag::Undecided; drag_start_ = f.io->MousePos; }
        if (drag_ != Drag::None) {
            if (!ImGui::IsMouseDown(0)) drag_ = Drag::None;
            else {
                const float dx = f.io->MousePos.x - drag_start_.x, dy = f.io->MousePos.y - drag_start_.y;
                if (drag_ == Drag::Undecided && std::max(std::fabs(dx), std::fabs(dy)) > thr) {
                    drag_ = std::fabs(dy) > std::fabs(dx) * 1.3f ? Drag::Scroll : Drag::Widget;
                    if (drag_ == Drag::Scroll) ImGui::ClearActiveID();
                }
                if (drag_ == Drag::Scroll) sc_ref -= f.io->MouseDelta.y;
            }
        }
        const float max_scroll = std::max(0.f, f.content_h + 33.f * u + top_extra * 0.f - (f.vmax.y - f.vmin.y) + 20.f * u);
        sc_ref = std::clamp(sc_ref, 0.f, max_scroll);
        // scrollbar thumb
        if (max_scroll > 0.f) {
            const float vh = f.vmax.y - f.vmin.y, th = std::max(60.f * u, vh * vh / (vh + max_scroll)), ty = f.vmin.y + 8.f * u + (vh - 16.f * u - th) * (sc_ref / max_scroll);
            f.dl->AddRectFilled({f.wmax.x - 14.f * u - col::scroll_w * u, ty}, {f.wmax.x - 14.f * u, ty + th}, rgb(col::scrollbar), 6.f * u);
        }
    }
    draw_header(f);
    draw_nav(f);
    const float oe = ease_out(open_anim_);
    if (oe < 0.999f) shift_vertices(f.dl, win_vtx0, 0.f, 18.f * u * (1.f - oe));
    fade_vertices(f.dl, win_vtx0, oe * std::clamp(store_.f("ui.opacity", 100.f) / 100.f, 0.3f, 1.f));
    ImGui::End();
    ImGui::PopStyleVar(2);
    if (oe > 0.01f) {
        ImGui::GetBackgroundDrawList()->AddRectFilled({0.f, 0.f}, f.display, IM_COL32(0, 0, 0, int(92.f * oe)));
    }
    draw_keyboard(f);
}

Action Menu::draw(ImVec2 display, uint64_t now_ms) {
    Frame f;
    f.display = display;
    f.now = now_ms;
    f.io = &ImGui::GetIO();
    now_ms_ = now_ms;
    if (!reg_ || !semi_ || !logo_) return Action::None;   // fonts are attached right after the ImGui context is created
    apply_ui_settings();
    f.u = display.y / 1272.f * std::clamp(store_.f("ui.scale", 1.f), 0.5f, 1.6f);
    draw_opener(f);
    draw_bar_opener(f);
    const float dt = last_ms_ ? std::min(0.1f, float(now_ms - last_ms_) / 1000.f) : 0.f;
    last_ms_ = now_ms;
    // menu fade (150 ms) and page fade (110 ms, 200 ms for detail pages)
    open_anim_ = std::clamp(open_anim_ + (open_ ? 1.f : -1.f) * dt / 0.15f, 0.f, 1.f);
    const std::string pk = page_key();
    if (pk != last_page_key_) { last_page_key_ = pk; page_anim_ = 0.f; page_sheet_ = !(stack_.empty() && cfg_open_.empty()); page_dur_ = page_sheet_ ? anim::kSheetSeconds : 0.11f; }
    page_anim_ = std::min(1.f, page_anim_ + (page_sheet_ ? anim::sheet_step(dt) : dt / page_dur_));
    popup_anim_ = std::min(1.f, popup_anim_ + dt / 0.15f);
    if (open_anim_ > 0.f) draw_window(f);
    skins_.frame_end(now_ms);
    draw_toasts(f);
    return f.action;
}

std::vector<platform::Rect> Menu::capture_rects() const {
    std::vector<platform::Rect> r;
    ImGuiContext& g = *ImGui::GetCurrentContext();
    for (ImGuiWindow* w : g.Windows) {
        if (!w->WasActive || w->Hidden || (w->Flags & ImGuiWindowFlags_NoMouseInputs) || (w->Flags & ImGuiWindowFlags_ChildWindow)) continue;
        r.push_back({w->Pos.x, w->Pos.y, w->Pos.x + w->Size.x, w->Pos.y + w->Size.y});
    }
    return r;
}

}  // namespace nuar
