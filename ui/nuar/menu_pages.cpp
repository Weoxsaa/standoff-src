
// ================================================================================
// Проверенные сурсы в боте @imguisource_bot
// Официальный канал: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Второй канал: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

// Parts of the menu that sit around the settings pages: configs page (save icon), modal dialogs, the on-screen keyboard, notifications,
// the "…" and profile pop-ups, theme/interface settings and config (de)serialisation. Layout numbers were measured on the running app.
#include <algorithm>
#include <cctype>

#include "imgui_internal.h"
#include "menu_internal.h"
#include "catalog_selection.h"
#include "platform/clipboard.h"
#include "platform/log.h"

namespace nuar {
using namespace ui;

namespace {

struct ProfCat { const char* name; std::vector<const char*> weapons; };
const std::vector<ProfCat>& prof_cats() {
    static const std::vector<ProfCat> c = {
        {"Пистолеты", {"G22", "USP", "P350", "Desert Eagle", "TEC-9", "F/S", "Berettas"}},
        {"ПП", {"UMP45", "Akimbo Uzi", "MP7", "P90", "MP5", "MAC10"}},
        {"Винтовки", {"VAL", "M4A1", "AKR", "AKR12", "M4", "M16", "FAMAS", "FN FAL"}},
        {"Снайперки", {"AWM", "M40", "M110", "Mallard"}},
        {"Дробовики", {"SM1014", "FabM", "SPAS"}},
        {"Тяжёлое", {"M60"}},
    };
    return c;
}

const char* kAimPrefixes[3] = {"aim.", "trigger.", "auto."};

std::string trim(std::string s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\n' || s.back() == '\r' || s.back() == '\t')) s.pop_back();
    size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t')) ++i;
    return s.substr(i);
}

size_t utf8_count(const std::string& s) { size_t n = 0; for (unsigned char c : s) if ((c & 0xC0) != 0x80) ++n; return n; }

std::string upper_utf8(const std::string& s) {
    if (s.size() == 1) return std::string(1, char(std::toupper(static_cast<unsigned char>(s[0]))));
    if (s.size() == 2) {
        const unsigned char a = static_cast<unsigned char>(s[0]), b = static_cast<unsigned char>(s[1]);
        if (a == 0xD0 && b >= 0xB0 && b <= 0xBF) return std::string{char(0xD0), char(b - 0x20)};       // а-п
        if (a == 0xD1 && b >= 0x80 && b <= 0x8F) return std::string{char(0xD0), char(b + 0x20)};       // р-я
        if (a == 0xD1 && b == 0x91) return std::string{char(0xD0), char(0x81)};                         // ё
    }
    return s;
}

void text_c(ImDrawList* dl, ImFont* fo, float px, ImVec2 c, ImU32 col_, const char* t) {   // centred on c
    const ImVec2 ts = fo->CalcTextSizeA(px, FLT_MAX, 0.f, t);
    dl->AddText(fo, px, {c.x - ts.x * 0.5f, c.y - ts.y * 0.5f}, col_, t);
}

}  // namespace

ResolvedAimProfile Menu::aim_profile_for_weapon(const char* weapon) const {
    std::string category;
    if (weapon) for (const auto& group : prof_cats()) {
        for (const char* entry : group.weapons) if (std::strcmp(entry,weapon) == 0) {
            category = group.name; break;
        }
        if (!category.empty()) break;
    }
    return resolve_aim_profile(store_,profile_id_,profile_snap_,weapon ? weapon : "",category);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// state: toasts, interface settings, configs
// ---------------------------------------------------------------------------------------------------------------------------------------------
void Menu::toast(const std::string& msg) {
    toasts_.push_back({msg, now_ms_});
    if (toasts_.size() > 4) toasts_.erase(toasts_.begin());
}

void Menu::apply_ui_settings() {
    static int last_light = -1;
    static unsigned last_acc = 0xffffffffu;
    unsigned acc = 0x4a8fff;
    if (const Value* a = store_.find("ui.accent")) acc = (unsigned(std::clamp(a->v[0], 0.f, 1.f) * 255.f + 0.5f) << 16) | (unsigned(std::clamp(a->v[1], 0.f, 1.f) * 255.f + 0.5f) << 8) | unsigned(std::clamp(a->v[2], 0.f, 1.f) * 255.f + 0.5f);
    const int light = store_.f("ui.theme") > 0.5f ? 1 : 0;
    if (light != last_light || acc != last_acc) { last_light = light; last_acc = acc; set_theme(light != 0, acc); }
    static const float rounds[3] = {0.45f, 1.f, 1.45f}, scrolls[3] = {12.f, 18.f, 26.f};
    col::round_k = rounds[std::clamp(int(store_.f("ui.round", 1.f) + 0.5f), 0, 2)];
    col::scroll_w = scrolls[std::clamp(int(store_.f("ui.scroll") + 0.5f), 0, 2)];
    if (cfgs_.ready() && ++ui_check_ >= 60) {   // interface settings are saved on their own (not part of a config)
        ui_check_ = 0;
        const std::string d = store_.dump(nullptr, "ui.");
        if (d != ui_saved_ && cfgs_.write_file(data_dir_ + "espfull_ui.cfg", d)) ui_saved_ = d;
    }
}

void Menu::init_persistence() {
    cfgs_.set_dir(data_dir_ + "espfull_configs");
    const std::string ui_text = cfgs_.read_file(data_dir_ + "espfull_ui.cfg");
    if (!ui_text.empty()) store_.load(ui_text, nullptr, "ui.");
    ui_saved_ = store_.dump(nullptr, "ui.");
    cfg_dirty_ = true;
    if (!cfgs_.autoload().empty()) {
        const std::string n = cfgs_.autoload();
        if (load_config(n)) LOGI("autoload config '%s' applied", n.c_str());
    }
}

std::string Menu::serialize_config() {
    std::string out = "# espFULL config\n@current " + profile_id_ + "\n" + store_.dump("ui.");
    out += "@catalog 1\n";
    out += dump_catalog_selection(skins_.weapons(), store_);
    out += catalog_profiles_.serialize(skins_.weapons(),store_);
    for (const auto& p : profile_snap_) out += "@profile " + p.first + "\n" + p.second;
    return out;
}

void Menu::apply_config_text(const std::string& text) {
    std::string main;
    std::vector<std::pair<std::string, std::string>> snaps;
    std::string cur = "general";
    bool in_snap = false;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t nl = text.find('\n', pos);
        if (nl == std::string::npos) nl = text.size();
        const std::string line = text.substr(pos, nl - pos);
        pos = nl + 1;
        if (line.rfind("@current ", 0) == 0) cur = trim(line.substr(9));
        else if (line.rfind("@profile ", 0) == 0) { snaps.emplace_back(trim(line.substr(9)), std::string{}); in_snap = true; }
        else if (!in_snap && (line.rfind("@preview",0)==0 || line.rfind("@catalog",0)==0 || line.rfind("@skin ",0)==0)) continue;
        else if (in_snap) snaps.back().second += line + "\n";
        else main += line + "\n";
    }
    store_.reset_except("ui.");
    store_.load(main, "ui.");
    if (!catalog_profiles_.restore_document(text,skins_.weapons(),store_)) toast("Некоторые локальные выборы конфигурации отклонены");
    profile_id_ = cur;
    profile_snap_ = snaps;
}

bool Menu::load_config(const std::string& name) {
    std::string text;
    if (!cfgs_.load(name, text)) return false;
    apply_config_text(text);
    cfgs_.set_active(name);
    return true;
}

void Menu::select_profile(const std::string& id) {
    if (id == profile_id_) return;
    std::string snap;
    for (const char* p : kAimPrefixes) snap += store_.dump(nullptr, p);
    bool found = false;
    for (auto& e : profile_snap_) if (e.first == profile_id_) { e.second = snap; found = true; }
    if (!found) profile_snap_.emplace_back(profile_id_, snap);
    for (const char* p : kAimPrefixes) store_.reset_prefix(p);
    for (size_t i = 0; i < profile_snap_.size(); ++i) if (profile_snap_[i].first == id) { for (const char* p : kAimPrefixes) store_.load(profile_snap_[i].second, nullptr, p); profile_snap_.erase(profile_snap_.begin() + long(i)); break; }
    profile_id_ = id;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// button
// ---------------------------------------------------------------------------------------------------------------------------------------------
bool Menu::button(Frame& f, ImVec2 mn, ImVec2 mx, const char* id, const char* label, int icon, bool primary, float em) {
    const float u = f.u;
    ImDrawList* dl = f.dl;
    ImGui::SetCursorScreenPos(mn);
    const bool hit = ImGui::InvisibleButton(id, {mx.x - mn.x, mx.y - mn.y});
    const bool act = ImGui::IsItemActive();
    const float rd = 12.f * u * col::round_k;
    dl->AddRectFilled(mn, mx, primary ? rgb(col::accent) : rgb(col::button), rd);
    if (act) dl->AddRectFilled(mn, mx, col::light ? IM_COL32(0, 0, 0, 18) : IM_COL32(255, 255, 255, 14), rd);
    if (col::field_border && !primary) dl->AddRect(mn, mx, rgb(col::field_border), rd, 0, 1.5f);
    const float px = em * u * kEm;
    const ImVec2 ts = reg_->CalcTextSizeA(px, FLT_MAX, 0.f, label);
    const float iw = icon ? 30.f * u + 16.f * u : 0.f;
    const float sx = (mn.x + mx.x) * 0.5f - (iw + ts.x) * 0.5f, cy = (mn.y + mx.y) * 0.5f;
    const ImU32 c = rgb(col::bright);
    if (icon) {
        const ImVec2 ic{sx + 15.f * u, cy};
        const float s = 13.f * u, th = 2.8f * u;
        switch (icon) {
        case 1: icon_plus(dl, ic, s, c, th); break;
        case 2: icon_download(dl, ic, s, c, th); break;
        case 3: icon_upload(dl, ic, s, c, th); break;
        case 4: icon_pencil(dl, ic, s, c, th); break;
        case 5: icon_share(dl, ic, s, c, th); break;
        case 6: icon_refresh(dl, ic, s * 0.95f, c, th); break;
        case 7: icon_trash(dl, ic, s, c, th); break;
        case 8: icon_copy(dl, ic, s, c, th); break;
        }
    }
    dl->AddText(reg_, px, {sx + iw, cy - ts.y * 0.5f}, c, label);
    return hit;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// configs page
// ---------------------------------------------------------------------------------------------------------------------------------------------
void Menu::draw_configs(Frame& f) {
    const float u = f.u;
    ImDrawList* dl = f.dl;
    if (cfg_dirty_) { cfg_list_ = cfgs_.list(); cfg_dirty_ = false; }
    auto X = [&](float dx) { return f.wmin.x + dx * u; };
    auto Y = [&](float dy) { return f.wmin.y + dy * u - f.scroll; };
    const float rd = 22.f * u * col::round_k;

    if (!cfg_open_.empty() && !cfgs_.exists(cfg_open_)) cfg_open_.clear();
    if (!cfg_open_.empty()) {
        const std::string name = cfg_open_;
        const float cy = Y(214);
        icon_arrow_l(dl, {X(98), cy}, 19.f * u, rgb(col::bright), 3.f * u);
        const ImVec2 ts = semi_->CalcTextSizeA(43.f * u * kEm, FLT_MAX, 0.f, name.c_str());
        dl->AddText(semi_, 43.f * u * kEm, {X(160), cy - ts.y * 0.5f}, rgb(col::text), name.c_str());
        ImGui::SetCursorScreenPos({X(60), cy - 45.f * u});
        if (ImGui::InvisibleButton("##cback", {420.f * u, 90.f * u})) { cfg_open_.clear(); return; }
        const float top = Y(276);
        dl->AddRectFilled({X(44), top}, {X(888), top + 470.f * u}, rgb(col::card), rd);
        const bool auto_on = cfgs_.autoload() == name;
        const char* labels[5] = {"Сохранить", "Переименовать", "Поделиться", auto_on ? "Выключить автозагрузку" : "Включить автозагрузку", "Удалить"};
        const int icons[5] = {3, 4, 5, 6, 7};
        for (int i = 0; i < 5; ++i) {
            const ImVec2 mn{X(78), top + (14.f + 92.f * float(i)) * u};
            ImGui::PushID(i);
            const bool hit = button(f, mn, {X(852), mn.y + 78.f * u}, "##cb", labels[i], icons[i]);
            ImGui::PopID();
            if (!hit) continue;
            if (i == 0) { if (cfgs_.save(name, serialize_config())) { cfgs_.set_active(name); toast("Конфиг сохранён: " + name); } else toast("Не удалось сохранить конфиг"); }
            else if (i == 1) { dlg_ = Dlg::Rename; dlg_target_ = name; dlg_text_ = name; kb_open_ = true; dlg_anim_ = 0.f; }
            else if (i == 2) {
                const std::string code = cfgs_.share(name);
                if (code.empty()) toast("Не удалось поделиться");
                else { dlg_ = Dlg::Share; dlg_code_ = code; kb_open_ = false; dlg_anim_ = 0.f; }
            } else if (i == 3) {
                if (auto_on) { cfgs_.set_autoload(""); toast("Автозагрузка выключена"); } else { cfgs_.set_autoload(name); toast("Автозагрузка включена"); }
            } else { dlg_ = Dlg::Delete; dlg_target_ = name; kb_open_ = false; dlg_anim_ = 0.f; }
        }
        f.content_h = (746.f - 125.f) * u;
        return;
    }

    // list: configs on the left, actions on the right
    float yl = 158.f;
    if (cfg_list_.empty()) {
        dl->AddRectFilled({X(44), Y(yl)}, {X(888), Y(yl + 100.f)}, rgb(col::card), rd);
        dl->AddText(reg_, 38.5f * u * kEm, {X(84), Y(yl + 50.f) - reg_->CalcTextSizeA(38.5f * u * kEm, FLT_MAX, 0.f, "Пока нет конфигов").y * 0.5f}, rgb(col::dim), "Пока нет конфигов");
        yl += 100.f;
    }
    for (size_t i = 0; i < cfg_list_.size(); ++i) {
        const std::string& n = cfg_list_[i];
        const float top = Y(yl);
        dl->AddRectFilled({X(44), top}, {X(888), top + 224.f * u}, rgb(col::card), rd);
        const ImVec2 ts = semi_->CalcTextSizeA(40.4f * u * kEm, FLT_MAX, 0.f, n.c_str());
        dl->PushClipRect({X(44), top}, {X(650), top + 224.f * u}, true);
        dl->AddText(semi_, 40.4f * u * kEm, {X(84), top + 68.f * u - ts.y * 0.5f}, rgb(col::text), n.c_str());
        dl->PopClipRect();
        const char* tag = cfgs_.active() == n ? "Активен" : (cfgs_.autoload() == n ? "Автозагрузка" : "");
        if (*tag) {
            const ImVec2 tg = reg_->CalcTextSizeA(33.f * u * kEm, FLT_MAX, 0.f, tag);
            dl->AddText(reg_, 33.f * u * kEm, {X(758) - tg.x, top + 68.f * u - tg.y * 0.5f}, rgb(col::dim), tag);
        }
        icon_chevron_r(dl, {X(802), top + 68.f * u}, 13.f * u, rgb(col::dim), 3.f * u);
        ImGui::PushID(int(i));
        ImGui::SetCursorScreenPos({X(44), top});
        if (ImGui::InvisibleButton("##open", {844.f * u, 120.f * u})) { cfg_open_ = n; stack_.clear(); }
        const ImVec2 mn{X(84), top + 132.f * u};
        if (button(f, mn, {X(848), mn.y + 78.f * u}, "##load", "Загрузить", 2)) {
            if (load_config(n)) toast("Конфиг загружен: " + n); else toast("Не удалось загрузить конфиг");
        }
        ImGui::PopID();
        yl += 224.f + 41.f;
    }
    {
        const float top = Y(158.f);
        dl->AddRectFilled({X(932), top}, {X(1776), top + 196.f * u}, rgb(col::card), rd);
        if (button(f, {X(972), top + 14.f * u}, {X(1734), top + 90.f * u}, "##create", "Создать", 1)) { dlg_ = Dlg::Create; dlg_text_.clear(); kb_open_ = true; dlg_anim_ = 0.f; }
        if (button(f, {X(972), top + 106.f * u}, {X(1734), top + 182.f * u}, "##import", "Импортировать", 2)) { dlg_ = Dlg::Import; dlg_text_.clear(); kb_open_ = true; dlg_anim_ = 0.f; }
    }
    f.content_h = (std::max(yl, 354.f) - 125.f) * u;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// dialogs
// ---------------------------------------------------------------------------------------------------------------------------------------------
void Menu::dlg_confirm() {
    if (dlg_ == Dlg::CatalogSearch) {
        catalog_query_ = trim(dlg_text_);
        scroll_ref() = 0.f;
    } else if (dlg_ == Dlg::Create || dlg_ == Dlg::Rename) {
        const std::string n = trim(dlg_text_);
        if (!ConfigManager::valid_name(n)) { toast("Некорректное название"); return; }
        if (dlg_ == Dlg::Create) {
            if (cfgs_.exists(n)) { toast("Конфиг уже существует"); return; }
            if (!cfgs_.save(n, serialize_config())) { toast("Не удалось сохранить конфиг"); return; }
            cfgs_.set_active(n);
            toast("Конфиг создан: " + n);
        } else {
            if (n != dlg_target_ && cfgs_.exists(n)) { toast("Конфиг уже существует"); return; }
            if (!cfgs_.rename(dlg_target_, n)) { toast("Не удалось переименовать"); return; }
            if (cfg_open_ == dlg_target_) cfg_open_ = n;
            toast("Конфиг переименован: " + n);
        }
    } else if (dlg_ == Dlg::Import) {
        std::string name, text;
        if (!cfgs_.import_code(dlg_text_, name, text)) { toast("Неверный код конфига"); return; }
        name = cfgs_.unique_name(name);
        if (!cfgs_.save(name, text)) { toast("Не удалось импортировать конфиг"); return; }
        toast("Конфиг импортирован: " + name);
    } else if (dlg_ == Dlg::Delete) {
        if (!cfgs_.remove(dlg_target_)) { toast("Не удалось удалить конфиг"); return; }
        cfg_open_.clear();
        toast("Конфиг удалён");
    }
    dlg_ = Dlg::None;
    kb_open_ = false;
    cfg_dirty_ = true;
}

void Menu::draw_dialog(Frame& f) {
    if (dlg_ == Dlg::None) { dlg_anim_ = 0.f; return; }
    const float u = f.u;
    ImDrawList* dl = f.dl;
    const int v0 = dl->VtxBuffer.Size;
    dlg_anim_ = std::min(1.f, dlg_anim_ + f.io->DeltaTime / 0.15f);
    const float k = ease_out(dlg_anim_);
    // backdrop over the page area (header and navigation stay crisp, as in the original)
    dl->AddRectFilled(f.vmin, f.vmax, col::light ? IM_COL32(240, 242, 245, 190) : IM_COL32(0, 0, 0, 170));
    ImGui::SetCursorScreenPos(f.vmin);
    ImGui::SetNextItemAllowOverlap();
    const bool outside = ImGui::InvisibleButton("##dlgmodal", {f.vmax.x - f.vmin.x, f.vmax.y - f.vmin.y});

    float w = 1036.f, h = 422.f, top = 320.f;
    const bool field = dlg_ == Dlg::Create || dlg_ == Dlg::Rename || dlg_ == Dlg::Import || dlg_ == Dlg::CatalogSearch;
    if (dlg_ == Dlg::Import) { w = 1040.f; h = 516.f; top = 274.f; }
    else if (dlg_ == Dlg::Share) { w = 774.f; h = 318.f; top = 370.f; }
    else if (dlg_ == Dlg::Delete) { h = 384.f; top = 340.f; }
    if (field && kb_open_) top = std::min(top, (f.display.y * 0.60f - f.wmin.y) / u - h - 20.f);   // keep the dialog above the keyboard
    top = std::max(top, 140.f);
    const float x0 = (f.wmin.x + f.wmax.x) * 0.5f - w * 0.5f * u, y0 = f.wmin.y + top * u + (1.f - k) * 14.f * u;
    const ImVec2 mn{x0, y0}, mx{x0 + w * u, y0 + h * u};
    dl->AddRectFilled(mn, mx, rgb(col::card), 26.f * u * col::round_k);
    dl->AddRect(mn, mx, rgb(col::outline), 26.f * u * col::round_k, 0, 1.5f);
    ImGui::SetCursorScreenPos(mn);
    ImGui::SetNextItemAllowOverlap();
    ImGui::InvisibleButton("##dlgbody", {mx.x - mn.x, mx.y - mn.y});   // swallows taps inside the dialog (it is above the modal button)
    bool inside_tap = ImGui::IsItemClicked();
    (void)inside_tap;
    const char* title = dlg_ == Dlg::CatalogSearch ? "Поиск в каталоге" : dlg_ == Dlg::Create ? "Создать конфиг" : dlg_ == Dlg::Rename ? "Переименовать конфиг" : dlg_ == Dlg::Import ? "Импортировать конфиг" : dlg_ == Dlg::Share ? "Поделиться" : "Удалить конфиг?";
    const ImVec2 tt = semi_->CalcTextSizeA(40.4f * u * kEm, FLT_MAX, 0.f, title);
    dl->AddText(semi_, 40.4f * u * kEm, {x0 + 26.f * u, y0 + 58.f * u - tt.y * 0.5f}, rgb(col::text), title);
    bool close = false;
    ImGui::SetCursorScreenPos({x0 + (w - 100.f) * u, y0 + 18.f * u});
    if (ImGui::InvisibleButton("##dlgx", {80.f * u, 80.f * u})) close = true;
    icon_close(dl, {x0 + (w - 60.f) * u, y0 + 58.f * u}, 13.f * u, rgb(col::bright), 3.f * u);

    auto label = [&](const char* t, float dy) { dl->AddText(reg_, 38.7f * u * kEm, {x0 + 40.f * u, y0 + dy * u - reg_->CalcTextSizeA(38.7f * u * kEm, FLT_MAX, 0.f, t).y * 0.5f}, rgb(col::dim), t); };
    auto text_field = [&](float dy0, float dy1) {
        const ImVec2 a{x0 + 42.f * u, y0 + dy0 * u}, b{x0 + (w - 40.f) * u, y0 + dy1 * u};
        dl->AddRectFilled(a, b, rgb(col::field), 12.f * u * col::round_k);
        dl->AddRect(a, b, rgb(kb_open_ ? col::accent : (col::field_border ? col::field_border : col::outline)), 12.f * u * col::round_k, 0, kb_open_ ? 2.f : 1.5f);
        ImGui::SetCursorScreenPos(a);
        if (ImGui::InvisibleButton("##dlgfield", {b.x - a.x, b.y - a.y})) kb_open_ = true;
        dl->PushClipRect(a, b, true);
        const float px = 38.5f * u * kEm;
        const ImVec2 ts = reg_->CalcTextSizeA(px, FLT_MAX, 0.f, dlg_text_.c_str());
        const float tx = std::min(a.x + 20.f * u, b.x - 20.f * u - ts.x - 6.f * u);
        dl->AddText(reg_, px, {tx, (a.y + b.y) * 0.5f - ts.y * 0.5f}, rgb(col::bright), dlg_text_.c_str());
        if (kb_open_ && int(now_ms_ / 530) % 2 == 0) dl->AddLine({tx + ts.x + 3.f * u, (a.y + b.y) * 0.5f - 26.f * u}, {tx + ts.x + 3.f * u, (a.y + b.y) * 0.5f + 26.f * u}, rgb(col::accent), 2.f * u);
        dl->PopClipRect();
    };
    auto wide_button = [&](float dy0, const char* id, const char* t, int icon) {
        return button(f, {x0 + 42.f * u, y0 + dy0 * u}, {x0 + (w - 40.f) * u, y0 + (dy0 + 78.f) * u}, id, t, icon);
    };
    if (dlg_ == Dlg::CatalogSearch) {
        label("Название карточки", 160.f);
        text_field(196.f, 274.f);
        if (wide_button(316.f, "##search_ok", "Найти", 0)) dlg_confirm();
    } else if (dlg_ == Dlg::Create || dlg_ == Dlg::Rename) {
        label("Название", 160.f);
        text_field(196.f, 274.f);
        if (wide_button(316.f, "##dlgok", dlg_ == Dlg::Create ? "Создать" : "Переименовать", dlg_ == Dlg::Create ? 1 : 4)) dlg_confirm();
    } else if (dlg_ == Dlg::Import) {
        label("Код", 161.f);
        text_field(198.f, 276.f);
        if (wide_button(320.f, "##dlgpaste", "Вставить", 8)) {
            std::string c;
            for (unsigned char ch : platform::clipboard_get()) if (std::isalnum(ch) && c.size() < 11) c += char(std::toupper(ch));
            if (c.empty()) toast("Буфер обмена пуст"); else dlg_text_ = c;
        }
        if (wide_button(412.f, "##dlgimp", "Импортировать", 2)) dlg_confirm();
    } else if (dlg_ == Dlg::Share) {
        const ImVec2 cs = reg_->CalcTextSizeA(40.f * u * kEm, FLT_MAX, 0.f, dlg_code_.c_str());
        dl->AddText(reg_, 40.f * u * kEm, {x0 + 33.f * u, y0 + 168.f * u - cs.y * 0.5f}, rgb(col::bright), dlg_code_.c_str());
        if (button(f, {x0 + 33.f * u, y0 + 220.f * u}, {x0 + (w - 33.f) * u, y0 + 298.f * u}, "##dlgcopy", "Скопировать", 8)) {
            if (platform::clipboard_set(dlg_code_)) toast("Код скопирован"); else toast("Не удалось скопировать");
        }
    } else if (dlg_ == Dlg::Delete) {
        dl->AddText(reg_, 38.f * u * kEm, {x0 + 40.f * u, y0 + 150.f * u - reg_->CalcTextSizeA(38.f * u * kEm, FLT_MAX, 0.f, dlg_target_.c_str()).y * 0.5f}, rgb(col::dim), dlg_target_.c_str());
        if (wide_button(188.f, "##dlgdel", "Удалить", 7)) dlg_confirm();
        if (wide_button(278.f, "##dlgcancel", "Отмена", 0)) close = true;
    }
    fade_vertices(dl, v0, k);
    if (outside || close) { dlg_ = Dlg::None; kb_open_ = false; }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// on-screen keyboard (the original uses the system keyboard; there is none we can drive from inside the overlay)
// ---------------------------------------------------------------------------------------------------------------------------------------------
void Menu::kb_type(const char* utf8) {
    const size_t limit = dlg_ == Dlg::Import ? 11 : dlg_ == Dlg::CatalogSearch ? 64 : 24;
    if (utf8_count(dlg_text_) >= limit) return;
    std::string ch = utf8;
    if (kb_shift_) { ch = upper_utf8(ch); kb_shift_ = false; }
    dlg_text_ += ch;
}

void Menu::kb_backspace() {
    while (!dlg_text_.empty()) {
        const unsigned char c = static_cast<unsigned char>(dlg_text_.back());
        dlg_text_.pop_back();
        if ((c & 0xC0) != 0x80) break;
    }
}

void Menu::draw_keyboard(Frame& f) {
    const bool want = kb_open_ && (dlg_ == Dlg::Create || dlg_ == Dlg::Rename || dlg_ == Dlg::Import || dlg_ == Dlg::CatalogSearch) && open_;
    if (!want) return;
    const float u = f.u;
    const float kh = f.display.y * 0.40f, kw = f.wmax.x - f.wmin.x;
    const ImVec2 mn{f.wmin.x, f.display.y - kh};
    ImGui::SetNextWindowPos(mn);
    ImGui::SetNextWindowSize({kw, kh});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
    ImGui::Begin("##nuar_kb", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(mn, {mn.x + kw, mn.y + kh}, rgb(col::light ? 0xdfe3e8 : 0x161618), 22.f * u * col::round_k, ImDrawFlags_RoundCornersTop);
    dl->AddLine(mn, {mn.x + kw, mn.y}, rgb(col::outline), 1.5f);
    const char* ru[4] = {"1234567890", "йцукенгшщзх", "фывапролджэ", "ячсмитьбю"};
    const char* en[4] = {"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm"};
    const char* sy[4] = {"1234567890", "@#$%&*-+=/", "()[]{}<>_.", "!?,:;'\""};
    const char** rows = kb_sym_ ? sy : (kb_ru_ ? ru : en);
    const float pad = 20.f * u, gap = 9.f * u, rh = (kh - 2.f * pad - gap * 4.f) / 5.f;
    auto split = [](const char* s) { std::vector<std::string> v; for (const char* p = s; *p;) { size_t n = ((static_cast<unsigned char>(*p) & 0xE0) == 0xC0) ? 2 : 1; v.emplace_back(p, n); p += n; } return v; };
    auto key = [&](float x0, float y0, float x1, float y1, const std::string& id, const char* label, int kind) {   // kind: 0 plain, 1 accent, 2 special
        ImGui::SetCursorScreenPos({x0, y0});
        ImGui::PushID(id.c_str());
        const bool hit = ImGui::InvisibleButton("##k", {x1 - x0, y1 - y0});
        const bool act = ImGui::IsItemActive();
        ImGui::PopID();
        unsigned bg = kind == 1 ? col::accent : (kind == 2 ? (col::light ? 0xcfd5dc : 0x232326) : (col::light ? 0xffffff : 0x2a2a2e));
        dl->AddRectFilled({x0, y0}, {x1, y1}, rgb(bg), 12.f * u * col::round_k);
        if (act) dl->AddRectFilled({x0, y0}, {x1, y1}, col::light ? IM_COL32(0, 0, 0, 24) : IM_COL32(255, 255, 255, 22), 12.f * u * col::round_k);
        text_c(dl, reg_, 40.f * u * kEm, {(x0 + x1) * 0.5f, (y0 + y1) * 0.5f}, kind == 1 ? IM_COL32(255, 255, 255, 255) : rgb(col::bright), label);
        return hit;
    };
    const float x_l = mn.x + pad, x_r = mn.x + kw - pad;
    for (int r = 0; r < 4; ++r) {
        const auto keys = split(rows[r]);
        const int n = int(keys.size());
        const float y0 = mn.y + pad + float(r) * (rh + gap), y1 = y0 + rh;
        const float side = r == 3 ? 1.5f : 0.f;                                  // shift / backspace are wider
        const float kwid = ((x_r - x_l) - gap * float(n - 1) - 2.f * side * ((x_r - x_l) / 11.f) - (r == 3 ? 2.f * gap : 0.f)) / float(n);
        float x = x_l;
        if (r == 3) {
            const float sw = side * ((x_r - x_l) / 11.f);
            if (key(x, y0, x + sw, y1, "shift", "", kb_shift_ ? 1 : 2)) kb_shift_ = !kb_shift_;
            {
                const ImVec2 c{x + sw * 0.5f, (y0 + y1) * 0.5f};
                const ImU32 cc = kb_shift_ ? IM_COL32(255, 255, 255, 255) : rgb(col::bright);
                dl->AddPolyline(std::array<ImVec2, 3>{{{c.x - 15.f * u, c.y - 1.f * u}, {c.x, c.y - 16.f * u}, {c.x + 15.f * u, c.y - 1.f * u}}}.data(), 3, cc, 0, 3.f * u);
                dl->AddLine({c.x, c.y - 14.f * u}, {c.x, c.y + 16.f * u}, cc, 3.f * u);
            }
            x += sw + gap;
        }
        for (const auto& k : keys) {
            std::string shown = (kb_shift_ && r > 0) ? upper_utf8(k) : k;
            if (key(x, y0, x + kwid, y1, "k" + std::to_string(r) + k, shown.c_str(), 0)) kb_type(k.c_str());
            x += kwid + gap;
        }
        if (r == 3) {
            const float sw = x_r - x;
            ImGui::SetCursorScreenPos({x, y0});
            ImGui::PushID("bs");
            ImGui::InvisibleButton("##bs", {sw, rh});
            const bool act = ImGui::IsItemActive();
            ImGui::PopID();
            if (ImGui::IsItemActivated()) { kb_backspace(); bs_hold_ = 0.f; }
            if (act) { bs_hold_ += f.io->DeltaTime; if (bs_hold_ > 0.4f) { kb_backspace(); bs_hold_ = 0.34f; } }
            dl->AddRectFilled({x, y0}, {x + sw, y1}, rgb(col::light ? 0xcfd5dc : 0x232326), 12.f * u * col::round_k);
            const ImVec2 c{x + sw * 0.5f, (y0 + y1) * 0.5f};
            dl->AddLine({c.x - 18.f * u, c.y}, {c.x + 18.f * u, c.y}, rgb(col::bright), 3.f * u);
            dl->AddPolyline(std::array<ImVec2, 3>{{{c.x - 6.f * u, c.y - 12.f * u}, {c.x - 18.f * u, c.y}, {c.x - 6.f * u, c.y + 12.f * u}}}.data(), 3, rgb(col::bright), 0, 3.f * u);
        }
    }
    {   // bottom row: symbols, language, space, dot, done
        const float y0 = mn.y + pad + 4.f * (rh + gap), y1 = y0 + rh, unit = (x_r - x_l) / 11.f;
        float x = x_l;
        if (key(x, y0, x + unit * 1.6f, y1, "sym", kb_sym_ ? (kb_ru_ ? "АБВ" : "ABC") : "?123", 2)) kb_sym_ = !kb_sym_;
        x += unit * 1.6f + gap;
        if (key(x, y0, x + unit * 1.4f, y1, "lang", kb_ru_ ? "RU" : "EN", 2)) { kb_ru_ = !kb_ru_; kb_sym_ = false; }
        x += unit * 1.4f + gap;
        const float sp1 = x_r - unit * 2.6f - gap * 2.f;
        if (key(x, y0, sp1, y1, "space", kb_ru_ ? "Русский" : "English", 0)) kb_type(" ");
        x = sp1 + gap;
        if (key(x, y0, x + unit * 1.1f, y1, "dot", ".", 0)) kb_type(".");
        x += unit * 1.1f + gap;
        if (key(x, y0, x_r, y1, "done", "", 1)) dlg_confirm();
        {
            const ImVec2 c{(x + x_r) * 0.5f, (y0 + y1) * 0.5f};
            dl->AddPolyline(std::array<ImVec2, 3>{{{c.x - 15.f * u, c.y + 1.f * u}, {c.x - 4.f * u, c.y + 12.f * u}, {c.x + 16.f * u, c.y - 12.f * u}}}.data(), 3, IM_COL32(255, 255, 255, 255), 0, 3.4f * u);
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// notifications
// ---------------------------------------------------------------------------------------------------------------------------------------------
void Menu::draw_toasts(Frame& f) {
    const float u = f.u;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    float y = 28.f * u;
    for (size_t i = 0; i < toasts_.size();) {
        const float age = float(now_ms_ - toasts_[i].t0) / 1000.f;
        const float life = 3.2f;
        if (age > life) { toasts_.erase(toasts_.begin() + long(i)); continue; }
        const float in = ease_out(age / 0.2f), out = std::clamp((life - age) / 0.3f, 0.f, 1.f), a = in * out;
        const float w = 508.f * u, px = 39.6f * u * kEm, wrap = w - 40.f * u;
        const ImVec2 ts = reg_->CalcTextSizeA(px, FLT_MAX, wrap, toasts_[i].msg.c_str());
        const float h = std::max(83.f * u, ts.y + 29.f * u);
        const float x1 = f.display.x - 19.f * u + (1.f - in) * 40.f * u, x0 = x1 - w;
        const int v0 = dl->VtxBuffer.Size;
        dl->AddRectFilled({x0, y}, {x1, y + h}, rgb(col::light ? 0xffffff : 0x141416, 0.97f), 16.f * u * col::round_k);
        dl->AddRect({x0, y}, {x1, y + h}, rgb(col::accent), 16.f * u * col::round_k, 0, 2.f * u);
        dl->AddText(reg_, px, {x0 + 20.f * u, y + (h - ts.y) * 0.5f}, rgb(col::text), toasts_[i].msg.c_str(), nullptr, wrap);
        fade_vertices(dl, v0, a);
        y += h + 12.f * u;
        ++i;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// "…" menu and the profile list
// ---------------------------------------------------------------------------------------------------------------------------------------------
void Menu::draw_menu_popup(Frame& f) {
    const float u = f.u;
    ImDrawList* dl = f.dl;
    const int v0 = dl->VtxBuffer.Size;
    dl->AddRectFilled(f.vmin, f.vmax, col::light ? IM_COL32(240, 242, 245, 175) : IM_COL32(0, 0, 0, 150));
    ImGui::SetCursorScreenPos(f.vmin);
    ImGui::SetNextItemAllowOverlap();
    if (ImGui::InvisibleButton("##menumodal", {f.vmax.x - f.vmin.x, f.vmax.y - f.vmin.y})) menu_popup_ = false;
    const float cy = f.vmin.y + (33.f + 40.f) * u - f.scroll, pw = 314.f * u, ph = 352.f * u;
    const float x1 = f.wmax.x - 56.f * u, x0 = x1 - pw, y0 = cy + 46.f * u;
    dl->AddRectFilled({x0, y0}, {x1, y0 + ph}, rgb(col::popup), 14.f * u * col::round_k);
    dl->AddRect({x0, y0}, {x1, y0 + ph}, rgb(col::outline), 14.f * u * col::round_k, 0, 1.5f);
    const char* items[3] = {"Копировать", "Вставить", "Сбросить"};
    for (int i = 0; i < 3; ++i) {
        const bool enabled = i != 1 || !aim_clip_.empty();
        const float iy = y0 + 8.f * u + float(i) * 113.f * u;
        ImGui::PushID(i);
        ImGui::SetCursorScreenPos({x0 + 8.f * u, iy});
        const bool hit = ImGui::InvisibleButton("##mi", {pw - 16.f * u, 104.f * u});
        const bool act = ImGui::IsItemActive();
        ImGui::PopID();
        if (act && enabled) dl->AddRectFilled({x0 + 8.f * u, iy}, {x1 - 8.f * u, iy + 104.f * u}, rgb(col::seg_unsel), 8.f * u);
        const ImVec2 ts = reg_->CalcTextSizeA(38.5f * u * kEm, FLT_MAX, 0.f, items[i]);
        dl->AddText(reg_, 38.5f * u * kEm, {x0 + 46.f * u, iy + 52.f * u - ts.y * 0.5f}, rgb(enabled ? col::bright : col::dim), items[i]);
        if (hit && enabled) {
            if (i == 0) { aim_clip_.clear(); for (const char* p : kAimPrefixes) aim_clip_ += store_.dump(nullptr, p); toast("Профиль скопирован"); }
            else if (i == 1) { store_.load(aim_clip_); toast("Профиль вставлен"); }
            else { for (const char* p : kAimPrefixes) store_.reset_prefix(p); toast("Профиль сброшен"); }
            menu_popup_ = false;
        }
    }
    fade_vertices(dl, v0, ease_out(popup_anim_));
}

void Menu::draw_profile_popup(Frame& f) {
    const float u = f.u;
    ImDrawList* dl = f.dl;
    const int v0 = dl->VtxBuffer.Size;
    dl->AddRectFilled(f.vmin, f.vmax, col::light ? IM_COL32(240, 242, 245, 175) : IM_COL32(0, 0, 0, 150));
    ImGui::SetCursorScreenPos(f.vmin);
    ImGui::SetNextItemAllowOverlap();
    if (ImGui::InvisibleButton("##profmodal", {f.vmax.x - f.vmin.x, f.vmax.y - f.vmin.y})) profile_popup_ = false;
    const float px0 = f.wmin.x + 56.f * u, px1 = f.wmin.x + 1658.f * u, py0 = f.vmin.y + 38.f * u, py1 = f.vmax.y - 37.f * u;
    dl->AddRectFilled({px0, py0}, {px1, py1}, rgb(col::popup), 14.f * u * col::round_k);
    dl->AddRect({px0, py0}, {px1, py1}, rgb(col::outline), 14.f * u * col::round_k, 0, 1.5f);

    struct Entry { int kind; std::string label, id; int cat; };   // kind: 0 general, 1 category (collapsed), 2 category (open header), 3 "whole category", 4 weapon
    std::vector<Entry> list;
    list.push_back({0, "Общий профиль", "general", -1});
    const auto& cats = prof_cats();
    for (int c = 0; c < int(cats.size()); ++c) {
        if (profile_cat_ != c) { list.push_back({1, cats[size_t(c)].name, "", c}); continue; }
        list.push_back({2, cats[size_t(c)].name, "", c});
        list.push_back({3, "Вся категория", std::string("cat:") + cats[size_t(c)].name, c});
        for (const char* w : cats[size_t(c)].weapons) list.push_back({4, w, std::string("w:") + w, c});
    }
    const float pitch = 113.f * u, rowh = 100.f * u, pad = 15.f * u;
    const float view_h = py1 - py0, total = pad * 2.f + float(list.size()) * pitch;
    const float max_scroll = std::max(0.f, total - view_h);
    static float scroll = 0.f;
    static bool pd_active = false, pd_dragged = false;
    static ImVec2 pd_start{};
    static int last_open = -1;
    if (popup_anim_ == 0.f && last_open != 1) { scroll = 0.f; }
    last_open = 1;
    const bool in_panel = ImGui::IsMouseHoveringRect({px0, py0}, {px1, py1}, false);
    if (ImGui::IsMouseClicked(0) && in_panel) { pd_active = true; pd_dragged = false; pd_start = f.io->MousePos; }
    if (pd_active) {
        if (!ImGui::IsMouseDown(0)) pd_active = false;
        else {
            if (std::fabs(f.io->MousePos.y - pd_start.y) > 14.f * u) pd_dragged = true;
            if (pd_dragged) scroll -= f.io->MouseDelta.y;
        }
    }
    scroll = std::clamp(scroll, 0.f, max_scroll);

    // weapon icons come from the skin pack
    auto weapon_icon = [&](const std::string& name, ImVec2 right_mid, float maxh, float maxw) -> float {
        for (const auto& w : skins_.weapons()) {
            if (w.name != name) continue;
            int iw = 0, ih = 0;
            const GLuint tex = skins_.texture(w.icon_off, w.icon_len, &iw, &ih);
            if (!tex || iw <= 0) return 0.f;
            const float s = std::min(maxh / float(ih), maxw / float(iw)), dw = float(iw) * s, dh = float(ih) * s;
            dl->AddImage(ImTextureRef(ImTextureID(tex)), {right_mid.x - dw, right_mid.y - dh * 0.5f}, {right_mid.x, right_mid.y + dh * 0.5f}, {0, 0}, {1, 1}, rgb(col::light ? 0x535c67 : 0xffffff));
            return dw;
        }
        return 0.f;
    };
    dl->PushClipRect({px0, py0 + 1.f}, {px1, py1 - 1.f}, true);
    ImGui::PushClipRect({px0, py0 + 1.f}, {px1, py1 - 1.f}, true);
    float y = py0 + pad - scroll;
    for (size_t i = 0; i < list.size(); ++i, y += pitch) {
        if (y + rowh < py0 || y > py1) continue;
        const Entry& e = list[i];
        const ImVec2 a{px0 + 14.f * u, y}, b{px1 - 42.f * u, y + rowh};
        const bool selected = (e.kind == 0 || e.kind == 3 || e.kind == 4) && e.id == profile_id_;
        ImGui::PushID(int(i));
        ImGui::SetCursorScreenPos(a);
        const bool hit = ImGui::InvisibleButton("##pr", {b.x - a.x, b.y - a.y});
        const bool act = ImGui::IsItemActive() && !pd_dragged;
        ImGui::PopID();
        if (selected) { dl->AddRectFilled(a, b, rgb(col::seg_sel), 8.f * u); dl->AddRectFilled(a, {a.x + 4.f * u, b.y}, rgb(col::accent), 2.f * u); }
        else if (act) dl->AddRectFilled(a, b, rgb(col::seg_unsel), 8.f * u);
        const float indent = (e.kind == 3 || e.kind == 4) ? 87.f : 47.f;
        const float cy = y + rowh * 0.5f;
        const ImVec2 ts = reg_->CalcTextSizeA(38.5f * u * kEm, FLT_MAX, 0.f, e.label.c_str());
        dl->AddText(reg_, 38.5f * u * kEm, {px0 + indent * u, cy - ts.y * 0.5f}, rgb(col::bright), e.label.c_str());
        if (e.kind == 1) {
            icon_chevron_r(dl, {px1 - 74.f * u, cy}, 11.f * u, rgb(col::dim), 3.f * u);
            float rx = px1 - 128.f * u;
            const auto& ws = cats[size_t(e.cat)].weapons;
            for (size_t k = ws.size(); k-- > 0;) { const float dw = weapon_icon(ws[k], {rx, cy}, 28.f * u, 64.f * u); rx -= dw + 8.f * u; }
        } else if (e.kind == 2) icon_chevron_d(dl, {px1 - 74.f * u, cy}, 11.f * u, rgb(col::dim), 3.f * u);
        else if (e.kind == 4) weapon_icon(e.label, {px1 - 62.f * u, cy}, 30.f * u, 90.f * u);
        if (hit && !pd_dragged) {
            if (e.kind == 1) profile_cat_ = e.cat;
            else if (e.kind == 2) profile_cat_ = -1;
            else { select_profile(e.id); profile_popup_ = false; }
        }
    }
    ImGui::PopClipRect();
    dl->PopClipRect();
    if (max_scroll > 0.f) {
        const float th = std::max(60.f * u, view_h * view_h / total), ty = py0 + 10.f * u + (view_h - 20.f * u - th) * (scroll / max_scroll);
        dl->AddRectFilled({px1 - 24.f * u, ty}, {px1 - 12.f * u, ty + th}, rgb(col::scrollbar), 6.f * u);
    }
    fade_vertices(dl, v0, ease_out(popup_anim_));
}

}  // namespace nuar
