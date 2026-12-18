
// ================================================================================
// Community links:
// - @imguisource_bot
// - @ImGui_Source_FIXNEY (ImGui Source)
// - @il2cpp_src (shit src 🧨)
// ================================================================================

#pragma once
#include "core/anti_aim.h"
#include "game/third_person_runtime.h"
#include <unordered_map>
namespace game {
struct AntiAimApi {
    net::ReadFn read;
    std::function<bool(uintptr_t,const void*,size_t)> write;
    std::function<uintptr_t(uintptr_t)> clone;
    std::function<uintptr_t(uintptr_t)> retain;
    std::function<void(uintptr_t)> release;
    std::function<uint8_t(uintptr_t,uintptr_t,uintptr_t)> category;
    uintptr_t category_getter=0;
    std::function<void(const char*)> log;
    std::function<bool(uintptr_t,const std::function<void()>&)> preserve_pose;
};
class AntiAimRuntime {
public:
    explicit AntiAimRuntime(AntiAimApi api):api_(std::move(api)),memory_(api_.read){}
    void publish(const third::AngleConfig&);
    void prediction(const std::function<void()>&);
    bool predicting() const {return prediction_depth_!=0;}
    void set_pose_guard(std::function<bool(uintptr_t,const std::function<void()>&)> guard){api_.preserve_pose=std::move(guard);}
    void on_command(uintptr_t command,uintptr_t pawn);
    bool prepare(const third::AngleIdentity&,uintptr_t command,uintptr_t history,uint32_t tick,
                 third::Angles,uint64_t revision);
    void serialize(uintptr_t command,const std::function<void(uintptr_t)>&);
    void serialize_span(ThirdObjectSpan,const std::function<void(ThirdObjectSpan)>&);
    void copy(uintptr_t destination,uintptr_t source,const std::function<void(uintptr_t)>&);
    void replay(uintptr_t history,uint64_t pawn_id,uintptr_t command,uintptr_t snapshot,const std::function<void()>&);
    uintptr_t replay_angles(uintptr_t simulation,uintptr_t snapshot);
    uintptr_t replay_navigation(uintptr_t simulation,uintptr_t snapshot);
    void consume(uintptr_t history,uintptr_t command);
    // Movement features (air strafe, auto jump, fast stop) edit the real command AFTER prepare() cloned it; bring the spoofed clone back in line.
    void resync(uintptr_t command);
    void reset();
    struct Stats {uint64_t commands=0,prepared=0,serialized=0,copied=0,replayed=0,rejected=0;};
    Stats stats() const;
private:
    struct Root {
        uintptr_t object=0,handle=0;
        std::function<void(uintptr_t)> free;
        ~Root(){if(handle&&free)free(handle);}
    };
    using Owner=std::shared_ptr<Root>;
    Owner retain(uintptr_t);
    Owner clone(uintptr_t);
    bool payload(uintptr_t,antiaim::Payload&) const;
    bool identity(const third::AngleIdentity&) const;
    antiaim::Weapon weapon(uintptr_t pawn) const;
    struct Record {
        Owner original,modified,simulation,pawn;
        third::AngleIdentity id;
        antiaim::Payload payload,wire;
        uintptr_t history=0;
        uint32_t tick=0;
        uint64_t revision=0;
        third::AngleConfig config;
        std::shared_ptr<const third::AngleConfig> settings;
        std::atomic<bool> sent{false};
    };
    using RecordOwner=std::shared_ptr<Record>;
    struct Alias {Owner command;RecordOwner record;antiaim::Payload payload;};
    RecordOwner lookup(uintptr_t,bool sending);
    void report();
    AntiAimApi api_;
    net::NetReader memory_;
    mutable std::mutex mutex_;
    std::shared_ptr<const third::AngleConfig> config_;
    std::unordered_map<uintptr_t,RecordOwner> records_;
    std::unordered_map<uintptr_t,Alias> aliases_;
    uint64_t epoch_=0,net_id_=0;
    uintptr_t world_=0,simulation_=0;
    uint32_t newest_tick_=0;
    antiaim::ActionGate gate_;
    struct Before {uintptr_t command=0,pawn=0;uint32_t tick=0;antiaim::Weapon weapon;};
    Before before_;
    Stats stats_;
    struct Replay {
        AntiAimRuntime* owner=nullptr;
        RecordOwner record;
        std::vector<Owner> roots;
        uintptr_t angles_source=0,angles_copy=0,navigation_source=0,navigation_copy=0;
        bool invalid=false;
    };
    static thread_local Replay* replay_;
    static thread_local unsigned prediction_depth_;
};
AntiAimApi make_unity_anti_aim_api(uintptr_t base);
}
