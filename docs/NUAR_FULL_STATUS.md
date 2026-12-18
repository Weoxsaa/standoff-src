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
Сводка по семействам ключей конфига (ЧАСТИЧНО: 334, СВОЯ РЕАЛИЗАЦИЯ: 27, НЕ ВОССТАНОВЛЕНО: 11).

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

| семейство ключей Nuar | ключей | смещения в cfg | состояние | где код |
|---|---|---|---|---|
| `aim.default` | 88 | 0…352 | ЧАСТИЧНО | core/aim_*.{h,cpp}, core/aim_motion.h, core/backtrack.{h,cpp}, game/aim_runtime.cpp, ui/nuar/aim_bind.cpp (wait_aim, hold [0..2], buffer, interpolation/extrapolation, backtrack [50 rec / 500 ms / 3 ms / 256 evals] перенесены/реализованы; серверный TickId не подменяется); Nuar: хук 0x256BD00, профиль 0x32A4 байт публикуется sub_2562B08 |
| `aim.pistols` | 98 | 188…18392 | ЧАСТИЧНО | core/aim_*.{h,cpp}, core/aim_motion.h, core/backtrack.{h,cpp}, game/aim_runtime.cpp, ui/nuar/aim_bind.cpp (wait_aim, hold [0..2], buffer, interpolation/extrapolation, backtrack [50 rec / 500 ms / 3 ms / 256 evals] перенесены/реализованы; серверный TickId не подменяется); Nuar: хук 0x256BD00, профиль 0x32A4 байт публикуется sub_2562B08 |
| `aim.smgs` | 98 | 244…1072 | ЧАСТИЧНО | core/aim_*.{h,cpp}, core/aim_motion.h, core/backtrack.{h,cpp}, game/aim_runtime.cpp, ui/nuar/aim_bind.cpp (wait_aim, hold [0..2], buffer, interpolation/extrapolation, backtrack [50 rec / 500 ms / 3 ms / 256 evals] перенесены/реализованы; серверный TickId не подменяется); Nuar: хук 0x256BD00, профиль 0x32A4 байт публикуется sub_2562B08 |
| `aim.rifles` | 98 | 604…1432 | ЧАСТИЧНО | core/aim_*.{h,cpp}, core/aim_motion.h, core/backtrack.{h,cpp}, game/aim_runtime.cpp, ui/nuar/aim_bind.cpp (wait_aim, hold [0..2], buffer, interpolation/extrapolation, backtrack [50 rec / 500 ms / 3 ms / 256 evals] перенесены/реализованы; серверный TickId не подменяется); Nuar: хук 0x256BD00, профиль 0x32A4 байт публикуется sub_2562B08 |
| `aim.snipers` | 98 | 964…1792 | ЧАСТИЧНО | core/aim_*.{h,cpp}, core/aim_motion.h, core/backtrack.{h,cpp}, game/aim_runtime.cpp, ui/nuar/aim_bind.cpp (wait_aim, hold [0..2], buffer, interpolation/extrapolation, backtrack [50 rec / 500 ms / 3 ms / 256 evals] перенесены/реализованы; серверный TickId не подменяется); Nuar: хук 0x256BD00, профиль 0x32A4 байт публикуется sub_2562B08 |
| `aim.shotguns` | 98 | 1324…2152 | ЧАСТИЧНО | core/aim_*.{h,cpp}, core/aim_motion.h, core/backtrack.{h,cpp}, game/aim_runtime.cpp, ui/nuar/aim_bind.cpp (wait_aim, hold [0..2], buffer, interpolation/extrapolation, backtrack [50 rec / 500 ms / 3 ms / 256 evals] перенесены/реализованы; серверный TickId не подменяется); Nuar: хук 0x256BD00, профиль 0x32A4 байт публикуется sub_2562B08 |
| `aim.heavy` | 98 | 1684…2512 | ЧАСТИЧНО | core/aim_*.{h,cpp}, core/aim_motion.h, core/backtrack.{h,cpp}, game/aim_runtime.cpp, ui/nuar/aim_bind.cpp (wait_aim, hold [0..2], buffer, interpolation/extrapolation, backtrack [50 rec / 500 ms / 3 ms / 256 evals] перенесены/реализованы; серверный TickId не подменяется); Nuar: хук 0x256BD00, профиль 0x32A4 байт публикуется sub_2562B08 |
| `visuals.ally_color` | 5 | 2044…2056 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.enemy_box_visible_color` | 5 | 2348…2360 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.enemy_box_hidden_color` | 5 | 2404…2416 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `aim.auto_knife` | 2 | 12956…12960 | ЧАСТИЧНО | core/auto_knife.{h,cpp}, core/trigger_control.*, game/trigger_{runtime,unity}.cpp (KnifeParameters 0x3C/0x5C, маски 81920/16400, задержка [0..250] мс, xws+0x32), ui/nuar/{aim,trigger}_bind.cpp; Nuar: sub_258A0F4/sub_26CBA88/sub_26CC19C; в игре не проверено |
| `visuals.enabled` | 1 | 12964 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.include_teammates` | 1 | 12965 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.only_visible` | 1 | 12984 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.esp_only_heard` | 1 | 12985 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.player_chams` | 18 | 12986…13228 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.heard_duration` | 1 | 12988 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.custom_models.remote_enabled` | 1 | 12992 | НЕ ВОССТАНОВЛЕНО | нет (внешние DLC-паки контента wqv.azts/umrz + hfu.nzne + aro.zzzs 98–103 отсутствуют локально) |
| `visuals.custom_models.remote_targets` | 1 | 12996 | НЕ ВОССТАНОВЛЕНО | нет (внешние DLC-паки контента wqv.azts/umrz + hfu.nzne + aro.zzzs 98–103 отсутствуют локально) |
| `visuals.custom_models.local_enabled` | 1 | 13004 | НЕ ВОССТАНОВЛЕНО | нет (внешние DLC-паки контента wqv.azts/umrz + hfu.nzne + aro.zzzs 98–103 отсутствуют локально) |
| `visuals.player_chams_appearance.metallic` | 1 | 13040 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.player_chams_appearance.animation` | 2 | 13068…13072 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.player_chams_appearance.soft_glow` | 2 | 13080…13084 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.teammate_chams_through_walls` | 1 | 13088 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.teammate_chams_appearance.style` | 1 | 13092 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.teammate_chams_appearance.rendering` | 1 | 13096 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.teammate_chams_appearance.outline_width` | 1 | 13100 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.teammate_chams_appearance.solid_shading` | 1 | 13104 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.teammate_chams_appearance.pearl_gloss` | 1 | 13108 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.teammate_chams_appearance.metallic` | 2 | 13112…13116 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.teammate_chams_appearance.rim_width` | 1 | 13120 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.teammate_chams_appearance.glow_width` | 1 | 13124 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.teammate_chams_appearance.glow_fill` | 1 | 13128 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.teammate_chams_appearance.grid_scale` | 1 | 13132 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.teammate_chams_appearance.grid_thickness` | 1 | 13136 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.teammate_chams_appearance.animation` | 3 | 13140…13148 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.teammate_chams_appearance.soft_glow` | 3 | 13152…13160 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.teammate_chams_wall_rim_width` | 1 | 13232 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.own_player_chams.enabled` | 1 | 13236 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.own_player_chams.color` | 8 | 13256…19388 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.own_player_chams.appearance.style` | 1 | 13276 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.own_player_chams.appearance.rendering` | 1 | 13280 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.own_player_chams.appearance.outline_width` | 1 | 13284 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.own_player_chams.appearance.solid_shading` | 1 | 13288 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.own_player_chams.appearance.pearl_gloss` | 1 | 13292 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.own_player_chams.appearance.metallic` | 2 | 13296…13300 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.own_player_chams.appearance.rim_width` | 1 | 13304 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.own_player_chams.appearance.glow_width` | 1 | 13308 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.own_player_chams.appearance.glow_fill` | 1 | 13312 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.own_player_chams.appearance.grid_scale` | 1 | 13316 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.own_player_chams.appearance.grid_thickness` | 1 | 13320 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.own_player_chams.appearance.animation` | 3 | 13324…13332 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.own_player_chams.appearance.soft_glow` | 3 | 13336…13344 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.hands_chams.enabled` | 1 | 13348 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.hands_chams.color` | 8 | 13368…19404 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.hands_chams.appearance.style` | 1 | 13388 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.hands_chams.appearance.rendering` | 1 | 13392 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.hands_chams.appearance.outline_width` | 1 | 13396 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.hands_chams.appearance.solid_shading` | 1 | 13400 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.hands_chams.appearance.pearl_gloss` | 1 | 13404 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.hands_chams.appearance.metallic` | 2 | 13408…13412 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.hands_chams.appearance.rim_width` | 1 | 13416 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.hands_chams.appearance.glow_width` | 1 | 13420 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.hands_chams.appearance.glow_fill` | 1 | 13424 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.hands_chams.appearance.grid_scale` | 1 | 13428 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.hands_chams.appearance.grid_thickness` | 1 | 13432 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.hands_chams.appearance.animation` | 3 | 13436…13444 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.hands_chams.appearance.soft_glow` | 3 | 13448…13456 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.gloves_chams.enabled` | 1 | 13460 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.gloves_chams.color` | 8 | 13480…19420 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.gloves_chams.appearance.style` | 1 | 13500 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.gloves_chams.appearance.rendering` | 1 | 13504 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.gloves_chams.appearance.outline_width` | 1 | 13508 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.gloves_chams.appearance.solid_shading` | 1 | 13512 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.gloves_chams.appearance.pearl_gloss` | 1 | 13516 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.gloves_chams.appearance.metallic` | 2 | 13520…13524 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.gloves_chams.appearance.rim_width` | 1 | 13528 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.gloves_chams.appearance.glow_width` | 1 | 13532 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.gloves_chams.appearance.glow_fill` | 1 | 13536 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.gloves_chams.appearance.grid_scale` | 1 | 13540 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.gloves_chams.appearance.grid_thickness` | 1 | 13544 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.gloves_chams.appearance.animation` | 3 | 13548…13556 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.gloves_chams.appearance.soft_glow` | 3 | 13560…13568 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.weapon` | 23 | 13572…15492 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.weapon_chams.color` | 7 | 13592…19436 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.weapon_chams.appearance.metallic` | 1 | 13636 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.weapon_chams.appearance.animation` | 2 | 13664…13668 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.weapon_chams.appearance.soft_glow` | 2 | 13676…13680 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.backtrack` | 21 | 13684…13784 | ЧАСТИЧНО | esp/draw_world.cpp (draw_ghosts), esp/renderer.cpp, game/world_source.cpp (история поз 3D + hit/kill afterimage), ui/nuar/bind.cpp; в игре не проверено |
| `visuals.backtrack_appearance.metallic` | 1 | 13748 | ЧАСТИЧНО | esp/draw_world.cpp (draw_ghosts), esp/renderer.cpp, game/world_source.cpp (история поз 3D + hit/kill afterimage), ui/nuar/bind.cpp; в игре не проверено |
| `visuals.backtrack_appearance.animation` | 2 | 13776…13780 | ЧАСТИЧНО | esp/draw_world.cpp (draw_ghosts), esp/renderer.cpp, game/world_source.cpp (история поз 3D + hit/kill afterimage), ui/nuar/bind.cpp; в игре не проверено |
| `visuals.backtrack_appearance.soft_glow` | 2 | 13788…13792 | ЧАСТИЧНО | esp/draw_world.cpp (draw_ghosts), esp/renderer.cpp, game/world_source.cpp (история поз 3D + hit/kill afterimage), ui/nuar/bind.cpp; в игре не проверено |
| `visuals.third_person` | 4 | 13796…13804 | ЧАСТИЧНО | core/third_person.cpp, game/third_person_*.cpp; Nuar: цепочка в docs/THIRD_PERSON_ANALYSIS.md |
| `visuals.camera_fov` | 2 | 13808…13812 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.world_stretch` | 2 | 13816…13820 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.hide_scope` | 1 | 13824 | ЧАСТИЧНО | game/camera_effects.cpp, core/camera_effects.h, docs/NUAR_CAMERA_RECOIL.md; Nuar: sub_26213A0 + sub_2622B0C / mnx.uoff sub_2627E1C + zah sub_2628350+sub_2628260 + sub_2627404 / sub_26286A8+sub_26289B0; второй scope-хук выведен, не подтверждён; в игре не проверено |
| `visuals.remove_scope_zoom` | 1 | 13825 | ЧАСТИЧНО | core/camera_effects.h (compute_camera_fov), game/camera_fx.cpp, game/camera_effects.cpp (local_scoped_for_camera), docs/NUAR_CAMERA_RECOIL.md; Nuar: sub_2626228/sub_26276AC/sub_26234A8; работает независимо от hide_scope; в игре не проверено |
| `visuals.no_camera_shake` | 1 | 13826 | ЧАСТИЧНО | game/camera_effects.cpp, core/camera_effects.h, docs/NUAR_CAMERA_RECOIL.md; Nuar: sub_26213A0 + sub_2622B0C / mnx.uoff sub_2627E1C + zah sub_2628350+sub_2628260 + sub_2627404 / sub_26286A8+sub_26289B0; второй scope-хук выведен, не подтверждён; в игре не проверено |
| `visuals.no_weapon_sway` | 1 | 13827 | ЧАСТИЧНО | game/camera_effects.cpp, core/camera_effects.h, docs/NUAR_CAMERA_RECOIL.md; Nuar: sub_26213A0 + sub_2622B0C / mnx.uoff sub_2627E1C + zah sub_2628350+sub_2628260 + sub_2627404 / sub_26286A8+sub_26289B0; второй scope-хук выведен, не подтверждён; в игре не проверено |
| `visuals.custom_crosshair` | 1 | 13828 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.crosshair_style` | 1 | 13829 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.crosshair_size` | 1 | 13848 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.crosshair_gap` | 1 | 13852 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.crosshair_thickness` | 1 | 13856 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.crosshair_outline` | 1 | 13860 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.crosshair_hide_scoped` | 1 | 13861 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.atmosphere` | 8 | 13862…13896 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.atmosphere_wind` | 1 | 13900 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.jump_circles` | 1 | 13904 | ЧАСТИЧНО | esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено |
| `visuals.jump_circle_opacity` | 1 | 13924 | ЧАСТИЧНО | esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено |
| `visuals.jump_circle_radius` | 1 | 13928 | ЧАСТИЧНО | esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено |
| `visuals.jump_circle_duration` | 1 | 13932 | ЧАСТИЧНО | esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено |
| `visuals.jump_circle_width` | 1 | 13936 | ЧАСТИЧНО | esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено |
| `visuals.jump_circle_on_landing` | 1 | 13940 | ЧАСТИЧНО | esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено |
| `visuals.no_flash` | 1 | 13941 | ЧАСТИЧНО | game/view_effects.cpp, core/view_effects.h; Nuar: sub_262AA64 + хуки sub_262D5FC/sub_262D774 (HUD) + ufb.bkaq 0xA3B3648 (мировые частицы дыма WeaponId==92); в игре не проверено |
| `visuals.no_smoke` | 1 | 13942 | ЧАСТИЧНО | game/view_effects.cpp, core/view_effects.h; Nuar: sub_262AA64 + хуки sub_262D5FC/sub_262D774 (HUD) + ufb.bkaq 0xA3B3648 (мировые частицы дыма WeaponId==92); в игре не проверено |
| `visuals.viewmodel_x` | 1 | 13944 | ЧАСТИЧНО | core/camera_effects.h (viewmodel::ViewmodelController), game/camera_effects.cpp (apply_viewmodel), main.cpp, docs/NUAR_CAMERA_RECOIL.md; Nuar: публикатор sub_26395a0, исполнитель sub_262EA30 (yio+0x48 + GetBoneTransform(54) + rge.hgiz); в игре не проверено |
| `visuals.viewmodel_y` | 1 | 13948 | ЧАСТИЧНО | core/camera_effects.h (viewmodel::ViewmodelController), game/camera_effects.cpp (apply_viewmodel), main.cpp, docs/NUAR_CAMERA_RECOIL.md; Nuar: публикатор sub_26395a0, исполнитель sub_262EA30 (yio+0x48 + GetBoneTransform(54) + rge.hgiz); в игре не проверено |
| `visuals.viewmodel_z` | 1 | 13952 | ЧАСТИЧНО | core/camera_effects.h (viewmodel::ViewmodelController), game/camera_effects.cpp (apply_viewmodel), main.cpp, docs/NUAR_CAMERA_RECOIL.md; Nuar: публикатор sub_26395a0, исполнитель sub_262EA30 (yio+0x48 + GetBoneTransform(54) + rge.hgiz); в игре не проверено |
| `visuals.viewmodel_fov` | 2 | 13956…13960 | ЧАСТИЧНО | core/camera_effects.h (viewmodel::ViewmodelController), game/camera_effects.cpp (apply_viewmodel), main.cpp, docs/NUAR_CAMERA_RECOIL.md; Nuar: публикатор sub_26395a0, исполнитель sub_262EA30 (yio+0x48 + GetBoneTransform(54) + rge.hgiz); в игре не проверено |
| `visuals.fog` | 4 | 13964…13988 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.background` | 2 | 13992 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.sky_mode` | 1 | 14012 | ЧАСТИЧНО | game/camera_fx.{h,cpp} (Unity RenderSettings ambientMode/ambientLight/ambientIntensity/skybox, Camera.clearFlags), esp/postfx.cpp (sub_26B9E10); в игре не проверено |
| `visuals.sky_strength` | 1 | 14016 | ЧАСТИЧНО | game/camera_fx.{h,cpp} (Unity RenderSettings ambientMode/ambientLight/ambientIntensity/skybox, Camera.clearFlags), esp/postfx.cpp (sub_26B9E10); в игре не проверено |
| `visuals.world_tint` | 3 | 14020…14040 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.night_mode_strength` | 1 | 14044 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.fullbright` | 2 | 14048…14052 | ЧАСТИЧНО | game/camera_fx.{h,cpp} (Unity RenderSettings ambientMode/ambientLight/ambientIntensity/skybox, Camera.clearFlags), esp/postfx.cpp (sub_26B9E10); в игре не проверено |
| `visuals.bloom_mode` | 1 | 14056 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.bloom_intensity` | 1 | 14060 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.bloom_threshold` | 1 | 14064 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.color_grading_mode` | 1 | 14068 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.color_temperature` | 1 | 14072 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.color_tint` | 1 | 14076 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.color_saturation` | 1 | 14080 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.color_contrast` | 1 | 14084 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.map_geometry` | 11 | 14088…14128 | НЕ ВОССТАНОВЛЕНО | нет |
| `visuals.map_geometry_soft_glow` | 2 | 14132…14136 | НЕ ВОССТАНОВЛЕНО | нет |
| `visuals.dropped_weapons` | 1 | 14140 | ЧАСТИЧНО | esp/draw_world.cpp; Nuar: 0x2694618, 0x2694C70; раскладка реконструирована (UNVERIFIED) |
| `visuals.dropped_weapon_display` | 1 | 14144 | ЧАСТИЧНО | esp/draw_world.cpp; Nuar: 0x2694618, 0x2694C70; раскладка реконструирована (UNVERIFIED) |
| `visuals.dropped_weapon_categories` | 1 | 14148 | ЧАСТИЧНО | esp/draw_world.cpp; Nuar: 0x2694618, 0x2694C70; раскладка реконструирована (UNVERIFIED) |
| `visuals.dropped_weapon_scale` | 1 | 14152 | ЧАСТИЧНО | esp/draw_world.cpp; Nuar: 0x2694618, 0x2694C70; раскладка реконструирована (UNVERIFIED) |
| `visuals.dropped_weapon_max_distance` | 1 | 14156 | ЧАСТИЧНО | esp/draw_world.cpp; Nuar: 0x2694618, 0x2694C70; раскладка реконструирована (UNVERIFIED) |
| `visuals.dropped_weapon_ammo_gradient` | 1 | 14176 | ЧАСТИЧНО | esp/draw_world.cpp; Nuar: 0x2694618, 0x2694C70; раскладка реконструирована (UNVERIFIED) |
| `visuals.bomb` | 5 | 14244…15448 | ЧАСТИЧНО | esp/draw_world.cpp; Nuar: 0x2694618, 0x2694C70; раскладка реконструирована (UNVERIFIED) |
| `visuals.bomb_status` | 3 | 14248…14252 | ЧАСТИЧНО | esp/draw_world.cpp; Nuar: 0x2694618, 0x2694C70; раскладка реконструирована (UNVERIFIED) |
| `visuals.surface_info` | 6 | 14289…14317 | ЧАСТИЧНО | core/penetration.h, game/penetration.{h,cpp} (pen::surface_name 32 материала из off_2A31E58), esp/overlay_fx.cpp (карточка sub_25FEE58), ui/nuar/bind.cpp; в игре не проверено |
| `visuals.grenade_helper` | 1 | 14318 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.grenade_active_smoke` | 1 | 14319 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.grenade_active_flame` | 1 | 14320 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.grenade_targets` | 1 | 14324 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.grenade_trail` | 1 | 14344 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.grenade_icon` | 1 | 14345 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.grenade_distance_colors` | 1 | 14346 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.grenade_color_near_distance` | 1 | 14380 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.grenade_color_far_distance` | 1 | 14384 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.grenade_area_style` | 1 | 14388 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.grenade_danger_pulse` | 1 | 14389 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.grenade_endpoint` | 4 | 14390…14392 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.grenade_offscreen` | 1 | 14412 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.grenade_timer` | 2 | 14413 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.grenade_he_radius` | 2 | 14432 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.grenade_smoke_effect` | 1 | 14452 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.grenade_flame_effect` | 1 | 14472 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.damage_text` | 3 | 14492…14512 | ЧАСТИЧНО | game/hit_feed.cpp (хук byn.hnav 0xA489654), core/hit_feed.h, esp/draw_hits.cpp (геометрия маркера, стэк урона, сегментный hit_log с hp_after по Nuar 0x2680F90/sub_2683040); в игре не проверено |
| `visuals.damage_text_soft_glow` | 2 | 14516…14520 | ЧАСТИЧНО | game/hit_feed.cpp (хук byn.hnav 0xA489654), core/hit_feed.h, esp/draw_hits.cpp (геометрия маркера, стэк урона, сегментный hit_log с hp_after по Nuar 0x2680F90/sub_2683040); в игре не проверено |
| `visuals.hit_marker` | 3 | 14524…14544 | ЧАСТИЧНО | game/hit_feed.cpp (хук byn.hnav 0xA489654), core/hit_feed.h, esp/draw_hits.cpp (геометрия маркера, стэк урона, сегментный hit_log с hp_after по Nuar 0x2680F90/sub_2683040); в игре не проверено |
| `visuals.hit_marker_soft_glow` | 2 | 14548…14552 | ЧАСТИЧНО | game/hit_feed.cpp (хук byn.hnav 0xA489654), core/hit_feed.h, esp/draw_hits.cpp (геометрия маркера, стэк урона, сегментный hit_log с hp_after по Nuar 0x2680F90/sub_2683040); в игре не проверено |
| `visuals.afterimage` | 20 | 14556…14660 | ЧАСТИЧНО | esp/draw_world.cpp (draw_ghosts), esp/renderer.cpp, game/world_source.cpp (история поз 3D + hit/kill afterimage), ui/nuar/bind.cpp; в игре не проверено |
| `visuals.afterimage_appearance.metallic` | 1 | 14608 | ЧАСТИЧНО | esp/draw_world.cpp (draw_ghosts), esp/renderer.cpp, game/world_source.cpp (история поз 3D + hit/kill afterimage), ui/nuar/bind.cpp; в игре не проверено |
| `visuals.afterimage_appearance.animation` | 2 | 14636…14640 | ЧАСТИЧНО | esp/draw_world.cpp (draw_ghosts), esp/renderer.cpp, game/world_source.cpp (история поз 3D + hit/kill afterimage), ui/nuar/bind.cpp; в игре не проверено |
| `visuals.afterimage_appearance.soft_glow` | 2 | 14648…14652 | ЧАСТИЧНО | esp/draw_world.cpp (draw_ghosts), esp/renderer.cpp, game/world_source.cpp (история поз 3D + hit/kill afterimage), ui/nuar/bind.cpp; в игре не проверено |
| `visuals.particles` | 6 | 14664…14692 | ЧАСТИЧНО | esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено |
| `visuals.hit_sound` | 1 | 14696 | ЧАСТИЧНО | tools/gen_hit_sounds.py + core/hit_sound.{h,cpp} + core/hit_sound_data.gen.h (все 15 оригинальных MP3 Nuar hit..cash декодированы в 44.1 кГц моно PCM), game/hit_sound.{h,cpp} (OpenSL ES), game/hit_feed.cpp (trigger_hit_sound), ui/nuar/{pages,bind}.cpp (off_2A6FDF8 + qword_87CA48); в игре не проверено |
| `visuals.hit_feedback_duration` | 1 | 14700 | ЧАСТИЧНО | game/hit_feed.cpp (хук byn.hnav 0xA489654), core/hit_feed.h, esp/draw_hits.cpp (геометрия маркера, стэк урона, сегментный hit_log с hp_after по Nuar 0x2680F90/sub_2683040); в игре не проверено |
| `visuals.hit_log` | 6 | 14704…14736 | ЧАСТИЧНО | game/hit_feed.cpp (хук byn.hnav 0xA489654), core/hit_feed.h, esp/draw_hits.cpp (геометрия маркера, стэк урона, сегментный hit_log с hp_after по Nuar 0x2680F90/sub_2683040); в игре не проверено |
| `visuals.hit_tracer` | 9 | 14740…14804 | ЧАСТИЧНО | esp/draw_tracers.cpp; Nuar: 0x267EE38; свечение приближено |
| `visuals.hit_tracer_soft_glow` | 2 | 14808…14812 | ЧАСТИЧНО | esp/draw_tracers.cpp; Nuar: 0x267EE38; свечение приближено |
| `visuals.box` | 9 | 14816…14908 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.box_animation` | 2 | 14828…14832 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.outline` | 1 | 14900 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.skeleton` | 5 | 14912…14968 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.skeleton_animation` | 2 | 14960…14964 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.hitboxes` | 1 | 14969 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.hitbox_targets` | 1 | 14972 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.hitbox_parts` | 1 | 14976 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.hitbox_style` | 1 | 14980 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.hitbox_thickness` | 1 | 15080 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.hitbox_fill_opacity` | 1 | 15084 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.hitbox_only_visible` | 1 | 15088 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.hitbox_max_distance` | 1 | 15092 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.snaplines` | 2 | 15096…15097 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.snapline_origin` | 1 | 15132 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.snapline_target` | 1 | 15136 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.snapline_thickness` | 1 | 15140 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.offscreen_arrows` | 1 | 15144 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.offscreen_arrow_size` | 1 | 15148 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.offscreen_arrow_position` | 1 | 15152 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.footsteps` | 1 | 15188 | ЧАСТИЧНО | esp/draw_world.cpp (draw_footsteps), game/world_source.cpp (on_footstep, хук gup.bacy 0xA4A0DEC), ui/nuar/bind.cpp; Nuar: sub_267F22C; в игре не проверено |
| `visuals.footstep_targets` | 1 | 15192 | ЧАСТИЧНО | esp/draw_world.cpp (draw_footsteps), game/world_source.cpp (on_footstep, хук gup.bacy 0xA4A0DEC), ui/nuar/bind.cpp; Nuar: sub_267F22C; в игре не проверено |
| `visuals.footstep_duration` | 1 | 15228 | ЧАСТИЧНО | esp/draw_world.cpp (draw_footsteps), game/world_source.cpp (on_footstep, хук gup.bacy 0xA4A0DEC), ui/nuar/bind.cpp; Nuar: sub_267F22C; в игре не проверено |
| `visuals.footstep_radius` | 1 | 15232 | ЧАСТИЧНО | esp/draw_world.cpp (draw_footsteps), game/world_source.cpp (on_footstep, хук gup.bacy 0xA4A0DEC), ui/nuar/bind.cpp; Nuar: sub_267F22C; в игре не проверено |
| `visuals.footstep_max_distance` | 1 | 15236 | ЧАСТИЧНО | esp/draw_world.cpp (draw_footsteps), game/world_source.cpp (on_footstep, хук gup.bacy 0xA4A0DEC), ui/nuar/bind.cpp; Nuar: sub_267F22C; в игре не проверено |
| `visuals.trails` | 1 | 15240 | ЧАСТИЧНО | esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено |
| `visuals.trail_targets` | 1 | 15244 | ЧАСТИЧНО | esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено |
| `visuals.trail_style` | 1 | 15248 | ЧАСТИЧНО | esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено |
| `visuals.trail_duration` | 1 | 15300 | ЧАСТИЧНО | esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено |
| `visuals.trail_width` | 1 | 15304 | ЧАСТИЧНО | esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено |
| `visuals.trail_taper` | 1 | 15308 | ЧАСТИЧНО | esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено |
| `visuals.trail_only_visible` | 1 | 15309 | ЧАСТИЧНО | esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено |
| `visuals.trail_animation` | 3 | 15310…15316 | ЧАСТИЧНО | esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено |
| `visuals.trail_soft_glow` | 3 | 15320…15328 | ЧАСТИЧНО | esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено |
| `visuals.trail_max_distance` | 1 | 15332 | ЧАСТИЧНО | esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено |
| `visuals.name` | 2 | 15336 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.avatar` | 5 | 15356…15384 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.distance` | 3 | 15388…15648 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.ping` | 2 | 15408 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.money` | 2 | 15428 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.weapon_ammo_empty_color` | 5 | 15493…19052 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.weapon_ammo_low_color` | 5 | 15512…19068 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.weapon_ammo_half_color` | 5 | 15532…19084 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.weapon_ammo_full_color` | 5 | 15552…19100 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.loadout` | 3 | 15572…15576 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.head_dot_size` | 1 | 15628 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.head_dot_style` | 1 | 15632 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.text_scale` | 1 | 15636 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.text_outline` | 1 | 15640 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.death_fade` | 2 | 15641…15644 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.distance_fade` | 3 | 15649…15656 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.esp_soft_glow` | 3 | 15660…15668 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.color_styles` | 186 | 15672…16893 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.health_bar` | 3 | 16912…16952 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.health_text` | 2 | 16972 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.armor_bar` | 4 | 16992…17016 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.armor_text` | 2 | 17036 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.armor_indicator` | 2 | 17056 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.scope_indicator` | 2 | 17076 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.blind_indicator` | 2 | 17096 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.reload_indicator` | 2 | 17116 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.spawn_protection_indicator` | 2 | 17136 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.player_esp_placements.name_avatar` | 1 | 17156 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.player_esp_placements.telemetry` | 1 | 17157 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.player_esp_placements.weapon_ammo` | 1 | 17158 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.player_esp_placements.loadout` | 1 | 17159 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.player_esp_placements.status_indicators` | 1 | 17160 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.player_esp_placements.health_text` | 1 | 17161 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.player_esp_placements.armor_text` | 1 | 17162 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.player_esp_placements.money` | 1 | 17163 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.player_esp_placements.bomb` | 1 | 17164 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `misc.anti_aim.enabled` | 1 | 17168 | ЧАСТИЧНО | core/anti_aim.cpp, game/anti_aim_*.cpp; Nuar: 0x251DBFC, 0x25190A0 (docs/ANTIAIM_ANALYSIS.md) |
| `misc.anti_aim.pitch` | 2 | 17172…17188 | ЧАСТИЧНО | core/anti_aim.cpp, game/anti_aim_*.cpp; Nuar: 0x251DBFC, 0x25190A0 (docs/ANTIAIM_ANALYSIS.md) |
| `misc.anti_aim.yaw` | 1 | 17176 | ЧАСТИЧНО | core/anti_aim.cpp, game/anti_aim_*.cpp; Nuar: 0x251DBFC, 0x25190A0 (docs/ANTIAIM_ANALYSIS.md) |
| `misc.anti_aim.base` | 1 | 17180 | ЧАСТИЧНО | core/anti_aim.cpp, game/anti_aim_*.cpp; Nuar: 0x251DBFC, 0x25190A0 (docs/ANTIAIM_ANALYSIS.md) |
| `misc.anti_aim.jitter` | 1 | 17184 | ЧАСТИЧНО | core/anti_aim.cpp, game/anti_aim_*.cpp; Nuar: 0x251DBFC, 0x25190A0 (docs/ANTIAIM_ANALYSIS.md) |
| `misc.anti_aim.offset` | 1 | 17192 | ЧАСТИЧНО | core/anti_aim.cpp, game/anti_aim_*.cpp; Nuar: 0x251DBFC, 0x25190A0 (docs/ANTIAIM_ANALYSIS.md) |
| `misc.anti_aim.spin_speed` | 1 | 17196 | ЧАСТИЧНО | core/anti_aim.cpp, game/anti_aim_*.cpp; Nuar: 0x251DBFC, 0x25190A0 (docs/ANTIAIM_ANALYSIS.md) |
| `misc.anti_aim.range` | 1 | 17200 | ЧАСТИЧНО | core/anti_aim.cpp, game/anti_aim_*.cpp; Nuar: 0x251DBFC, 0x25190A0 (docs/ANTIAIM_ANALYSIS.md) |
| `misc.anti_aim.interval_ms` | 1 | 17204 | ЧАСТИЧНО | core/anti_aim.cpp, game/anti_aim_*.cpp; Nuar: 0x251DBFC, 0x25190A0 (docs/ANTIAIM_ANALYSIS.md) |
| `misc.movement.enabled` | 1 | 17208 | ЧАСТИЧНО | core/movement.cpp (air strafe, точная математика sub_2559308), game/movement.cpp (хук bni.baqa); docs/NUAR_MOVEMENT.md; в игре не проверено |
| `misc.movement.strength` | 1 | 17212 | ЧАСТИЧНО | core/movement.cpp (air strafe, точная математика sub_2559308), game/movement.cpp (хук bni.baqa); docs/NUAR_MOVEMENT.md; в игре не проверено |
| `misc.movement.edge_jump` | 1 | 17216 | ЧАСТИЧНО | core/movement.{h,cpp} (edge_jump_should_trigger, fast_stop_solve), game/movement.{h,cpp} (hk_jump, 19 Unity/BCL RVA с проверкой прологов), tests/test_movement.cpp; Nuar: sub_2559CAC, sub_25559D0; в игре не проверено |
| `misc.movement.auto_jump` | 1 | 17217 | ЧАСТИЧНО | game/movement.cpp (хук bni.oaow), core/movement.cpp: jump_ready; в игре не проверено |
| `misc.movement.fast_stop` | 1 | 17218 | ЧАСТИЧНО | core/movement.{h,cpp} (edge_jump_should_trigger, fast_stop_solve), game/movement.{h,cpp} (hk_jump, 19 Unity/BCL RVA с проверкой прологов), tests/test_movement.cpp; Nuar: sub_2559CAC, sub_25559D0; в игре не проверено |
| `skins.enabled` | 1 | 17220 | ЧАСТИЧНО | game/skin_hook.cpp, game/weapon_meta.h (weu.ukxb/nxww/hkxl + 8-записный откат), game/character_skin.{h,cpp} (wqv.azts/umrz, hfu.nzne, wqv.OnTermination, GCHandle, gloves_pattern), ui/nuar/{skin_data,catalog_profiles,menu}.cpp; в игре не проверено |
| `skins.weapons` | 256 | 17224…18376 | ЧАСТИЧНО | game/skin_hook.cpp, game/weapon_meta.h (weu.ukxb/nxww/hkxl + 8-записный откат), game/character_skin.{h,cpp} (wqv.azts/umrz, hfu.nzne, wqv.OnTermination, GCHandle, gloves_pattern), ui/nuar/{skin_data,catalog_profiles,menu}.cpp; в игре не проверено |
| `misc.ping.enabled` | 1 | 17240 | ЧАСТИЧНО | core/misc_features.h, game/misc_features.{h,cpp}, tests/test_misc_features.cpp; хуки qnv.Write (0x83668CC) + pje.gvez (0xA971CE4); Nuar: sub_27581E8/sub_2759084; в игре не проверено |
| `misc.ping.mode` | 1 | 17244 | ЧАСТИЧНО | core/misc_features.h, game/misc_features.{h,cpp}, tests/test_misc_features.cpp; хуки qnv.Write (0x83668CC) + pje.gvez (0xA971CE4); Nuar: sub_27581E8/sub_2759084; в игре не проверено |
| `misc.ping.fixed` | 1 | 17248 | ЧАСТИЧНО | core/misc_features.h, game/misc_features.{h,cpp}, tests/test_misc_features.cpp; хуки qnv.Write (0x83668CC) + pje.gvez (0xA971CE4); Nuar: sub_27581E8/sub_2759084; в игре не проверено |
| `misc.ping.min` | 1 | 17252 | ЧАСТИЧНО | core/misc_features.h, game/misc_features.{h,cpp}, tests/test_misc_features.cpp; хуки qnv.Write (0x83668CC) + pje.gvez (0xA971CE4); Nuar: sub_27581E8/sub_2759084; в игре не проверено |
| `misc.ping.max` | 1 | 17256 | ЧАСТИЧНО | core/misc_features.h, game/misc_features.{h,cpp}, tests/test_misc_features.cpp; хуки qnv.Write (0x83668CC) + pje.gvez (0xA971CE4); Nuar: sub_27581E8/sub_2759084; в игре не проверено |
| `misc.name.enabled` | 1 | 17264 | ЧАСТИЧНО | core/misc_features.h, game/misc_features.{h,cpp}, tests/test_misc_features.cpp; хук tbs.vfkd (0xA940C3C) + String.FastAllocateString (0x6909678); Nuar: sub_275476C; в игре не проверено |
| `misc.chat.enabled` | 1 | 17328 | НЕ ВОССТАНОВЛЕНО | нет; только загрузчик конфига (потребитель RPC в Nuar не найден) |
| `misc.chat.mode` | 1 | 17332 | НЕ ВОССТАНОВЛЕНО | нет; только загрузчик конфига (потребитель RPC в Nuar не найден) |
| `skins.character.gloves_definition_id` | 1 | 18396 | ЧАСТИЧНО | game/skin_hook.cpp, game/weapon_meta.h (weu.ukxb/nxww/hkxl + 8-записный откат), game/character_skin.{h,cpp} (wqv.azts/umrz, hfu.nzne, wqv.OnTermination, GCHandle, gloves_pattern), ui/nuar/{skin_data,catalog_profiles,menu}.cpp; в игре не проверено |
| `skins.character.gloves_pattern` | 1 | 18400 | ЧАСТИЧНО | game/skin_hook.cpp, game/weapon_meta.h (weu.ukxb/nxww/hkxl + 8-записный откат), game/character_skin.{h,cpp} (wqv.azts/umrz, hfu.nzne, wqv.OnTermination, GCHandle, gloves_pattern), ui/nuar/{skin_data,catalog_profiles,menu}.cpp; в игре не проверено |
| `skins.character.agent_t_definition_id` | 1 | 18404 | ЧАСТИЧНО | game/skin_hook.cpp, game/weapon_meta.h (weu.ukxb/nxww/hkxl + 8-записный откат), game/character_skin.{h,cpp} (wqv.azts/umrz, hfu.nzne, wqv.OnTermination, GCHandle, gloves_pattern), ui/nuar/{skin_data,catalog_profiles,menu}.cpp; в игре не проверено |
| `skins.character.agent_ct_definition_id` | 1 | 18408 | ЧАСТИЧНО | game/skin_hook.cpp, game/weapon_meta.h (weu.ukxb/nxww/hkxl + 8-записный откат), game/character_skin.{h,cpp} (wqv.azts/umrz, hfu.nzne, wqv.OnTermination, GCHandle, gloves_pattern), ui/nuar/{skin_data,catalog_profiles,menu}.cpp; в игре не проверено |
| `visuals.box_fill_color` | 4 | 18688…18700 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.enemy_skeleton_visible_color` | 5 | 18704…18716 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.enemy_skeleton_hidden_color` | 5 | 18720…18732 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.hitbox_enemy_visible_color` | 5 | 18736…18748 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.hitbox_enemy_occluded_color` | 5 | 18752…18764 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.hitbox_ally_visible_color` | 5 | 18768…18780 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.hitbox_ally_occluded_color` | 5 | 18784…18796 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.hitbox_own_visible_color` | 5 | 18800…18812 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.hitbox_own_occluded_color` | 5 | 18816…18828 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.enemy_head_dot_visible_color` | 5 | 18832…18844 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.enemy_head_dot_hidden_color` | 5 | 18848…18860 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.enemy_snapline_visible_color` | 5 | 18864…18876 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.enemy_snapline_hidden_color` | 5 | 18880…18892 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.enemy_arrow_visible_color` | 5 | 18896…18908 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.enemy_arrow_hidden_color` | 5 | 18912…18924 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.name_color` | 4 | 18928…18940 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.avatar_tint` | 4 | 18944…18956 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.distance_color` | 4 | 18960…18972 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.ping_color` | 4 | 18976…18988 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.money_color` | 4 | 18992…19004 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.bomb_color` | 4 | 19008…19020 | ЧАСТИЧНО | esp/draw_world.cpp; Nuar: 0x2694618, 0x2694C70; раскладка реконструирована (UNVERIFIED) |
| `visuals.weapon_color` | 4 | 19024…19036 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.loadout_color` | 4 | 19104…19116 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.low_health_color` | 5 | 19120…19132 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.full_health_color` | 5 | 19136…19148 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.health_bar_text_color` | 4 | 19152…19164 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.armor_bar_color` | 4 | 19168…19180 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.armor_bar_text_color` | 4 | 19184…19196 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.health_text_color` | 4 | 19200…19212 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.armor_text_color` | 4 | 19216…19228 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.armor_indicator_color` | 4 | 19232…19244 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.scope_indicator_color` | 4 | 19248…19260 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.blind_indicator_color` | 4 | 19264…19276 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.reload_indicator_color` | 4 | 19280…19292 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.spawn_protection_indicator_color` | 4 | 19296…19308 | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.enemy_chams_color` | 5 | 19312…19324 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.enemy_chams_wall_color` | 5 | 19328…19340 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.teammate_chams_color` | 5 | 19344…19356 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.teammate_chams_wall_color` | 5 | 19360…19372 | ЧАСТИЧНО | core/chams_*.cpp, game/chams_*.cpp; Nuar: 25AB54C, 25A4FEC, 25C54E4, 25C5D68, 255874C; история из BakeMesh/Skeleton, smoke-black/white и градиентные плоскости не перенесены |
| `visuals.backtrack_color` | 4 | 19440…19452 | ЧАСТИЧНО | esp/draw_world.cpp (draw_ghosts), esp/renderer.cpp, game/world_source.cpp (история поз 3D + hit/kill afterimage), ui/nuar/bind.cpp; в игре не проверено |
| `visuals.background_color` | 4 | 19456…19468 | ЧАСТИЧНО | esp/draw_players.cpp (smooth_bar 1-exp(-18*dt), pill rounding 0.18*h, avatar badge sub_268DC44, glow sub_2692E08, self hitboxes, head_dot), game/world_source.cpp, ui/nuar/{details,bind}.cpp |
| `visuals.fog_color` | 4 | 19472…19484 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.world_tint_color` | 4 | 19488…19500 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.map_geometry_color` | 4 | 19504…19516 | НЕ ВОССТАНОВЛЕНО | нет |
| `visuals.dropped_weapon_color` | 5 | 19520…19532 | ЧАСТИЧНО | esp/draw_world.cpp; Nuar: 0x2694618, 0x2694C70; раскладка реконструирована (UNVERIFIED) |
| `visuals.dropped_weapon_ammo_empty_color` | 5 | 19536…19548 | ЧАСТИЧНО | esp/draw_world.cpp; Nuar: 0x2694618, 0x2694C70; раскладка реконструирована (UNVERIFIED) |
| `visuals.dropped_weapon_ammo_low_color` | 5 | 19552…19564 | ЧАСТИЧНО | esp/draw_world.cpp; Nuar: 0x2694618, 0x2694C70; раскладка реконструирована (UNVERIFIED) |
| `visuals.dropped_weapon_ammo_medium_color` | 5 | 19568…19580 | ЧАСТИЧНО | esp/draw_world.cpp; Nuar: 0x2694618, 0x2694C70; раскладка реконструирована (UNVERIFIED) |
| `visuals.dropped_weapon_ammo_full_color` | 5 | 19584…19596 | ЧАСТИЧНО | esp/draw_world.cpp; Nuar: 0x2694618, 0x2694C70; раскладка реконструирована (UNVERIFIED) |
| `visuals.damage_text_color` | 4 | 19600…19612 | ЧАСТИЧНО | game/hit_feed.cpp (хук byn.hnav 0xA489654), core/hit_feed.h, esp/draw_hits.cpp (геометрия маркера, стэк урона, сегментный hit_log с hp_after по Nuar 0x2680F90/sub_2683040); в игре не проверено |
| `visuals.hit_marker_color` | 4 | 19616…19628 | ЧАСТИЧНО | game/hit_feed.cpp (хук byn.hnav 0xA489654), core/hit_feed.h, esp/draw_hits.cpp (геометрия маркера, стэк урона, сегментный hit_log с hp_after по Nuar 0x2680F90/sub_2683040); в игре не проверено |
| `visuals.afterimage_color` | 4 | 19632…19644 | ЧАСТИЧНО | esp/draw_world.cpp (draw_ghosts), esp/renderer.cpp, game/world_source.cpp (история поз 3D + hit/kill afterimage), ui/nuar/bind.cpp; в игре не проверено |
| `visuals.particles_color` | 4 | 19648…19660 | ЧАСТИЧНО | esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено |
| `visuals.hit_tracer_color` | 4 | 19664…19676 | ЧАСТИЧНО | esp/draw_tracers.cpp; Nuar: 0x267EE38; свечение приближено |
| `visuals.hit_tracer_enemy_color` | 4 | 19680…19692 | ЧАСТИЧНО | esp/draw_tracers.cpp; Nuar: 0x267EE38; свечение приближено |
| `visuals.hit_tracer_ally_color` | 4 | 19696…19708 | ЧАСТИЧНО | esp/draw_tracers.cpp; Nuar: 0x267EE38; свечение приближено |
| `visuals.hit_log_color` | 4 | 19712…19724 | ЧАСТИЧНО | game/hit_feed.cpp (хук byn.hnav 0xA489654), core/hit_feed.h, esp/draw_hits.cpp (геометрия маркера, стэк урона, сегментный hit_log с hp_after по Nuar 0x2680F90/sub_2683040); в игре не проверено |
| `visuals.grenade_path_color` | 5 | 19728…19740 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.grenade_near_color` | 5 | 19744…19756 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.grenade_far_color` | 5 | 19760…19772 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.grenade_endpoint_color` | 4 | 19776…19788 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.crosshair_color` | 5 | 19792…19804 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.atmosphere_color` | 4 | 19808…19820 | СВОЯ РЕАЛИЗАЦИЯ | esp/world_fx.h, esp/postfx.cpp (night/tint выровнены по формуле sub_26B9E10), overlay_fx.cpp, game/camera_fx.cpp; остальное — собственная реализация |
| `visuals.jump_circle_color` | 5 | 19824…19836 | ЧАСТИЧНО | esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено |
| `visuals.grenade_timer_color` | 4 | 19840…19852 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.grenade_he_radius_color` | 4 | 19856…19868 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.grenade_smoke_color` | 5 | 19872…19884 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.grenade_flame_color` | 5 | 19888…19900 | ЧАСТИЧНО | core/grenades.{h,cpp}, game/grenades.{h,cpp}, esp/draw_grenades.cpp, ui/nuar/bind.cpp, tests/test_grenades.cpp; Nuar: 0x267F89C, 0x2696294; в игре не проверено |
| `visuals.enemy_footstep_color` | 5 | 19904…19916 | ЧАСТИЧНО | esp/draw_world.cpp (draw_footsteps), game/world_source.cpp (on_footstep, хук gup.bacy 0xA4A0DEC), ui/nuar/bind.cpp; Nuar: sub_267F22C; в игре не проверено |
| `visuals.ally_footstep_color` | 5 | 19920…19932 | ЧАСТИЧНО | esp/draw_world.cpp (draw_footsteps), game/world_source.cpp (on_footstep, хук gup.bacy 0xA4A0DEC), ui/nuar/bind.cpp; Nuar: sub_267F22C; в игре не проверено |
| `visuals.trail_own_color` | 5 | 19936…19948 | ЧАСТИЧНО | esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено |
| `visuals.trail_enemy_color` | 5 | 19952…19964 | ЧАСТИЧНО | esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено |
| `visuals.trail_ally_color` | 5 | 19968…19980 | ЧАСТИЧНО | esp/draw_world.cpp (draw_trails 256pt ring/1mm dedup, draw_jump_circles, draw_hit_particles), game/world_source.cpp, ui/nuar/bind.cpp; Nuar: 0x260D2C0/0x26130F8/0x25E88F4; в игре не проверено |
| `visuals.bomb_status_color` | 4 | 19984…19996 | ЧАСТИЧНО | esp/draw_world.cpp; Nuar: 0x2694618, 0x2694C70; раскладка реконструирована (UNVERIFIED) |
| `visuals.bomb_defuse_color` | 4 | 20000…20012 | ЧАСТИЧНО | esp/draw_world.cpp; Nuar: 0x2694618, 0x2694C70; раскладка реконструирована (UNVERIFIED) |
| `visuals.surface_info_color` | 4 | 20016…20028 | ЧАСТИЧНО | core/penetration.h, game/penetration.{h,cpp} (pen::surface_name 32 материала из off_2A31E58), esp/overlay_fx.cpp (карточка sub_25FEE58), ui/nuar/bind.cpp; в игре не проверено |
| `fov_rainbow.enabled` | 1 | 20032 | ЧАСТИЧНО | core/aim_control.{h,cpp}, ui/nuar/{aim_bind,pages}.cpp, main.cpp (HSV->RGB в draw_aim_feedback); в игре не проверено |
| `fov_rainbow.saturation` | 1 | 20036 | ЧАСТИЧНО | core/aim_control.{h,cpp}, ui/nuar/{aim_bind,pages}.cpp, main.cpp (HSV->RGB в draw_aim_feedback); в игре не проверено |
| `fov_rainbow.brightness` | 1 | 20040 | ЧАСТИЧНО | core/aim_control.{h,cpp}, ui/nuar/{aim_bind,pages}.cpp, main.cpp (HSV->RGB в draw_aim_feedback); в игре не проверено |
| `fov_rainbow.customized` | 1 | 20044 | ЧАСТИЧНО | core/aim_control.{h,cpp}, ui/nuar/{aim_bind,pages}.cpp, main.cpp (HSV->RGB в draw_aim_feedback); в игре не проверено |
| `target_marker_rainbow.enabled` | 1 | 20048 | ЧАСТИЧНО | core/aim_control.{h,cpp}, ui/nuar/{aim_bind,pages}.cpp, main.cpp (HSV->RGB в draw_aim_feedback); в игре не проверено |
| `target_marker_rainbow.saturation` | 1 | 20052 | ЧАСТИЧНО | core/aim_control.{h,cpp}, ui/nuar/{aim_bind,pages}.cpp, main.cpp (HSV->RGB в draw_aim_feedback); в игре не проверено |
| `target_marker_rainbow.brightness` | 1 | 20056 | ЧАСТИЧНО | core/aim_control.{h,cpp}, ui/nuar/{aim_bind,pages}.cpp, main.cpp (HSV->RGB в draw_aim_feedback); в игре не проверено |
| `recoil.enabled` | 1 | 20060 | ЧАСТИЧНО | core/recoil.cpp, game/aim_runtime.cpp, core/aim_control.cpp, docs/NUAR_CAMERA_RECOIL.md; Nuar: sub_256ADA8/sub_256B638/sub_256B924/sub_256B9B0/sub_256A920/sub_256AA98/sub_256E480/sub_256E344 + стык sub_256BD00; серия через BurstTracker; в игре не проверено |
| `recoil.no_spread` | 1 | 20064 | ЧАСТИЧНО | core/spread_solve.h (sub_2582234), game/aim_runtime.cpp (Silent + standalone sub_257DDD4 с AccuracyContext+0x40), game/trigger_unity.cpp (sub_258196C/sub_258375C); в игре не проверено |
| `recoil.smoothing_percent` | 1 | 20068 | ЧАСТИЧНО | core/recoil.cpp, game/aim_runtime.cpp, core/aim_control.cpp, docs/NUAR_CAMERA_RECOIL.md; Nuar: sub_256ADA8/sub_256B638/sub_256B924/sub_256B9B0/sub_256A920/sub_256AA98/sub_256E480/sub_256E344 + стык sub_256BD00; серия через BurstTracker; в игре не проверено |
| `trigger.delay_ms` | 1 | 20072 | ЧАСТИЧНО | core/trigger_*.cpp, game/trigger_unity.cpp (включая delay_ms, wait_aim, buffer_shot, weapon_at_rest_percent); Nuar: sub_25FBB7C, sub_2585C08, sub_2586058, sub_2588DC0 |
| `trigger.conditions.scoped_only` | 1 | 20076 | ЧАСТИЧНО | core/trigger_*.cpp, game/trigger_unity.cpp (включая delay_ms, wait_aim, buffer_shot, weapon_at_rest_percent); Nuar: sub_25FBB7C, sub_2585C08, sub_2586058, sub_2588DC0 |
| `aim.weapons` | 1 | — | ЧАСТИЧНО | core/aim_*.{h,cpp}, core/aim_motion.h, core/backtrack.{h,cpp}, game/aim_runtime.cpp, ui/nuar/aim_bind.cpp (wait_aim, hold [0..2], buffer, interpolation/extrapolation, backtrack [50 rec / 500 ms / 3 ms / 256 evals] перенесены/реализованы; серверный TickId не подменяется); Nuar: хук 0x256BD00, профиль 0x32A4 байт публикуется sub_2562B08 |
| `misc.chat.messages` | 1 | — | НЕ ВОССТАНОВЛЕНО | нет; только загрузчик конфига (потребитель RPC в Nuar не найден) |
| `misc.name.text` | 1 | — | ЧАСТИЧНО | core/misc_features.h, game/misc_features.{h,cpp}, tests/test_misc_features.cpp; хук tbs.vfkd (0xA940C3C) + String.FastAllocateString (0x6909678); Nuar: sub_275476C; в игре не проверено |
| `visuals.armor_bar_text` | 1 | — | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.box_fill` | 1 | — | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
| `visuals.custom_models.local_model_id` | 1 | — | НЕ ВОССТАНОВЛЕНО | нет (внешние DLC-паки контента wqv.azts/umrz + hfu.nzne + aro.zzzs 98–103 отсутствуют локально) |
| `visuals.custom_models.remote_model_id` | 1 | — | НЕ ВОССТАНОВЛЕНО | нет (внешние DLC-паки контента wqv.azts/umrz + hfu.nzne + aro.zzzs 98–103 отсутствуют локально) |
| `visuals.health_bar_text` | 1 | — | ЧАСТИЧНО | esp/draw_players.cpp; Nuar: 0x2685D60, 0x2684694; перенос по поведению |
