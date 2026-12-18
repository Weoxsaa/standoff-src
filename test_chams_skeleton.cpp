
// ================================================================================
// Do not re-upload without credits:
// Bot: @imguisource_bot
// ImGui Source: @ImGui_Source_FIXNEY
// shit src 🧨: @il2cpp_src
// ================================================================================

#include "core/chams_skeleton.h"
#include <cassert>
#include <cmath>
#include <cstdio>
int main(){
 chams::Projection p;p.clip=p.inverse={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};p.width=1280;p.height=720;
 chams::Projected a,b;assert(chams::project(p,{-.5f,0,.4f},a));assert(chams::project(p,{.5f,.5f,.5f},b));
 chams::SkeletonGeometry g;assert(chams::skeleton_line(p,a,b,true,2,{1,0,0,.75f},{0,0,1,1},g));
 assert(g.positions.size()==8&&g.colors.size()==8&&g.indices.size()==36&&g.foreground.size()==36);
 for(size_t i=0;i<8;++i){assert(std::isfinite(g.positions[i].x)&&std::isfinite(g.positions[i].z));assert(g.colors[i][3]==((i%4==0||i%4==3)?0.f:191.f/255.f));}
 assert(!chams::skeleton_line(p,a,a,true,2,{1,1,1,1},{1,1,1,1},g));
 std::array<esp::Vec3,19> bones{};for(size_t i=0;i<bones.size();++i)bones[i]={-.7f+float(i)*.07f,float(i%3)*.1f,.5f};
 assert(chams::skeleton_geometry(p,bones,(1u<<19)-1,{.3f,.6f,1,.8f},2,1,g));assert(g.positions.size()==288&&g.indices.size()==1296&&g.foreground.size()==648);
 for(auto i:g.indices)assert(i<g.positions.size());
 assert(!chams::skeleton_geometry(p,bones,1,{1,1,1,1},2,1,g));
 puts("skeleton: antialias fringe, projected segments, 19-bone topology and bounded buffers passed");
}
