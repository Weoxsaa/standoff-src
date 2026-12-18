
// ================================================================================
// Uploaded to @imguisource_bot
// Sub: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Sub: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#include "grenades.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace nade {

size_t nearest_point_progress(const esp::Vec3* pts, size_t n, const esp::Vec3& pos, size_t hint_idx,
                              float* out_t) {
    if (!pts || n < 2 || !esp::finite_f(pos.x) || !esp::finite_f(pos.y) || !esp::finite_f(pos.z)) {
        if (out_t) *out_t = 0.0f;
        return 0;
    }
    const size_t start = std::min(hint_idx, n - 2);
    size_t best_i = start;
    float best_t = 0.0f;
    float best_d2 = std::numeric_limits<float>::max();
    for (size_t i = start; i + 1 < n; ++i) {
        const esp::Vec3& a = pts[i];
        const esp::Vec3& b = pts[i + 1];
        const float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
        const float l2 = dx * dx + dy * dy + dz * dz;
        float t = 0.0f;
        if (l2 > 1e-6f) {
            t = ((pos.x - a.x) * dx + (pos.y - a.y) * dy + (pos.z - a.z) * dz) / l2;
            t = std::clamp(t, 0.0f, 1.0f);
        }
        const float px = a.x + dx * t - pos.x;
        const float py = a.y + dy * t - pos.y;
        const float pz = a.z + dz * t - pos.z;
        const float d2 = px * px + py * py + pz * pz;
        if (d2 < best_d2) {
            best_d2 = d2;
            best_i = i;
            best_t = t;
        }
    }
    if (out_t) *out_t = best_t;
    return best_i;
}

void build_circle_polygon(const esp::Vec3& center, float radius, int segments, std::vector<esp::Vec3>& out) {
    out.clear();
    if (!esp::finite_f(center.x) || !esp::finite_f(center.y) || !esp::finite_f(center.z) ||
        !esp::finite_f(radius) || radius <= 0.0f || segments < 3) {
        return;
    }
    const int n = std::min(segments, 96);
    out.reserve(size_t(n));
    constexpr float kTwoPi = 6.2831853071795864769f;
    for (int i = 0; i < n; ++i) {
        const float a = kTwoPi * float(i) / float(n);
        out.push_back({center.x + std::cos(a) * radius, center.y, center.z + std::sin(a) * radius});
    }
}

bool compute_offscreen_marker(const esp::Vec3& p, const esp::Vec2& screen_size,
                              float margin, esp::Vec2& out_pos, float& out_angle) {
    if (!esp::finite_f(p.x) || !esp::finite_f(p.y) || !esp::finite_f(p.z) ||
        !(screen_size.x > 0.0f) || !(screen_size.y > 0.0f)) {
        return false;
    }
    const bool on_screen = p.z > 0.0f && p.x >= 0.0f && p.x <= screen_size.x && p.y >= 0.0f && p.y <= screen_size.y;
    if (on_screen) return false;

    const float cx = screen_size.x * 0.5f;
    const float cy = screen_size.y * 0.5f;
    float vx = p.x - cx;
    float vy = p.y - cy;
    if (p.z <= 0.0f) {
        vx = -vx;
        vy = -vy;
    }
    const float len = std::hypot(vx, vy);
    if (!(len > 1e-4f)) {
        vx = 0.0f;
        vy = -1.0f;
    } else {
        vx /= len;
        vy /= len;
    }
    const float rx = std::max(cx - margin, 8.0f);
    const float ry = std::max(cy - margin, 8.0f);
    float scale = std::numeric_limits<float>::max();
    if (std::abs(vx) > 1e-4f) scale = std::min(scale, rx / std::abs(vx));
    if (std::abs(vy) > 1e-4f) scale = std::min(scale, ry / std::abs(vy));
    out_pos = {std::clamp(cx + vx * scale, margin, screen_size.x - margin),
               std::clamp(cy + vy * scale, margin, screen_size.y - margin)};
    out_angle = std::atan2(vy, vx);
    return true;
}

}  // namespace nade
