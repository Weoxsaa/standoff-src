
// ================================================================================
// Bot: @imguisource_bot
// Channel #1: @ImGui_Source_FIXNEY | ImGui Source
// Channel #2: @il2cpp_src | shit src 🧨
// ================================================================================

#include "chams_runtime.h"
#include <algorithm>
#include <cmath>
namespace game {
void ChamsRuntime::end_frame(){
 if(inside_cleanup_)return;inside_cleanup_=true;
 try{if(api_.restore_replacements)api_.restore_replacements();}catch(...){status_=Status::Invalid;}
 frame_config_.reset();inside_cleanup_=false;
}
void ChamsRuntime::begin_frame(const ChamsFrame& f){
 if(inside_prepare_||inside_render_)return;inside_prepare_=true;
 struct Reset{bool& flag;~Reset(){flag=false;}} reset{inside_prepare_};
 try{
  end_frame();const auto c=std::atomic_load(&config_);
  if(!c||!f.camera||!f.epoch||f.items.size()>192)return;
  frame_config_=c;
  if(std::none_of(c->groups.begin(),c->groups.end(),[](const auto& g){return g.enabled;}))return;
  if(!api_.ready||!api_.ready())return;
  if(api_.replacements&&!api_.replacements(f,*c)){end_frame();status_=Status::Invalid;}
 }catch(...){end_frame();status_=Status::Invalid;}
}
bool ChamsRuntime::render(const ChamsFrame& frame){
 if(inside_render_||inside_prepare_)return false;
 inside_render_=true;struct Reset{bool& flag;~Reset(){flag=false;}} reset{inside_render_};
 try{return render_impl(frame);}catch(...){try{if(api_.cancel)api_.cancel();}catch(...){}history_.clear();status_=Status::Invalid;return false;}
}
bool ChamsRuntime::render_impl(const ChamsFrame& f){
 const auto c=frame_config_?frame_config_:std::atomic_load(&config_);
 if(!c||std::none_of(c->groups.begin(),c->groups.end(),[](const auto& g){return g.enabled;})){
  history_.clear();if(api_.cancel)api_.cancel();status_=Status::Disabled;return false;
 }
 const auto abort=[&](Status status){if(api_.cancel)api_.cancel();status_=status;return false;};
 if(!f.camera||!f.epoch||f.items.size()>192||c->show<0||c->show>2||c->history_who<0||c->history_who>2
    ||c->history_count<1||c->history_count>8||c->history_ms<100||c->history_ms>2000)return abort(Status::Invalid);
 if(epoch_!=f.epoch||f.now_ms<last_){history_.clear();epoch_=f.epoch;}
 last_=f.now_ms;
 if(!api_.ready||!api_.current||!api_.begin||!api_.cancel||!api_.renderer||!api_.execute)return abort(Status::Unavailable);
 if(!api_.ready()){status_=Status::WaitingForAssets;return false;}
 if(!api_.begin(f.camera))return abort(Status::Invalid);
 bool drew=false;
 std::vector<uintptr_t> present;
 for(const auto& item:f.items){
  if(item.group>=6||!item.renderer||!item.renderer_id||!item.full_id||!item.pawn||!api_.current(f,item))continue;
  present.push_back(item.renderer);
  const auto& g=c->groups[item.group];
  const bool heard=item.heard_known&&item.heard_at_ms&&f.now_ms>=item.heard_at_ms&&f.now_ms-item.heard_at_ms<2000;
  const bool show=item.group>=2||c->show==0||(c->show==1&&item.visible)||(c->show==2&&heard);
  if(g.enabled&&c->show==2&&item.group<2&&!item.heard_known)return abort(Status::Unavailable);
  if(g.enabled&&show){
   chams::MaterialPlan plan;
   if(item.group<2&&c->show!=1){
    // Exact Nuar sub_2596DF0: behind-walls pass uses ZTest=5 (Greater), never 8 (Always), so it only draws when occluded.
    if(!chams::material_plan(g.style,g.appearance,g.hidden,false,5,false,-1,plan))return abort(Status::Invalid);
    if(!api_.renderer(item,plan,g.style==6))return abort(Status::Invalid);drew=true;
    if(g.glow){if(!api_.glow)return abort(Status::Unavailable);if(!api_.glow(item,plan,g.glow_radius,g.glow_intensity))return abort(Status::Invalid);}
   }
   {
    if(!chams::material_plan(g.style,g.appearance,g.visible,false,4,false,-1,plan))return abort(Status::Invalid);
    if(!api_.renderer(item,plan,g.style==6))return abort(Status::Invalid);drew=true;
   }
   if(g.glow){
    if(!api_.glow)return abort(Status::Unavailable);
    if(!api_.glow(item,plan,g.glow_radius,g.glow_intensity))return abort(Status::Invalid);
   }
  }
  const auto& h=c->groups[6];
  const bool history_target=item.history_eligible&&item.group<2&&(c->history_who==2||item.group==uint8_t(c->history_who));
  if(!h.enabled||!history_target||(c->history_visible&&!item.visible)){history_.erase(item.renderer);continue;}
  if(!api_.capture||!api_.mesh)return abort(Status::Unavailable);
  auto& cache=history_[item.renderer];
  const auto& old=cache.identity;
  if(old.pawn!=item.pawn||old.full_id!=item.full_id||old.renderer_id!=item.renderer_id)cache={item,{},0};
  auto& samples=cache.frames;
  samples.erase(std::remove_if(samples.begin(),samples.end(),[&](const auto& s){return f.now_ms<s.stamp||f.now_ms-s.stamp>c->history_ms;}),samples.end());
  const uint32_t interval=std::max(1u,c->history_ms/c->history_count);
  if(samples.empty()||f.now_ms-cache.sampled>=interval){
   ChamsMesh snapshot;
   if(!api_.capture(item,snapshot)||!snapshot.mesh||!snapshot.owner)return abort(Status::Invalid);
   for(float v:snapshot.matrix)if(!std::isfinite(v))return abort(Status::Invalid);
   samples.push_back({f.now_ms,std::move(snapshot)});cache.sampled=f.now_ms;
  }
  if(samples.size()>c->history_count)samples.erase(samples.begin(),samples.end()-c->history_count);
  chams::MaterialPlan plan;
  if(!chams::material_plan(h.style,h.appearance,h.visible,false,c->history_visible?4:8,false,-1,plan))return abort(Status::Invalid);
  for(const auto& sample:samples)if(sample.stamp!=f.now_ms){
   auto snapshot=sample.snapshot;snapshot.skeleton=h.style==2;
   if(!api_.mesh(snapshot,plan,h.style==6))return abort(Status::Invalid);drew=true;
   if(h.glow){if(!api_.glow_mesh)return abort(Status::Unavailable);if(!api_.glow_mesh(snapshot,plan,h.glow_radius,h.glow_intensity))return abort(Status::Invalid);}
  }
 }
 for(auto it=history_.begin();it!=history_.end();)if(std::find(present.begin(),present.end(),it->first)==present.end())it=history_.erase(it);else ++it;
 if(!frame_config_&&std::atomic_load(&config_)!=c)return abort(Status::Invalid);
 if(!drew){api_.cancel();status_=Status::Rendered;return true;}
 if(!api_.execute())return abort(Status::Invalid);
 status_=Status::Rendered;return true;
}
}
