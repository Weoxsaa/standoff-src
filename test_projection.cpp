
// ================================================================================
// Эксклюзив от @imguisource_bot
// Канал: @ImGui_Source_FIXNEY (ImGui Source)
// Резерв: @il2cpp_src (shit src 🧨)
// ================================================================================

// Host test (macOS clang): a pinhole camera stands in for Camera.WorldToScreenPoint.
#include <cassert>
#include <cstdio>
#include "../src/core/projection.h"
using namespace esp;
int main() {
    const float W = 1920, H = 1080, fov_y = 60.0f * 3.14159265f / 180.0f;
    const float fy = (H * 0.5f) / std::tan(fov_y * 0.5f);
    // camera at origin looking down +Z; Unity screen space: origin bottom-left.
    WorldToScreenFn cam = [&](const Vec3& p, Vec3& o) { o = {W * 0.5f + fy * p.x / p.z, H * 0.5f + fy * p.y / p.z, p.z}; };
    Vec3 out;
    assert(project_point(cam, {0, 0, 10}, H, out));
    assert(std::fabs(out.x - 960) < 1e-3f && std::fabs(out.y - 540) < 1e-3f && out.z == 10.0f);
    assert(project_point(cam, {0, 1, 10}, H, out) && out.y < 540);  // above centre -> smaller y after the flip
    PlayerScreen r;
    Vec3 feet{2, -1.0f, 12}, head{2, 0.6f, 12};
    assert(build_player_screen_record(cam, feet, &head, true, W, H, 1.0f, r));
    assert(r.head_ok && r.box3d_ok && r.rect_visible);
    assert(r.rect_right > r.rect_left && r.rect_bottom > r.rect_top);
    const float h = r.feet.y - r.head.y;
    assert(h > 0);
    // rect rules: top = head - 0.12*span, bottom = feet + 0.04*span, half width = 0.24 * (bottom-top)
    assert(std::fabs(r.rect_top - (r.head.y - 0.12f * h)) < 1e-3f);
    assert(std::fabs(r.rect_bottom - (r.feet.y + 0.04f * h)) < 1e-3f);
    const float cx = (r.rect_left + r.rect_right) * 0.5f;
    assert(std::fabs(cx - (r.head.x + r.feet.x) * 0.5f) < 1e-3f);
    assert(std::fabs((r.rect_right - r.rect_left) - 0.48f * (r.rect_bottom - r.rect_top)) < 1e-3f);
    assert(r.height_px > 0);
    // behind the camera -> no rect and no 3D box
    PlayerScreen b; Vec3 bf{0, -1, -5}, bh{0, 0.6f, -5};
    assert(build_player_screen_record(cam, bf, &bh, true, W, H, 1.0f, b) && !b.box3d_ok && !b.rect_visible);
    // non-finite input rejected
    assert(!build_player_screen_record(cam, {NAN, 0, 5}, nullptr, false, W, H, 1.0f, b));
    // Reused records cannot retain geometry from a previous successful projection.
    assert(!build_player_screen_record(cam, {NAN,0,5}, &head, true, W,H,1.f,r));
    assert(!r.head_ok && !r.feet_ok && !r.box3d_ok && !r.rect_visible && r.head_scale == 0.f);
    assert(!project_point({}, feet, H, out));
    assert(!project_point([](const Vec3&,Vec3&) {}, feet, H, out));
    assert(!project_point(cam, feet, NAN, out));
    assert(!build_player_screen_record(cam,feet,&head,true,0,H,1.f,r));
    assert(build_player_screen_record(cam,feet,&head,true,W,H,1.f,r));
    Box3dCorners corners = r.box3d;
    int count=0;
    WorldToScreenFn interrupted = [&](const Vec3& p, Vec3& q) { cam(p,q); if (++count == 4) q.z = -1; };
    assert(!build_box3d(interrupted,feet,head,H,1.f,corners));
    for (const auto& v : corners.p) assert(v.x == 0.f && v.y == 0.f);
    std::puts("projection tests passed (record reuse, invalid source, transactional corners)");
}
