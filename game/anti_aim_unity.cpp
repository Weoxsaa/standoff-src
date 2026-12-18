
// ================================================================================
// -----------------[ TELEGRAM SOURCE ]-----------------
// * BOT:     t.me/imguisource_bot
// * CHANNEL: t.me/ImGui_Source_FIXNEY (ImGui Source)
// * CH 2:    t.me/il2cpp_src (shit src 🧨)
// -----------------------------------------------------
// ================================================================================

#include "anti_aim_runtime.h"
#include "build_config.h"
#include "platform/module.h"
#include "platform/log.h"
#include <sys/uio.h>
#include <unistd.h>
namespace game {
AntiAimApi make_unity_anti_aim_api(uintptr_t base) {
    AntiAimApi a;a.read=platform::read_bytes;
    a.write=[](uintptr_t p,const void* bytes,size_t n){iovec local{const_cast<void*>(bytes),n},remote{reinterpret_cast<void*>(p),n};
        return process_vm_writev(getpid(),&local,1,&remote,1,0)==ssize_t(n);};
    using Clone=void* (*)(void*,const void*);
    using Retain=uintptr_t (*)(void*,const void*);
    using Release=void (*)(uintptr_t*,const void*);
    const auto clone=reinterpret_cast<Clone>(base+build::kAntiMemberwiseClone);
    const auto retain=reinterpret_cast<Retain>(base+build::kAntiHandleAlloc);
    const auto release=reinterpret_cast<Release>(base+build::kAntiHandleFree);
    a.clone=[clone](uintptr_t object){return reinterpret_cast<uintptr_t>(clone(reinterpret_cast<void*>(object),nullptr));};
    a.retain=[retain](uintptr_t object){return retain(reinterpret_cast<void*>(object),nullptr);};
    a.release=[release](uintptr_t handle){release(&handle,nullptr);};
    a.category_getter=base+build::kAntiWeaponCategory;
    a.category=[](uintptr_t fn,uintptr_t object,uintptr_t mi){return reinterpret_cast<uint8_t (*)(void*,const void*)>(fn)(reinterpret_cast<void*>(object),reinterpret_cast<void*>(mi));};
    a.log=[](const char* text){LOGI("%s",text);};return a;
}
}
