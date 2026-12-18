
// ================================================================================
// Exclusive release:
// TG Bot: t.me/imguisource_bot
// TG 1: t.me/ImGui_Source_FIXNEY (ImGui Source)
// TG 2: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#include "projection.h"

#include <algorithm>
#include <limits>

namespace esp {

bool project_point(const WorldToScreenFn& w2s, const Vec3& world, float screen_h, Vec3& out) {
    out = {};
    if (!w2s || !finite_f(screen_h) || screen_h <= 0.f || !finite_f(world.x) || !finite_f(world.y) || !finite_f(world.z)) return false;
    const float invalid = std::numeric_limits<float>::quiet_NaN();
    Vec3 projected{invalid,invalid,invalid};
    w2s(world, projected);
    projected.y = screen_h - projected.y;
    if (!finite_f(projected.x) || !finite_f(projected.y) || !finite_f(projected.z)) return false;
    out = projected;
    return true;
}

bool build_box3d(const WorldToScreenFn& w2s, const Vec3& feet, const Vec3& head, float screen_h, float depth_scale, Box3dCorners& out) {
    out = {};
    if (!w2s || !finite_f(screen_h) || screen_h <= 0.f || !finite_f(feet.x) || !finite_f(feet.y) || !finite_f(feet.z) || !finite_f(head.x) || !finite_f(head.y) || !finite_f(head.z)) return false;
    float h = std::fabs(head.y - feet.y);
    if (h <= 0.5f) {
        const float dx = head.x - feet.x, dy = head.y - feet.y, dz = head.z - feet.z;
        h = std::sqrt(dx * dx + dy * dy + dz * dz);
    }
    if (!(h >= 0.5f) || !finite_f(h)) return false;
    float k = std::clamp(depth_scale, 0.5f, 2.0f);
    if (!finite_f(depth_scale)) k = 1.0f;
    const float cx = (feet.x + head.x) * 0.5f, cz = (feet.z + head.z) * 0.5f;
    const float half_w = h * 0.24f, half_d = k * (h * 0.16f);
    const float y_lo = std::min(feet.y, head.y), y_hi = std::max(feet.y, head.y);
    const float bottom = y_lo + h * -0.04f, top = y_hi + h * 0.12f;
    const float xl = cx - half_w, xr = cx + half_w, zn = cz - half_d, zf = cz + half_d;
    const Vec3 c[8] = {{xl, bottom, zn}, {xr, bottom, zn}, {xr, bottom, zf}, {xl, bottom, zf},
                       {xl, top, zn},    {xr, top, zn},    {xr, top, zf},    {xl, top, zf}};
    Box3dCorners projected{};
    for (int i = 0; i < 8; ++i) {
        Vec3 s;
        if (!project_point(w2s, c[i], screen_h, s) || s.z <= 0.f) return false;
        projected.p[i] = {s.x, s.y};
    }
    out = projected;
    return true;
}

bool build_player_screen_record(const WorldToScreenFn& w2s, const Vec3& feet, const Vec3* head, bool want_box3d,
                                float screen_w, float screen_h, float scale_param, PlayerScreen& rec) {
    const float width_k = rec.width_k, depth_scale = rec.depth_scale;
    rec = {};
    rec.width_k = width_k;
    rec.depth_scale = depth_scale;
    if (!finite_f(screen_w) || screen_w <= 0.f || !finite_f(screen_h) || screen_h <= 0.f) return false;
    Vec3 f;
    if (!project_point(w2s, feet, screen_h, f)) return false;
    rec.feet = f;
    rec.height_px = 0;
    rec.head_ok = false;
    rec.box3d_ok = false;
    rec.rect_visible = false;
    rec.feet_ok = true;
    if (f.z > 0.0f) {  // payload: skipped when depth <= 0
        Vec3 t;
        if (project_point(w2s, {feet.x, feet.y + 1.7f, feet.z}, screen_h, t) && t.z > 0.0f) {
            const float h = std::fabs(rec.feet.y - t.y) * 1.16f;
            if (finite_f(h)) rec.height_px = h;
        }
    }
    if (head) {
        Vec3 hs;
        if (project_point(w2s, *head, screen_h, hs)) {
            rec.head = hs;
            rec.head_ok = true;
            rec.feet_ok = false;  // payload overwrites the flag byte with the "head valid" encoding
            if (want_box3d) rec.box3d_ok = build_box3d(w2s, feet, *head, screen_h, rec.depth_scale, rec.box3d);
            if (hs.z > 0.0f && finite_f(scale_param)) {
                const float v = (scale_param * 0.12f) / hs.z;
                if (finite_f(v) && v >= 0.0f) rec.head_scale = v;
            }
            if (hs.z > 0.0f && f.z > 0.0f) {
                const float lo = std::min(rec.head.y, rec.feet.y), hi = std::max(rec.head.y, rec.feet.y);
                const float span = hi - lo;
                if (span >= 4.0f && span <= screen_h * 1.5f) {
                    const float k = (finite_f(rec.width_k) && rec.width_k > 0.0f) ? rec.width_k : 1.0f;
                    const float top = lo + span * -0.12f, bottom = hi + span * 0.04f;
                    const float cx = (rec.head.x + rec.feet.x) * 0.5f, half = (bottom - top) * 0.24f * k;
                    const float left = cx-half, right = cx+half;
                    if (finite_f(left) && finite_f(right) && finite_f(top) && finite_f(bottom) && left < right) {
                        rec.rect_top = top; rec.rect_bottom = bottom;
                        rec.rect_left = left; rec.rect_right = right;
                        rec.rect_visible = !(left > screen_w || right < 0.0f) && bottom >= 0.0f && top <= screen_h;
                    }
                }
            }
        }
    }
    return true;
}

}  // namespace esp
