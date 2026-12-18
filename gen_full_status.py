#!/usr/bin/env python3

# ================================================================================
# Community links:
# - @imguisource_bot
# - @ImGui_Source_FIXNEY (ImGui Source)
# - @il2cpp_src (shit src 🧨)
# ================================================================================

"""Writes docs/NUAR_FULL_STATUS.md: one file with every Nuar cheat function, its state in espFULL and where its code lies in deobf/named.c.
The per-key appendix is generated from deobf/cfg_key_offsets.json; statuses come from the RULES table below (hand-maintained)."""
import json, os, re, collections
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
keys = json.load(open(os.path.join(root, '..', 'deobf', 'cfg_key_offsets.json')))
OK, PART, NO, OWN = 'ПЕРЕНЕСЕНО', 'ЧАСТИЧНО', 'НЕ ВОССТАНОВЛЕНО', 'СВОЯ РЕАЛИЗАЦИЯ'
# (regex on key, status, where it lies in espFULL / what the Nuar code is)
RULES = [
 (r'^aim\.auto_knife', PART, 'core/auto_knife.{h,cpp}, core/trigger_control.*, game/trigger_{runtime,unity}.cpp (KnifeParameters 0x3C/0x5C, маски 81920/16400, задержка [0..250] мс, xws+0x32), ui/nuar/{aim,trigger}_bind.cpp; Nuar: sub_258A0F4/sub_26CBA88/sub_26CC19C; в игре не проверено'),
 (r'^aim\.auto_stop', PART, 'core/movement.{h,cpp} (auto_stop_solve, auto_stop_walk_speed), game/movement.cpp (hk_jump), game/aim_runtime.cpp, game/trigger_{runtime,unity}.cpp, ui/nuar/aim_bind.cpp; Nuar: sub_25559D0/sub_2558874; в игре не проверено'),
 (r'^aim\.auto_scope', PART, 'core/auto_scope.h, core/{aim,trigger}_control.*, game/aim_runtime.cpp, game/trigger_{runtime,unity}.cpp (xws+0x34/+0x3D, GunWithScopeParameters); Nuar: sub_256EE94/sub_256F550/sub_2571214; в игре не проверено'),
 (r'^aim\.', PART, 'core/aim_*.{h,cpp}, core/aim_motion.h, core/backtrack.{h,cpp}, game/aim_runtime.cpp, ui/nuar/aim_bind.cpp (wait_aim, hold [0..2], buffer, interpolation/extrapolation, backtrack [50 rec / 500 ms / 3 ms / 256 evals] перенесены/реализованы; серверный TickId не подменяется); Nuar: хук 0x256BD00, профиль 0x32A4 байт публикуется sub_2562B08'),
 (r'^trigger\.', PART, 'core/trigger_*.cpp, game/trigger_unity.cpp (включая delay_ms, wait_aim, buffer_shot, weapon_at_rest_percent); Nuar: sub_25FBB7C, sub_2585C08, sub_2586058, sub_2588DC0'),
 (r'^recoil\.no_spread', PART, 'core/spread_solve.h (sub_2582234), game/aim_runtime.cpp (Silent + standalone sub_257DDD4 с AccuracyContext+0x40), game/trigger_unity.cpp (sub_258196C/sub_258375C); в игре не проверено'),
 (r'^recoil\.', PART, 'core/recoil.cpp, game/aim_runtime.cpp, core/aim_control.cpp, docs/NUAR_CAMERA_RECOIL.md; Nuar: sub_256ADA8/sub_256B638/sub_256B924/sub_256B9B0/sub_256A920/sub_256AA98/sub_256E480/sub_256E344 + стык sub_256BD00; серия через BurstTracker; в игре не проверено'),
 (r'^(fov_rainbow|target_marker_rainbow)\.', PART, 'core/aim_control.{h,cpp}, ui/nuar/{aim_bind,pages}.cpp, main.cpp (HSV->RGB в draw_aim_feedback); в игре не проверено'),
 (r'^skins\.', PART, 'game/skin_hook.cpp, game/weapon_meta.h (weu.ukxb/nxww/hkxl + 8-записный откат), game/character_skin.{h,cpp} (wqv.azts/umrz, hfu.nzne, wqv.OnTermination, GCHandle, gloves_pattern), ui/nuar/{skin_data,catalog_profiles,menu}.cpp; в игре не проверено'),
 (r'^misc\.anti_aim', PART, 'core/anti_aim.cpp, game/anti_aim_*.cpp; Nuar: 0x251DBFC, 0x25190A0 (docs/ANTIAIM_ANALYSIS.md)'),
 (r'^misc\.ping', PART, 'core/misc_features.h, game/misc_features.{h,cpp}, tests/test_misc_features.cpp; хуки qnv.Write (0x83668CC) + pje.gvez (0xA971CE4); Nuar: sub_27581E8/sub_2759084; в игре не проверено'),
 (r'^misc\.name', PART, 'core/misc_features.h, game/misc_features.{h,cpp}, tests/test_misc_features.cpp; хук tbs.vfkd (0xA940C3C) + String.FastAllocateString (0x6909678); Nuar: sub_275476C; в игре не проверено'),
 (r'^misc\.chat', NO, 'нет; только загрузчик конфига (потребитель RPC в Nuar не найден)'),
 (r'^visuals\.(player_chams|teammate_chams|enemy_chams|own_player_chams|hands_chams|gloves_chams|weapon_chams|esp_only_heard|heard_duration)', PART,
     'core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены'),
 (r'^visuals\.(backtrack|afterimage)', PART, 'esp/draw_world.cpp (draw_ghosts), esp/renderer.cpp, game/world_source.cpp (история поз 3D + hit/kill afterimage), ui/nuar/bind.cpp; в игре не проверено'),
 (r'^visuals\.(footstep|footsteps|ally_footstep|enemy_footstep)', PART, 'esp/draw_world.cpp (draw_footsteps), game/world_source.cpp (on_footstep, хук gup.bacy 0xA4A0DEC), ui/nuar/bind.cpp; Nuar: sub_267F22C; в игре не проверено'),
 (r'^visuals\.grenade', PART, 'core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено'),
 (r'^visuals\.hit_sound', PART, 'tools/gen_hit_sounds.py + core/hit_sound.{h,cpp} + core/hit_sound_data.gen.h (все 15 оригинальных MP3 Nuar hit..cash декодированы в 44.1 кГц моно PCM), game/hit_sound.{h,cpp} (OpenSL ES), game/hit_feed.cpp (trigger_hit_sound), ui/nuar/{pages,bind}.cpp (off_2A6FDF8 + qword_87CA48); в игре не проверено'),
 (r'^visuals\.(damage_text|hit_marker|hit_log|hit_feedback)', PART, 'game/hit_feed.cpp (хук byn.hnav 0xA489654), core/hit_feed.h, esp/draw_hits.cpp (геометрия маркера, стэк урона, сегментный hit_log с hp_after по Nuar 0x2680F90/sub_2683040); в игре не проверено'),
 (r'^visuals\.(trail|jump_circle|particles)', PART, 'esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено'),
 (r'^visuals\.surface_info', PART, 'core/penetration.h, game/penetration.{h,cpp} (pen::surface_name 32 материала из off_2A31E58), esp/overlay_fx.cpp (карточка sub_25FEE58), ui/nuar/bind.cpp; в игре не проверено'),
 (r'^visuals\.map_geometry', NO, 'нет'),
 (r'^misc\.movement\.(enabled|strength)', PART, 'core/movement.cpp (air strafe, точная математика sub_2559308), game/movement.cpp (хук bni.baqa); docs/NUAR_MOVEMENT.md; в игре не проверено'),
 (r'^misc\.movement\.auto_jump', PART, 'game/movement.cpp (хук bni.oaow), core/movement.cpp: jump_ready; в игре не проверено'),
 (r'^misc\.movement\.(edge_jump|fast_stop)', PART, 'core/movement.{h,cpp} (edge_jump_should_trigger, fast_stop_solve), game/movement.{h,cpp} (hk_jump, 19 Unity/BCL RVA с проверкой прологов), tests/test_movement.cpp; Nuar: sub_2559CAC, sub_25559D0; в игре не проверено'),
 (r'^visuals\.(no_flash|no_smoke)', PART, 'game/view_effects.cpp, core/view_effects.h; Nuar: sub_262AA64 + хуки sub_262D5FC/sub_262D774 (HUD) + ufb.bkaq 0xA3B3648 (мировые частицы дыма WeaponId==92); в игре не проверено'),
 (r'^visuals\.(no_camera_shake|no_weapon_sway|hide_scope)', PART, 'game/camera_effects.cpp, core/camera_effects.h, docs/NUAR_CAMERA_RECOIL.md; Nuar: sub_26213A0 + sub_2622B0C / mnx.uoff sub_2627E1C + zah sub_2628350+sub_2628260 + sub_2627404 / sub_26286A8+sub_26289B0; второй scope-хук выведен, не подтверждён; в игре не проверено'),
 (r'^visuals\.remove_scope_zoom', PART, 'core/camera_effects.h (compute_camera_fov), game/camera_fx.cpp, game/camera_effects.cpp (local_scoped_for_camera), docs/NUAR_CAMERA_RECOIL.md; Nuar: sub_2626228/sub_26276AC/sub_26234A8; работает независимо от hide_scope; в игре не проверено'),
 (r'^visuals\.viewmodel', PART, 'core/camera_effects.h (viewmodel::ViewmodelController), game/camera_effects.cpp (apply_viewmodel), main.cpp, docs/NUAR_CAMERA_RECOIL.md; Nuar: публикатор sub_26395a0, исполнитель sub_262EA30 (yio+0x48 + GetBoneTransform(54) + rge.hgiz); в игре не проверено'),
 (r'^visuals\.custom_models', NO, 'нет (внешние DLC-паки контента wqv.azts/umrz + hfu.nzne + aro.zzzs 98–103 отсутствуют локально)'),
 (r'^visuals\.(head_dot|enemy_head_dot|avatar|hitbox|esp_soft_glow|background)', PART, 'esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp'),
 (r'^visuals\.hit_tracer', PART, 'esp/draw_tracers.cpp; Nuar: 0x267EE38; свечение приближено'),
 (r'^visuals\.(dropped_weapon|bomb)', PART, 'esp/draw_world.cpp; Nuar: 0x2694618, 0x2694C70; раскладка реконструирована (UNVERIFIED)'),
 (r'^visuals\.third_person', PART, 'core/third_person.cpp, game/third_person_*.cpp; Nuar: цепочка в docs/THIRD_PERSON_ANALYSIS.md'),
 (r'^visuals\.(sky|fullbright)', PART, 'game/camera_fx.{h,cpp} (Unity RenderSettings ambientMode/ambientLight/ambientIntensity/skybox, Camera.clearFlags), esp/postfx.cpp (sub_26B9E10); в игре не проверено'),
 (r'^visuals\.(camera_fov|world_stretch|fog|night_mode|bloom|color_|world_tint|crosshair|custom_crosshair|atmosphere)', OWN,
     'esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация'),
 (r'^visuals\.color_styles', NO, 'стили/rainbow цветов меню; не разобрано'),
 (r'^visuals\.(enabled|include_teammates|only_visible|box|skeleton|health|armor|name|distance|weapon|money|ping|loadout|snapline|offscreen|outline|text_|death_fade|scope_indicator|blind_indicator|reload_indicator|spawn_protection|full_health|low_health|enemy_(box|skeleton|snapline|arrow)|ally_color|player_esp_placements|esp_)', PART,
     'esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению'),
]
def classify(k):
    for rx, st, wh in RULES:
        if re.search(rx, k): return st, wh
    return 'НЕ КЛАССИФИЦИРОВАНО', ''
def family(k):
    best = None
    for o in keys:
        if o != k and (k.startswith(o + '_') or k.startswith(o + '.')) and (best is None or len(o) > len(best)): best = o
    return best or k
fam = collections.OrderedDict()
for k in keys:
    if k.startswith('aim.') or k.startswith('skins.weapons') or k.startswith('visuals.color_styles'):
        top = '.'.join(k.split('.')[:2])
    else: top = family(k)
    fam.setdefault(top, []).append(k)
rows = []
for f, ks in fam.items():
    offs = [keys[k]['off'] for k in ks if keys[k]['off'] is not None]
    st, wh = classify(f)
    rows.append((min(offs) if offs else 10**9, f, len(ks), (str(min(offs)) if min(offs) == max(offs) else f'{min(offs)}…{max(offs)}') if offs else '—', st, wh))
rows.sort()
cnt = collections.Counter(r[4] for r in rows)
appendix = ['| семейство ключей Nuar | ключей | смещения в cfg | состояние | где код |', '|---|---|---|---|---|']
for _, f, n, off, st, wh in rows: appendix.append(f'| `{f}` | {n} | {off} | {st} | {wh} |')
head = open(os.path.join(root, 'docs', 'NUAR_FULL_STATUS.head.md')).read()
out = head.replace('@@COUNTS@@', ', '.join(f'{k}: {v}' for k, v in cnt.most_common())).replace('@@APPENDIX@@', '\n'.join(appendix))
open(os.path.join(root, 'docs', 'NUAR_FULL_STATUS.md'), 'w').write(out)
print(cnt, len(rows), 'families')
