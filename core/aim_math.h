
// ================================================================================
// Original upload at: @imguisource_bot
// Channels: @ImGui_Source_FIXNEY (ImGui Source), @il2cpp_src (shit src 🧨)
// ================================================================================

// Native reconstruction of Nuar payload math for build 308.
// Provenance and the boundary of this component: docs/NUAR_AIM_RECOVERY.md.
#pragma once

#include <array>
#include <cstdint>
#include "projection.h"

namespace aim {

struct Angles {
    float pitch = 0;
    float yaw = 0;
};

// The six three-float rows read by payload RVA 0x2586934, in source order.
// The caller must supply the measured frame. This type does not infer a
// frame from a game object's address or from a world-space point.
struct SolveFrame {
    std::array<esp::Vec3, 6> rows{};
    esp::Vec3 reference_direction;
    Angles current;
    float minimum_pitch = 0;
    float maximum_pitch = 0;
};

enum class SolveResult { Solved = 0, Unreachable = 1, InvalidInput = 2 };

float normalize_degrees(float angle);                        // payload 0x255C698
float dot(const esp::Vec3& a, const esp::Vec3& b);            // payload 0x255C784
bool normalize_direction(esp::Vec3& direction);              // payload 0x255C7E4
SolveResult solve_angles(const SolveFrame& frame, const esp::Vec3& direction,
                         Angles& result);                   // payload 0x2586934

// The basic exp(-50 / smoothness * dt) branch of 0x256BD00.
// Inertia, randomness and the upstream weapon-specific multiplier are separate.
float smoothing_gain(float smoothness, float delta_seconds);

// Byte stored by 0x255FBE0 at result+0x184. 0x256BD00 calls 0x256E58C
// only when this byte is 2. The source word is the dword at
// profile_table + index*0x180 + 0x2C, also copied to result+4.
// The qword at payload RVA 0x2C82388 has no relocation.
uint8_t config_steering_byte(uint32_t source_word);

// Payload 0x256E480. The tick multiplies smoothness by this result, then
// clamps it to 1..20. mode is the dword at profile slot + 0x90
// (schema randomness, offset 144). Values below 1 return 1. Value 1 uses
// amplitude 0.15; every other value uses 0.35. mode itself is not mixed
// into the hash. seed_a is the low half of x1, seed_b is x2, slot_word is
// w3, salt is x4 and mix is w5. The tick passes mix = 2. salt is the xor of
// the qwords at 0x2C832D0 and 0x2C832B8; both are zero in the file and have
// no relocation, so this function is not called from the controller.
float smoothness_random_scale(int32_t mode, uint32_t seed_a, uint64_t seed_b,
                              uint32_t slot_word, uint64_t salt, uint32_t mix);

// Payload 0x256E58C. The ARM64 body returns a boolean in w0 and writes two
// floats. The saved decompilation incorrectly declares a float return type.
bool assisted_manual_delta(const Angles& manual_delta, const Angles& target_delta,
                           float gain, Angles& result);

// Recovered state layout and dynamics from payload 0x256E710.
struct InertialState {
    uint64_t target = 0;
    Angles velocity;
    Angles overshoot;
    float overshoot_seconds = 0;
    uint8_t initialized = 0, overshooting = 0;
    uint8_t reserved[2]{};
};
bool inertial_delta(InertialState& state, uint64_t target, Angles error,
                    float delta_seconds, float smoothness, float inertia_percent,
                    float overshoot_percent, float fov_degrees, Angles& result);

}  // namespace aim
