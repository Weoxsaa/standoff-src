
// ================================================================================
// [METADATA]
// BOT=https://t.me/imguisource_bot
// MAIN_CHANNEL=https://t.me/ImGui_Source_FIXNEY
// EXTRA_CHANNEL=https://t.me/il2cpp_src
// ================================================================================

#include "core/aim_math.h"

#include <bit>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>

namespace {
bool near(float a, float b, float tolerance = 0.001f) { return std::fabs(a - b) <= tolerance; }
}

int main() {
    using namespace aim;
    assert(normalize_degrees(180) == -180);
    assert(normalize_degrees(-180) == -180);
    assert(normalize_degrees(540) == -180);
    assert(normalize_degrees(-541) == 179);
    assert(std::isnan(normalize_degrees(INFINITY)));
    assert(dot({1, 2, 3}, {4, 5, 6}) == 32);
    esp::Vec3 direction{0, 3, 4};
    assert(normalize_direction(direction) && near(direction.y, 0.6f) && near(direction.z, 0.8f));
    direction = {1e-5f, 0, 0};
    assert(!normalize_direction(direction) && direction.x == 1e-5f);
    direction = {std::numeric_limits<float>::max(), 0, 0};
    assert(!normalize_direction(direction));
    direction = {NAN, 1, 0};
    assert(!normalize_direction(direction));

    SolveFrame frame;
    frame.rows = {{{1,0,0}, {0,1,0}, {0,0,1}, {1,0,0}, {0,1,0}, {0,0,1}}};
    frame.reference_direction = {0, 0, 1};
    frame.minimum_pitch = -180;
    frame.maximum_pitch = 180;
    Angles output{17, 23};
    assert(solve_angles(frame, {0, 0, 1}, output) == SolveResult::Solved);
    assert(near(output.pitch, 0) && near(output.yaw, 0));
    frame.reference_direction = {1, 0, 1};
    assert(solve_angles(frame, {0, 0, 1}, output) == SolveResult::Solved);
    assert(near(output.yaw, 45, 0.002f));
    frame.reference_direction = {0, 0, 1};
    frame.current = {-170, -179};
    assert(solve_angles(frame, {0, 0, 1}, output) == SolveResult::Solved);
    assert(near(std::fabs(output.pitch), 180) && near(std::fabs(output.yaw), 180, 0.002f));
    frame.current = {};
    frame.minimum_pitch = 10;
    frame.maximum_pitch = 20;
    output = {17, 23};
    assert(solve_angles(frame, {0,0,1}, output) == SolveResult::Unreachable);
    assert(output.pitch == 17 && output.yaw == 23);
    frame.minimum_pitch = -90;
    frame.maximum_pitch = 90;
    frame.reference_direction = {0, 1, 0};
    assert(solve_angles(frame, {1,0,0}, output) == SolveResult::Unreachable);
    frame.reference_direction = {0, 2, 0};
    assert(solve_angles(frame, {0,0,1}, output) == SolveResult::Unreachable);
    frame.reference_direction = {0, 0, 1};
    assert(solve_angles(frame, {NAN,0,1}, output) == SolveResult::InvalidInput);
    frame.rows[1].y = INFINITY;
    assert(solve_angles(frame, {0,0,1}, output) == SolveResult::InvalidInput);

    assert(config_steering_byte(2) == 2);
    assert(config_steering_byte(1) == 1);
    assert(config_steering_byte(0) == 0);
    assert(config_steering_byte(3) == 0);
    const uint32_t seed_a = 0x12345678u;
    const uint64_t seed_b = 0x9ABCDEF012345678ull;
    const uint32_t slot_word = 0x42u;
    const uint64_t salt = 0x1111111111111111ull;
    assert(smoothness_random_scale(0, seed_a, seed_b, slot_word, salt, 2) == 1.0f);
    assert(smoothness_random_scale(-1, seed_a, seed_b, slot_word, salt, 2) == 1.0f);
    const float low = smoothness_random_scale(1, seed_a, seed_b, slot_word, salt, 2);
    const float high = smoothness_random_scale(2, seed_a, seed_b, slot_word, salt, 2);
    assert(std::bit_cast<uint32_t>(low) == 0x3F7C5E36u);
    assert(std::bit_cast<uint32_t>(high) == 0x3F77867Eu);
    assert(smoothness_random_scale(50, seed_a, seed_b, slot_word, salt, 2) == high);
    assert(smoothness_random_scale(2, seed_a, seed_b, slot_word, salt ^ 1ull, 2) != high);
    const float one_frame = smoothing_gain(6, 1.0f / 60.0f);
    const float two_frames = smoothing_gain(6, 1.0f / 30.0f);
    assert(near(1.0f - two_frames, (1.0f - one_frame) * (1.0f - one_frame), 1e-6f));
    assert(smoothing_gain(1, 0.1f) == 1);
    assert(smoothing_gain(6, NAN) == smoothing_gain(6, 0.016667f));
    assert(smoothing_gain(6, 0.5f) == smoothing_gain(6, 0.016667f));
    assert(std::isnan(smoothing_gain(NAN, 0.01f)));
    assert(assisted_manual_delta({3,4}, {6,8}, 1, output));
    assert(near(output.pitch, 3) && near(output.yaw, 4));
    assert(assisted_manual_delta({30,40}, {6,8}, 0.25f, output));
    assert(near(output.pitch, 1.5f) && near(output.yaw, 2));
    assert(!assisted_manual_delta({-3,-4}, {6,8}, 1, output));
    assert(output.pitch == 0 && output.yaw == 0);
    assert(!assisted_manual_delta({3,4}, {6,8}, 0, output));
    assert(!assisted_manual_delta({3,4}, {0,0}, 1, output));
    assert(!assisted_manual_delta({NAN,4}, {6,8}, 1, output));
    std::puts("aim math tests passed (solver branches, invalid inputs, time scaling and boolean ABI)");
}
