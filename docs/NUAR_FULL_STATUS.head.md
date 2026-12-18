# Nuar 1.1.0 (build 308) → espFULL: полный список функций, состояние и где лежит код

Дата: 2026-12-14. Всё получено **статически** (декомпилят `deobf/named.c`, 9104 функции, RVA нагрузки `libq7m4t8k2.so`). В игре и на телефоне новые правки не запускались.
Файл собирается скриптом `tools/gen_full_status.py` из шаблона `docs/NUAR_FULL_STATUS.head.md`; приложение (таблица всех 2028 ключей) генерируется из `deobf/cfg_key_offsets.json`.

## Легенда

| Метка | Значение |
|---|---|
| **ПЕРЕНЕСЕНО** | логика взята из декомпила и воспроизведена; проверено хост-тестами, **в игре не проверено** |
| **ЧАСТИЧНО** | часть логики перенесена, остальное в таблице ниже |
| **СВОЯ РЕАЛИЗАЦИЯ** | эффект сделан заново по смыслу меню, не переносом кода Nuar (значения, формулы и лимиты могут отличаться) |
| **НЕ ВОССТАНОВЛЕНО** | кода в espFULL нет |
| `[не найдено]` | в декомпиле код, который реально исполняет фичу, ещё не найден (для ряда фич место нашлось — см. п.10) |

Адреса `sub_XXXXXXX` / `0xXXXXXXX` ищутся в `deobf/named.c` по заголовку `// ==== 0xADDR size=…` (в нижнем регистре), номер строки указан там, где проверен.
Сводка по семействам ключей конфига (@@COUNTS@@).

## 0. Главная причина, почему многое «не найдено»

1. **Потребители конфига не читают его по смещению.** Смещение ключа встречается только в загрузчике `0x273745C` (ключ → смещение, named.c:2863962), в функциях-копировщиках конфига
   (`0x2725AC0` named.c:2846665 — все визуальные флаги; `0x2730960` :2858772; `0x271C688` :2837525; `0x2730718` :2858666; `0x2730010` :2858375) и в меню. Игровая логика читает уже
   **копии** (другие структуры) и **глобалы**. Пример: `sub_2562B08` (named.c:2509256) публикует профиль Aim (0x32A4 байт) в глобалы `byte_414ACD0…ACEC`, `dword_414AD00/04`; прямых читателей этих глобалов по имени в named.c нет
   (доступ через арифметику адресов).
2. **Игровые методы Nuar находит по реестру отпечатков** (272 записи, `docs/NUAR_HOOK_REGISTRY.md`). **Поправка к прежним заметкам:** статически заполнено не 17, а **221** запись, из них 143 однозначно сопоставлены методам игры
   (остальное — короткие геттеры Unity с одинаковым хешем). Пусты в файле только 51 (индексы 209–252, 254, 256–258, 269–271) — их доставляет загрузчик во время работы. Слоты `gm_idx_N` из `libro.so` — отдельный набор.
3. Часть методов Nuar находит по хэшу 16 замаскированных инструкций (FNV-1a64, дескриптор +0x58, resolver `sub_270E450`, хэш `sub_270F240`). Так подтверждён `off_33EBCF8 = jcj.oeys`.

## 1. Triggerbot

Файлы espFULL: `src/core/trigger_{control,timing,damage,spread,chance}.*`, `src/game/trigger_{runtime,unity}.cpp`, `src/ui/nuar/trigger_bind.cpp`. Тесты: `tests/test_trigger_*.cpp`. Заметки: `docs/TRIGGER_HELPERS_NOTES_20261207.md`, `docs/CHAMS_TRIGGER_RESTORE.md`.

| Функция | Состояние | Где лежит код Nuar |
|---|---|---|
| выстрел по лучу (Raycast, collider → HitBox, группы костей, HP/команда/дым/зум/земля) | ПЕРЕНЕСЕНО | `trigger_unity.cpp: trace()`; готовность атаки `fdn.usmt` |
| режимы прицел / точка Aim/Silent / оба | ПЕРЕНЕСЕНО | там же |
| задержка, реакция | ПЕРЕНЕСЕНО | `core/trigger_timing.*`; таймер 255874C |
| min_damage | ЧАСТИЧНО (нет проверки в игре) | формула `sub_25FBB7C` (урон по кости, кривая дистанции `AnimationCurve.Evaluate` 0x6A65E08, броня/ArmorPenetration); параметры оружия `sub_2586058` |
| hit chance | ЧАСТИЧНО (нет проверки в игре) | seed `Random.CreateFromIndex(tick)`, лучи `rax.ofug` 0x965B074 / `ahl.hsht` 0x965A570, решение `sub_2585C08`, интервал Вильсона 95%; `off_33EBCF8 = jcj.oeys` (0x965BDC0) |
| слоты `off_33EBD10`, `off_33EBD18` | определены по смыслу, **хэшем не подтверждены** | записи 202/203 в файле пусты |
| геттеры `qword_33EBD00`, `qword_33EBD08` | НЕ ВОССТАНОВЛЕНО | не определены |
| **walls (пробитие стен)** | ЧАСТИЧНО (в игре не проверено) | `core/penetration.h`, `game/penetration.{h,cpp}`, `game/trigger_unity.cpp` (хук `PenetrationConfiguration::Install` 0x965DD50, `SurfaceCaster::.ctor` 0x965A008 / `bfem` 0x965A078 с маской 81936, `PenetrationConfiguration::hser` 0x965A280, thin-маска `0x200F`, `falloff` в `damage_for_hit`); Nuar: `sub_25F89F0`/`sub_25F77DC`/`sub_25FA530`/`0x25FDxxx` |
| пауза при движении | ЧАСТИЧНО (в игре не проверено) | `core/trigger_control.*`, `game/trigger_unity.cpp`, `ui/nuar/trigger_bind.cpp` (`xws+0x28` move Vec2 > 1e-4) |
| порог weapon_at_rest_percent | ЧАСТИЧНО (в игре не проверено) | `core/trigger_spread.h` (`weapon_at_rest_ok`), `core/trigger_control.*`, `game/trigger_unity.cpp` (чтение `boe.RecoilProgress`/`RecoilActual`/`AccuracyMult`), `ui/nuar/{trigger_bind,pages}.cpp`; при 100% строгий порог Nuar `sub_2586058` (`recoil_sq <= 0.0025f`) |
| реальная фаза команды / shot binding / seed таймера | НЕ ПОДТВЕРЖДЕНО | требует проверки на устройстве |
| `trigger.delay_ms` (cfg 20072), `trigger.conditions.scoped_only` (20076) | ЧАСТИЧНО (`delay_ms` привязан в `trigger_bind.cpp` + `trigger_control.cpp`) | `trigger.delay_ms` передаётся как нижний порог задержки реакции |

## 2. Chams

Файлы: `src/core/chams_{glow,material,skeleton}.*`, `src/game/chams_{runtime,unity}.*`, `chams_build.gen.h`, `src/ui/nuar/chams_bind.*`. Заметки: `docs/CHAMS_SMOKE_NOTES_20261207.md`, `docs/CHAMS_TRIGGER_RESTORE.md`.

| Функция | Состояние | Где лежит код Nuar |
|---|---|---|
| девять стилей (Flat/Solid/Outline/Pearl/Rim/Glow/Wireframe/Grid/Metallic → `{0,1,4,5,7,8,6,9,10}`) | ПЕРЕНЕСЕНО | рецепт материалов `0x25AB54C` (264 случая) |
| bundle UnityFS (Surface/Wire/ChamsGlow/BacktrackSkeleton, 77 353 байта) | ПЕРЕНЕСЕНО | извлечён из нагрузки |
| glow (маска, H/V-blur, композиция) | ПЕРЕНЕСЕНО (без проверки на GPU) | kernel `0x25A4FEC` (519 случаев) |
| Skeleton-chams (полосы, сглаживание, 2 submesh) | ПЕРЕНЕСЕНО | сегмент `0x25C54E4` (800), полный `0x25C5D68` (120 поз) |
| «только слышимые» (шаги, выстрелы, FMOD) | ПЕРЕНЕСЕНО (срок слышимости фиксирован 2 с, это выбор адаптера) | `gup.bacy`, `xob.bajc`, `xob.oajm`, FMOD Start/SetParameterByName |
| таймер | ПЕРЕНЕСЕНО | `0x255874C` (1200 случаев) |
| подмена `sharedMaterials` и откат | ПЕРЕНЕСЕНО | свой код вокруг оригинальных материалов |
| **smoke-black/white композиция** | НЕ ВОССТАНОВЛЕНО (отключена в клонах материалов) | `sub_25A6824`, `sub_25A8628`, `sub_25A8080`; форматы RT известны, Clear-флаги и ориентацию нужно смотреть на GPU |
| **history / association pipeline** | ЧАСТИЧНО (история через `BakeMesh`/кости + 3D-слепки `world_source.cpp`) | оригинальный `0x25A...` использует сетевые snapshot'ы/RT Nuar |
| градиентные плоскости | НЕ ВОССТАНОВЛЕНО | там же |
| третья метка времени в heard-кэше | НЕ ВОССТАНОВЛЕНО | не найдена |
| точный жизненный цикл графических проходов | НЕ ПОДТВЕРЖДЕНО | нужен Huawei |

## 3. Aim / Silent

Файлы: `src/core/aim_*.{h,cpp}`, `src/game/aim_runtime.*`, `src/ui/nuar/aim_bind.cpp`. Документы: `docs/NUAR_AIM_RECOVERY.md`, `NUAR_AIM_HITBOXES.md`, `NUAR_AIM_MULTIPOINT.md`, `NUAR_SILENT_FRESH_POINT.md`.
Хук прицела Nuar: `0x256BD00` (`apr.ouni`); публикация профиля: `sub_2562B08` (named.c:2509256). Профили по категориям оружия: `aim.default/pistols/smgs/rifles/snipers/shotguns/heavy` (98 ключей каждый).

| Настройка | Состояние | Примечание |
|---|---|---|
| `aim.enabled`, `mode`, `hitbox`, `inertia`, `multipoint`, `random` | ЧАСТИЧНО | перенесено, в игре не подтверждено (`aim.random`: SplitMix64 `sub_256E480`/`sub_256E344`/`sub_256ADA8`, Unicorn 600/600) |
| `aim.return`, `first`, `ready`, `pause` | ЧАСТИЧНО | перенесено в `core/aim_control.*`, `game/aim_runtime.*`, `ui/nuar/aim_bind.cpp` (`aim.return`: 80 мс плавный возврат `sub_256BD00` LABEL_195; `aim.ready`: `fdn.usmt` slot 4; `aim.pause`: прыжок `cwp+96/+108` и движение `xws+0x28`; `aim.first`: урон / прямая видимость); в игре не проверено |
| `aim.extrapolation`, `aim.interpolation` | ЧАСТИЧНО | `core/aim_motion.h` (`TargetMotionTracker` сглаживания/упреждения с защитой от телепортов), `game/aim_runtime.cpp`, `ui/nuar/aim_bind.cpp`; в игре не проверено |
| `aim.backtrack` | ЧАСТИЧНО | `core/backtrack.{h,cpp}` + `aim_runtime.cpp` (история 50 записей / 500 мс, `dt` `[0.0041667, 0.1]` с, бюджет 3 мс / 256 оценок, поиск 6 записей, как в Nuar `sub_252CDEC`/`sub_252DE2C`; серверный `TickId` не подменяется, в игре не проверено) |
| `aim.wait_aim`, `aim.hold`, `aim.buffer` | ЧАСТИЧНО | перенесено в `core/aim_control.*`, `core/trigger_control.*`, `game/{aim_runtime,trigger_unity}.cpp`, `ui/nuar/{aim,trigger}_bind.cpp` (`hold`: окно 48/96 мс; `buffer`: удержание цели до 96 мс; `wait_aim`: ожидание доводки ≤ 1.25°); в игре не проверено |
| `aim.min_damage`, `aim.walls` (пробитие) | ЧАСТИЧНО | перенесено в `core/penetration.h`, `game/penetration.*`, `core/aim_control.*`, `game/aim_runtime.cpp` (`SurfaceCaster::bfem` 0x4000 + `PenetrationConfiguration::hser` + `trigger::damage_for_hit` в `on_local` и `capture`); в игре не проверено |
| `aim.recoil` | ЧАСТИЧНО | перенесено в `core/recoil.*` + `game/aim_runtime.*` (`sub_256ADA8` + ветка серии `start_after_shots > 0` + `sub_256BD00`/`sub_256A920` + `g_camera_recoil_offset`, Unicorn 1500/1500; `BurstTracker` адаптирован, в игре не проверено) |
| `aim.spread` | ЧАСТИЧНО | перенесено как в Nuar: 1-шаговый сдвиг + 2D Newton-Raphson `core/spread_solve.h` (`sub_2582234`), Silent Aim + standalone No Spread (`sub_257DDD4(v203,0,1)` с обнулением `AccuracyContext+0x40`) в `AimRuntime::capture`, плюс предсказанные лучи разброса в Triggerbot (`sub_258196C`, `trigger_unity.cpp`); в игре не проверено |
| `aim.auto_knife` / `auto.knife` | ЧАСТИЧНО | `core/auto_knife.{h,cpp}`, `game/trigger_{runtime,unity}.cpp` (`KnifeParameters` 0x3C/0x5C, маски 81920/16400, задержка [0..250] мс, `xws+0x32 = 1`), `ui/nuar/{aim,trigger}_bind.cpp`; Nuar: `sub_258A0F4`/`sub_26CBA88`/`sub_26CC19C`; в игре не проверено |

## 4. Auto (автоматические действия)

| Функция | Состояние | Где лежит |
|---|---|---|
| `auto.scope` | ЧАСТИЧНО (в игре не проверено) | `core/auto_scope.h`, `core/{aim,trigger}_control.*`, `game/aim_runtime.*`, `game/trigger_{runtime,unity}.cpp`, `ui/nuar/{aim,trigger}_bind.cpp`; Nuar: `sub_256EE94`/`sub_256F550`/`sub_2571214` (`GunWithScopeParameters`, `xws+0x34/+0x3D`, удержание выстрела до `boe+0x94 == 1`) |
| `auto.stop` и `auto.stop.mode/react/on_target/lead/jump/between/crouch/on_shot` | ЧАСТИЧНО (в игре не проверено) | `core/movement.{h,cpp}` (`auto_stop_walk_speed`, `auto_stop_solve`), `game/movement.{h,cpp}` (`hk_jump`), `game/aim_runtime.cpp`, `game/trigger_{runtime,unity}.cpp`, `ui/nuar/aim_bind.cpp`, `main.cpp`; Nuar: `sub_25559D0`/`sub_2558874` |
| `auto.knife` | ЧАСТИЧНО (в игре не проверено) | см. п.3 (`core/auto_knife.*`, `game/trigger_unity.cpp`) |

## 5. Anti-aim, Third Person, Skinchanger

| Функция | Состояние | Где лежит |
|---|---|---|
| Anti-aim (pitch/yaw, jitter/spin/custom) | ЧАСТИЧНО | `core/anti_aim.cpp`, `game/anti_aim_*.cpp`; Nuar: движение `0x251DBFC` (300 пар совпали побитово), автомат оружия `0x25190A0` (294 случая); не восстановлены внутренние temporal/association-хелперы |
| Third Person (камера, углы модели) | ЧАСТИЧНО | `core/third_person.cpp`, `game/third_person_*`; цепочка в `docs/THIRD_PERSON_ANALYSIS.md`; локальные ветки hitboxes добавлены (`hitbox_targets & 4`) |
| Skinchanger (оружие) | ЧАСТИЧНО (в игре новая версия не проверена) | `game/skin_hook.cpp`, `game/weapon_meta.h`, `game/skin_override.h`; Nuar: `sub_274CA00`/`sub_274CBB4`/`sub_274EB70`/`sub_274F198`, хук `ubg.vhzb` (`0xA3AF04C`), `weu.ukxb`/`weu.nxww`/`weu.hkxl`, 8-записный откат с защитой от коллизий, без правки `lqg.hmij` (см. `docs/NUAR_SKINCHANGER.md`) |
| Skinchanger (персонаж, `skins.character`) | ЧАСТИЧНО (в игре не проверено) | `game/character_skin.{h,cpp}`, `ui/nuar/{catalog_profiles,menu}.cpp`, `main.cpp`; Nuar: `sub_271A928`/`sub_271ABDC`/`sub_271B13C`/`sub_271B4CC`/`sub_271B908`, стартовые хуки `wqv.azts`/`hfu.nzne`/`wqv.OnTermination`, `wqv.umrz(wqv,0,0)`, `aro.gmzx`/`aro.zzzs`, `GCHandle.Alloc/Free`, `skn.gloves_pattern` |

## 6. Движение и «misc»

Конфиг: `misc.movement` — enabled 17208, strength 17212, edge_jump 17216, auto_jump 17217, fast_stop 17218. Копируется в `0x2725AC0`, `0x2730960`, `0x271C688`, загружается `0x273745C`, меню — named.c ≈2943440.

| Функция | Состояние | Где лежит код |
|---|---|---|
| Air strafe | ЧАСТИЧНО (математика точная, в игре не проверено) | `core/movement.cpp: air_strafe`, `game/movement.cpp: hk_air` (хук `bni.baqa` 0xAA04CB4); Nuar: `sub_2559308`, `sub_255522C` (:2499195), публикатор `sub_25557F0`; `docs/NUAR_MOVEMENT.md` |
| Bhop / auto_jump | ЧАСТИЧНО (в игре не проверено) | `game/movement.cpp: hk_jump` (хук `bni.oaow` 0xA9FBE54), `core/movement.cpp: jump_ready`; Nuar: `sub_2559810` |
| Edge jump | ЧАСТИЧНО (в игре не проверено) | `core/movement.{h,cpp}` (`predict_horizontal_step`, `edge_jump_should_trigger`), `game/movement.cpp` (`try_edge_jump` + 19 Unity/BCL RVA), `tests/test_movement.cpp`; Nuar: `sub_2559CAC`; `docs/NUAR_MOVEMENT.md` |
| Fast stop | ЧАСТИЧНО (в игре не проверено) | `core/movement.{h,cpp}` (`fast_stop_solve`, `clamp_move_to_speed`, `scale_move_input`), `game/movement.cpp` (`hk_jump`), `tests/test_movement.cpp`; Nuar: `sub_25559D0`/`sub_2558944`/`sub_2557CAC`/`sub_2557ED4`; `docs/NUAR_MOVEMENT.md` |
| Fake ping (`misc.ping`, 17240+) | ЧАСТИЧНО (в игре не проверено) | `core/misc_features.h`, `game/misc_features.{h,cpp}`, `tests/test_misc_features.cpp`; хуки `qnv.Write` (0x83668CC) + `pje.gvez` (0xA971CE4); Nuar: `sub_27581E8` / `sub_2759084` |
| Fake name (`misc.name`, 17264) | ЧАСТИЧНО (в игре не проверено) | `core/misc_features.h`, `game/misc_features.{h,cpp}`, `tests/test_misc_features.cpp`; хук `tbs.vfkd` (0xA940C3C) + `String.FastAllocateString` (0x6909678); Nuar: `sub_275476C` |
| Chat (`misc.chat`, 17328) | НЕ ВОССТАНОВЛЕНО | только загрузчик (потребитель RPC в Nuar отсутствует) |
| Autoaccept | ЧАСТИЧНО (в игре не проверено) | `core/misc_features.h`, `game/misc_features.{h,cpp}`, `tests/test_misc_features.cpp`; хуки `td.OnStart` (0xAB759BC) / `td.kwu` (0xAB71F40) → `Button.Press` (0x8FE63A0); Nuar: `sub_27500A0` / `sub_2751ACC` |
| Recoil (`recoil.enabled/no_spread/smoothing_percent`, 20060–20068) | ЧАСТИЧНО (в игре не проверено) | `core/recoil.*`, `core/spread_solve.h`, `game/aim_runtime.*`, `game/trigger_unity.cpp`; `sub_256ADA8`, `sub_26BFFBC`, `sub_2561900`, `sub_256BD00`, `sub_2582234`, `sub_257DDD4`, `sub_258196C`; см. `docs/NUAR_CAMERA_RECOIL.md` |
| Rainbow-эффекты FOV и маркера цели | ЧАСТИЧНО (в игре не проверено) | `core/aim_control.{h,cpp}`, `ui/nuar/{aim_bind,pages}.cpp`, `main.cpp` (`aim.fov_rainbow`, `aim.target_rainbow`, HSV→RGB в `draw_aim_feedback`) |

## 7. ESP

Порядок диспетчера Nuar `0x263A9C0` (named.c, снимок из тройного буфера): трассеры → шаги / гранаты → игроки → выпавшее оружие → бомба → остальные проходы.

| Проход | Состояние | espFULL | Nuar |
|---|---|---|---|
| Проекция, запись игрока на экране, 3D-бокс | ПЕРЕНЕСЕНО | `core/projection.cpp` | `0x26FF200`, `0x26FFC24`, `0x26FF3E4` |
| Трассеры (`hit_tracer`) | ЧАСТИЧНО (свечение приближено) | `esp/draw_tracers.cpp` | `0x267EE38` |
| Шаги (`footsteps`, `vis.steps`) | ЧАСТИЧНО (в игре не проверено) | `esp/snapshot.h`, `esp/draw_world.cpp` (`draw_footsteps`), `game/world_source.cpp` (`on_footstep`), `main.cpp` (`hk_footstep`), `ui/nuar/bind.cpp` | `0x267F22C` |
| Гранаты (`grenade_helper`, траектория, зоны) | ЧАСТИЧНО (в игре не проверено) | `core/grenades.*`, `game/grenades.*`, `esp/draw_grenades.cpp`, `tests/test_grenades.cpp` | `0x267F89C`, `0x2696294` |
| hit marker / damage text / hit log + hit sound | ЧАСТИЧНО (15 хитсаундов + геометрия маркера/урона/логов перенесены по декомпилу; в игре не проверено) | `game/hit_feed.cpp`, `tools/gen_hit_sounds.py`, `core/hit_sound_data.gen.h`, `core/hit_feed.h`, `esp/draw_hits.cpp`, `ui/nuar/{pages,bind}.cpp` | `0x2680F90`, `sub_2683040`, `sub_25E3938`, `off_2A51CD8`, `sub_271A0F4` |
| Рамка, сглаженные полосы (`1-exp(-18*dt)`), пилюли (`0.18*h`), 3D-хитбоксы (включая self), подписи, индикаторы (`spawn_protect` `umw+0x10`), avatar, soft_glow, head_dot, скелет (`Animator.GetBoneTransform`), снапленты, offscreen, loadout, 2D-радар | ЧАСТИЧНО (отрисовка приближена к Nuar; `vis.st_blind` не читается с удалённых пешек; `head_dot` выведен в `details.cpp`/`bind.cpp`) | `esp/draw_players.cpp`, `esp/overlay_fx.cpp`, `game/player_reader.cpp`, `game/world_source.cpp`, `ui/nuar/{details,bind}.cpp` | `0x2685D60`, `0x2684694`, `0x268B378`, `0x268DC44`, `0x268E65C`, `0x2692E08` |
| Индикатор прострела и поверхность (`cam.wallbang`, `surface_info`) | ЧАСТИЧНО (в игре не проверено) | `core/penetration.h`, `game/penetration.{h,cpp}` (32 материала из `off_2A31E58`), `esp/overlay_fx.cpp` (`sub_25FEE58`), `ui/nuar/bind.cpp` | `sub_25FA530`, `sub_25FEE58` |
|Выпавшее оружие | ЧАСТИЧНО (раскладка реконструирована, UNVERIFIED) | `esp/draw_world.cpp` | `0x2694618` |
| Бомба | ЧАСТИЧНО (часть точная) | там же | `0x2694C70` |
| Trails, Jump circles, Backtrack ghosts, Afterimage, Particles | ЧАСТИЧНО (перенесены и привязаны; в игре не проверено) | `esp/draw_world.cpp`, `esp/renderer.cpp`, `game/world_source.cpp`, `ui/nuar/bind.cpp` | `0x260D2C0`, `0x26130F8`, `0x25E88F4`, `0x2683500` |
| `map_geometry` (`14088..14132` — только конфиг в `named.c`, рендер-потребитель отсутствует, как и в `misc.chat`; `0x268408C` — это 2D-скелеты `asc_863780`) | НЕ ВОССТАНОВЛЕНО (`visuals.map_geometry`) | — | — |
| Меню предпросмотра ESP | — | — | `4_esp_preview_menu.c` (1956 функций) |

Данные о мире: игроки находятся сканом кучи по классу `apr` (`game/player_finder` / `world_source`); видимость, трассеры, выпавшее оружие и бомба идут через `game/net_world.*` — см. `docs/MISSING.md`.

## 8. Камера и мир (приближено к Nuar / своя реализация)

`esp/world_fx.h` (WorldFx), `esp/postfx.cpp` (`world_tint`/`night_mode` перенесены на формулу `sub_26B9E10`, bloom/grading — своя реализация), `game/camera_fx.{h,cpp}` (`sky`/`fullbright` с Unity `RenderSettings` & `Camera.clearFlags`, с сохранением и откатом оригиналов; FOV, stretch, fog), `esp/overlay_fx.cpp` (crosshair, weather ≈ `atmosphere`).

| Функция | Состояние |
|---|---|
| `night_mode`, `world_tint`, `sky`, `fullbright` | ЧАСТИЧНО (приведено к `sub_26B9E10` и `UnityEngine.RenderSettings`/`Camera`, в игре не проверено) |
| `fov`, `stretch`, `fog`, `bloom`, `color grading`, `crosshair`, `weather` | СВОЯ РЕАЛИЗАЦИЯ |
| `no_flash`, `no_smoke` (HUD + мировые частицы дыма `ufb.bkaq`) | ПЕРЕНЕСЕНО, в игре не проверено (`core/view_effects.h`, `game/view_effects.cpp`) |
| `hide_scope`, `no_camera_shake` (`zah` + `mnx.uoff` + `g_camera_recoil_offset`), `no_weapon_sway` | ПЕРЕНЕСЕНО, в игре не проверено (`game/camera_effects.cpp`, `docs/NUAR_CAMERA_RECOIL.md`) |
| `remove_scope_zoom` | ПЕРЕНЕСЕНО, в игре не проверено (`core/camera_effects.h` `sub_2626228`, `game/camera_fx.cpp`, `docs/NUAR_CAMERA_RECOIL.md`) |
| `viewmodel` x/y/z/fov | ПЕРЕНЕСЕНО, в игре не проверено (`core/camera_effects.h` + `game/camera_effects.cpp`, `sub_26395A0` → `sub_262EA30`, `docs/NUAR_CAMERA_RECOIL.md`) |
| `custom_models` / смена моделей | НЕ ВОССТАНОВЛЕНО (внешние DLC-паки `wqv.azts/umrz` + `hfu.nzne`, хуки `98..103`) |

## 9. Что именно мешает закрыть список (по убыванию пользы)

1. Неперенесённые или зависящие от отсутствующих DLC-ассетов / не найденных потребителей в Nuar: `custom_models` (отсутствуют внешние DLC-бандлы сторонних 3D-моделей), `misc.chat` (нет RPC-потребителя в `named.c`), `visuals.map_geometry` (нет рендер-потребителя в `named.c`), Chams smoke/gradient, `vis.st_blind` для удалённых игроков.
2. Chams smoke/history: нужен GPU для проверки Clear-флагов и ориентации.
3. Проверка в игре: ничего из перенесённого на устройстве Huawei PLQ110 не запускалось (ADB-устройство не подключено).

## 10. Найденные потребители (обновление 2026-12-09, статически)

Метод: реестр отпечатков (272 записи, `docs/NUAR_HOOK_REGISTRY.md`) даёт, какие методы игры Nuar резолвит; функции, которые зовут `sub_2717D30(N)`, — это установщики хуков; конфиг в игровой код попадает не по смещению, а через
**публикующую функцию**, которая раскладывает поля по глобалам/битовым маскам, а хуки читают эти глобалы. Приведённые адреса — функции и строки `named.c`; «что делает» — по структуре кода, **не проверено на устройстве**.

| Функция | Где лежит код | Что установлено |
|---|---|---|
| **no_flash, no_smoke** — **ПЕРЕНЕСЕНО (HUD + мировые частицы дыма), 07–08.12.2026** в `src/game/view_effects.{h,cpp}`, `src/core/view_effects.h`, тест `tests/test_view_effects.cpp`; не проверено в игре | публикатор `sub_262AA64` (:2647925): `dword_441AE10` = no_flash (бит0) \| no_smoke (бит1); установщик `sub_262E454` (:2650163) хукает `GrenadeBlindEffectView.tsbv` (160), `GrenadeSmokeEffectView.afei` (161), `ufb.bkaq` (163, мировые частицы дыма `WeaponId==92`) | скрытие HUD через `gsbl`/`tsed` + `SmokeWorldHider` (`Component.get_gameObject` + `GameObject.SetActive`) |
| **hide_scope, remove_scope_zoom, no_camera_shake, no_weapon_sway** — **ПЕРЕНЕСЕНО (07–08.12.2026)** в `core/camera_effects.h`, `game/camera_effects.{h,cpp}`, `game/camera_fx.cpp`; в игре не проверено | публикатор `sub_26213A0` (:2642234); FOV/зум `sub_2625D44`, `sub_2626228`, `sub_26276AC`, `sub_26234A8`; прицел `SniperScopeComponent.alfg` (84), тряска `mnx.uoff` (85, `sub_2627E1C`) + `zah.LateTick` (86) + `Animator.Play` + `sub_2627404` (`g_camera_recoil_offset`), покачивание `rjd.umdj`/`umed` (96/97) | подробно `docs/NUAR_CAMERA_RECOIL.md` |
| **viewmodel x/y/z/fov** — **ПЕРЕНЕСЕНО (08.12.2026)** в `core/camera_effects.h`, `game/camera_effects.cpp`; в игре не проверено | публикатор `sub_26395A0` (:2659804 → `2E411D0…E4`), потребитель `sub_262EA30` (:2650463, из `sub_2631EA0`): FOV в `ArmsCamera` `yio+0x48`, позиция через `ziy+0x30 → +0x30 → Animator.GetBoneTransform(54)` + `rge.hgiz` | подробно `docs/NUAR_CAMERA_RECOIL.md` |
| **hit marker / hit log / damage text / hit sound** — ПОРТИРОВАНО частично (`hit_sound` полностью извлечён); в игре не проверено | события урона `sub_25E55C4` → `byn.hnav(DamageData&)` (176, `sub_25E3938`) → `game/hit_feed.cpp`; звук `tools/gen_hit_sounds.py` → `core/hit_sound_data.gen.h` + `core/hit_sound.*` + `game/hit_sound.*` (все 15 MP3 Nuar `hit`..`cash`, `off_2A51CD8`, маппинг UI `off_2A6FDF8` + `qword_87CA48`, воспроизведение через OpenSL ES) | отрисовка хитмаркера/урона/логов (`esp/draw_hits.cpp`) своя; 15 хитсаундов и таблица выбора соответствуют Nuar 1.1.0 |
| **Шаги (`vis.steps`)** — **ПЕРЕНЕСЕНО (09.12.2026)** в `esp/snapshot.h`, `esp/draw_world.cpp`, `game/world_source.{h,cpp}`, `main.cpp` (`hk_footstep`), `ui/nuar/bind.cpp`; в игре не проверено | проход Nuar `0x267F22C`; источник шагов `gup.bacy` (`0xA4A0DEC`) | 16-сегментные кольца на земле с фильтрацией enemy/ally, радиусом, дальностью и затуханием |
| **Grenade helper (траектория и зоны)** — **ПЕРЕНЕСЕНО** в `core/grenades.*`, `game/grenades.*`, `esp/draw_grenades.cpp`, тест `tests/test_grenades.cpp`; в игре не проверено | `sub_25D5ABC` (`mrh.uusl`, `mrh.LateTick`, `aha.belg`), отрисовка `0x267F89C`, `0x2696294` | |
| **Autoaccept (принять матч)** — **ПЕРЕНЕСЕНО (08.12.2026)** в `core/misc_features.h`, `game/misc_features.{h,cpp}`; в игре не проверено | `sub_27500A0` (:2883781) / `sub_2751ACC`: `td.OnStart` (187, 0xAB759BC), `td.kwu` (188, 0xAB71F40), `UnityEngine.UI.Button.Press` (191, 0x8FE63A0) | автонажатие `_confirmButton` (`td+0x50 -> +0xA0`) |
| **Fake name** — **ПЕРЕНЕСЕНО (08.12.2026)** в `core/misc_features.h`, `game/misc_features.{h,cpp}`; в игре не проверено | `sub_275476C` (:2887233): `tbs.vfkd(ConnectionUserData&) → byte[]` (23, 0xA940C3C) + `String.FastAllocateString` (64, 0x6909678) | подмена UTF-16 имени в `ConnectionUserData` |
| **Fake ping** — **ПЕРЕНЕСЕНО (08.12.2026)** в `core/misc_features.h`, `game/misc_features.{h,cpp}`; в игре не проверено | `sub_27581E8` (:2890670) / `sub_2759084`: `qnv.Write` (21, 0x83668CC) + `pje.gvez` (22, 0xA971CE4) | подмена пинга в `ClientPacket+0x04` и `PlayerStatisticData+0x08` |
| **Custom models** | `sub_271A928` (:2836313): `wqv.azts/umrz`, `hfu.nzne` (пакеты контента + VideoSettings), `aro.zzzs` (98–103) | |
| **Walls (пробитие)** — **ПЕРЕНЕСЕНО (09.12.2026)** в `core/penetration.h`, `game/penetration.{h,cpp}`, `game/trigger_unity.cpp`, `game/aim_runtime.cpp`, тест `tests/test_penetration.cpp`; в игре не проверено | `sub_25F89F0`: хук `PenetrationConfiguration.Install` (152, 0x965DD50, `sub_25F77DC`); `SurfaceCaster::.ctor` (155, 0x965A008), `SurfaceCaster::bfem` (156, 0x965A078), `PenetrationConfiguration::hser` (157, 0x965A280) | симуляция `0x4000` (Aim) и `81936` (Trigger), thin-маска `0x200F`, `falloff` в `trigger::damage_for_hit` |
| **Movement (air strafe, bhop, edge jump, fast stop, auto stop)** — **ПЕРЕНЕСЕНО (09.12.2026)** в `core/movement.{h,cpp}`, `game/movement.{h,cpp}`, `ui/nuar/aim_bind.cpp`, тест `tests/test_movement.cpp`; в игре не проверено | публикатор `sub_25557F0`, хуки `bni.baqa` → `sub_255522C`, `bni.oaow` → `sub_2559810`, `edge_jump` `sub_2559CAC` + 19 Unity/BCL RVA с проверкой прологов, `fast_stop`/`auto.stop` `sub_25559D0`/`sub_2558874`/`sub_2558944`/`sub_2557CAC`/`sub_2557ED4` | подробно `docs/NUAR_MOVEMENT.md` |
| **Auto scope (`auto.scope`)** — **ПЕРЕНЕСЕНО (09.12.2026)** в `core/auto_scope.h`, `core/{aim,trigger}_control.*`, `game/aim_runtime.*`, `game/trigger_{runtime,unity}.cpp`, `ui/nuar/{aim,trigger}_bind.cpp`; в игре не проверено | `sub_256EE94`, `sub_256F550`, `sub_2571214`, `sub_25713D4` (`GunWithScopeParameters`, `xws+0x34/+0x3D`, `boe+0x94 == 1`) | импульс зума `xws+0x34` с кулдауном 250 мс и удержанием выстрела до входа в зум |
| **Не используются из реестра** | 51 запись пуста в файле (209–252 и др.) — их присылает загрузчик в рантайме; возможно, среди них и недостающие хуки | |

## Приложение: все 2028 ключей конфига Nuar по семействам

Смещения — в конфиге Nuar (`cfg_key_offsets.json`); `—` означает, что у ключа смещение не определено (цветовые поля читаются отдельной структурой).
Состояние определено правилами в `tools/gen_full_status.py` (по префиксу ключа, не по построчной проверке кода: для `ЧАСТИЧНО` смотрите разделы 1–8).

@@APPENDIX@@
