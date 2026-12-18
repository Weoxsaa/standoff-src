
// ================================================================================
// TG Links: bot=t.me/imguisource_bot main=t.me/ImGui_Source_FIXNEY extra=t.me/il2cpp_src
// ================================================================================

#include "ui/nuar/chams_bind.h"
#include "ui/nuar/trigger_bind.h"
#include "ui/nuar/aim_bind.h"
#include <cassert>
#include <cstdio>
int main(){
 nuar::Store s;s.def("aim.enabled").v[0]=1;s.def("trigger.enabled").v[0]=1;s.def("aim.hitbox").v[0]=2;
 assert(nuar::aim_config_from_store(s).unavailable_setting.empty());
 auto t=nuar::trigger_from_store(s);assert(t.enabled&&!t.own_conditions&&t.conditions.groups==14&&t.unavailable.empty());
 s.def("trigger.cond").v[0]=1;s.def("trigger.hitbox").v[0]=0;s.def("aim.walls").v[0]=1;
 t=nuar::trigger_from_store(s);assert(t.own_conditions&&t.conditions.groups==1&&!t.conditions.walls&&t.unavailable.empty());
 s.def("trigger.walls").v[0]=1;t=nuar::trigger_from_store(s);assert(t.conditions.walls&&t.unavailable.empty());s.def("trigger.walls").v[0]=0;
 s.def("trigger.cond").v[0]=0;s.def("aim.pause").v[0]=2;t=nuar::trigger_from_store(s);assert(t.conditions.pause_moving&&t.unavailable.empty());s.def("aim.pause").v[0]=0;s.def("trigger.cond").v[0]=1;
 s.def("trigger.min_damage").v[0]=35;t=nuar::trigger_from_store(s);assert(t.unavailable.empty()&&t.conditions.minimum_damage==35);s.def("trigger.min_damage").v[0]=0;
 s.def("trigger.chance").v[0]=50;t=nuar::trigger_from_store(s);assert(t.unavailable.empty()&&t.hit_chance==50);s.def("trigger.chance").v[0]=0;
 s.def("mod.enemy").v[0]=1;s.def("mod.enemy.style").v[0]=6;auto c=nuar::chams_from_store(s);assert(c.groups[0].enabled&&c.groups[0].style==6);
 s.def("mod.enemy.style").v[0]=8;c=nuar::chams_from_store(s);assert(c.groups[0].style==10);
 s.def("mod.history").v[0]=1;s.def("mod.history.style").v[0]=7;s.def("mod.history.len").v[0]=2;c=nuar::chams_from_store(s);
 assert(c.groups[6].style==10&&c.history_ms==1000&&c.history_count==6);
 s.def("mod.own_body.anim").v[0]=1;s.def("mod.own_body.animation").v[0]=4;assert(nuar::chams_from_store(s).groups[2].appearance.animation==4);
 s.def("auto.knife").v[0]=1;s.def("aim.wait_aim").v[0]=1;s.def("aim.buffer").v[0]=1;
 t=nuar::trigger_from_store(s);assert(t.auto_knife.enabled&&t.wait_aim&&t.buffer_shot);
 puts("chams/trigger bindings: independent controls, inherited/own conditions, unavailable evidence, styles, auto_knife and history passed");
}
