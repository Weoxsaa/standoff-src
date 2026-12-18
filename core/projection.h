
// ================================================================================
// Source Distribution:
//   Bot:     https://t.me/imguisource_bot
//   Primary: https://t.me/ImGui_Source_FIXNEY (ImGui Source)
//   Second:  https://t.me/il2cpp_src (shit src 🧨)
// ================================================================================

// Screen projection and per-player screen geometry, restored from Nuar 1.1.0 build 308
// (payload RVAs 0x26FF200 project_point, 0x26FFC24 build_player_screen_record, 0x26FF3E4 build_box3d).
// Coordinate convention: world is Unity (Y up, metres); screen is pixels with origin at the TOP-left
// (Unity's WorldToScreenPoint returns bottom-left, so Y is flipped with the screen height). z is the depth in front of the camera.
#pragma once
#include <cmath>
#include <cstdint>
#include <functional>

namespace esp {

struct Vec2 { float x = 0, y = 0; };
struct Vec3 { float x = 0, y = 0, z = 0; };

// Camera.WorldToScreenPoint with the "mono eye": returns the point in Unity screen space (origin bottom-left, z = depth).
// The game-side implementation lives in game/unity_api.cpp; tests inject a pinhole camera.
using WorldToScreenFn = std::function<void(const Vec3& world, Vec3& out)>;

// A finite check that mirrors the payload: |v| must not exceed FLT_MAX (rejects NaN and +-inf).
inline bool finite_f(float v) { return std::isfinite(v); }

// 0x26FF200. Projects one point; writes (x, screenH - y, z). Returns false if any component is not finite.
bool project_point(const WorldToScreenFn& w2s, const Vec3& world, float screen_h, Vec3& out);

struct Box3dCorners {
    // 0..3 = bottom face (-x,-z), (+x,-z), (+x,+z), (-x,+z); 4..7 = same order on the top face.
    Vec2 p[8];
};

// 0x26FF3E4. Builds the 8-corner box between `feet` and `head` (half width 0.24 h, half depth 0.16 h * clamp(depth_scale, 0.5, 2),
// bottom at min(y) - 0.04 h, top at max(y) + 0.12 h, where h is |dy|, or the 3D distance if |dy| <= 0.5).
// Returns false if h < 0.5 or if any corner is not in front of the camera (z must be positive and finite).
bool build_box3d(const WorldToScreenFn& w2s, const Vec3& feet, const Vec3& head, float screen_h, float depth_scale, Box3dCorners& out);

// Fields of the per-player record that the projection stage fills (Nuar record offsets in the comments).
struct PlayerScreen {
    float height_px = 0;      // +24  |feet_y - (feet+1.7m)_y| * 1.16, 0 if unavailable
    float head_scale = 0;     // +28  (scale_param * 0.12) / head_depth
    float width_k = 1.0f;     // +336 box width multiplier (input; 1.0 when not finite)
    float depth_scale = 1.0f; // +20  3D box depth scale (input)
    float rect_left = 0, rect_top = 0, rect_right = 0, rect_bottom = 0;  // +340,+344,+348,+352
    Vec3 feet;                // +356,+360(flipped),+364(depth)
    Vec3 head;                // +368,+372(flipped),+376(depth)
    bool feet_ok = false;     // +380 low bit (set by the feet projection, cleared again when the head projects)
    bool head_ok = false;
    bool rect_visible = false; // +408
    bool box3d_ok = false;     // +426
    Box3dCorners box3d;       // +1136
};

// 0x26FFC24. `head` may be null (head_valid=false). `scale_param` is the a9 argument (Nuar passes the head scale factor).
// Returns false when the feet cannot be projected; output validity flags and geometry are cleared on each call.
bool build_player_screen_record(const WorldToScreenFn& w2s, const Vec3& feet, const Vec3* head, bool want_box3d,
                                float screen_w, float screen_h, float scale_param, PlayerScreen& rec);

}  // namespace esp
