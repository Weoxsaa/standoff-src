
// ================================================================================
// Exclusive release:
// TG Bot: t.me/imguisource_bot
// TG 1: t.me/ImGui_Source_FIXNEY (ImGui Source)
// TG 2: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#include "chams_bind.h"
#include <algorithm>
#include <cmath>
namespace nuar {
game::ChamsConfig chams_from_store(const Store& s){
 game::ChamsConfig out;
 const char* prefixes[]={"mod.enemy","mod.ally","mod.own_body","mod.own_hands","mod.own_gloves","mod.own_weapon","mod.history"};
 // The menu's nine styles are distinct from the material recipe's eleven roles.
 constexpr int main_styles[]={0,1,4,5,7,8,6,9,10};
 constexpr int history_styles[]={2,0,5,7,8,9,6,10};
 auto number=[&](const std::string& k,float fallback,float low,float high){float v=s.f(k,fallback);return std::isfinite(v)?std::clamp(v,low,high):fallback;};
 auto color=[&](const std::string& key,std::array<float,4> fallback){if(auto p=s.find(key))for(size_t i=0;i<4;++i)fallback[i]=std::isfinite(p->v[i])?std::clamp(p->v[i],0.f,1.f):fallback[i];return fallback;};
 for(size_t i=0;i<7;++i){
  std::string k=prefixes[i];auto& g=out.groups[i];g.enabled=s.b(k);g.glow=s.b(k+".glow");g.replacement=number(k+".blend",0,0,1)!=0;
  const int style=int(number(k+".style",0,0,i==6?7:8));g.style=i==6?history_styles[style]:main_styles[style];
  g.visible=color(k+(i<2?".c1":".c"),g.visible);g.hidden=color(k+".c2",g.hidden);
  g.glow_radius=number(k+".glow_radius",8,1,32);g.glow_intensity=number(k+".glow_intensity",100,0,100)/100.f;
  auto& a=g.appearance;
  a.animation=s.b(k+".anim")?uint8_t(number(k+".animation",1,0,4)):0;
  a.animation_speed=number(k+".animation_speed",1,.1f,5);a.animation_strength=number(k+".animation_strength",50,0,100);
  a.outline=number(k+".outline",2,.5f,12);a.shading=number(k+".shading",100,0,100);
  a.gloss=number(k+".gloss",60,0,100);a.metallic=number(k+".metallic",100,0,100);
  a.metallic_gloss=number(k+".metallic_gloss",70,0,100);a.rim=number(k+".rim",45,0,100);
  a.glow_width=number(k+".glow_width",45,0,100);a.fill=number(k+".fill",35,0,100);
  a.grid_scale=number(k+".grid_scale",100,25,100);a.grid_thickness=number(k+".grid_thickness",1,.5f,2);
 }
 out.show=int(number("mod.show",0,0,2));out.history_who=int(number("mod.history.who",0,0,2));out.history_visible=s.f("mod.history.visible",1)!=0;
 constexpr uint32_t durations[]={750,500,1000},counts[]={4,3,6};const auto h=int(number("mod.history.len",0,0,2));out.history_ms=durations[h];out.history_count=counts[h];
 return out;
}
}
