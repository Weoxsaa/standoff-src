
// ================================================================================
// Source Distribution:
//   Bot:     https://t.me/imguisource_bot
//   Primary: https://t.me/ImGui_Source_FIXNEY (ImGui Source)
//   Second:  https://t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#pragma once
#include "core/chams_material.h"
#include "core/projection.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>
namespace game {
struct ChamsGroup {
 bool enabled=false,glow=false,replacement=false;
 int style=0;
 float glow_radius=8,glow_intensity=1;
 std::array<float,4> visible{1,1,1,1},hidden{1,0,0,1};
 chams::Appearance appearance;
 bool operator==(const ChamsGroup&) const=default;
};
struct ChamsConfig {
 // Enemy, ally, own body, hands, gloves, weapon, position history.
 std::array<ChamsGroup,7> groups;
 int show=0,history_who=0;
 bool history_visible=true;
 uint32_t history_ms=750,history_count=4;
 bool operator==(const ChamsConfig&) const=default;
};
struct ChamsItem {
 uintptr_t renderer=0,pawn=0;
 uint64_t full_id=0,renderer_id=0;
 uint8_t group=0;
 bool visible=false,heard_known=false;uint64_t heard_at_ms=0;bool history_eligible=true;
};
struct ChamsFrame {uintptr_t camera=0;uint64_t epoch=0,now_ms=0;std::vector<ChamsItem> items;};
struct ChamsPose {
 std::array<esp::Vec3,19> bones{};uint32_t mask=0;
 uintptr_t mesh=0;std::shared_ptr<void> owner;
};
struct ChamsMesh {
 uintptr_t mesh=0;std::array<float,16> matrix{};
 // Owns the cloned/baked Unity resource; never aliases the game's source mesh.
 std::shared_ptr<void> owner;
 std::shared_ptr<ChamsPose> pose;bool skeleton=false;
};
struct ChamsApi {
 std::function<bool()> ready;
 std::function<bool(const ChamsFrame&,const ChamsConfig&)> replacements;
 std::function<void()> restore_replacements;
 std::function<bool(const ChamsFrame&,const ChamsItem&)> current;
 std::function<bool(uintptr_t camera)> begin;
 std::function<void()> cancel;
 std::function<bool(const ChamsItem&,const chams::MaterialPlan&,bool wire)> renderer;
 std::function<bool(const ChamsItem&,ChamsMesh&)> capture;
 std::function<bool(const ChamsMesh&,const chams::MaterialPlan&,bool wire)> mesh;
 std::function<bool(const ChamsItem&,const chams::MaterialPlan&,float,float)> glow;
 std::function<bool(const ChamsMesh&,const chams::MaterialPlan&,float,float)> glow_mesh;
 std::function<bool()> execute;
};
class ChamsRuntime {
public:
 explicit ChamsRuntime(ChamsApi api):api_(std::move(api)){}
 void publish(const ChamsConfig& c){auto p=std::atomic_load(&config_);if(!p||!(*p==c))std::atomic_store(&config_,std::make_shared<const ChamsConfig>(c));}
 bool render(const ChamsFrame&);
 void begin_frame(const ChamsFrame&);
 void end_frame();
 void invalidate(){end_frame();history_.clear();if(api_.cancel)api_.cancel();status_=Status::Invalid;}
 enum class Status {Disabled,WaitingForAssets,Invalid,Unavailable,Rendered};
 Status status() const{return status_.load();}
private:
 bool render_impl(const ChamsFrame&);
 bool inside_render_=false,inside_prepare_=false,inside_cleanup_=false;
 std::shared_ptr<const ChamsConfig> frame_config_;
 ChamsApi api_;std::shared_ptr<const ChamsConfig> config_;
 struct Historical {uint64_t stamp=0;ChamsMesh snapshot;};
 struct History {ChamsItem identity;std::vector<Historical> frames;uint64_t sampled=0;};
 std::unordered_map<uintptr_t,History> history_;
 uint64_t epoch_=0,last_=0;
 std::atomic<Status> status_{Status::Disabled};
};
}
