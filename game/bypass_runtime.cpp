
// ================================================================================
// Watermark:
// t.me/imguisource_bot
// t.me/ImGui_Source_FIXNEY (ImGui Source)
// t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#include "bypass_runtime.h"
#include "platform/archive_bypass/bypass.h"
#include "platform/archive_bypass/profile.hpp"
#include "platform/module.h"
#include "platform/log.h"
#include <chrono>
#include <thread>
#include <exception>
namespace game {
void start_archive_bypass(uintptr_t base,uint64_t extent) {
    const auto checked=bypass::profile::check(base,extent,platform::read_bytes);
    if(!checked.compatible){
        if(bypass::profile::check(base,extent,platform::read_bytes,true).compatible){
            LOGI("Huawei bypass: matching patches already present; no new writes; detection_verified=0");return;
        }
        LOGW("Huawei bypass: incompatible profile at RVA=0x%llx; no patches applied; AC compatibility unverified",
             static_cast<unsigned long long>(checked.mismatch));
        return;
    }
    std::thread([base,extent]{
        bypass::DelayGate gate;
        const auto started=std::chrono::steady_clock::now();
        while(std::chrono::steady_clock::now()-started<std::chrono::milliseconds(bypass::unity_wait_timeout_ms)){
            platform::Module current;
            if(!platform::find_module("libunity.so",current)||current.base!=base||current.extent!=extent)return;
            const auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
            if(gate.observe(ms,base)){
                // Recheck identity after the delay, before the transaction can write.
                if(!bypass::profile::check(base,extent,platform::read_bytes).compatible){LOGW("Huawei bypass: profile changed during delay");return;}
                bool applied=false;
                try{applied=bypass::install(base,extent);}
                catch(const std::exception& error){LOGE("Huawei bypass: install failed: %s",error.what());return;}
                catch(...){LOGE("Huawei bypass: install failed with unknown exception");return;}
                LOGI("Huawei bypass: installed=%d; detection_verified=0",int(applied));
                if(applied)return;
                // A peer may briefly block the RT signal or execute the exact
                // patch span. Retry only while the whole pristine profile is
                // still present; partial or externally changed code stops here.
                if(!bypass::profile::check(base,extent,platform::read_bytes).compatible){
                    LOGE("Huawei bypass: transaction left a changed profile; restart required");return;
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
        LOGW("Huawei bypass: delayed installer timed out");
    }).detach();
}
}
