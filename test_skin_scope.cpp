
// ================================================================================
// Скачано через бота @imguisource_bot
// Каналы проекта:
// -> ImGui Source: t.me/ImGui_Source_FIXNEY
// -> shit src 🧨: t.me/il2cpp_src
// ================================================================================

#include "game/skin_scope.h"
#include "fake_mem.h"
#include <cassert>
#include <cstdio>
struct Mem {
    Fake f;
    bool read(uintptr_t p,void* out,size_t n){return f.rd(p,out,n);}
    bool write(uintptr_t p,const void* bytes,size_t n){auto it=f.seg.upper_bound(p);if(it==f.seg.begin())return false;--it;if(p+n>it->first+it->second.size())return false;std::memcpy(it->second.data()+p-it->first,bytes,n);return true;}
    uintptr_t object(const char* cls){return f.object(f.klass(cls),256);}
};
int main(){
 for(int scenario=0;scenario<8;++scenario){
    Mem m;m.f.next=0x200000000;auto apr=m.object("rxm"),lqg=m.object("cgr"),world=m.object("rxc"),pawn=m.object("Pawn"),container=m.object("ojc"),weapon=m.object("ewd");
    const uint64_t id=0x0001010505010001;
    m.f.put<uint64_t>(pawn+16,id);m.f.put<uint64_t>(apr+24,pawn);m.f.put<uint64_t>(apr+32,world);
    m.f.put<uint64_t>(lqg+24,pawn);m.f.put<uint64_t>(lqg+32,world);m.f.put<uint64_t>(lqg+0x68,container);m.f.put<uint64_t>(container+0x80,weapon);
    m.f.put<uint8_t>(weapon+16,43);m.f.put<uint16_t>(weapon+0xD0,7);m.f.put<int32_t>(weapon+0x1c,111);
    game::wm::LocalIdentity identity;assert(identity.capture(m,apr)&&identity.matches(m,lqg));
    game::wm::SkinSource source;assert(source.capture(m,lqg,identity));assert(source.apply(m,134500));
    if(scenario==1)m.f.put<uint64_t>(pawn+16,id+1);
    if(scenario==2)m.f.put<uint64_t>(lqg+24,m.object("OtherPawn"));
    if(scenario==3)m.f.put<uint64_t>(container+0x80,m.object("OtherWeapon"));
    if(scenario==4)m.f.put<uint16_t>(weapon+0xD0,8);
    if(scenario==5)m.f.put<int32_t>(weapon+0x1c,222);
    if(scenario==6)m.f.put<uint64_t>(apr+32,m.object("OtherWorld"));
    if(scenario==7)m.f.put<uint8_t>(weapon+0x18+20,99); // same MetaId, other metadata changed
    assert(source.restore(m)==(scenario==0));
    int32_t value=0;assert(m.read(weapon+0x1c,&value,4));assert(value==(scenario==0?111:scenario==5?222:134500));
 }
 std::puts("skin scope: exact local identity, source restore, respawn/world/weapon/metadata changes passed");
}
