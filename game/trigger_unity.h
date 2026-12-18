
// ================================================================================
// Find more on @imguisource_bot | @ImGui_Source_FIXNEY | @il2cpp_src
// ================================================================================

#pragma once
#include "trigger_runtime.h"
#include "aim_runtime.h"
namespace game {
class TriggerUnity {
public:
 TriggerUnity(uintptr_t,UnityApi&,std::weak_ptr<AimRuntime>);
 TriggerApi api();
 void on_local(uintptr_t,const PlayerReader&);
 void observe(uintptr_t system,uintptr_t command);
 bool prepare(TriggerRuntime&,uintptr_t simulation);
private:
 struct State;std::shared_ptr<State> state_;
};
}
