
// ================================================================================
// Telegram:
// - Bot: https://t.me/imguisource_bot
// - ImGui Source: https://t.me/ImGui_Source_FIXNEY
// - shit src 🧨: https://t.me/il2cpp_src
// ================================================================================

#pragma once
#include <array>
#include <cstdint>
#include "angle_snapshot.h"
namespace antiaim {
struct Movement {float x=0,y=0;};
bool rotate(Movement,float old_yaw,float new_yaw,Movement&);
// xws payload, excluding padding: tick/delta, nullable view, movement,
// action bytes and nullable full NetObjectId. Shared by aliases and resends.
struct Payload {
    std::array<uint8_t,8> clock{};
    uint8_t has_view=0;
    third::Angles view;
    Movement move;
    std::array<uint8_t,15> actions{};
    uint8_t has_target=0;
    std::array<uint8_t,8> target{};
    bool operator==(const Payload&) const;
};
bool actions_allow(const Payload&);
struct Weapon {uint8_t category=0,state=255;bool valid=false;};
// Original 25190A0 keeps one state per epoch/full player ID.
class ActionGate {
public:
    bool accept(bool actions,Weapon before,Weapon after);
    void reset(){state_=0;}
private:uint8_t state_=0;
};
class PoseLimiter {
public:
    bool update(const third::AngleIdentity&,uint32_t tick,third::Angles current,third::Angles goal,
                float step,const third::AngleConfig&,third::Angles&);
    void reset(){valid_=false;}
private:
    third::AngleIdentity id_;
    third::Angles previous_;
    uint32_t tick_=0;
    bool valid_=false;
};

}
