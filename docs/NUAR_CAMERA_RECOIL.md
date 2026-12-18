# Камера, вид и recoil Nuar: что разобрано и что перенесено (07.12.2026)

Все проверки статические (named.c, дизассемблирование `libq7m4t8k2.so` и `libunity.so`). В игре ничего не запускалось.

## Маска `qword_441A898` и публикатор `sub_26213A0`
Публикатор берёт поля визуального блока (смещения внутри блока): 844 camera_fov, 848 camera_fov_value, 852 world_stretch, 856 world_stretch_percent,
860 hide_scope, 861 remove_scope_zoom, 862 no_camera_shake, 863 no_weapon_sway (→ `byte_441A99C`), 864 custom_crosshair (→ `byte_441ACCC`).
Маска: **бит0 = hide_scope, бит1 = hide_scope И remove_scope_zoom, бит2 = no_camera_shake**, выше бита 2 (значение >> 3) — счётчик смен бита 2.
Константы проверены по файлу: `qword_3276A80 ^ 0xE73E47E00B3A7AF3 = ~1`, `qword_3276A18/B30/B48/B58 ^ … = 4` (то есть `~mask & ~4`-форма = «бит2 не стоит»).

## Перенесено (не проверено в игре)
| Функция | Nuar | espFULL |
|---|---|---|
| hide_scope | хук `SniperScopeComponent.alfg` (реестр 84, 0xA9C98E4, единственный кандидат), обработчик `sub_2622B0C`: после оригинала запомнить alpha у `CanvasGroup` (+80) и поставить 0; перед следующим оригиналом вернуть, если alpha всё ещё 0 | `game/camera_effects.cpp`, `core/camera_effects.h` (`ScopeHider`) |
| то же для второго оверлея | второй хук (`qword_441A710`, тот же `sub_2622B0C`, дескриптор собирается на стеке в `sub_2623310`, сборка HUD.dll, возврат Void) | **выведено, не подтверждено**: `CollimatorSightComponent.alfg` 0xA9DA1A4 (тот же базовый класс, `_canvasGroup` тоже +80). Хэш-разрешение дескриптора не делалось |
| no_camera_shake | хук `zah.LateTick` (реестр 86, 0xAF50518): на время оригинала TLS-ячейка = аниматор `zah+16`; хук `Animator.Play(int)` (реестр 87, 0x84D292C: единственный вызов Animator в `zah` — `bl 0x84d292c`) пропускает Play именно для этого аниматора. `sub_2628054`: один раз на поколение маски `HasState(0, 1432961145)` → `Play(1432961145, 0, 0)` + `Update(0)` | `ScopeHider`/`ShakeReset`/`skip_play`; реестр 91 = `Animator.Play(int,int,float)` 0x84C543C (подтверждено: `0x84d292c` хвостом прыгает на него) |
| no_weapon_sway | хуки `rjd.umdj(Transform, yio)` (реестр 96, 0xA4CC5E0) и `rjd.umed(GunSightViewParameters, yio)` (97, 0xA4CF184), обработчики `sub_26286A8` / `sub_26289B0`: после оригинала вернуть позицию и euler у Transform (umdj) / 24 байта `yio+16` (umed), если это руки локального игрока (`sub_2628540`: у `PlayerAnimationData` локального игрока `IsFirstPerson` +164, `ArmsShaker` +232 == this, `ArmsCamera` +144 == yio) | `sway::` в `core/camera_effects.h`; локальный `PlayerAnimationData` берётся из единственного хука `lqg.hmij` (`observe_local_animation`, +0xA0) |

Отличия от Nuar (все честно проставлены в коде):
* Проверка «это локальный `zah`» (`zah+24 == qword_414B2C0`) не делается: считается, что `zah` один на клиент.
* Для позиции/euler используются мировые `get/set_position` и `get/set_eulerAngles` (слоты Nuar 94/95 двусмысленны между world и local; восстановление симметрично, поэтому результат тот же, пока родитель не двигается в самом вызове).
* GC-handle на `CanvasGroup` не держится: указатель хранится сырым и проверяется на жизнь (`m_CachedPtr != 0`) перед использованием.
* Хуки ставятся независимо; `Animator.Play`-хук ставится только вместе с `zah.LateTick` (иначе блокировал бы всегда).
* Флаг `espfull.nocameffx` отключает все четыре группы.

## Обновление 08.12.2026: перенесены `remove_scope_zoom`, `viewmodel x/y/z/fov` и `recoil` (не проверено в игре)

### 1. `remove_scope_zoom` (`sub_26276AC`, `sub_2625D44`, `sub_2626228`, `sub_26234A8`)
* Формула `sub_2626228` перенесена в `src/core/camera_effects.h` (`camfx::compute_camera_fov`): при `remove_zoom_active` возвращает `wanted_fov` (если включён `cam.fov`) либо `60.0` (если `cam.fov` выключен, как `sub_26276AC`); без `remove_zoom_active` и с известным `base_fov` из `ntp+0x10 (yio) + 0x48` масштабирует FOV пропорционально `2*atan(tan(base/2)*tan(want/2)/tan(30°))`.
* Интегрировано в `game/camera_fx.cpp` (`CameraFx::on_tick(cam, scoped, base_fov_hint)`), вызывается из `hk_third_camera` (`ntp.ordq`) с чтением `yio+0x48` и сверкой зума (`game::local_scoped_for_camera`, аналогично `sub_26234A8`: `PlayerAnimationData` `+164`/`+208`/`+241`/`+256` + `boe.AimState`).
* Меню: добавлен независимый тумблер `cam.no_zoom` («Зум прицела», связан с `visuals.remove_scope_zoom`). Отличие от Nuar: в Nuar `sub_26213A0` требует `hide_scope && remove_scope_zoom`, у нас тумблер `cam.no_zoom` работает самостоятельно.

### 2. `viewmodel x/y/z/fov` (`sub_26395A0` → `2E411D0…E4` → `sub_262EA30`)
* Публикатор найден: `sub_26395A0` (named.c:2659804) копирует поля `+980…+996` визуального блока (`byte_4462318`, смещения `13944…13960` в `cfg_key_offsets.json`) в атомарные глобалы `dword_2E411D4/D8/DC` (x/y/z), `byte_2E411E0` (`viewmodel_fov`), `dword_2E411E4` (`viewmodel_fov_value`, дефолт `45.0f`).
* Потребитель найден: `sub_262EA30` (named.c:2650463), вызывается из `sub_2631EA0` перед `spr.LateTick`. Проверяет `PlayerAnimationData.IsFirstPerson` (`+164`), берёт `ArmsCamera` `yio` (`+144`):
  * **FOV:** пишет `viewmodel_fov_value` в `yio+0x48` (`qaud`); наш контроллер (`viewmodel::ViewmodelController` в `src/core/camera_effects.h`) также восстанавливает исходное значение при выключении, если игра не перезаписала его.
  * **X/Y/Z:** берёт локальный `ziy` → `+0x30` (`CharacterBindings`) → `+0x30` (`Animator`) → `Animator.GetBoneTransform(54)` (`UpperChest`), вызывает `rge.hgiz(ValueTransform{{x,y,z},{0,0,0}}, yio+0x10)` (`kValueTransform_Compose`) и сдвигает позицию кости на `composed.pos - yio.pos` через `Transform.set_position`.
* Подключено в `game/camera_effects.{h,cpp}` (`publish_viewmodel`, `observe_local_ziy`, `apply_viewmodel`), вызывается в `hk_third_camera` перед `orig_third_camera`. Новых RVA/прологов не потребовалось — все 4 метода уже закреплены в `build_config.h`. Меню: `cam.wx/wy/wz`, `cam.wfov`, добавлен ползунок `cam.wfov.val` (45..100°, дефолт 45°), все привязаны к `visuals.viewmodel_*`.

### 3. `recoil` (`sub_256ADA8`, `sub_256B638`, `sub_256ACF8`, `sub_256B760`, `sub_256B870`, `sub_256B9B0`, `sub_256B924`, `sub_256A920`, `sub_256AA98`, `sub_2561900`, `sub_256BD00`)
* Разобран стык с `sub_256BD00` (named.c:2515857..2515879) и возвращаемое значение `sub_256B9B0` по ARM64-дизассемблеру (`0x256B9B0..0x256BB88`): `sub_256B9B0` возвращает в `s0` итоговую цель оси (`*base_target + delta` либо обновлённый `*base_target`), а `sub_256BD00` складывает базовый угол (ручной или от Aim) с `delta`, вызывает `apr.nyzi` и фиксирует фактически применённый сдвиг после клампа pitch через `sub_256A920`.
* Перенесено в `src/core/recoil.{h,cpp}` (`RecoilController`, `BurstTracker`, ветка `start_after_shots == 0` и ветка серии `start_after_shots > 0` с `step_axis`, `clamp_toward_zero`, `carry` и затуханием).
* Интегрировано в `src/game/aim_runtime.{h,cpp}` (чтение `boe+0x78` множителя и `RecoilState` по `boe+0xA0/A8/B0/BC`, работа как с Aim, так и отдельно при `with_aimbot_only == false`, вычет `recoil_applied` из ручной дельты `Controller::update`, откат `unwind_recoil` по `sub_256AA98` при выключении/смене оружия).
* Меню: добавлена страница деталей `recoil` в `src/ui/nuar/details.cpp` (`aim.recoil.vert/horiz/smooth/start_after/aim_only`), `aim.recoil`, её параметры, `aim.random` и `aim.spread` переведены из `Unavailable` в `Partial` в `src/ui/nuar/aim_bind.cpp`.
* Отличия от Nuar: счётчик выстрелов серии `BurstTracker` строится из изменений `RecoilState.LastShotTime`/`Progress` (с выдачей pre-shot `prev_shot_time_` на кадре нового выстрела, чтобы `new_shot_time` перепривязывал `start_axis_tracking` на каждом выстреле серии), а не из обфусцированного рекордера `zmmword_2C8285C`.

### 4. Добор оставшегося из блока (08.12.2026): `mnx.uoff`, `g_camera_recoil_offset`, `aim.random`, `aim.spread`
* **Хук реестра 85 `mnx.uoff` (`0xAA0C508`, обработчик Nuar `sub_2627E1C`):** перенесено в `src/core/camera_effects.h` (`camfx::skip_recoil_kick`) и `src/game/camera_effects.cpp` (`hk_recoil_kick`, пролог проверен по `libunity.so`). При включённом `no_camera_shake` и совпадении `*( *(mnx+0x38) + 0x10 ) == local_main_yio` пропускает `orig_mnx_uoff` (убирает отдачу камеры от выстрела).
* **`g_camera_recoil_offset` (`sub_256A920` → `sub_2627404` + откат `sub_26218F4`):** оказалось, что это локальная TLS-переменная `aim_assist`, а не внешний импорт. Перенесено в `camfx::CameraRecoilCancel` (`src/core/camera_effects.h`), публикуется из `AimRuntime` после `recoil_.commit` и сбрасывается в `unwind_recoil`; в `hk_third_camera` (`main.cpp`) вычитает `(applied_pitch, applied_yaw)` из `yio+0x1C` (`yio.wnvc.euler`) в `Transform.set_eulerAngles(spr+0x18)` и возвращает `yio+0x1C` при выключении, если угол не изменён игрой (`std::remainder < 0.001°`).
* **`aim.random` (`sub_256E480`, `sub_256E344`, `sub_256ADA8:2513941..2513972`):** перенесён точный SplitMix64 (константа `0x4B7FFFFF = 16777215.0f` подтверждена по ARM64 `0x256E558`, где Hex-Rays округлил её до `16777000.0`). Подключено в `aim::Controller::update` (джиттер `reaction_ms` и `smoothness` с клампом `[1, 20]`) и `aim::RecoilController::update` (джиттер `vertical_percent` и `horizontal_percent`).
* **`aim.spread` / `recoil.no_spread` (`sub_2582234`, `sub_25838C8`, `sub_2583AE0`, `sub_258196C`, `sub_257DDD4`):**
  * В `src/core/spread_solve.h` перенесён полный цикл `sub_2582234`: 1-шаговый предварительный сдвиг углов (`named.c:2533528..2533541`) + до 6 итераций 2D Newton-Raphson (`h = 0.05°`, ранний выход `<= 0.01°`, приёмка `<= 0.05°`, шаг `±15°`, `det >= 1e-9`).
  * В `AimRuntime::capture` (`src/game/aim_runtime.cpp`) работают **оба** пути Nuar: (1) Silent Aim с целью (`&fresh_point`); (2) **Standalone No Spread** без Silent Aim / без цели (`sub_257DDD4(v203, 0, 1)`), вычисляющий целевой луч с обнулённым `WeaponContext.AccuracyContext` (`+0x40`, 8 байт, `sub_2583AE0 a3=1`) и восстанавливающий углы камеры сразу после выстрела (`capture_silently`).
  * В `TriggerUnity::State::evaluate` (`src/game/trigger_unity.cpp`) и `trigger_bind.cpp` подключена связка с Triggerbot (`sub_258196C:2533047`): при включённом `aim.spread` трассируются точные предсказанные лучи разброса (`sub_258375C`: `hit_random_state(tick)` → `rax.ofug` → `ahl.hsht`).
* **Carry-непрерывность серии recoil (`sub_2569B50`):** `BurstTracker::observe` принимает текущую цель `RecoilController::target()` и передаёт `have_carry` + `carry_target`/`carry_base` на 4-м и последующих выстрелах серии (`shot_count > start_after_shots + 1`).
* **Исправления самопроверки:** (1) `BurstTracker::observe` выдаёт `prev_shot_time_` на кадре перехода выстрела; (2) `aim::Controller::update` сохраняет `previous_view_` без `frame.recoil_applied`; (3) `AimRuntime::on_local` сохраняет `identity_` для standalone `no_spread`, не теряет standalone recoil при ранних выходах Aim и делает `unwind_recoil` при смене настроек.

### Проверки 08.12.2026 (хост + Unicorn + Android сборка; телефон не использовался)
* Unicorn ARM64 дифференциальная сверка против `deobf/libq7m4t8k2.so`: **1800/1800** совпадений (`sub_2626228`: 300, `sub_256B638`: 300, `sub_256B924`: 300, `sub_256B9B0`: 300, `sub_256E480`: 300, `sub_256E344`: 300).
* `./build.sh test` (39 тестов, включая `test_recoil`, `test_camera_effects`, `test_camera_fx`, `test_aim_control`, `test_world_fx`) и ASan/UBSan для `test_recoil`/`test_camera_effects`/`test_aim_control` — прошли.
* `./build.sh` (Android ARM64): `build/libespfull.so` SHA-256 `d483fda9d7bf30a1a841b903f23e947210c03cd09d91c86edd3a586fca5d2ea4`, `build/libespfull.stripped.so` SHA-256 `1673d9d9a5160662e1699824cd1ca8633d80a794abfaf2803dab1451251d8bb8`.
* Не проверялось в живой игре: фактическое поведение `remove_scope_zoom`, сдвиг кости 54 и FOV `ArmsCamera`, `mnx.uoff` + `CameraRecoilCancel`, `RecoilState`/`aim.random`/`aim.spread` (Silent, standalone и Triggerbot) на Huawei.

## Статус блока
Все пункты из блока камеры/отдачи (`hide_scope`, `remove_scope_zoom`, `no_camera_shake` включая `mnx.uoff` и `g_camera_recoil_offset`, `no_weapon_sway`, `viewmodel x/y/z/fov`, `recoil` с серией и carry, `aim.random`, `aim.spread` для Silent, standalone и Triggerbot) перенесены и проверены статически + хост-тестами + Unicorn ARM64; живая проверка в игре на устройстве не выполнялась.
