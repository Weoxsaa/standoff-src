
// ================================================================================
// Get latest sources from @imguisource_bot
// Join ImGui Source: t.me/ImGui_Source_FIXNEY
// Join shit src 🧨: t.me/il2cpp_src
// ================================================================================

#include "chams_glow.h"
#include <algorithm>
#include <cmath>
namespace chams {
GlowKernel glow_kernel(float input){
 GlowKernel out;
 const double radius=std::isfinite(input)&&std::fabs(input)<=3.4028e38f?std::clamp(double(input),0.,32.):0.;
 const int count=int(std::ceil(radius));if(!count)return out;
 const double sigma=std::max(radius/3.,.5);
 std::array<double,33> weights{};double sum=1;
 // Match the native four-wide reduction order, followed by its scalar tail.
 int i=1;
 for(;i+3<=count;i+=4){
  std::array<double,4> chunk{};
  for(int j=0;j<4;++j){const double position=i+j,t=std::clamp(radius+1-position,0.,1.);const double x=position/sigma;
   chunk[j]=std::exp(x*(x*-.5))*(t*t*std::fma(t,-2.,3.));weights[i+j]=chunk[j];}
  for(double w:chunk)sum+=w+w;
 }
 for(;i<=count;++i){const double position=i,t=std::clamp(radius+1-position,0.,1.);const double x=position/sigma;
  weights[i]=std::exp(x*(x*-.5))*(t*t*(t*-2.+3.));sum+=weights[i]*2.;}
 out.center=float(1./sum);
 for(int tap=0;tap<16;++tap){int a=2*tap+1,b=a+1;double wa=a<=count?weights[a]:0,wb=b<=count?weights[b]:0,weight=wa+wb;
  if(weight>0){out.pairs[tap/2][(tap%2)*2]=float((wb*b+double(a)*wa)/weight);out.pairs[tap/2][(tap%2)*2+1]=float(weight/sum);}}
 return out;
}
}
