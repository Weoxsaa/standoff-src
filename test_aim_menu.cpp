
// ================================================================================
// Watermark:
// t.me/imguisource_bot
// t.me/ImGui_Source_FIXNEY (ImGui Source)
// t.me/il2cpp_src (shit src 🧨)
// ================================================================================

// Exercise the real ImGui controls, Store, profile resolver and Aim controller.
// Test-engine hooks collect submitted hit rectangles; they do not simulate Unity.
#include "ui/nuar/menu.h"
#include "imgui_internal.h"
#include <cassert>
#include <cstdio>
#include <unordered_map>

namespace {
std::unordered_map<ImGuiID,ImRect> items;
ImGuiID child(ImGuiID parent, const char* text) { return ImHashStr(text,0,parent); }
ImGuiID child(ImGuiID parent, int index) { return ImHashData(&index,sizeof(index),parent); }
}
void ImGuiTestEngineHook_ItemAdd(ImGuiContext*, ImGuiID id, const ImRect& box, const ImGuiLastItemData*) { items[id] = box; }
void ImGuiTestEngineHook_ItemInfo(ImGuiContext*, ImGuiID, const char*, ImGuiItemStatusFlags) {}
void ImGuiTestEngineHook_Log(ImGuiContext*, const char*, ...) {}
const char* ImGuiTestEngine_FindItemDebugLabel(ImGuiContext*, ImGuiID) { return ""; }
namespace platform {
bool clipboard_set(const std::string&) { return false; }
std::string clipboard_get() { return {}; }
}

int main() {
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {1920,1272};
    io.DeltaTime = 1.f/60;
    // Match the native GL backend, which supports the dynamic font atlas.
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    io.Fonts->AddFontDefault();
    ImGui::GetCurrentContext()->TestEngineHookItems = true;
    {
        nuar::Menu menu("", "");
        menu.attach_fonts();
        menu.set_open(true);
        menu.set_aim_runtime_status("general","Ожидание данных игры");
        uint64_t time = 1000;
        auto frame = [&] {
            items.clear(); time += 17;
            ImGui::NewFrame(); menu.draw(io.DisplaySize,time); ImGui::Render();
            assert(ImGui::GetDrawData()->TotalVtxCount > 0);
        };
        for (int i=0;i<16;++i) frame();
        auto* window = ImGui::FindWindowByName("##nuar_menu");
        assert(window);
        const auto root = window->ID;
        auto click = [&](ImGuiID id, float fraction=0.5f) {
            assert(items.contains(id));
            const auto box = items.at(id);
            const ImVec2 point{box.Min.x+(box.Max.x-box.Min.x)*fraction,(box.Min.y+box.Max.y)*0.5f};
            assert(point.x>=0 && point.x<io.DisplaySize.x && point.y>=0 && point.y<io.DisplaySize.y);
            io.AddMousePosEvent(point.x,point.y); frame();
            io.AddMouseButtonEvent(0,true); frame();
            io.AddMouseButtonEvent(0,false); frame();
            frame();
        };
        auto config = [&] {
            const auto profile = menu.aim_profile_for_weapon("AKR");
            auto result = nuar::aim_config_from_store(profile.store);
            result.profile_id = profile.id;
            return result;
        };
        const auto card = child(root,"Аимбот");
        const auto toggle = child(card,"##tth");
        assert(!config().enabled);
        click(toggle);
        assert(menu.open() && config().enabled);
        aim::Frame input;
        input.now_ms=time; input.generation=1; input.local_alive=true;
        input.input_active=input.fire_known=input.firing=true;
        input.pose.rows={{{1,0,0},{0,1,0},{0,0,1},{1,0,0},{0,1,0},{0,0,1}}};
        input.pose.minimum_pitch=-89; input.pose.maximum_pitch=89;
        input.candidates.push_back({1,{0.2f,0,10},100,true,true,true,true,false,true,false});
        aim::Controller controller;
        assert(controller.update(config(),input,1.f/60).state==aim::State::Ready);
        click(child(child(child(card,"aim.mode"),2),"##sg"));
        input.now_ms=time;
        auto decision=controller.update(config(),input,1.f/60);
        assert(config().mode==2 && decision.state==aim::State::Ready && decision.silent);
        // A live slider edit reaches the same snapshot used by Silent.
        click(child(child(card,"aim.smooth"),"##sl"),0.85f);
        assert(config().smoothness>15);
        // Disable is reflected while the menu remains open.
        click(toggle); input.now_ms=time;
        assert(menu.open() && !config().enabled);
        assert(controller.update(config(),input,1.f/60).state==aim::State::Disabled);
        click(toggle);
        // A mismatched editor/profile has a direct route to the effective profile.
        menu.set_aim_runtime_status("w:AKR","Включён — нет подходящей цели");
        frame(); click(child(root,"##active_aim_profile"));
        assert(config().profile_id=="w:AKR" && !config().enabled);
        click(toggle);
        assert(config().enabled);
        assert(nuar::aim_config_from_store(menu.aim_profile_for_weapon("USP").store).enabled);
        // Switching back restores the general values, without modifying AKR.
        menu.set_aim_runtime_status("general","Включён — нет подходящей цели");
        frame(); click(child(root,"##active_aim_profile"));
        assert(menu.store().f("aim.mode")==2 && menu.store().b("aim.enabled"));
        assert(menu.aim_profile_for_weapon("AKR").id=="w:AKR");
        assert(menu.aim_profile_for_weapon("AKR").store.f("aim.mode")==0);
        // Profile reset through the actual menu pop-up affects all Aim prefixes.
        click(child(root,"##dots"));
        click(child(child(root,2),"##mi"));
        assert(!menu.store().b("aim.enabled") && menu.store().f("aim.mode")==0);
        assert(menu.aim_profile_for_weapon("AKR").store.b("aim.enabled"));
        // Scroll the actual page to multipoint, then verify the dependent
        // center switch is inactive until its slider is returned to zero.
        const auto choice=child(root,"Выбор цели");
        const auto multipoint=child(child(choice,"aim.multipoint"),"##sl");
        const auto center=child(child(choice,"aim.hb_center"),"##tgb");
        auto scroll=[&] {
            const ImVec2 start{window->Pos.x+window->Size.x*0.5f,window->Pos.y+window->Size.y-205};
            io.AddMousePosEvent(start.x,start.y); frame();
            io.AddMouseButtonEvent(0,true); frame();
            io.AddMousePosEvent(start.x,start.y-250); frame();
            io.AddMouseButtonEvent(0,false); frame(); frame();
        };
        bool reached=false;
        for(int i=0;i<8;++i) {
            if (items.contains(center) && items.contains(multipoint)) {
                const float y=items.at(center).GetCenter().y;
                if (y>window->Pos.y+304 && y<window->Pos.y+window->Size.y-175) { reached=true; break; }
            }
            scroll();
        }
        assert(reached);
        click(center);
        assert(menu.store().b("aim.hb_center"));
        click(multipoint,0.65f);
        auto edited_config=nuar::aim_config_from_store(menu.store());
        assert(edited_config.multipoint_percent>0 && edited_config.unavailable_setting.empty() && !edited_config.hitbox_center);
        click(center);
        assert(menu.store().b("aim.hb_center"));
        click(multipoint,0.f);
        assert(nuar::aim_config_from_store(menu.store()).multipoint_percent==0);
        assert(nuar::aim_config_from_store(menu.store()).hitbox_center);
        click(center);
        assert(!menu.store().b("aim.hb_center"));
        // Opening/closing the overlay never changes a saved enabled flag.
        menu.set_open(false); for(int i=0;i<12;++i) frame();
        assert(menu.aim_profile_for_weapon("AKR").store.b("aim.enabled"));
    }
    ImGui::DestroyContext();
    std::puts("aim menu integration passed (real clicks, Aim/Silent, sliders, profiles, reset and multipoint/center dependency)");
}
