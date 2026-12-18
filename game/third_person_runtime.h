
// ================================================================================
// Оригинал опубликован в @imguisource_bot
// TG: ImGui Source - @ImGui_Source_FIXNEY
// TG: shit src 🧨 - @il2cpp_src
// ================================================================================

#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include "core/third_person.h"
#include "core/angle_snapshot.h"
#include "core/anti_aim.h"
#include "core/third_target.h"
#include <limits>
#include "net_world.h"

namespace game {
struct ThirdValueTransform { esp::Vec3 position, euler; };
struct ThirdQuaternion { float x=0,y=0,z=0,w=1; };
struct ThirdObjectSpan { uintptr_t data=0;int32_t count=0,padding=0; };
static_assert(sizeof(ThirdObjectSpan)==16);
using ThirdFrameFn=void (*)(void*,void*,void*,ThirdObjectSpan,const void*);
struct ThirdApi {
    net::ReadFn read;
    std::function<bool(uintptr_t,const void*,size_t)> write;
    std::function<uint64_t()> now;
    std::function<uintptr_t()> main_camera;
    std::function<ThirdValueTransform(ThirdValueTransform,ThirdValueTransform)> compose;
    // Returns a hit distance; negative/nonfinite values mean no usable hit.
    std::function<float(esp::Vec3,esp::Vec3,float)> sphere_cast;
    std::function<void(uintptr_t,esp::Vec3)> set_offset;
    std::function<void(uintptr_t,uintptr_t,third::Mode,uintptr_t)> invoke_mode;
    std::function<ThirdQuaternion(uintptr_t)> get_local_rotation;
    std::function<void(uintptr_t,ThirdQuaternion)> set_local_rotation;
    std::function<void(uintptr_t,float,float)> set_angles;
    std::function<void(uintptr_t)> apply_angles;
    std::function<uintptr_t(uintptr_t,uint32_t)> command_frame;
    std::function<float(uintptr_t,uintptr_t,uintptr_t)> pitch_limit;
    uintptr_t minimum_pitch_getter=0,maximum_pitch_getter=0,distance_getter=0;
    std::function<bool(uintptr_t,esp::Vec3&)> position;
    std::function<ThirdQuaternion(uintptr_t)> get_rotation;
    std::function<uintptr_t(uintptr_t,int)> bone_transform;
    // Trace codes match the original direct-ray protocol (2 accepts).
    std::function<unsigned(esp::Vec3,esp::Vec3,uintptr_t,float)> trace_head;
    std::function<uint64_t()> now_ns;
    std::function<void(const char*)> log;
    std::function<void(uintptr_t,uintptr_t)> observe_command;
    std::function<bool(const third::AngleIdentity&,uintptr_t,uintptr_t,uint32_t,third::Angles,uint64_t)> prepare_angles;
    std::function<void()> reset_angles;
    uintptr_t image_begin=0, image_end=0;
};
// Every object read/write happens in game callbacks. The renderer publishes an
// immutable settings snapshot; it never touches Unity or a controller state.
class ThirdPersonRuntime {
public:
    explicit ThirdPersonRuntime(ThirdApi api) : api_(std::move(api)), memory_(api_.read) { snapshots_.ready(true); }
    void publish(const third::Config&,const third::AngleConfig& = {});
    void on_local(uintptr_t apr,float delta_seconds=0);
    void on_command(uintptr_t system,uintptr_t command);
    void on_frame(uintptr_t history,uintptr_t command);
    void capture(uintptr_t flt,const std::function<void()>& original);
    void on_camera(uintptr_t ntp);
    void animate(uintptr_t lqg,const std::function<void()>& original);
    bool preserve_pose(uintptr_t simulation,const std::function<void()>& original);
    bool active() const { return active_.load(std::memory_order_relaxed); }
    // The local models are in a third-person mode (WeaponContext.HitTransform may then follow the third-person model).
    bool third_models() const { return third_models_.load(std::memory_order_relaxed); }
private:
    struct Context {
        uintptr_t apr=0,world=0,pawn=0,service=0,yio=0,camera=0,root=0;
        uintptr_t native_camera=0,native_root=0;
        uintptr_t logical_head=0,logical_body=0,native_head=0,native_body=0;
        uintptr_t health=0,weapon=0,model=0,bindings=0;
        uint64_t id=0;
        bool operator==(const Context&) const = default;
    };
    bool context(uintptr_t service,Context&,bool& knife,bool& alive) const;
    bool same_context(const Context&) const;
    bool model_mode(const Context&,third::Mode);
    bool dispatch_mode(uintptr_t object,third::Mode);
    esp::Vec3 collide(const Context&,esp::Vec3) const;
    void clear();
    void status(const char* message);
    struct Settings { third::Config camera;third::AngleConfig angles; };
    std::shared_ptr<const Settings> sync_settings();
    bool simulation_identity(uintptr_t,third::AngleIdentity&) const;
    bool same_simulation(const third::AngleIdentity&) const;
    void invalidate_scene();
    bool frame_clock(double&,float&,uintptr_t& history) const;
    bool finalize_command();
    bool pitch_limits(uintptr_t simulation,float&,float&) const;
    bool select_target(uintptr_t simulation,float& yaw);
    ThirdApi api_;
    net::NetReader memory_;
    third::Controller controller_;
    std::shared_ptr<const Settings> settings_;
    third::AngleSnapshots snapshots_;
    antiaim::PoseLimiter pose_limiter_;
    std::atomic<bool> active_{false};
    std::atomic<bool> third_models_{false};
    Context context_,initialized_camera_context_;
    bool camera_initialized_=false;
    uintptr_t local_=0,local_world_=0,local_pawn_=0;
    uint64_t local_id_=0,epoch_=0;
    uint64_t local_ms_=0,models_ms_=0;
    bool modified_=false;
    third::Mode mode_=third::Mode::First;
    bool animating_=false;
    struct PitchContext {uintptr_t config=0,head=0,body=0;uint64_t epoch=0,stamp=0;} pitch_;
    struct ClockRecord {uintptr_t command=0,history=0;uint32_t tick=0;float time=0,step=0;uint64_t epoch=0;};
    std::array<ClockRecord,64> clocks_{};
    size_t clock_next_=0;
    mutable std::mutex clock_mutex_;
    std::thread::id game_thread_;
    uint64_t previous_target_=0;
    uintptr_t last_simulation_=0;
    size_t capture_depth_=0;
    struct Command {
        third::Angles view;
        uintptr_t apr=0,world=0,pawn=0,pointer=0;
        uint64_t id=0,epoch=0;
        uint32_t tick=0;
        bool valid=false;
    } command_;
    const char* status_=nullptr;
};
class UnityApi;
ThirdApi make_unity_third_api(uintptr_t base,UnityApi&);
} // namespace game
