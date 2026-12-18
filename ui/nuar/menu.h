
// ================================================================================
// Сурс взят из бота @imguisource_bot
// Подпишись на ImGui Source: t.me/ImGui_Source_FIXNEY
// Подпишись на shit src 🧨: t.me/il2cpp_src
// ================================================================================

// The Nuar menu look and behaviour, rebuilt on ImGui draw lists: dark rounded window, gradient header with tabs, two-column cards, switches,
// sliders, segmented controls, drop-downs, colour swatches, detail pages with a back arrow, bottom navigation. Dimensions, colours and font sizes
// were measured from the running app (see menu_extract/); fonts (Manrope, Gochi Hand) come from the same process.
#pragma once
#include <string>
#include <deque>
#include <vector>

#include "imgui.h"
#include "model.h"
#include "platform/touch_input.h"
#include "config_manager.h"
#include "skin_data.h"
#include "catalog_filter.h"
#include "catalog_profiles.h"
#include "store.h"
#include "aim_bind.h"

namespace nuar {

enum class Action { None, Save, Reset };

class Menu {
public:
    Menu(const std::string& skins_pak_path, const std::string& data_dir);
    void gl_context_lost() { skins_.drop_textures(); }
    void attach_fonts();                              // after ImGui::CreateContext(): registers the embedded fonts
    Action draw(ImVec2 display, uint64_t now_ms);     // between NewFrame() and Render()
    std::vector<platform::Rect> capture_rects() const;
    void set_status(const std::string& s, uint64_t now_ms) { (void)now_ms; toast(s); }
    void toast(const std::string& msg);                // notification in the top-right corner (like the original)
    void init_persistence();                           // loads the interface settings and the autoload config; call once after the menu is created
    Store& store() { return store_; }
    const Model& model() const { return model_; }
    const Store& store() const { return store_; }
    bool open() const { return open_; }
    ResolvedAimProfile aim_profile_for_weapon(const char* weapon) const;
    void set_aim_runtime_status(const std::string& profile, const std::string& status) {
        aim_runtime_profile_ = profile; aim_runtime_status_ = status;
    }
    // Skins chosen in the catalog that have a game weapon id; republish when skin_revision() changes.
    const std::vector<AppliedSkin>& applied_skins() const { return catalog_profiles_.applied(); }
    const AppliedCharacter& applied_character() const { return catalog_profiles_.applied_character(); }
    uint64_t skin_revision() const { return catalog_profiles_.revision(); }
    void set_open(bool v) { if(v && !open_) catalog_profiles_.refresh(skins_.weapons(),store_); open_ = v; }

private:
    struct Frame;
    void draw_window(Frame& f);
    void draw_header(Frame& f);
    void draw_nav(Frame& f);
    float draw_card(Frame& f, const Card& c, float x, float y, float w);
    float draw_row(Frame& f, const Row& r, float x, float y, float w);
    void draw_combo_popup(Frame& f);
    void draw_skins(Frame& f);
    void draw_page(Frame& f, const Page& p, float top_extra);
    void draw_opener(Frame& f);
    void draw_configs(Frame& f);
    void draw_settings(Frame& f);
    void draw_dialog(Frame& f);
    void draw_keyboard(Frame& f);
    void draw_toasts(Frame& f);
    void draw_menu_popup(Frame& f);
    void draw_profile_popup(Frame& f);
    void draw_bar_opener(Frame& f);
    void apply_ui_settings();
    void save_ui_settings();
    std::string serialize_config();                    // current settings (+ profile snapshots) as text
    void apply_config_text(const std::string& text);
    bool load_config(const std::string& name);
    void select_profile(const std::string& id);
    void kb_type(const char* utf8);
    void kb_backspace();
    void dlg_confirm();
    bool button(Frame& f, ImVec2 mn, ImVec2 mx, const char* id, const char* label, int icon, bool primary = false, float em = 38.5f);
    std::string page_key() const;
    std::string value_text(const Row& r) const;

    Model model_;
    Store store_;
    bool open_ = false;
    int section_ = 0;
    std::vector<int> tab_;                  // selected tab per section
    std::vector<std::string> stack_;        // detail pages, last = shown
    std::deque<std::pair<std::string, float>> scroll_;   // scroll offset per page key
    float& scroll_ref();
    std::string status_;
    uint64_t status_until_ = 0;
    ImFont *reg_ = nullptr, *semi_ = nullptr, *logo_ = nullptr;
    // touch scrolling
    enum class Drag { None, Undecided, Scroll, Widget } drag_ = Drag::None;
    ImVec2 drag_start_{};
    // moving the window by its header (as in Nuar: the position is kept as the window centre in fractions of the screen, ui.pos_x / ui.pos_y)
    bool win_drag_ = false, win_drag_on_ = false;
    ImVec2 win_drag_start_{}, win_drag_origin_{};
    bool eye_on_ = false;
    SkinData skins_;
    CatalogProfiles catalog_profiles_;
    int last_skin_weapon_ = 0;
    int skins_weapon_ = -1;     // -1 = catalog, otherwise index into skins_.weapons()
    CatalogGroup catalog_group_ = CatalogGroup::All;
    CatalogVariant catalog_variant_ = CatalogVariant::All;
    std::string catalog_query_;
    std::string skins_path_;
    // animations measured from the original (screen recording): menu fade 150 ms, page fade 110 ms (detail pages 200 ms)
    float open_anim_ = 0.f, page_anim_ = 1.f, page_dur_ = 0.11f;
    bool page_sheet_ = false;   // the current page is a detail sheet (slide + fade) rather than a plain page fade
    std::string last_page_key_;
    uint64_t last_ms_ = 0;
    float row_padl_ = 41.f, row_padr_ = 41.f;   // inner card padding of the card being drawn (design px)
    // open drop-down (Nuar shows it as a panel over the dimmed page)
    struct ComboState { bool open = false; bool multi = false; std::string key; std::vector<std::string> opts; ImVec2 fmin{}, fmax{}; float x0 = 0, x1 = 0; float anim = 0.f; float scroll = 0.f; bool drag = false, dragged = false; ImVec2 drag_start{}; } combo_;
    // pages that replace the section content: configs (save icon) and interface settings (gear)
    enum class Mode { Main, Configs, Settings } mode_ = Mode::Main;
    std::string cfg_open_;                  // config whose card is shown ("" = list)
    ConfigManager cfgs_;
    std::string data_dir_;
    // modal dialogs of the configs page
    enum class Dlg { None, Create, Rename, Import, Delete, Share, CatalogSearch } dlg_ = Dlg::None;
    std::string dlg_text_, dlg_target_, dlg_code_;
    float dlg_anim_ = 0.f;
    bool kb_shift_ = false, kb_ru_ = true, kb_sym_ = false;
    struct Toast { std::string msg; uint64_t t0; };
    std::vector<Toast> toasts_;
    // popups
    bool menu_popup_ = false;               // "…" next to the profile bar
    bool profile_popup_ = false;
    std::string profile_id_ = "general";    // "general", "cat:<category>" or "w:<weapon>"
    std::string aim_runtime_profile_, aim_runtime_status_ = "Нет данных от игры";
    int profile_cat_ = -1;                  // expanded category in the profile list (-1 = none)
    std::vector<std::pair<std::string, std::string>> profile_snap_;   // id -> aim settings of the profiles that are not selected
    bool kb_open_ = false;
    std::vector<std::string> cfg_list_;
    bool cfg_dirty_ = true;
    std::string ui_saved_;
    int ui_check_ = 0;
    float bs_hold_ = 0.f;
    std::string aim_clip_;
    float popup_anim_ = 0.f;
    uint64_t now_ms_ = 0;
};

void build_model(Model& m, Store& s);   // pages.cpp

}  // namespace nuar
