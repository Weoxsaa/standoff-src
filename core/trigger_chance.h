
// ================================================================================
// Бот с сурсами: @imguisource_bot
// Основной канал (ImGui Source): @ImGui_Source_FIXNEY
// Дополнительный канал (shit src 🧨): @il2cpp_src
// ================================================================================

#pragma once
// Hit-chance maths recovered from Nuar (pure functions, no game access).
//  - hit_random_state(): sub_2581C90 = Unity.Mathematics.Random.CreateFromIndex(tick).state
//    (WangHash(tick+62) with the constant 61 = qword_2C83EE0 ^ 0xFD53E0FA, then one Xorshift step; checked against the payload constant).
//  - chance_decision(): sub_2585C08. Passing rule is the point estimate hits*100 >= total*threshold; the Wilson 95% interval it also
//    stores (z = 1.95996398) is exposed for diagnostics only.
#include <cstdint>
namespace trigger {
uint32_t hit_random_state(uint32_t tick);
struct Wilson { double low = 0, high = 100; };
Wilson wilson_percent(uint32_t hits, uint32_t total);
enum class Chance : uint8_t { Pass = 1, Fail = 2, Skip = 0, Invalid = 5 };  // Skip: threshold 0 (no check), Invalid: bad input
// total must be in [4,64] and equal `expected_total`; hits <= total; threshold in [0,100] (finite).
Chance chance_decision(uint32_t hits, uint32_t total, uint32_t expected_total, float threshold);
// Rays per shot simulation: Nuar throws 64/bullets batches of `bullets` rays (bullets in 1..16). 0 = invalid.
uint32_t chance_total_rays(uint32_t bullets);
}
