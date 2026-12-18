
// ================================================================================
// Protected source: @imguisource_bot
// Official channels: t.me/ImGui_Source_FIXNEY & t.me/il2cpp_src
// ================================================================================

#include "chams_skeleton.h"
#include <algorithm>
#include <cmath>
namespace chams {
namespace {
float byte(float v){return float(int(std::fma(std::clamp(v,0.f,1.f),255.f,.5f)))/255.f;}
bool finite(esp::Vec3 v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
}
bool project(const Projection& p,esp::Vec3 v,Projected& out){
 Projected r;
 for(int i=0;i<4;++i)r.clip[i]=std::fma(p.clip[8+i],v.z,std::fma(p.clip[i],v.x,p.clip[4+i]*v.y))+p.clip[12+i];
 const float w=r.clip[3];
 if(std::all_of(r.clip.begin(),r.clip.end(),[](float x){return std::isfinite(x);})&&w>.0001f){
  r.screen={(r.clip[0]/w+1.f)*.5f*p.width,(1.f-r.clip[1]/w)*.5f*p.height};
  r.valid=std::isfinite(r.screen[0])&&std::isfinite(r.screen[1]);
 }
 out=r;return r.valid;
}
bool unproject(const Projection& p,const Projected& point,std::array<float,2> screen,esp::Vec3& output){
 const float z=point.clip[2],w=point.clip[3];
 const float x=w*std::fma(screen[0]/p.width,2.f,-1.f),y=w*std::fma(-screen[1]/p.height,2.f,1.f);
 const auto& m=p.inverse;
 const float denominator=std::fma(m[15],w,std::fma(m[11],z,std::fma(m[3],x,m[7]*y)));
 if(!std::isfinite(denominator)||std::fabs(denominator)<.000001f)return false;
 esp::Vec3 result;
 result.x=std::fma(m[12],w,std::fma(m[8],z,std::fma(m[0],x,m[4]*y)))/denominator;
 result.y=std::fma(m[13],w,std::fma(m[9],z,std::fma(m[1],x,m[5]*y)))/denominator;
 result.z=std::fma(m[14],w,std::fma(m[10],z,std::fma(m[2],x,m[6]*y)))/denominator;
 if(!finite(result))return false;output=result;return true;
}
bool skeleton_line(const Projection& projection,const Projected& a,const Projected& b,bool foreground,float width,
                   std::array<float,4> from,std::array<float,4> to,SkeletonGeometry& out){
 const float dy=b.screen[1]-a.screen[1],dx=b.screen[0]-a.screen[0];
 const float length=std::sqrt(std::fma(dx,dx,dy*dy));
 if(!std::isfinite(length)||length<.0001f||!std::isfinite(width)||projection.width<=0||projection.height<=0)return false;
 for(float v:from)if(!std::isfinite(v))return false;for(float v:to)if(!std::isfinite(v))return false;
 if(out.positions.size()>280||out.indices.size()>1260||(foreground&&out.foreground.size()>612))return false;
 width=std::max(width,1.f);const float nx=dy/length,ny=-dx/length,inner=(width-1.f)*.5f;
 const float offsets[]={inner+1,inner,-inner,-1-inner};const bool major_y=std::fabs(dx)<std::fabs(dy);
 const float major=major_y?dy:dx;const float alpha=byte(from[3]);
 std::array<esp::Vec3,8> positions;std::array<std::array<float,4>,8> colors;
 for(int endpoint=0;endpoint<2;++endpoint){const auto& source=endpoint?b:a;
  for(int j=0;j<4;++j){const auto index=4*endpoint+j;
   const std::array<float,2> screen{std::fma(nx,offsets[j],source.screen[0]+.5f),std::fma(ny,offsets[j],source.screen[1]+.5f)};
   if(!unproject(projection,source,screen,positions[index]))return false;
   const float t=std::clamp((screen[major_y?1:0]-a.screen[major_y?1:0])/major,0.f,1.f);
   for(int channel=0;channel<3;++channel)colors[index][channel]=byte(std::fma(to[channel]-from[channel],t,from[channel]));
   colors[index][3]=(j==0||j==3)?0:alpha;
  }
 }
 constexpr uint16_t triangles[]={5,1,2,2,1,5,2,6,5,5,6,2,5,1,0,0,1,5,0,4,5,5,4,0,6,2,3,3,2,6,3,7,6,6,7,3};
 const auto base=uint16_t(out.positions.size());
 out.positions.insert(out.positions.end(),positions.begin(),positions.end());out.colors.insert(out.colors.end(),colors.begin(),colors.end());
 for(auto index:triangles){out.indices.push_back(base+index);if(foreground)out.foreground.push_back(base+index);}return true;
}
bool skeleton_geometry(const Projection& p,const std::array<esp::Vec3,19>& points,uint32_t mask,
                       std::array<float,4> color,float width,float border,SkeletonGeometry& output){
 std::array<Projected,19> projected{};
 for(size_t i=0;i<19;++i)if(mask&(1u<<i))project(p,points[i],projected[i]);
 constexpr uint8_t edges[]={10,9,9,8,8,7,7,0,8,11,11,13,13,15,15,17,8,12,12,14,14,16,16,18,0,1,1,3,3,5,0,2,2,4,4,6};
 SkeletonGeometry next;auto black=std::array<float,4>{0,0,0,byte(color[3]*.86275f)};
 for(auto& c:color)c=byte(c);
 for(size_t i=0;i<sizeof(edges);i+=2){auto a=edges[i],b=edges[i+1];if(!projected[a].valid||!projected[b].valid)continue;
  skeleton_line(p,projected[a],projected[b],false,width+border*2,black,black,next);
  skeleton_line(p,projected[a],projected[b],true,width,color,color,next);
 }
 if(next.positions.empty())return false;output=std::move(next);return true;
}
}
