
// ================================================================================
// Все обновления тут:
// Бот: https://t.me/imguisource_bot
// Канал: https://t.me/ImGui_Source_FIXNEY (ImGui Source)
// Второй: https://t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#pragma once
#include "core/auto_knife.h"
#include "core/auto_scope.h"
#include "core/trigger_control.h"
#include "game/net_world.h"
#include <atomic>
#include <functional>
#include <memory>
namespace game {
struct TriggerApi {
 net::ReadFn read;
 std::function<bool(uintptr_t,const void*,size_t)> write;
 // A live evaluator must reacquire world/weapon/target and supply real trace evidence.
 std::function<bool(uintptr_t simulation,uintptr_t command,const trigger::Config&,trigger::Frame&)> evaluate;
 std::function<bool(uintptr_t simulation,uintptr_t command,const trigger::Config&,const trigger::Frame&,const trigger::Target&)> current;
 std::function<bool(uintptr_t simulation,uintptr_t command,const auto_knife::Config&,auto_knife::Frame&)> evaluate_knife;
 std::function<void(uint64_t now_ms,bool has_target,bool shot_fired,bool weapon_ready)> report_combat;
};
class TriggerRuntime {
public:
 explicit TriggerRuntime(TriggerApi api):api_(std::move(api)),memory_(api_.read){}
 void publish(const trigger::Config& c){auto previous=std::atomic_load(&config_);if(!previous||!(*previous==c))std::atomic_store(&config_,std::make_shared<const trigger::Config>(c));}
 // Called before AntiAim preparation, so ActionGate observes generated attack.
 // No persistent raw command reference is retained between calls.
 bool prepare(uintptr_t simulation,uintptr_t command);
 trigger::Status status() const{return status_.load();}
private:
 bool prepare_impl(uintptr_t simulation,uintptr_t command);
 TriggerApi api_;net::NetReader memory_;
 std::shared_ptr<const trigger::Config> config_;
 trigger::Controller controller_;
 auto_knife::Controller knife_controller_;
 auto_scope::Controller auto_scope_;
 std::atomic<trigger::Status> status_=trigger::Status::Disabled;
 uintptr_t last_command_=0;uint32_t last_tick_=0;uint64_t last_epoch_=0,last_local_=0;
};
}
