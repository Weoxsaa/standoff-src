
// ================================================================================
// [TG] @imguisource_bot -> @ImGui_Source_FIXNEY (ImGui Source) -> @il2cpp_src (shit src 🧨)
// ================================================================================

#include "aim_math.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

namespace aim {
namespace {

constexpr float kDegreesPerRadian = 57.296f;  // literal used by the payload

bool finite(const esp::Vec3& value) {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

bool finite(const Angles& value) {
    return std::isfinite(value.pitch) && std::isfinite(value.yaw);
}

}  // namespace

float normalize_degrees(float angle) {
    float wrapped = std::fmod(angle + 180.0f, 360.0f);
    if (wrapped < 0.0f) wrapped += 360.0f;
    return wrapped - 180.0f;
}

float dot(const esp::Vec3& a, const esp::Vec3& b) {
    // The binary multiplies Y first, then uses FMADD for X and Z.
    return std::fma(a.z, b.z, std::fma(a.x, b.x, a.y * b.y));
}

bool normalize_direction(esp::Vec3& direction) {
    if (!finite(direction)) return false;
    const float squared = (direction.x * direction.x + direction.y * direction.y)
                        + direction.z * direction.z;
    if (!std::isfinite(squared) || squared <= 0.000001f) return false;
    const float inverse = 1.0f / std::sqrt(squared);
    direction = {direction.x * inverse, direction.y * inverse, direction.z * inverse};
    return true;
}

SolveResult solve_angles(const SolveFrame& frame, const esp::Vec3& direction, Angles& result) {
    if (!finite(direction) || !finite(frame.reference_direction) || !finite(frame.current)
        || !std::isfinite(frame.minimum_pitch) || !std::isfinite(frame.maximum_pitch)
        || frame.minimum_pitch > frame.maximum_pitch) return SolveResult::InvalidInput;
    for (const auto& row : frame.rows) if (!finite(row)) return SolveResult::InvalidInput;

    const float source_x = dot(frame.rows[0], direction);
    const float source_y = dot(frame.rows[1], direction);
    const float source_z = dot(frame.rows[2], direction);
    const float reference_x = dot(frame.rows[3], frame.reference_direction);
    const float reference_y = dot(frame.rows[4], frame.reference_direction);
    const float reference_z = dot(frame.rows[5], frame.reference_direction);
    const float radius = std::hypot(source_y, source_z);
    if (!finite(esp::Vec3{source_x, source_y, source_z})
        || !finite(esp::Vec3{reference_x, reference_y, reference_z})
        || !std::isfinite(radius)) return SolveResult::InvalidInput;

    float sine = 0.0f;
    if (radius > 0.000001f) {
        sine = -reference_y / radius;
        if (!std::isfinite(sine)) return SolveResult::InvalidInput;
    } else if (std::fabs(reference_y) > 0.000001f) {
        return SolveResult::Unreachable;
    }
    if (std::fabs(sine) > 1.0f) return SolveResult::Unreachable;

    const float arc = std::asin(std::clamp(sine, -1.0f, 1.0f)) * kDegreesPerRadian;
    const float phase = std::atan2(source_y, source_z) * kDegreesPerRadian;
    const std::array<float, 2> pitches = radius > 0.000001f
        ? std::array<float, 2>{arc + phase, phase + 180.0f - arc}
        : std::array<float, 2>{frame.current.pitch, frame.current.pitch};

    bool found = false;
    float best_score = 0.0f;
    Angles best;
    for (float pitch : pitches) {
        pitch = normalize_degrees(pitch);
        if (pitch < frame.minimum_pitch - 0.0001f || pitch > frame.maximum_pitch + 0.0001f) continue;
        pitch = std::clamp(pitch, frame.minimum_pitch, frame.maximum_pitch);
        const float radians = pitch / kDegreesPerRadian;
        const float rotated_z = source_z * std::cos(radians) + source_y * std::sin(radians);
        const float yaw = normalize_degrees((std::atan2(reference_x, reference_z)
                                           - std::atan2(source_x, rotated_z)) * kDegreesPerRadian);
        const float pitch_delta = pitch - frame.current.pitch;
        const float yaw_delta = normalize_degrees(yaw - frame.current.yaw);
        const float score = yaw_delta * yaw_delta + pitch_delta * pitch_delta;
        if (!std::isfinite(score)) return SolveResult::InvalidInput;
        // The payload keeps the first solution when the scores tie.
        if (!found || score < best_score) {
            found = true;
            best_score = score;
            best = {pitch, yaw};
        }
    }
    if (!found) return SolveResult::Unreachable;
    result = best;
    return SolveResult::Solved;
}

uint8_t config_steering_byte(uint32_t source_word) {
    constexpr uint32_t kLow = 0xD86F5C41u;
    const uint32_t equals_one = kLow ^ 0xD86F5C40u;
    const uint32_t when_two = kLow ^ 0x43u;
    if (source_word == 2) return static_cast<uint8_t>(when_two);
    return source_word == equals_one ? 1u : 0u;
}

float smoothness_random_scale(int32_t mode, uint32_t seed_a, uint64_t seed_b,
                              uint32_t slot_word, uint64_t salt, uint32_t mix) {
    constexpr uint32_t kCutoff = 0xE41301ABu ^ 0xE41301AAu;
    if (mode < static_cast<int32_t>(kCutoff)) return 1.0f;
    constexpr uint64_t kSlotShift = (0xA8AADE90E41301ABull ^ 0xA8AADE90E41301BAull) & 63ull;
    uint64_t mixed = (static_cast<uint64_t>(seed_a) << 32) ^ seed_b;
    mixed ^= salt;
    mixed ^= static_cast<uint64_t>(slot_word) << kSlotShift;
    mixed ^= static_cast<uint64_t>(mix) * 0x9E3779B97F4A7C15ull;
    mixed ^= mixed >> 30;
    mixed *= 0xBF58476D1CE4E5B9ull;
    mixed ^= mixed >> 27;
    mixed *= 0x94D049BB133111EBull;
    const float unit = static_cast<float>(mixed >> 40) / std::bit_cast<float>(0x4B7FFFFFu);
    const float signed_unit = std::fma(unit, 2.0f, -1.0f);
    const float amplitude = std::bit_cast<float>(mode == 1 ? 0x3E19999Au : 0x3EB33333u);
    return std::fma(signed_unit, amplitude, 1.0f);
}

float smoothing_gain(float smoothness, float delta_seconds) {
    if (!std::isfinite(smoothness)) return NAN;
    smoothness = std::clamp(smoothness, 1.0f, 20.0f);
    if (!std::isfinite(delta_seconds) || delta_seconds <= 0.0f || delta_seconds > 0.25f)
        delta_seconds = 0.016667f;
    if (smoothness <= 1.0f) return 1.0f;
    return std::clamp(1.0f - std::exp((-50.0f / smoothness) * delta_seconds), 0.0f, 1.0f);
}

bool assisted_manual_delta(const Angles& manual, const Angles& target, float gain, Angles& result) {
    result = {};
    const float magnitude = std::hypot(target.pitch, target.yaw);
    if (!finite(manual) || !std::isfinite(magnitude) || !std::isfinite(gain)
        || magnitude <= 0.0001f) return false;
    float projected = std::fma(manual.pitch, target.pitch, manual.yaw * target.yaw) / magnitude;
    if (!std::isfinite(projected) || projected <= 0.0001f) return false;
    projected = std::min(projected, std::clamp(gain, 0.0f, 1.0f) * magnitude);
    const float scale = projected / magnitude;
    result = {target.pitch * scale, target.yaw * scale};
    return projected > 0.0001f;
}

bool inertial_delta(InertialState& state, uint64_t target, Angles error,
                    float dt, float smoothness, float inertia_percent,
                    float overshoot_percent, float fov, Angles& result) {
    result = {};
    if (!target || !finite(error) || !std::isfinite(dt) || dt <= 0 || dt > 0.25f
        || !std::isfinite(smoothness) || smoothness < 1 || smoothness > 20
        || !std::isfinite(inertia_percent) || !std::isfinite(overshoot_percent) || !std::isfinite(fov)
        || std::fabs(error.pitch) > 360 || std::fabs(error.yaw) > 360) {
        state = {}; return false;
    }
    const float inertia = std::clamp(inertia_percent, 0.0f, 100.0f)/100.0f;
    const float overshoot = std::clamp(overshoot_percent, 0.0f, 100.0f)/100.0f;
    if (state.initialized != 1 || state.target != target) {
        state = {};
        state.target = target;
        state.initialized = 1;
        const float magnitude = std::hypot(error.pitch, error.yaw);
        if (magnitude >= 2 && magnitude <= 30 && overshoot > 0) {
            const float length = std::min(overshoot*(magnitude*0.16f), std::clamp(fov*0.2f, 0.1f, 1.0f));
            state.overshoot = {(error.pitch/magnitude)*length, (error.yaw/magnitude)*length};
            state.overshooting = 1;
        }
    }
    dt = std::min(dt, 0.05f);
    Angles offset;
    if (state.overshooting) {
        state.overshoot_seconds += dt;
        const float lifetime = std::clamp((smoothness*0.65f)/6.0f, 0.65f, 2.5f);
        const float progress = state.overshoot.yaw*(error.yaw+state.overshoot.yaw)
                             +(error.pitch+state.overshoot.pitch)*state.overshoot.pitch;
        if (state.overshoot_seconds >= lifetime || progress <= 0) state.overshooting = 0;
        else offset = state.overshoot;
    }
    error.pitch += offset.pitch;
    error.yaw += offset.yaw;
    const float rate = 50.0f/smoothness;
    const float time_constant = inertia*0.145f+0.015f;
    const float max_speed = std::exp(inertia*-0.8f)*720.0f;
    const float acceleration = std::exp(inertia*-2.0f)*8000.0f;
    const int steps = std::max(1, int(std::ceil(dt*120.0f)));
    const float step = dt/float(steps);
    const float decay = std::exp(-step/time_constant);
    auto axis = [&](float& remaining, float& velocity, float& accumulated) {
        float consumed = remaining;
        float next_velocity = 0;
        const float distance = std::fabs(remaining);
        if (distance > 0.0001f) {
            const float speed = std::min(std::sqrt((acceleration+acceleration)*distance), std::min(rate*distance, max_speed));
            const float desired_velocity = std::copysign(speed, remaining);
            const float change = (desired_velocity+(velocity-desired_velocity)*decay)-velocity;
            next_velocity = velocity+std::clamp(change, -(acceleration*step), acceleration*step);
            consumed = (step*0.5f)*(velocity+next_velocity);
            if (remaining*consumed > 0 && std::fabs(consumed) >= distance) {
                next_velocity = 0;
                consumed = remaining;
            }
        }
        accumulated += consumed;
        remaining -= consumed;
        velocity = next_velocity;
    };
    for (int i = 0; i < steps; ++i) {
        axis(error.pitch, state.velocity.pitch, result.pitch);
        axis(error.yaw, state.velocity.yaw, result.yaw);
    }
    if (!finite(result) || !finite(state.velocity)) { state = {}; result = {}; return false; }
    return true;
}

}  // namespace aim
