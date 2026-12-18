
// ================================================================================
// [METADATA]
// BOT=https://t.me/imguisource_bot
// MAIN_CHANNEL=https://t.me/ImGui_Source_FIXNEY
// EXTRA_CHANNEL=https://t.me/il2cpp_src
// ================================================================================

#include "chams_material.h"
#include <algorithm>
#include <cmath>
namespace chams {
bool material_plan(int style,const Appearance& a,std::array<float,4> color,
                   bool allow_depth_write,float depth,bool rim_override,float override_width,MaterialPlan& out) {
    if(style<0||style>10||!std::isfinite(depth)||!std::isfinite(override_width))return false;
    for(float v:color)if(!std::isfinite(v))return false;
    for(float v:{a.outline,a.shading,a.gloss,a.metallic,a.metallic_gloss,a.rim,a.glow_width,a.fill,
                 a.grid_scale,a.grid_thickness,a.animation_speed,a.animation_strength})if(!std::isfinite(v))return false;
    MaterialPlan next;
    const auto scalar=[&](const char* name,float v){next.push_back({PropertyKind::Scalar,name,{v,0,0,0}});};
    const auto vector=[&](const char* name,std::array<float,4> v){next.push_back({PropertyKind::Vector,name,v});};
    const auto percent=[](float v){return std::clamp(v,0.f,100.f)/100.f;};
    scalar("_RBGradientSource",1);
    for(auto name:{"_RBGradientParams","_RBGradientColor0","_RBGradientColor1","_RBGradientPlane"})vector(name,{});
    vector("_Color",color);
    if(style==10)vector("_RBMetallicParams",{std::clamp(a.metallic,0.f,100.f)*.01f,std::clamp(a.metallic_gloss,0.f,100.f)*.01f,0,0});
    const bool solid=allow_depth_write&&((1u<<style)&0x4b3)&&style!=8&&style!=9&&color[3]>=1.f;
    const bool alpha=color[3]<1.f||style==8||style==9;
    scalar("_ZTest",depth);scalar("_ZWrite",solid?1.f:0.f);
    scalar("_RBColorMask",15);scalar("_RBStencilRef",0);scalar("_RBStencilReadMask",0);scalar("_RBStencilComp",8);
    constexpr float styles[]={6,3,0,0,4,0,0,1,2,5,7};
    scalar("_RBSurfaceStyle",styles[style]);
    float rim=.45f;
    if(style==7)rim=percent(rim_override&&override_width>=0?override_width:a.rim);
    if(style==8)rim=percent(a.glow_width);
    scalar("_RBRimWidth",rim);scalar("_RBOutlineWidth",std::clamp(a.outline,.5f,12.f));
    scalar("_RBFill",percent(a.fill));scalar("_RBGloss",percent(a.gloss));scalar("_RBShading",percent(a.shading));
    scalar("_RBGridScale",std::clamp(a.grid_scale,25.f,100.f)/100.f);
    scalar("_RBGridThickness",std::clamp(a.grid_thickness,.5f,2.f));
    scalar("_RBAnimation",float(a.animation));scalar("_RBAnimationSpeed",std::clamp(a.animation_speed,.1f,5.f));
    scalar("_RBAnimationStrength",std::clamp(a.animation_strength,0.f,100.f)*.01f);
    scalar("_RBSrcBlend",alpha?5.f:1.f);scalar("_RBDstBlend",alpha?10.f:0.f);
    next.push_back({PropertyKind::Queue,"renderQueue",{solid?2000.f:3000.f,0,0,0}});
    out=std::move(next);return true;
}
}
