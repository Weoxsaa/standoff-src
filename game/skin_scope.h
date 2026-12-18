
// ================================================================================
// Source provider: @imguisource_bot
// Channel: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Channel: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#pragma once
#include "weapon_meta.h"
namespace game::wm {
struct LocalIdentity {
    uintptr_t apr=0,pawn=0,world=0;uint64_t id=0;
    template<class Mem>bool capture(Mem& m,uintptr_t player) {
        apr=player;uint64_t p=0,w=0;
        if(local_owner(m,apr)<0||!m.read(apr+24,&p,8)||!m.read(apr+32,&w,8)||!plausible_ref(w)
            ||!m.read(p+16,&id,8))return false;
        pawn=p;world=w;return true;
    }
    template<class Mem>bool matches(Mem& m,uintptr_t system) const {
        uint64_t p=0,w=0,current=0;LocalIdentity fresh;
        return apr&&fresh.capture(m,apr)&&fresh.pawn==pawn&&fresh.world==world&&fresh.id==id
            &&m.read(system+24,&p,8)&&p==pawn&&m.read(system+32,&w,8)&&w==world
            &&m.read(p+16,&current,8)&&current==id;
    }
};
// Temporary input for lqg.hmij. Keep the visual animation output, then return
// its weapon metadata source to the value observed before the callback.
struct SkinSource {
    LocalIdentity local;uintptr_t system=0,container=0,weapon=0;
    uint8_t weapon_id=0;uint16_t meta=0;int32_t before=0,applied=0;bool modified=false;
    Meta metadata,expected;
    template<class Mem>bool capture(Mem& m,uintptr_t lqg,const LocalIdentity& identity) {
        local=identity;system=lqg;uint64_t c=0,w=0;
        if(!local.matches(m,system)||!m.read(system+0x68,&c,8)||!plausible_ref(c)
            ||!m.read(c+0x80,&w,8)||!plausible_ref(w)||!m.read(w+0x10,&weapon_id,1)||!weapon_id
            ||!m.read(w+0xD0,&meta,2)||!m.read(w+0x18,metadata.b,sizeof metadata.b))return false;
        before=metadata.skin();
        container=c;weapon=w;return true;
    }
    template<class Mem>bool apply(Mem& m,uint32_t wanted) {
        if(!weapon||!wanted||wanted>0x7fffffffu||int32_t(wanted)==before)return false;
        expected=metadata;expected.set_skin(int32_t(wanted));
        applied=int32_t(wanted);modified=m.write(weapon+0x1c,&applied,4);return modified;
    }
    template<class Mem>bool restore(Mem& m) {
        if(!modified)return true;modified=false;
        uint64_t c=0,w=0;uint8_t wid=0;uint16_t mid=0;Meta current;
        return local.matches(m,system)&&m.read(system+0x68,&c,8)&&c==container
            &&m.read(c+0x80,&w,8)&&w==weapon&&m.read(w+0x10,&wid,1)&&wid==weapon_id
            &&m.read(w+0xD0,&mid,2)&&mid==meta&&m.read(w+0x18,current.b,sizeof current.b)&&current==expected
            &&m.write(w+0x1c,&before,4);
    }
};
}
