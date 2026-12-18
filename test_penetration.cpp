
// ================================================================================
// Shared via @imguisource_bot
// Follow ImGui Source: https://t.me/ImGui_Source_FIXNEY
// Follow shit src 🧨: https://t.me/il2cpp_src
// ================================================================================

#include "core/penetration.h"
#include "core/trigger_damage.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {
bool near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) <= eps; }
}

int main() {
    // 1. Direct unobstructed point-to-point trace -> reached, falloff = 1.0, 0 walls.
    {
        pen::TraceResult res{};
        bool called = false;
        auto cast = [&](pen::CastSample& s) {
            assert(!called);
            called = true;
            s.stage = 0;
            s.was_hit = false;
            return true;
        };
        auto eval = [](int32_t, float) -> float { assert(false); return 0.0f; };
        assert(pen::trace_to_point({0, 0, 0}, {0, 0, 1}, 25.0f, 100.0f, 200.0f, cast, eval, res));
        assert(res.reached && near(res.falloff, 1.0f) && near(res.remaining_power, 200.0f) && res.walls_crossed == 0);
    }

    // 2. Single thick wall (Stage 0 -> Stage 1 -> Stage 2) reduces power and scales damage.
    {
        std::vector<pen::CastSample> seq = {
            // Wall entry at z = 10, surface type 5 (not thin)
            {5, {0, 0, 10}, 10.0f, 999, true, 0, 0.0f},
            // PostCast
            {5, {0, 0, 10}, 10.0f, 999, true, 1, 0.0f},
            // ReverseCast with thickness 0.4m -> cost 80
            {5, {0, 0, 10.4f}, 10.4f, 999, true, 2, 0.4f},
            // Next InitialCast hits behind target at z = 40 (> 25 + 0.05) -> reached!
            {5, {0, 0, 40}, 40.0f, 1000, true, 0, 0.0f},
        };
        size_t idx = 0;
        pen::TraceResult res{};
        auto cast = [&](pen::CastSample& s) { s = seq[idx++]; return true; };
        auto eval = [](int32_t surf, float thick) {
            assert(surf == 5 && near(thick, 0.4f));
            return 80.0f;
        };
        assert(pen::trace_to_point({0, 0, 0}, {0, 0, 1}, 25.0f, 100.0f, 200.0f, cast, eval, res));
        assert(res.reached && res.walls_crossed == 1 && near(res.remaining_power, 120.0f) && near(res.falloff, 0.6f));

        // Verify trigger::damage_for_hit scales linearly with falloff (0.6).
        trigger::WeaponDamageParams w{100, 40, 50, 30, 200, 80};
        int32_t direct_dmg = 0, wall_dmg = 0;
        assert(trigger::damage_for_hit(w, 9, 0, false, 1.0f, direct_dmg, 1.0f));
        assert(trigger::damage_for_hit(w, 9, 0, false, 1.0f, wall_dmg, res.falloff));
        assert(direct_dmg == 100 && wall_dmg == 60);
    }

    // 3. Thin surface (bitmask 0x200F: types 0,1,2,3,13) evaluates at thickness 0 immediately without Stage 1/2.
    {
        for (int32_t thin_type : {0, 1, 2, 3, 13}) {
            assert(pen::is_thin_surface(thin_type));
        }
        assert(!pen::is_thin_surface(4) && !pen::is_thin_surface(12) && !pen::is_thin_surface(14));

        std::vector<pen::CastSample> seq = {
            {13, {0, 0, 5}, 5.0f, 500, true, 0, 0.0f},
            {0, {0, 0, 0}, 0.0f, 0, false, 0, 0.0f},
        };
        size_t idx = 0;
        pen::TraceResult res{};
        auto cast = [&](pen::CastSample& s) { s = seq[idx++]; return true; };
        auto eval = [](int32_t surf, float thick) {
            assert(surf == 13 && thick == 0.0f);
            return 25.0f;
        };
        assert(pen::trace_to_point({0, 0, 0}, {0, 0, 1}, 15.0f, 100.0f, 100.0f, cast, eval, res));
        assert(res.reached && res.walls_crossed == 1 && near(res.falloff, 0.75f));
    }

    // 4. Unpenetrable wall (cost >= power) stops bullet cleanly (reached = false).
    {
        std::vector<pen::CastSample> seq = {
            {6, {0, 0, 8}, 8.0f, 800, true, 0, 0.0f},
            {6, {0, 0, 8}, 8.0f, 800, true, 1, 0.0f},
            {6, {0, 0, 9}, 9.0f, 800, true, 2, 1.0f},
        };
        size_t idx = 0;
        pen::TraceResult res{};
        auto cast = [&](pen::CastSample& s) { s = seq[idx++]; return true; };
        auto eval = [](int32_t, float) { return 250.0f; };
        assert(pen::trace_to_point({0, 0, 0}, {0, 0, 1}, 20.0f, 100.0f, 200.0f, cast, eval, res));
        assert(!res.reached && res.walls_crossed == 1 && res.falloff == 0.0f);
    }

    // 5. Triggerbot ray walk (trace_ray_for_target, mask 81936): wall -> thin surface -> enemy hitbox!
    {
        std::vector<pen::CastSample> seq = {
            {4, {0, 0, 5}, 5.0f, 100, true, 0, 0.0f},     // thick wall
            {4, {0, 0, 5}, 5.0f, 100, true, 1, 0.0f},     // post
            {4, {0, 0, 5.2f}, 5.2f, 100, true, 2, 0.2f},  // reverse (cost 50 -> power 150)
            {2, {0, 0, 9}, 9.0f, 101, true, 0, 0.0f},     // thin wood (cost 50 -> power 100)
            {0, {0, 0, 14}, 14.0f, 777, true, 0, 0.0f},   // enemy head collider 777
        };
        size_t idx = 0;
        pen::TraceResult res{};
        auto cast = [&](pen::CastSample& s) { s = seq[idx++]; return true; };
        auto classify = [](int32_t col, int32_t) {
            return col == 777 ? pen::HitKind::Target : pen::HitKind::Wall;
        };
        auto eval = [](int32_t, float) { return 50.0f; };
        assert(pen::trace_ray_for_target({0, 0, 0}, {0, 0, 1}, 100.0f, 200.0f, cast, classify, eval, res));
        assert(res.reached && res.hit_collider == 777 && res.walls_crossed == 2
            && near(res.hit_distance, 14.0f) && near(res.falloff, 0.5f));
    }

    // 6. Malformed stage sequence (Stage 2 without Stage 1) or negative/NaN cost is rejected cleanly.
    {
        pen::TraceResult res{};
        auto bad_stage = [](pen::CastSample& s) { s.stage = 2; s.thickness = 0.1f; return true; };
        auto eval = [](int32_t, float) { return 10.0f; };
        assert(!pen::trace_to_point({0, 0, 0}, {0, 0, 1}, 10.0f, 100.0f, 200.0f, bad_stage, eval, res));
    }

    // 7. Max 6 surfaces cap blocks 7th wall even with infinite power.
    {
        size_t idx = 0;
        pen::TraceResult res{};
        auto cast = [&](pen::CastSample& s) {
            s = {0, {0, 0, float(idx + 1)}, float(idx + 1), int32_t(10 + idx), true, 0, 0.0f};
            ++idx;
            return true;
        };
        auto eval = [](int32_t, float) { return 1.0f; };
        assert(pen::trace_to_point({0, 0, 0}, {0, 0, 1}, 20.0f, 100.0f, 1000.0f, cast, eval, res));
        assert(!res.reached);
    }

    // 8. Crosshair wallbang probe (probe_first_wall, sub_25FA530 a3==0): none, thin, thick penetrable, thick blocked.
    {
        pen::WallbangProbe wb{};
        auto no_hit = [](pen::CastSample& s) { s = {}; s.stage = 0; s.was_hit = false; return true; };
        auto eval = [](int32_t, float thick) { return thick == 0.0f ? 40.0f : 120.0f; };
        assert(pen::probe_first_wall({0, 0, 0}, {0, 0, 1}, 100.0f, 200.0f, no_hit, eval, wb));
        assert(wb.status == pen::WallbangStatus::None);

        auto thin_hit = [](pen::CastSample& s) { s = {13, {0, 0, 6}, 6.0f, 1, true, 0, 0.0f}; return true; };
        assert(pen::probe_first_wall({0, 0, 0}, {0, 0, 1}, 100.0f, 200.0f, thin_hit, eval, wb));
        assert(wb.status == pen::WallbangStatus::Penetrable && near(wb.falloff, 0.8f));

        std::vector<pen::CastSample> thick_seq = {
            {5, {0, 0, 10}, 10.0f, 9, true, 0, 0.0f},
            {5, {0, 0, 10}, 10.0f, 9, true, 1, 0.0f},
            {5, {0, 0, 10.5f}, 10.5f, 9, true, 2, 0.5f},
        };
        size_t i = 0;
        assert(pen::probe_first_wall({0, 0, 0}, {0, 0, 1}, 100.0f, 200.0f, [&](pen::CastSample& s) { s = thick_seq[i++]; return true; }, eval, wb));
        assert(wb.status == pen::WallbangStatus::Penetrable && near(wb.falloff, 0.4f) && near(wb.thickness, 0.5f));

        i = 0;
        assert(pen::probe_first_wall({0, 0, 0}, {0, 0, 1}, 100.0f, 100.0f, [&](pen::CastSample& s) { s = thick_seq[i++]; return true; }, eval, wb));
        assert(wb.status == pen::WallbangStatus::Blocked && wb.falloff == 0.0f);
    }

    puts("penetration: direct, thick wall, thin surface, blocked, trigger ray walk, malformed sequence, cap and wallbang probe passed");
    return 0;
}
