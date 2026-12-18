
// ================================================================================
// Все обновления тут:
// Бот: https://t.me/imguisource_bot
// Канал: https://t.me/ImGui_Source_FIXNEY (ImGui Source)
// Второй: https://t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#include "core/angle_snapshot.h"
#include "ui/nuar/third_bind.h"
#include "ui/nuar/model.h"
#include <cassert>
#include <cmath>
#include <cstdio>
namespace nuar { void build_model(Model&,Store&); }
int main() {
    third::AngleSnapshots channel;third::AngleConfig config;config.enabled=true;config.yaw=1;
    channel.ready(true);channel.configure(config);
    const third::AngleIdentity identity{0x1000,0x2000,0x3000,0x4000,0x0001010505010001,7};
    assert(channel.enter(identity.simulation,identity.epoch));assert(channel.publish(identity,{17,205}));channel.leave();
    auto owner=channel.latest();assert(owner&&owner->angles.pitch==17);
    const auto revision=channel.revision();channel.configure(config);assert(channel.latest()==owner&&channel.revision()==revision);
    config.offset=45;channel.configure(config);assert(!channel.latest()&&owner->angles.yaw==205);
    assert(channel.enter(identity.simulation,7));assert(channel.publish(identity,{17,205}));channel.leave();
    channel.invalidate();assert(channel.invalid()&&!channel.latest());
    channel.enter(identity.simulation,7);assert(!channel.publish(identity,{17,205}));channel.leave();
    channel.enter(identity.simulation,8);assert(!channel.invalid());assert(!channel.publish(identity,{17,205}));
    auto current=identity;current.epoch=8;assert(channel.publish(current,{17,205}));channel.leave();
    for(unsigned i=0;i<8;++i)assert(channel.enter(identity.simulation,8));
    assert(!channel.enter(0x9000,9)&&channel.depth()==8&&channel.current()==identity.simulation);
    channel.leave();assert(channel.depth()==8);for(unsigned i=0;i<8;++i)channel.leave();assert(channel.depth()==0);
    channel.leave();assert(channel.current()==0);
    channel.ready(false);assert(!channel.latest()&&owner->identity.net_id==identity.net_id);
    third::AngleFrame frame;frame.current={10,20};frame.base_yaw=30;frame.tick_seconds=.05f;frame.time_seconds=1.05;
    third::Angles pair;config={};config.enabled=true;config.pitch=1;config.yaw=1;frame.minimum_pitch=-80;frame.maximum_pitch=80;
    assert(third::snapshot_angles(config,frame,pair)&&pair.pitch==280&&pair.yaw==210);
    frame.pitch_allowed=false;assert(!third::snapshot_angles(config,frame,pair));config.pitch=0;assert(third::snapshot_angles(config,frame,pair));
    frame.tick_seconds=0;assert(!third::snapshot_angles(config,frame,pair));
    nuar::Model model;nuar::Store store;nuar::build_model(model,store);
    assert(!nuar::third_angles_from_store(store).enabled);
    store.find("msc.aa")->v[0]=1;store.find("msc.aa_pitch")->v[0]=5;store.find("msc.aa_pitch.angle")->v[0]=17;
    store.find("msc.aa_yaw.type")->v[0]=2;store.find("msc.aa_yaw.speed")->v[0]=90;
    assert(!nuar::third_angles_from_store(store).smooth);
    auto bound=nuar::third_angles_from_store(store);assert(!bound.smooth);assert(bound.enabled&&bound.pitch==5&&bound.yaw==3&&bound.custom_pitch==17&&bound.spin_speed==90);
    nuar::Model other_model;nuar::Store other;nuar::build_model(other_model,other);other.load(store.dump());
    assert(nuar::third_angles_from_store(other)==bound);other.reset();assert(!nuar::third_angles_from_store(other).enabled);
    store.find("msc.aa_yaw.interval")->v[0]=1e30f;assert(nuar::third_angles_from_store(store).interval_ms==500);
    store.find("msc.aa_yaw.interval")->v[0]=NAN;assert(nuar::third_angles_from_store(store).interval_ms==100);
    std::puts("angle snapshots: owner lifetime, revision, full identity, guards, 8-level nesting, modes and menu persistence passed");
}
