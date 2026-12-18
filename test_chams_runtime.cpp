
// ================================================================================
// Release channel: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Second channel: t.me/il2cpp_src (shit src 🧨)
// Telegram bot: t.me/imguisource_bot
// ================================================================================

#include "game/chams_runtime.h"
#include <cassert>
#include <cstdio>
#include <stdexcept>
using namespace game;
struct Fake {
 std::unique_ptr<ChamsRuntime> runtime;ChamsConfig config;ChamsFrame frame;
 bool material_replaced=false,skeleton_drawn=false;int prepared=0,restored=0,glow_draws=0;
 int queued=0,executed=0,cancels=0,draws=0,ghosts=0,alive_meshes=0;bool ready=true,current=true,change_menu=false,fail=false;
 Fake(bool with_glow=false){
  frame.camera=0x1000;frame.epoch=1;frame.now_ms=1000;frame.items={{0x2000,0x3000,0x20001,100,0,true,true,true}};
  ChamsApi a;
  a.replacements=[&](const auto&,const auto& c){++prepared;material_replaced=c.groups[0].replacement;return true;};
  a.restore_replacements=[&]{if(material_replaced){material_replaced=false;++restored;}};
  if(with_glow)a.glow=[&](const auto&,const auto&,float radius,float intensity){assert(radius==8&&intensity==1);++glow_draws;++queued;return true;};
  a.ready=[&]{return ready;};a.current=[&](const auto&,const auto&){return current;};
  a.begin=[&](uintptr_t cam){assert(cam==frame.camera);queued=0;return true;};a.cancel=[&]{++cancels;queued=0;};
  a.renderer=[&](const auto&,const auto&,bool){++draws;++queued;if(fail)throw std::runtime_error("setter");
   if(change_menu){auto c=config;c.groups[0].enabled=false;runtime->publish(c);}return true;};
  a.capture=[&](const auto&,ChamsMesh& out){out.mesh=0x4000;++alive_meshes;out.owner=std::shared_ptr<void>(new int(1),[&](void* p){delete static_cast<int*>(p);--alive_meshes;});return true;};
  a.mesh=[&](const auto& mesh,const auto&,bool){skeleton_drawn=mesh.skeleton;++ghosts;++queued;return true;};a.execute=[&]{executed+=queued;queued=0;return true;};
  runtime=std::make_unique<ChamsRuntime>(a);runtime->publish(config);
 }
 ~Fake(){runtime.reset();assert(alive_meshes==0);}
 bool render(){runtime->publish(config);return runtime->render(frame);}
};
int main(){
 {Fake x;assert(!x.render()&&x.executed==0&&x.draws==0);x.config.groups[0].enabled=true;x.ready=false;assert(!x.render()&&x.runtime->status()==ChamsRuntime::Status::WaitingForAssets);}
 {Fake x;x.config.groups[0].enabled=true;assert(x.render()&&x.executed==2);x.config.groups[0].enabled=false;assert(!x.render()&&x.executed==2);}
 {Fake x;x.config.groups[0].enabled=true;x.config.show=1;assert(x.render()&&x.executed==1);x.frame.items[0].visible=false;assert(x.render()&&x.executed==1);}
 {Fake x;x.config.groups[0].enabled=true;x.current=false;assert(x.render()&&x.executed==0);}
 {Fake x;x.config.groups[0].enabled=true;x.change_menu=true;assert(!x.render()&&x.executed==0&&x.queued==0);}
 {Fake x;x.config.groups[0].enabled=true;x.fail=true;assert(!x.render()&&x.executed==0&&x.queued==0);}
 {Fake x;x.config.groups[0].enabled=true;x.config.groups[0].glow=true;assert(!x.render()&&x.runtime->status()==ChamsRuntime::Status::Unavailable&&x.executed==0);}
 {Fake x;x.config.groups[0].enabled=true;x.config.show=2;x.frame.items[0].heard_known=false;assert(!x.render()&&x.runtime->status()==ChamsRuntime::Status::Unavailable&&x.executed==0);}
 {Fake x;x.config.groups[0].enabled=true;x.config.show=2;x.frame.items[0].heard_at_ms=x.frame.now_ms;assert(x.render()&&x.executed==2);
  x.frame.now_ms+=1999;assert(x.render()&&x.executed==4);++x.frame.now_ms;assert(x.render()&&x.executed==4);
  x.frame.items[0].heard_at_ms=x.frame.now_ms+1;assert(x.render()&&x.executed==4);
 }
 {Fake x;x.config.groups[6].enabled=true;assert(x.render()&&x.alive_meshes==1&&x.ghosts==0);
  x.frame.now_ms+=200;assert(x.render()&&x.alive_meshes==2&&x.ghosts==1);
  ++x.frame.items[0].full_id;x.frame.now_ms+=200;assert(x.render()&&x.alive_meshes==1); // pooled renderer must drop previous pawn's pose
  x.frame.now_ms+=200;assert(x.render()&&x.alive_meshes==2);++x.frame.epoch;assert(x.render()&&x.alive_meshes==1);
  x.frame.items.clear();assert(x.render()&&x.alive_meshes==0);
 }
 {Fake x;x.config.groups[0].enabled=true;x.config.groups[0].style=11;assert(!x.render()&&x.executed==0);}
 {Fake x;x.config.groups[6].enabled=true;x.config.groups[6].style=2;assert(x.render());x.frame.now_ms+=200;assert(x.render()&&x.skeleton_drawn);x.config.groups[6].style=6;x.frame.now_ms+=200;assert(x.render()&&!x.skeleton_drawn);}
 {Fake x(true);x.config.groups[0].enabled=x.config.groups[0].glow=true;assert(x.render()&&x.glow_draws==2&&x.executed==4);}
 {Fake x;x.config.groups[0].enabled=x.config.groups[0].replacement=true;x.runtime->publish(x.config);
  x.runtime->begin_frame(x.frame);assert(x.material_replaced&&x.prepared==1);
  auto changed=x.config;changed.groups[0].enabled=false;x.runtime->publish(changed);
  assert(x.runtime->render(x.frame)&&x.executed==2);x.runtime->end_frame();assert(!x.material_replaced&&x.restored==1);
  assert(!x.runtime->render(x.frame));
 }
 {Fake x;x.config.groups[0].enabled=x.config.groups[0].replacement=true;x.runtime->publish(x.config);
  x.runtime->begin_frame(x.frame);assert(x.material_replaced);x.runtime->invalidate();assert(!x.material_replaced&&x.restored==1);
 }
 {Fake x;x.runtime->begin_frame(x.frame);x.config.groups[0].enabled=true;x.runtime->publish(x.config);
  assert(!x.runtime->render(x.frame)&&x.executed==0);x.runtime->end_frame();assert(x.render()&&x.executed==2);
 }
 puts("chams runtime: transactional draw batches, depth passes, menu races, missing evidence and history lifetime passed");
}
