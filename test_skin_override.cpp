
// ================================================================================
// TG: @imguisource_bot | @ImGui_Source_FIXNEY | @il2cpp_src
// ================================================================================

#include "game/skin_override.h"
#include <atomic>
#include <cassert>
#include <cstdio>
#include <thread>
using namespace game;
int main() {
    SkinOverride t;
    assert(t.size()==0 && t.desired(45)==0);
    assert(t.publish({{45,134500},{12,1240209}}));
    assert(t.size()==2 && t.desired(45)==134500 && t.desired(12)==1240209 && t.desired(46)==0);
    // a rejected list changes nothing
    assert(!t.publish({{45,1},{45,2}}));             // duplicate weapon
    assert(!t.publish({{0,1}}));                     // weapon 0
    assert(!t.publish({{7,0}}));                     // definition 0
    assert(!t.publish({{7,0x80000000u}}));           // does not fit the game's int
    assert(t.desired(45)==134500 && t.size()==2);
    // the three normal -> StatTrak remaps read from Nuar's table; the same id on another weapon is untouched
    assert(t.publish({{15,240329},{43,240330},{11,240406},{16,240329}}));
    assert(t.desired(15)==1240329 && t.desired(43)==1240330 && t.desired(11)==1240406 && t.desired(16)==240329);
    assert(t.publish({}) && t.size()==0 && t.desired(45)==0);
    // knives: one chosen knife skin is wanted for every knife id, so the default knife (70) gets it; other weapons are untouched
    assert(t.publish({{72,47502},{45,134500}}));
    assert(t.desired(70)==47502 && t.desired(72)==47502 && t.desired(88)==47502 && t.desired(123)==47502 && t.desired(45)==134500 && t.desired(44)==0 && t.size()==17);
    assert(t.publish({{70,5},{72,6}}) && t.desired(70)==5 && t.desired(72)==6 && t.desired(71)==5);    // explicit entries are kept
    assert(t.publish({}) && t.size()==0 && t.desired(70)==0);
    // A held generation survives arbitrary publishes, including disabling the feature.
    SkinOverride c;assert(c.publish({{45,100},{12,100}}));const auto held=c.snapshot();
    for(int i=0;i<100;++i)assert(c.publish({{45,200},{12,200},{7,200}}));
    assert(c.publish({}));assert(held->desired(45)==100&&held->desired(12)==100&&held->size()==2);
    // Two writers and a reader must observe coherent values AND count in one snapshot.
    assert(c.publish({{45,100},{12,100}}));
    std::atomic<bool> stop{false};std::atomic<int> bad{0};
    std::thread reader([&]{while(!stop){
        const auto v=c.snapshot();const auto a=v->desired(45),b=v->desired(12);
        if(a!=b||!((a==100&&v->size()==2)||(a==200&&v->size()==3)))++bad;
    }});
    auto writer=[&](uint32_t id){for(int i=0;i<10000;++i){
        if(id==100)assert(c.publish({{45,id},{12,id}}));
        else assert(c.publish({{45,id},{12,id},{7,id}}));
    }};
    std::thread a(writer,100),b(writer,200);a.join();b.join();stop=true;reader.join();assert(bad==0);
    std::puts("skin override tests passed");
}
