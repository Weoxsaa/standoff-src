
// ================================================================================
// [TG] @imguisource_bot -> @ImGui_Source_FIXNEY (ImGui Source) -> @il2cpp_src (shit src 🧨)
// ================================================================================

#include "world_source.h"

#include <time.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <string>
#include <tuple>
#include <vector>

#include "../build_config.h"
#include "weapon_names.h"
#include "../platform/log.h"

namespace game {

uint64_t now_ms() {
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return uint64_t(ts.tv_sec) * 1000ull + uint64_t(ts.tv_nsec) / 1000000ull;
}

static uint64_t now_us() {
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return uint64_t(ts.tv_sec) * 1000000ull + uint64_t(ts.tv_nsec) / 1000ull;
}

static bool read_ptr(uintptr_t addr, uintptr_t& out) {
    uint64_t v = 0;
    if (!platform::read_u64(addr, v) || !UnityApi::plausible_pointer(v)) return false;
    out = uintptr_t(v);
    return true;
}

void WorldSource::on_remote_player(void* self) {
    stats_.remote_calls.fetch_add(1, std::memory_order_relaxed);
    std::lock_guard<std::mutex> g(mu_);
    remote_seen_[reinterpret_cast<uintptr_t>(self)] = now_ms();
}

void WorldSource::set_unity_base(uintptr_t base) {
    unity_base_ = base;
    bone_fn_ready_ = false;
    collider_geometry_.reset();
    if (!base) return;
    collider_geometry_ = std::make_unique<hitbox::ColliderGeometry>(base);
    uint8_t cur[16];
    for (const auto& p : build::kPrologues) {
        if (p.rva == build::kAnimator_GetBoneTransform) {
            bone_fn_ready_ = platform::read_bytes(base + p.rva, cur, 16) && std::memcmp(cur, p.bytes, 16) == 0;
            break;
        }
    }
}

void WorldSource::on_local_player(void* self) {
    stats_.local_calls.fetch_add(1, std::memory_order_relaxed);
    if (!UnityApi::plausible_pointer(reinterpret_cast<uint64_t>(self))) return;
    produce(reinterpret_cast<uintptr_t>(self));
}

void WorldSource::produce(uintptr_t local_self) {
    float W = 0, H = 0;
    if (!api_.screen_size(W, H)) return;
    if (selftest_) { produce_selftest(W, H); return; }
    if (watch_ && now_ms() - last_watch_ms_ >= 100) { last_watch_ms_ = now_ms(); watch_states(); }
    if (net_dump_ && now_ms() - last_netdump_ms_ > 3000) { last_netdump_ms_ = now_ms(); dump_net(local_self); }
    void* cam = api_.main_camera_native();
    if (!cam) { stats_.no_camera.fetch_add(1, std::memory_order_relaxed); return; }

    // Local eye = camera transform of the local player (apr +72, measured).
    uintptr_t cam_tf = 0;
    esp::Vec3 eye;
    if (!read_ptr(local_self + build::kApr_CameraTransform, cam_tf) || !api_.transform_position(cam_tf, eye)) return;

    esp::WorldToScreenFn w2s = [&](const esp::Vec3& p, esp::Vec3& o) {
        if (!api_.world_to_screen(cam, p, o)) o = {NAN, NAN, NAN};
    };

    auto snap = std::make_shared<esp::WorldSnapshot>();
    snap->timestamp_ms = now_ms();
    snap->screen = {W, H};
    if (unity_base_) {
        uintptr_t cam_native = 0;
        if (read_ptr(cam_tf + build::kUnityObject_CachedPtr, cam_native)) {
            struct Q { float x, y, z, w; } q{};
            reinterpret_cast<void (*)(void*, Q*, const void*)>(unity_base_ + build::kTransform_get_rotation_Injected)(
                reinterpret_cast<void*>(cam_native), &q, nullptr);
            if (std::isfinite(q.x) && std::isfinite(q.y) && std::isfinite(q.z) && std::isfinite(q.w)) {
                const float fx = 2.0f * (q.x * q.z + q.y * q.w);
                const float fz = 1.0f - 2.0f * (q.x * q.x + q.y * q.y);
                if (fx * fx + fz * fz > 1e-6f) {
                    snap->local_pose_valid = true;
                    snap->local_pos = eye;
                    snap->local_yaw_rad = std::atan2(fx, fz);
                }
            }
        }
    }

    // Players come from the game's network world (game/player_reader.h): structure ~2 Hz, values ~10 Hz, positions on every call.
    uintptr_t world = 0, local_pawn = 0;
    if (!net_.read_ptr(local_self + net_.layout().apr_world, world)) { stats_.no_camera.fetch_add(0, std::memory_order_relaxed); return; }
    net_.read_ptr(local_self + 0x18, local_pawn);   // afo.jquk: the local player's network object
    const uint64_t t_now = now_ms();
    if (world != reader_.world() || t_now - last_struct_ms_ >= 500) {
        const uint64_t t0 = now_us();
        reader_.refresh_structure(world, local_pawn);
        stats_.scan_ms.store(uint32_t(now_us() - t0), std::memory_order_relaxed);
        last_struct_ms_ = last_values_ms_ = t_now;
    } else if (t_now - last_values_ms_ >= 100) {
        const uint64_t t0 = now_us();
        reader_.refresh_values();
        stats_.scans.store(uint32_t(now_us() - t0), std::memory_order_relaxed);
        last_values_ms_ = t_now;
    }
    stats_.tracked_remote.store(uint32_t(reader_.players().size()), std::memory_order_relaxed);
    uint32_t acc = 0, rej = 0, vis_n = 0;
    const BlockedFn blocked = [&](const esp::Vec3& a, const esp::Vec3& b) { return api_.linecast_blocked(a, b); };
    std::unordered_map<uint64_t, bool> live_ids;
    {   // the local player's own state (custom crosshair hides when scoped)
        bool scoped = false;
        for (const TrackedPlayer& t : reader_.players()) if (t.is_local) scoped = t.scoped;
        stats_.local_scoped.store(scoped ? 1 : 0, std::memory_order_relaxed);
    }
    for (const TrackedPlayer& t : reader_.players()) if (t.is_local) { set_hit_local_owner(uint8_t(t.id)); break; }
    const bool want_skeleton = bone_fn_ready_ && unity_base_ && skeleton_enabled_.load(std::memory_order_relaxed);
    const bool want_hitboxes = collider_geometry_ && unity_base_ && hitboxes_enabled_.load(std::memory_order_relaxed);
    const bool want_trails = trails_enabled_.load(std::memory_order_relaxed);
    const bool want_jumps = jump_circles_enabled_.load(std::memory_order_relaxed);
    const bool want_bt = backtrack_enabled_.load(std::memory_order_relaxed);
    const bool want_after = afterimage_enabled_.load(std::memory_order_relaxed);
    const bool want_poses = bone_fn_ready_ && unity_base_ && (want_skeleton || want_bt || want_after);
    using GetBoneFn = void* (*)(void*, int, const void*);
    const auto get_bone = want_poses ? reinterpret_cast<GetBoneFn>(unity_base_ + build::kAnimator_GetBoneTransform) : nullptr;
    static constexpr uint8_t kSkelEdges[] = {
        10,9, 9,8, 8,7, 7,0,
        8,11, 11,13, 13,15, 15,17,
        8,12, 12,14, 14,16, 16,18,
        0,1, 1,3, 3,5,
        0,2, 2,4, 4,6,
    };
    auto append_trail = [&](uint64_t pid, uint8_t target_mask, bool vis, float dist_m, const esp::Vec3& feet) {
        if (!want_trails) return;
        auto& tr = trail_tracks_[pid];
        tr.target_mask = target_mask; tr.visible = vis; tr.dist_m = dist_m;
        if (!tr.pts.empty()) {
            const esp::Vec3& prev = tr.pts.back().pos;
            const float dx = feet.x - prev.x, dy = feet.y - prev.y, dz = feet.z - prev.z;
            if (dx * dx + dy * dy + dz * dz >= 1e-6f) { // Nuar sub_260D2C0: >= 1 mm dedup, max 256 pts
                if (tr.pts.size() >= 256) tr.pts.erase(tr.pts.begin());
                tr.pts.push_back({feet, t_now});
            }
        } else {
            tr.pts.push_back({feet, t_now});
        }
    };
    auto fallback_pose = [&](const esp::Vec3& feet, const esp::Vec3& head) {
        std::vector<PoseEdge3d> out;
        const float h = head.y - feet.y;
        const esp::Vec3 pelvis{feet.x, feet.y + h * 0.52f, feet.z};
        const esp::Vec3 chest{feet.x, feet.y + h * 0.78f, feet.z};
        const esp::Vec3 lsh{chest.x - 0.19f, chest.y, chest.z}, rsh{chest.x + 0.19f, chest.y, chest.z};
        const esp::Vec3 lft{feet.x - 0.12f, feet.y, feet.z}, rft{feet.x + 0.12f, feet.y, feet.z};
        out.push_back({pelvis, chest, false});
        out.push_back({chest, head, true});
        out.push_back({lsh, rsh, false});
        out.push_back({pelvis, lft, false});
        out.push_back({pelvis, rft, false});
        return out;
    };

    std::unordered_map<uint64_t, esp::PlayerEsp> cur_alive;
    std::unordered_map<uint64_t, BtSample3d> cur_poses;
    if (world != ghost_world_) {
        prev_alive_.clear(); ghosts_.clear(); trail_tracks_.clear();
        jump_events_.clear(); bt_history_.clear(); after_events_.clear();
        local_jump_init_ = false; local_airborne_ = false;
        ghost_world_ = world;
    }
    for (const TrackedPlayer& t : reader_.players()) {
        if (t.is_local) {
            esp::Vec3 lfeet{}, lhead{};
            if (api_.transform_position(t.feet_tf, lfeet) && api_.transform_position(t.head_tf, lhead)) {
                append_trail(t.id, 1u, true, 0.0f, lfeet);
                if (want_jumps && t.has_hp && t.hp > 0) {
                    if (!local_jump_init_) {
                        local_jump_init_ = true; local_ground_y_ = lfeet.y; local_prev_y_ = lfeet.y; local_airborne_ = false;
                    } else {
                        const float dground = lfeet.y - local_ground_y_;
                        const float dy_step = lfeet.y - local_prev_y_;
                        if (!local_airborne_) {
                            if (dground > 0.22f && dy_step > 0.01f) {
                                local_airborne_ = true;
                                if (!jump_on_landing_.load(std::memory_order_relaxed))
                                    jump_events_.push_back({{lfeet.x, local_ground_y_, lfeet.z}, t_now});
                            } else if (std::fabs(dground) < 0.22f) {
                                local_ground_y_ = lfeet.y;
                            }
                        } else if (lfeet.y <= local_ground_y_ + 0.09f || std::fabs(dy_step) < 0.002f) {
                            local_airborne_ = false;
                            local_ground_y_ = lfeet.y;
                            if (jump_on_landing_.load(std::memory_order_relaxed))
                                jump_events_.push_back({lfeet, t_now});
                        }
                        local_prev_y_ = lfeet.y;
                    }
                }
            }
            if (want_hitboxes && t.pawn && t.has_hp && t.hp > 0) {
                esp::PlayerEsp lp;
                lp.id = t.id; lp.is_local = true; lp.alive = true; lp.visible = true;
                std::vector<hitbox::Reference> refs;
                net::NetObject hb_no; hb_no.obj = t.pawn;
                if (hitbox::collect(net_, hb_no, hitbox::Api{}, 3, refs)) {
                    for (const auto& ref : refs) {
                        aim::geometry::Shape sh;
                        if (!collider_geometry_->read(net_, ref, sh) || !aim::geometry::valid(sh)) continue;
                        esp::Vec3 ex = sh.extents;
                        if (sh.kind == aim::geometry::Kind::Sphere) ex = {sh.radius, sh.radius, sh.radius};
                        else if (sh.kind == aim::geometry::Kind::Capsule) ex = {sh.radius, sh.radius, sh.radius + sh.half_segment};
                        esp::PlayerEsp::HitboxBox3d hb{};
                        hb.group = (sh.group == 0) ? 0 : (sh.group == 1 ? 1 : 2);
                        bool all_ok = true;
                        static constexpr int kSigns[8][3] = {
                            {-1,-1,-1}, { 1,-1,-1}, { 1, 1,-1}, {-1, 1,-1},
                            {-1,-1, 1}, { 1,-1, 1}, { 1, 1, 1}, {-1, 1, 1}
                        };
                        for (int ci = 0; ci < 8; ++ci) {
                            const esp::Vec3 wp{
                                sh.center.x + sh.axes[0].x * (ex.x * kSigns[ci][0]) + sh.axes[1].x * (ex.y * kSigns[ci][1]) + sh.axes[2].x * (ex.z * kSigns[ci][2]),
                                sh.center.y + sh.axes[0].y * (ex.x * kSigns[ci][0]) + sh.axes[1].y * (ex.y * kSigns[ci][1]) + sh.axes[2].y * (ex.z * kSigns[ci][2]),
                                sh.center.z + sh.axes[0].z * (ex.x * kSigns[ci][0]) + sh.axes[1].z * (ex.y * kSigns[ci][1]) + sh.axes[2].z * (ex.z * kSigns[ci][2])
                            };
                            esp::Vec3 sp{}; w2s(wp, sp);
                            if (sp.z <= 0.f || !std::isfinite(sp.x) || !std::isfinite(sp.y)) { all_ok = false; break; }
                            hb.p[ci] = {sp.x, sp.y};
                        }
                        if (all_ok) lp.hitboxes.push_back(hb);
                    }
                }
                if (!lp.hitboxes.empty()) snap->players.push_back(std::move(lp));
            }
            continue;
        }
        if (!t.has_hp) { ++rej; continue; }   // health unreadable: the pawn is not a live player (yet)
        esp::Vec3 feet, head;
        if (!api_.transform_position(t.feet_tf, feet) || !api_.transform_position(t.head_tf, head)) { ++rej; continue; }
        const float dy = head.y - feet.y;
        if (!(dy > 0.3f && dy < 2.8f)) { ++rej; continue; }
        const float dx = feet.x - eye.x, dz = feet.z - eye.z, dist = std::sqrt(dx * dx + (feet.y - eye.y) * (feet.y - eye.y) + dz * dz);
        esp::PlayerEsp p;
        p.id = t.id;
        p.feet = feet; p.head = head; p.distance_m = dist;
        p.alive = t.hp > 0;
        p.teammate = t.has_actor && reader_.local_team() != 0 && t.team == reader_.local_team();
        p.visible = vis_cache_.query(t.id, t_now, eye, feet, head, blocked);   // Physics.Linecast from the local camera to head / chest / pelvis
        live_ids[t.id] = true;
        if (p.visible) ++vis_n;
        p.has_vitals = true; p.hp = t.hp; p.armor = t.armor;
        p.helmet = t.helmet; p.scoped = t.scoped; p.reloading = t.reloading; p.has_bomb = t.has_bomb; p.spawn_protect = t.spawn_protect; p.items = t.items;
        if (t.has_actor) { p.name = t.name; p.money = t.money; }
        if (t.has_ping) p.ping_ms = int(t.ping);
        if (t.has_weapon) {
            if (const char* wn = weapon_name(t.weapon_id)) { p.has_weapon = true; p.weapon = wn; p.ammo = t.clip; p.ammo_max = t.reserve; }
        }
        if (p.alive) {
            cur_alive[p.id] = p;
            append_trail(p.id, p.teammate ? 4u : 2u, p.visible, p.distance_m, feet);
        }
        else if (!ghosts_.count(p.id) && prev_alive_.count(p.id)) ghosts_[p.id] = {prev_alive_[p.id], t_now};   // died: freeze the last alive record
        if (!p.alive) continue;   // dead players are drawn only as ghosts (death fade)
        esp::build_player_screen_record(w2s, feet, &head, true, W, H, 1.0f, p.screen);
        std::vector<PoseEdge3d> edges3d;
        if (get_bone && t.animator && (p.screen.rect_visible || want_bt || want_after)) {
            std::string acls;
            uintptr_t anative = 0;
            if (net_.class_name(t.animator, acls) && acls == "Animator"
                && read_ptr(t.animator + build::kUnityObject_CachedPtr, anative)) {
                esp::Vec3 wp[19]{};
                esp::Vec2 proj[19]{};
                bool ok[19]{};
                for (int b = 0; b < 19; ++b) {
                    void* tf = get_bone(reinterpret_cast<void*>(t.animator), b, nullptr);
                    esp::Vec3 sp{};
                    if (tf && api_.transform_position(reinterpret_cast<uintptr_t>(tf), wp[b])) {
                        w2s(wp[b], sp);
                        ok[b] = true;
                        if (std::isfinite(sp.x) && std::isfinite(sp.y) && sp.z > 0.0f) {
                            proj[b] = {sp.x, H - sp.y};
                        }
                    }
                }
                for (size_t e = 0; e < sizeof(kSkelEdges); e += 2) {
                    const uint8_t a = kSkelEdges[e], b = kSkelEdges[e + 1];
                    if (ok[a] && ok[b]) {
                        edges3d.push_back({wp[a], wp[b], a == 10 || b == 10});
                        if (want_skeleton && p.screen.rect_visible && (proj[a].x != 0.f || proj[a].y != 0.f) && (proj[b].x != 0.f || proj[b].y != 0.f))
                            p.preview_pose.push_back({proj[a], proj[b], a == 10 || b == 10});
                    }
                }
            }
        }
        if ((want_bt || want_after) && edges3d.empty()) edges3d = fallback_pose(feet, head);
        if (want_bt || want_after) {
            BtSample3d sample{t_now, p.teammate, p.visible, edges3d};
            cur_poses[p.id] = sample;
            if (want_bt) {
                auto& hist = bt_history_[p.id];
                const uint64_t bt_keep = uint64_t(std::clamp(bt_duration_s_.load(std::memory_order_relaxed), 0.25f, 1.5f) * 1000.0f);
                hist.erase(std::remove_if(hist.begin(), hist.end(), [&](const BtSample3d& s) { return t_now < s.t_ms || t_now - s.t_ms > bt_keep; }), hist.end());
                if (hist.empty() || t_now - hist.back().t_ms >= 50) {
                    if (hist.size() >= 32) hist.erase(hist.begin());
                    hist.push_back(sample);
                }
            }
        }
        if (want_hitboxes && t.pawn) {
            std::vector<hitbox::Reference> refs;
            net::NetObject hb_no; hb_no.obj = t.pawn;
            if (hitbox::collect(net_, hb_no, hitbox::Api{}, 3, refs)) {
                for (const auto& ref : refs) {
                    aim::geometry::Shape sh;
                    if (!collider_geometry_->read(net_, ref, sh) || !aim::geometry::valid(sh)) continue;
                    esp::Vec3 ex = sh.extents;
                    if (sh.kind == aim::geometry::Kind::Sphere) {
                        ex = {sh.radius, sh.radius, sh.radius};
                    } else if (sh.kind == aim::geometry::Kind::Capsule) {
                        ex = {sh.radius, sh.radius, sh.radius + sh.half_segment};
                    }
                    esp::PlayerEsp::HitboxBox3d hb{};
                    hb.group = (sh.group == 0) ? 0 : (sh.group == 1 ? 1 : 2);
                    bool all_ok = true;
                    static constexpr int kSigns[8][3] = {
                        {-1,-1,-1}, { 1,-1,-1}, { 1, 1,-1}, {-1, 1,-1},
                        {-1,-1, 1}, { 1,-1, 1}, { 1, 1, 1}, {-1, 1, 1}
                    };
                    for (int ci = 0; ci < 8; ++ci) {
                        const esp::Vec3 wp{
                            sh.center.x + sh.axes[0].x * (ex.x * kSigns[ci][0]) + sh.axes[1].x * (ex.y * kSigns[ci][1]) + sh.axes[2].x * (ex.z * kSigns[ci][2]),
                            sh.center.y + sh.axes[0].y * (ex.x * kSigns[ci][0]) + sh.axes[1].y * (ex.y * kSigns[ci][1]) + sh.axes[2].y * (ex.z * kSigns[ci][2]),
                            sh.center.z + sh.axes[0].z * (ex.x * kSigns[ci][0]) + sh.axes[1].z * (ex.y * kSigns[ci][1]) + sh.axes[2].z * (ex.z * kSigns[ci][2])
                        };
                        esp::Vec3 sp{};
                        w2s(wp, sp);
                        if (sp.z <= 0.f || !std::isfinite(sp.x) || !std::isfinite(sp.y)) { all_ok = false; break; }
                        hb.p[ci] = {sp.x, sp.y};
                    }
                    if (all_ok) p.hitboxes.push_back(hb);
                }
            }
        }
        snap->players.push_back(std::move(p));
        ++acc;
    }
    for (auto& [id, last] : prev_alive_) {   // vanished without a zero-health sample (pawn destroyed): also a death
        if (!cur_alive.count(id) && !ghosts_.count(id) && !live_ids.count(id)) ghosts_[id] = {last, t_now};
    }
    for (auto it = ghosts_.begin(); it != ghosts_.end();) {
        if (cur_alive.count(it->first) || t_now - it->second.died_ms > kGhostMs) { it = ghosts_.erase(it); continue; }
        esp::PlayerEsp g = it->second.last;
        g.alive = false; g.death_age_s = float(t_now - it->second.died_ms) / 1000.0f;
        const float gx = g.feet.x - eye.x, gz = g.feet.z - eye.z;
        g.distance_m = std::sqrt(gx * gx + (g.feet.y - eye.y) * (g.feet.y - eye.y) + gz * gz);
        esp::build_player_screen_record(w2s, g.feet, &g.head, true, W, H, 1.0f, g.screen);
        snap->players.push_back(std::move(g));
        ++it;
    }
    prev_alive_ = std::move(cur_alive);
    collect_hits(*snap, w2s, t_now);

    // Emit Nuar trails, jump circles, backtrack history copies, and hit/kill afterimage ghosts.
    if (want_trails) {
        const uint64_t dur_ms = uint64_t(std::clamp(trail_duration_s_.load(std::memory_order_relaxed), 0.1f, 6.0f) * 1000.0f);
        for (auto it = trail_tracks_.begin(); it != trail_tracks_.end();) {
            auto& pts = it->second.pts;
            pts.erase(std::remove_if(pts.begin(), pts.end(), [&](const TrailPt3d& tp) { return t_now < tp.t_ms || t_now - tp.t_ms > dur_ms; }), pts.end());
            if (pts.empty()) { it = trail_tracks_.erase(it); continue; }
            esp::TrailProj tp;
            tp.target_mask = it->second.target_mask;
            tp.visible = it->second.visible;
            tp.distance_m = it->second.dist_m;
            tp.pts.reserve(pts.size());
            for (const auto& p3 : pts) {
                esp::Vec3 sp{};
                const bool ok = esp::project_point(w2s, p3.pos, H, sp) && sp.z > 0.0f;
                const float age = float(t_now - p3.t_ms) / float(std::max<uint64_t>(dur_ms, 1));
                tp.pts.push_back({{sp.x, sp.y}, ok, 1.0f - std::clamp(age, 0.0f, 1.0f)});
            }
            if (tp.pts.size() >= 2) snap->trails.push_back(std::move(tp));
            ++it;
        }
    } else trail_tracks_.clear();

    if (want_jumps) {
        const float dur_s = std::clamp(jc_duration_s_.load(std::memory_order_relaxed), 0.1f, 7.0f);
        const float max_r = std::clamp(jc_radius_m_.load(std::memory_order_relaxed), 0.2f, 4.0f);
        const uint64_t dur_ms = uint64_t(dur_s * 1000.0f);
        jump_events_.erase(std::remove_if(jump_events_.begin(), jump_events_.end(), [&](const JumpEvent3d& je) { return t_now < je.t_ms || t_now - je.t_ms > dur_ms; }), jump_events_.end());
        for (const auto& je : jump_events_) {
            const float f = std::clamp(float(t_now - je.t_ms) / float(std::max<uint64_t>(dur_ms, 1)), 0.0f, 1.0f);
            const float r = max_r * (0.15f + 0.85f * f);
            esp::JumpCircleProj jc;
            jc.t_ms = je.t_ms;
            jc.alpha = 1.0f - f;
            bool any_ok = false;
            for (int k = 0; k < 24; ++k) {
                const float a = float(k) * (6.28318530718f / 24.0f);
                const esp::Vec3 wp{je.center.x + r * std::cos(a), je.center.y, je.center.z + r * std::sin(a)};
                esp::Vec3 sp{};
                if (esp::project_point(w2s, wp, H, sp) && sp.z > 0.0f) {
                    jc.ring[size_t(k)] = {sp.x, sp.y}; jc.ring_ok[size_t(k)] = 1; any_ok = true;
                }
            }
            jc.ok = any_ok;
            if (any_ok) snap->jump_circles.push_back(std::move(jc));
        }
    } else jump_events_.clear();

    auto project_edges = [&](const std::vector<PoseEdge3d>& edges3d, std::vector<esp::PreviewPoseSegment>& out) {
        for (const auto& e : edges3d) {
            esp::Vec3 sa{}, sb{};
            if (esp::project_point(w2s, e.a, H, sa) && esp::project_point(w2s, e.b, H, sb) && sa.z > 0.0f && sb.z > 0.0f)
                out.push_back({{sa.x, sa.y}, {sb.x, sb.y}, e.head});
        }
    };
    if (want_bt) {
        const float bt_dur = std::clamp(bt_duration_s_.load(std::memory_order_relaxed), 0.25f, 1.5f);
        const int copies = std::clamp(bt_copies_.load(std::memory_order_relaxed), 1, 6);
        for (const auto& [pid, hist] : bt_history_) {
            if (hist.empty() || !cur_poses.count(pid)) continue;
            const size_t step = std::max<size_t>(1, hist.size() / size_t(copies));
            int emitted = 0;
            for (size_t idx = 0; idx < hist.size() && emitted < copies; idx += step, ++emitted) {
                esp::GhostSkeleton gs;
                gs.t_ms = hist[idx].t_ms; gs.duration_s = bt_dur; gs.kind = 0;
                gs.teammate = hist[idx].teammate; gs.visible = hist[idx].visible;
                project_edges(hist[idx].edges, gs.segs);
                if (!gs.segs.empty()) snap->ghosts.push_back(std::move(gs));
            }
        }
    } else bt_history_.clear();

    if (want_after) {
        const float adur = std::clamp(after_duration_s_.load(std::memory_order_relaxed), 0.1f, 3.0f);
        const uint64_t adur_ms = uint64_t(adur * 1000.0f);
        for (const auto& ev : hit_store().recent(t_now, adur_ms)) {
            if (ev.seq <= last_after_seq_) continue;
            last_after_seq_ = ev.seq;
            if (ev.victim != 0 && cur_poses.count(ev.victim)) {
                const auto& ps = cur_poses[ev.victim];
                after_events_.push_back({t_now, ps.teammate, ev.victim_hp_after == 0, ps.edges});
            }
        }
        after_events_.erase(std::remove_if(after_events_.begin(), after_events_.end(), [&](const AfterEvent3d& ae) { return t_now < ae.t_ms || t_now - ae.t_ms > adur_ms; }), after_events_.end());
        for (const auto& ae : after_events_) {
            esp::GhostSkeleton gs;
            gs.t_ms = ae.t_ms; gs.duration_s = adur; gs.kind = 1;
            gs.teammate = ae.teammate; gs.is_kill = ae.is_kill;
            project_edges(ae.edges, gs.segs);
            if (!gs.segs.empty()) snap->ghosts.push_back(std::move(gs));
        }
    } else after_events_.clear();
    {
        const bool want_gh = grenade_helper_.load(std::memory_order_relaxed);
        const bool want_gs = want_gh && grenade_smoke_.load(std::memory_order_relaxed);
        const bool want_gf = want_gh && grenade_flame_.load(std::memory_order_relaxed);
        if (want_gh || want_gs || want_gf) {
            std::vector<uintptr_t> objs;
            net_.all_objects(world, objs);
            std::vector<nade::WorldTrajectory> wtrajs;
            std::vector<nade::WorldZone> wzones;
            collect_world_grenades(net_, api_, unity_base_, world, objs, reader_,
                                   want_gh, want_gs, want_gf, t_now,
                                   grenade_state_, wtrajs, wzones);
            for (const auto& wt : wtrajs) {
                esp::GrenadeProj gp;
                gp.weapon_id = wt.weapon_id;
                gp.owner_rel = wt.owner_rel;
                gp.is_preview = wt.is_preview;
                gp.remaining_s = wt.remaining_s;
                const float dx = wt.current_pos.x - eye.x, dy = wt.current_pos.y - eye.y, dz = wt.current_pos.z - eye.z;
                gp.distance_m = std::sqrt(dx * dx + dy * dy + dz * dz);

                esp::Vec3 sc{};
                if (esp::project_point(w2s, wt.current_pos, H, sc)) {
                    if (sc.z > 0.f && sc.x >= 0.f && sc.x <= W && sc.y >= 0.f && sc.y <= H) {
                        gp.current_ok = true;
                        gp.current_screen = {sc.x, sc.y};
                    } else if (!wt.is_preview) {
                        gp.offscreen = nade::compute_offscreen_marker(sc, {W, H}, 32.0f, gp.offscreen_pos, gp.offscreen_angle);
                    }
                }
                if (wt.has_endpoint) {
                    gp.has_endpoint = true;
                    esp::Vec3 es{};
                    if (esp::project_point(w2s, wt.endpoint, H, es) && es.z > 0.f) {
                        gp.endpoint_ok = true;
                        gp.endpoint = {es.x, es.y};
                    }
                }
                gp.path.reserve(wt.points.size());
                gp.path_ok.reserve(wt.points.size());
                for (const esp::Vec3& pt : wt.points) {
                    esp::Vec3 sp{};
                    const bool ok = esp::project_point(w2s, pt, H, sp) && sp.z > 0.f;
                    gp.path.push_back({sp.x, sp.y});
                    gp.path_ok.push_back(ok ? 1 : 0);
                }
                snap->grenades.push_back(std::move(gp));
            }
            std::vector<esp::Vec3> ring3d;
            for (const auto& wz : wzones) {
                for (size_t ci = 0; ci < wz.centers.size(); ++ci) {
                    esp::GrenadeZoneProj zp;
                    zp.kind = uint8_t(wz.kind);
                    zp.owner_rel = wz.owner_rel;
                    zp.is_active = wz.is_active;
                    zp.remaining_s = wz.remaining_s;
                    if (ci == 0) {
                        esp::Vec3 cs{};
                        if (esp::project_point(w2s, wz.centers[ci], H, cs) && cs.z > 0.f) {
                            zp.center_ok = true;
                            zp.center = {cs.x, cs.y};
                        }
                    }
                    nade::build_circle_polygon(wz.centers[ci], wz.radius, 48, ring3d);
                    zp.ring.reserve(ring3d.size());
                    zp.ring_ok.reserve(ring3d.size());
                    for (const esp::Vec3& rp : ring3d) {
                        esp::Vec3 sp{};
                        const bool ok = esp::project_point(w2s, rp, H, sp) && sp.z > 0.f;
                        zp.ring.push_back({sp.x, sp.y});
                        zp.ring_ok.push_back(ok ? 1 : 0);
                    }
                    snap->grenade_zones.push_back(std::move(zp));
                }
            }
        }
    }
    if (footsteps_enabled_.load(std::memory_order_relaxed)) {
        float dur_s = footstep_duration_s_.load(std::memory_order_relaxed);
        if (!std::isfinite(dur_s)) dur_s = 3.0f;
        dur_s = std::clamp(dur_s, 0.2f, 6.0f);
        float radius = footstep_radius_m_.load(std::memory_order_relaxed);
        if (!std::isfinite(radius)) radius = 0.55f;
        radius = std::clamp(radius, 0.1f, 2.0f);
        const uint64_t max_age_ms = static_cast<uint64_t>(dur_s * 1000.0f);

        std::lock_guard<std::mutex> lock(mu_);
        footstep_events_.erase(std::remove_if(footstep_events_.begin(), footstep_events_.end(),
            [&](const FootstepEvent& ev) { return t_now < ev.t_ms || (t_now - ev.t_ms) > max_age_ms; }),
            footstep_events_.end());
        for (const FootstepEvent& ev : footstep_events_) {
            esp::FootstepEntry fe;
            fe.t_ms = ev.t_ms;
            fe.teammate = ev.teammate;
            const float dx = ev.pos.x - eye.x, dy = ev.pos.y - eye.y, dz = ev.pos.z - eye.z;
            fe.distance_m = std::sqrt(dx * dx + dy * dy + dz * dz);
            esp::Vec3 cs{};
            if (esp::project_point(w2s, ev.pos, H, cs) && cs.z > 0.0f) {
                fe.center_ok = true;
                fe.center = {cs.x, cs.y};
            }
            bool any_ok = false;
            for (int k = 0; k < 16; ++k) {
                const float a = float(k) * (6.28318530718f / 16.0f);
                const esp::Vec3 wp{ev.pos.x + radius * std::cos(a), ev.pos.y, ev.pos.z + radius * std::sin(a)};
                esp::Vec3 sp{};
                if (esp::project_point(w2s, wp, H, sp) && sp.z > 0.0f) {
                    fe.ring[size_t(k)] = {sp.x, sp.y};
                    fe.ring_ok[size_t(k)] = 1;
                    any_ok = true;
                }
            }
            if (any_ok) snap->footsteps.push_back(std::move(fe));
        }
    } else {
        std::lock_guard<std::mutex> lock(mu_);
        footstep_events_.clear();
    }
    vis_cache_.retain_only(live_ids);
    stats_.visible_now.store(vis_n, std::memory_order_relaxed);
    stats_.accepted_remote.store(acc, std::memory_order_relaxed);
    stats_.rejected_remote.store(rej, std::memory_order_relaxed);
    out_.publish(std::move(snap));
    stats_.snapshots.fetch_add(1, std::memory_order_relaxed);

    const uint64_t n = now_ms();
    if (n - last_diag_ms_ > 2000) {
        last_diag_ms_ = n;
        LOGI("diag: local_calls=%u players=%u accepted=%u visible=%u rejected=%u no_camera=%u value_us=%u struct_us=%u", stats_.local_calls.load(), stats_.tracked_remote.load(), stats_.accepted_remote.load(), stats_.visible_now.load(), stats_.rejected_remote.load(), stats_.no_camera.load(), stats_.scans.load(), stats_.scan_ms.load());
    }
}

// Discovery (control file espfull.watch): logs every byte change of the state components of each tracked pawn (weapon container, blind, stun, flags ...) with the
// owner id, so that actions in the game (reload, scope, flash, spawn protection) can be matched to fields. Noisy components (positions, rotation) are skipped.
void WorldSource::watch_states() {
    static const char* kWatch[] = {"ojc", "hii", "nbf", "whi", "uaq", "tci", "xds", "fsc", "jxx", "qck", "lbd", "shq", "qzf", "igv", "efo"};
    int logged = 0;
    for (const TrackedPlayer& t : reader_.players()) {
        net::NetObject no;
        if (!net_.net_object(t.pawn, no)) continue;
        for (const char* cn : kWatch) {
            const auto* c = no.find(cn);
            if (!c) continue;
            uint8_t cur[0x100] = {};
            if (!platform::read_bytes(c->obj + 0x10, cur, 0xF0)) continue;
            auto key = std::to_string(t.id) + ":" + std::to_string(t.instance) + ":" + cn;
            auto it = watch_last_.find(key);
            if (it == watch_last_.end()) { watch_last_[key] = std::vector<uint8_t>(cur, cur + 0xF0); continue; }
            for (int i = 0; i < 0xF0 && logged < 60; ++i) {
                if (cur[i] == it->second[size_t(i)]) continue;
                // pointers change meaning of nothing here, but flag them: 8-byte aligned runs that look like addresses are skipped
                LOGI("watch: owner=%u %s+0x%x %02x -> %02x%s", t.id, cn, 0x10 + i, it->second[size_t(i)], cur[i], t.is_local ? " (local)" : "");
                ++logged;
            }
            it->second.assign(cur, cur + 0xF0);
        }
    }
    if (watch_last_.size() > 4000) watch_last_.clear();
}

// Discovery dump (control file espfull.netdump): every network object of the world, grouped by its set of component classes, plus the raw
// fields of the components that carry the ESP data (lcn = player info, nlo = health state; offsets from the IL2CPP dump).
void WorldSource::dump_net(uintptr_t local_self) {
    uintptr_t world = 0, pawn_obj = 0;
    if (!net_.read_ptr(local_self + net_.layout().apr_world, world)) { LOGI("netdump: apr+0x20 (world) unreadable"); return; }
    std::string wc;
    net_.class_name(world, wc);
    std::vector<uintptr_t> objs;
    std::string why;
    const bool ok = net_.all_objects(world, objs, &why);
    LOGI("netdump: local apr=%p world=%p class=%s objects=%zu ok=%d %s", (void*)local_self, (void*)world, wc.c_str(), objs.size(), int(ok), why.c_str());
    if (wc.empty()) {   // raw look at the class structure of the world object: where is the name?
        uint64_t klass = 0;
        platform::read_u64(world, klass);
        for (int i = 0; i < 8; ++i) {
            uint64_t w8 = 0; std::string str;
            platform::read_u64(klass + 8 * i, w8);
            net_.read_cstr(uintptr_t(w8), str);
            LOGI("netdump: klass=%p +0x%02x = %016llx '%s'", (void*)klass, 8 * i, (unsigned long long)w8, str.c_str());
        }
    }
    if (!ok) return;
    if (net_.read_ptr(local_self + 0x18, pawn_obj)) {
        net::NetObject no;
        if (net_.net_object(pawn_obj, no)) {
            std::string l;
            for (auto& c : no.comps) l += c.cls + " ";
            LOGI("netdump: local pawn %p owner=%u type=%u inst=%u comps: %s", (void*)pawn_obj, no.id.owner, no.id.type, no.id.instance, l.c_str());
        } else LOGI("netdump: local pawn %p components unreadable", (void*)pawn_obj);
    }
    struct Group { int n = 0; std::string sample; };
    std::map<std::string, Group> groups;
    int lcn_shown = 0, nlo_shown = 0, bad = 0;
    for (uintptr_t o : objs) {
        net::NetObject no;
        if (!net_.net_object(o, no)) { ++bad; continue; }
        std::string sig;
        for (auto& c : no.comps) sig += c.cls + ",";
        auto& g = groups[sig];
        if (g.n++ == 0) { char b[64]; snprintf(b, sizeof b, "owner=%u type=%u inst=%u obj=%p", no.id.owner, no.id.type, no.id.instance, (void*)o); g.sample = b; }
        if (const auto* c = no.find("lcn"); c && lcn_shown < 12) {
            ++lcn_shown;
            uint8_t team = 0; uint16_t us[5] = {}; uintptr_t sp = 0, sp2 = 0; std::string nm, nm2;
            net_.read_u8(c->obj + 0x10, team);
            for (int i = 0; i < 5; ++i) net_.read_u16(c->obj + 0x28 + 2 * i, us[i]);
            if (net_.read_ptr(c->obj + 0x18, sp)) net_.read_string(sp, nm);
            if (net_.read_ptr(c->obj + 0x20, sp2)) net_.read_string(sp2, nm2);
            LOGI("netdump: lcn owner=%u team=%u name='%s' s20='%s' u16@28..30=%u,%u,%u,%u,%u", no.id.owner, team, nm.c_str(), nm2.c_str(), us[0], us[1], us[2], us[3], us[4]);
        }
        if (const auto* c = no.find("efo"); c && nlo_shown < 12) {
            ++nlo_shown;
            uint16_t us[6] = {}; uint8_t b1 = 0; float f = 0;
            for (int i = 0; i < 6; ++i) net_.read_u16(c->obj + 0x10 + 2 * i, us[i]);
            net_.read_u8(c->obj + 0x1C, b1); net_.read_f32(c->obj + 0x20, f);
            LOGI("netdump: nlo owner=%u type=%u u16@10..1a=%u,%u,%u,%u,%u,%u b1c=%u f20=%.2f", no.id.owner, no.id.type, us[0], us[1], us[2], us[3], us[4], us[5], b1, f);
        }
    }
    for (auto& [sig, g] : groups) LOGI("netdump: x%d [%s] %s", g.n, sig.c_str(), g.sample.c_str());
    {   // the other fields of the registry (pgg): which one holds the objects of the remote players?
        uintptr_t mgr = 0, reg = 0;
        if (net_.read_ptr(world + 0x40, mgr) && net_.read_ptr(mgr + 0x30, reg)) {
            for (uint32_t off = 0x10; off <= 0x38; off += 8) {
                uintptr_t f = 0; std::string cn;
                if (!net_.read_ptr(reg + off, f)) { LOGI("netdump: pgg+0x%x not a pointer", off); continue; }
                net_.class_name(f, cn);
                uint64_t q[6] = {};
                for (int i = 0; i < 6; ++i) platform::read_u64(f + 0x10 + 8 * i, q[i]);
                LOGI("netdump: pgg+0x%x -> %p class='%s' +10..38: %llx %llx %llx %llx %llx %llx", off, (void*)f, cn.c_str(), (unsigned long long)q[0], (unsigned long long)q[1], (unsigned long long)q[2], (unsigned long long)q[3], (unsigned long long)q[4], (unsigned long long)q[5]);
            }
        }
    }
    {   // actors of the newest snapshot, read structurally (net_world.h)
        std::vector<uintptr_t> ks; uint32_t tick = 0; std::string w2;
        if (!net_.latest_actors(world, ks, &tick, &w2)) LOGI("netdump: actors: %s", w2.c_str());
        else {
            LOGI("netdump: actors: tick=%u count=%zu", tick, ks.size());
            for (uintptr_t k : ks) {
                uint8_t id = 0, b10 = 0, b11 = 0, b12 = 0, b20 = 0, b21 = 0, b30 = 0; uintptr_t sp = 0; std::string acc;
                net_.read_u8(k + 0x13, id); net_.read_u8(k + 0x10, b10); net_.read_u8(k + 0x11, b11); net_.read_u8(k + 0x12, b12);
                net_.read_u8(k + 0x20, b20); net_.read_u8(k + 0x21, b21); net_.read_u8(k + 0x30, b30);
                if (net_.read_ptr(k + 0x18, sp)) net_.read_string(sp, acc);
                {   // every property of the actor: class + first 0x38 bytes (u16 view) + strings behind pointers
                    uintptr_t list = 0, items = 0; int32_t sz = 0;
                    if (net_.read_ptr(k + 0x28, list) && net_.read_ptr(list + 0x10, items) && net_.read_i32(list + 0x18, sz) && sz > 0 && sz < 16) {
                        for (int32_t i = 0; i < sz; ++i) {
                            uintptr_t pr = 0; std::string cn;
                            if (!net_.read_ptr(items + 0x20 + 8 * i, pr) || !net_.class_name(pr, cn)) continue;
                            if (cn == "xpo") { uint32_t ping = 0; platform::read_bytes(pr + 0x10, &ping, 4); LOGI("netdump:   id=%u ping(xpo+0x10)=%u", id, ping); }
                            if (cn == "lcn" || cn == "xpo" || cn == "cjx" || cn == "grl" || cn == "rsq") continue;
                            uint8_t raw[0x40] = {}; platform::read_bytes(pr, raw, sizeof raw);
                            char hex[0x40 * 2 + 1];
                            for (int j = 0; j < 0x30; ++j) snprintf(hex + 2 * j, 3, "%02x", raw[0x10 + j]);
                            LOGI("netdump:   id=%u prop[%d] %s @%p +0x10: %s", id, i, cn.c_str(), (void*)pr, hex);
                        }
                    }
                }
                const uintptr_t l = net_.actor_prop(k, "lcn");
                if (!l) { LOGI("netdump:  actor id=%u b10..12=%u,%u,%u b20=%u b21=%u b30=%u acct=%s: no lcn", id, b10, b11, b12, b20, b21, b30, acc.c_str()); continue; }
                uint8_t team = 0, b32 = 0, b33 = 0, b34 = 0, b40 = 0; uint16_t u[5] = {}; double d = 0; uintptr_t s1 = 0, s2 = 0; std::string n1, n2;
                net_.read_u8(l + 0x10, team); net_.read_u8(l + 0x32, b32); net_.read_u8(l + 0x33, b33); net_.read_u8(l + 0x34, b34); net_.read_u8(l + 0x40, b40);
                for (int i = 0; i < 5; ++i) net_.read_u16(l + 0x28 + 2 * i, u[i]);
                platform::read_bytes(l + 0x38, &d, 8);
                if (net_.read_ptr(l + 0x18, s1)) net_.read_string(s1, n1);
                if (net_.read_ptr(l + 0x20, s2)) net_.read_string(s2, n2);
                LOGI("netdump:  actor id=%u b10..12=%u,%u,%u b20=%u b21=%u b30=%u lcn@%p team=%u s18='%s' s20='%s' u16@28..30=%u,%u,%u,%u,%u b32=%u b33=%u b34=%u d38=%.3f b40=%u", id, b10, b11, b12, b20, b21, b30, (void*)l, team, n1.c_str(), n2.c_str(), u[0], u[1], u[2], u[3], u[4], b32, b33, b34, d, b40);
            }
        }
    }
    for (uintptr_t o : objs) {   // match / mode state: every component of the type-2 object, raw (to find the "match is running" signal)
        net::NetObject no;
        if (!net_.net_object(o, no) || no.id.type != 2) continue;
        for (auto& c : no.comps) {
            uint8_t raw[0x40] = {}; platform::read_bytes(c.obj, raw, sizeof raw);
            char hex[0x30 * 2 + 1];
            for (int j = 0; j < 0x30; ++j) snprintf(hex + 2 * j, 3, "%02x", raw[0x10 + j]);
            LOGI("netdump: mode %s +0x10: %s", c.cls.c_str(), hex);
        }
    }
    {   // positions of the pawns from their own components, to compare with apr's transforms
        for (uintptr_t o : objs) {
            net::NetObject no;
            if (!net_.net_object(o, no) || no.id.type != 1) continue;
            const auto* g = no.find("mdu"); const auto* c = no.find("dcx");
            std::string line;
            char b[160];
            esp::Vec3 v;
            for (uint32_t off : {0x28u, 0x30u}) {
                uintptr_t t = 0;
                if (g && net_.read_ptr(g->obj + off, t) && api_.transform_position(t, v)) snprintf(b, sizeof b, " gkg+0x%x=(%.2f,%.2f,%.2f)", off, v.x, v.y, v.z);
                else snprintf(b, sizeof b, " gkg+0x%x=?", off);
                line += b;
            }
            for (uint32_t off : {0x10u, 0x1Cu, 0x28u}) {
                float f[3] = {};
                if (c && platform::read_bytes(c->obj + off, f, 12)) snprintf(b, sizeof b, " cwp+0x%x=(%.2f,%.2f,%.2f)", off, f[0], f[1], f[2]);
                else snprintf(b, sizeof b, " cwp+0x%x=?", off);
                line += b;
            }
            if (const auto* bo = no.find("ojc")) {   // current weapon: lhp = *(boe+0x80); id u8 @0x10, clip u8 @0x52, reserve u16 @0x54 (code: sub_2697928)
                uintptr_t lhp = 0; uint8_t wid = 0, clip = 0, st = 0; uint16_t reserve = 0;
                net_.read_u8(bo->obj + 0x18, st);
                if (net_.read_ptr(bo->obj + 0x80, lhp)) { net_.read_u8(lhp + 0x10, wid); net_.read_u8(lhp + 0xD2, clip); net_.read_u16(lhp + 0xD4, reserve); snprintf(b, sizeof b, " boe+18=%u weapon=%u clip=%u reserve=%u", st, wid, clip, reserve); }
                else snprintf(b, sizeof b, " boe+18=%u no weapon", st);
                line += b;
            }
            LOGI("netdump: pawn owner=%u inst=%u%s", no.id.owner, no.id.instance, line.c_str());
        }
    }
    LOGI("netdump: %zu objects, %zu distinct component sets, %d unreadable", objs.size(), groups.size(), bad);
}

void WorldSource::collect_hits(esp::WorldSnapshot& snap, const esp::WorldToScreenFn& w2s, uint64_t now) {
    hitfeed::Store& store = hit_store();
    std::vector<hitfeed::Candidate> cands;
    for (const esp::PlayerEsp& p : snap.players) cands.push_back({p.id, p.feet, p.head});
    for (const hitfeed::Event& e : store.recent(now, kHitKeepMs)) {
        hitfeed::Event r = e;
        if (!r.resolved) {   // attribute once, while the victim is still where the shot landed
            const uint64_t v = hitfeed::pick_victim(r.d.hit_point, cands);
            std::string name; bool team = false; int hp_after = -1;
            for (const esp::PlayerEsp& p : snap.players) if (v != 0 && p.id == v) {
                name = p.name; team = p.teammate;
                if (p.has_vitals && p.hp >= 0) hp_after = p.hp;
                break;
            }
            store.resolve(r.seq, v, name, team, hp_after);
            r.resolved = true; r.victim = v; r.victim_name = name; r.victim_team = team; r.victim_hp_after = hp_after;
        }
        esp::HitEntry h;
        h.t_ms = r.t_ms; h.damage = r.d.damage; h.hp_after = r.victim_hp_after; h.head = r.group == 1;
        h.part = hitfeed::group_name(r.group); h.name = r.victim_name;
        if (const char* wn = weapon_name(r.d.weapon)) h.weapon = wn;
        esp::Vec3 o;
        h.on_screen = esp::project_point(w2s, r.d.hit_point, snap.screen.y, o) && o.z > 0.0f && o.x >= 0.0f && o.x <= snap.screen.x && o.y >= 0.0f && o.y <= snap.screen.y;
        if (h.on_screen) h.screen = {o.x, o.y};
        snap.hits.push_back(std::move(h));
    }
}

void WorldSource::produce_selftest(float W, float H) {
    auto snap = std::make_shared<esp::WorldSnapshot>();
    const uint64_t t = now_ms();
    snap->timestamp_ms = t;
    snap->screen = {W, H};
    const float ph = float(t % 8000) / 8000.0f * 6.2831853f;
    for (int i = 0; i < 4; ++i) {
        esp::PlayerEsp p;
        p.id = 100 + uint64_t(i);
        p.teammate = i == 3; p.visible = i != 1; p.alive = true;
        p.distance_m = 12.0f + float(i) * 20.0f;
        p.has_vitals = true; p.hp = 100 - i * 23; p.armor = i == 2 ? 0 : 100 - i * 30; p.money = 800 + i * 1500; p.ping_ms = 30 + i * 11;
        p.has_weapon = true; p.weapon = i % 2 ? "AKR" : "M4"; p.ammo = 30 - i * 7; p.ammo_max = 90;
        p.name = "Player" + std::to_string(i + 1);
        const float cx = W * (0.25f + 0.17f * float(i)) + std::sin(ph + float(i)) * W * 0.03f, base = H * 0.78f;
        const float hgt = H * (0.42f - 0.07f * float(i));
        auto& s = p.screen;
        s.feet = {cx, base, 10}; s.head = {cx, base - hgt, 10}; s.feet_ok = s.head_ok = true;
        s.rect_top = s.head.y - 0.12f * hgt; s.rect_bottom = s.feet.y + 0.04f * hgt;
        const float half = (s.rect_bottom - s.rect_top) * 0.24f;
        s.rect_left = cx - half; s.rect_right = cx + half; s.rect_visible = true;
        const float dd = hgt * 0.12f;  // crude 3D box for the self test
        const esp::Vec2 fl{cx - half, base}, fr{cx + half, base}, hl{cx - half, base - hgt}, hr{cx + half, base - hgt};
        s.box3d.p[0] = fl; s.box3d.p[1] = fr; s.box3d.p[2] = {fr.x + dd, fr.y - dd}; s.box3d.p[3] = {fl.x + dd, fl.y - dd};
        s.box3d.p[4] = hl; s.box3d.p[5] = hr; s.box3d.p[6] = {hr.x + dd, hr.y - dd}; s.box3d.p[7] = {hl.x + dd, hl.y - dd};
        s.box3d_ok = true;
        snap->players.push_back(std::move(p));
    }
    {   // one player off screen, for the arrow
        esp::PlayerEsp p; p.id = 200; p.distance_m = 30; p.screen.head = {W * 1.4f, H * 0.3f, 5}; p.screen.head_ok = true; p.screen.rect_visible = false;
        snap->players.push_back(std::move(p));
    }
    const float u = std::fmod(float(t) / 1000.0f, 2.0f) / 2.0f;
    snap->tracers.push_back({{W * 0.5f, H * 0.9f}, {W * (0.2f + 0.6f * u), H * 0.35f}, 1.0f - u, 2});
    for (int i = 0; i < 3; ++i) {   // a rolling set of hits for the overlay check in the menu
        const uint64_t period = 1800;
        const uint64_t age = (t + uint64_t(i) * 600) % period;
        esp::HitEntry h; h.t_ms = t - age; h.damage = 24 + i * 31; h.head = i == 2; h.part = i == 2 ? "Head" : i == 1 ? "Torso" : "Legs";
        h.name = "Player" + std::to_string(i + 1); h.weapon = "AKR"; h.on_screen = true;
        h.screen = {W * (0.3f + 0.17f * float(i)), H * 0.5f};
        snap->hits.push_back(std::move(h));
    }
    esp::DroppedWeapon d; d.screen = {W * 0.62f, H * 0.7f}; d.on_screen = true; d.distance_m = 9; d.ammo = 12; d.ammo_max = 30; d.name = "AWM"; d.category = 3;
    snap->dropped.push_back(d);
    snap->bomb.state = esp::BombInfo::Planted; snap->bomb.on_screen = true; snap->bomb.screen = {W * 0.5f, H * 0.2f};
    snap->bomb.seconds_left = 40.0f - std::fmod(float(t) / 1000.0f, 40.0f); snap->bomb.damage_hp = 64; snap->bomb.lethal = false;
    for (int f = 0; f < 2; ++f) {
        esp::FootstepEntry fe;
        fe.t_ms = t - uint64_t((t + uint64_t(f) * 900) % 2400);
        fe.teammate = (f == 1);
        fe.distance_m = 14.0f + 10.0f * float(f);
        fe.center_ok = true;
        fe.center = {W * (0.35f + 0.30f * float(f)), H * 0.78f};
        for (int k = 0; k < 16; ++k) {
            const float a = float(k) * (6.28318530718f / 16.0f);
            fe.ring[size_t(k)] = {fe.center.x + std::cos(a) * (W * 0.025f), fe.center.y + std::sin(a) * (H * 0.018f)};
            fe.ring_ok[size_t(k)] = 1;
        }
        snap->footsteps.push_back(std::move(fe));
    }
    out_.publish(std::move(snap));
    stats_.snapshots.fetch_add(1, std::memory_order_relaxed);
}

void WorldSource::on_footstep(uintptr_t system) {
    if (!footsteps_enabled_.load(std::memory_order_relaxed) || !system) return;
    uintptr_t pawn = 0, world = 0;
    if (!net_.read_ptr(system + 24, pawn) || !pawn
        || !net_.read_ptr(system + 32, world) || world != reader_.world()) return;
    for (const TrackedPlayer& t : reader_.players()) {
        if (t.is_local || t.pawn != pawn || !t.has_hp || t.hp <= 0) continue;
        esp::Vec3 pos{};
        if (!api_.transform_position(t.feet_tf, pos)) return;
        const bool teammate = t.has_actor && reader_.local_team() != 0 && t.team == reader_.local_team();
        std::lock_guard<std::mutex> lock(mu_);
        if (footstep_events_.size() >= 64) footstep_events_.erase(footstep_events_.begin());
        footstep_events_.push_back({pos, now_ms(), teammate});
        return;
    }
}

}  // namespace game
