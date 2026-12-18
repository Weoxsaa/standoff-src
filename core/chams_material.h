
// ================================================================================
// Bot: @imguisource_bot
// Channel #1: @ImGui_Source_FIXNEY | ImGui Source
// Channel #2: @il2cpp_src | shit src 🧨
// ================================================================================

#pragma once
#include <array>
#include <cstdint>
#include <vector>
namespace chams {
struct Appearance {
    float outline=2,shading=100,gloss=60,metallic=100,metallic_gloss=70;
    float rim=45,glow_width=45,fill=35,grid_scale=100,grid_thickness=1;
    uint8_t animation=0;
    float animation_speed=1,animation_strength=0;
    bool operator==(const Appearance&) const=default;
};
enum class PropertyKind {Scalar,Vector,Queue};
struct Property {PropertyKind kind;const char* name;std::array<float,4> value{};};
using MaterialPlan=std::vector<Property>;
// Exact parameter recipe of Nuar 0x25AB54C for finite input and styles 0..10.
// This does not select renderers, mutate source materials, or execute a GPU pass.
bool material_plan(int style,const Appearance&,std::array<float,4> color,
                   bool allow_depth_write,float depth,bool rim_override,float override_width,MaterialPlan&);
}
