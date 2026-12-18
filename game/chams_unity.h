
// ================================================================================
// Official Telegram Bot: t.me/imguisource_bot
// Official Channels:
// 1. ImGui Source -> t.me/ImGui_Source_FIXNEY
// 2. shit src 🧨 -> t.me/il2cpp_src
// ================================================================================

#pragma once
#include "chams_runtime.h"
#include "player_reader.h"
#include "unity_api.h"
#include <memory>
#include <string>
namespace game {
// Pinned Huawei adapter. Constructed after build verification, used on Unity's game thread.
class ChamsUnity {
public:
 ChamsUnity(uintptr_t base,UnityApi& api,std::string bundle_path);
 ~ChamsUnity();
 ChamsApi api();
 void on_local(uintptr_t apr,const PlayerReader&);
 void observe_camera(uintptr_t yio,uintptr_t camera);
 void observe_animation(uintptr_t anim);
 bool handles_camera(uintptr_t camera);
 bool frame(uintptr_t camera,ChamsFrame&);
 void sound_scope(uintptr_t system,uint8_t kind,bool parameter,const std::function<void()>& original);
 void sound_started(uintptr_t handle,int result);
 void sound_parameter(uintptr_t handle,uintptr_t name,float value,int result);
 void sound_hooks_ready(bool);
private:
 struct State;std::shared_ptr<State> state_;
};
}
