# Мувмент Nuar: что найдено и что перенесено (2026-12-07, статически)

Конфиг: `misc.movement` — enabled (17208), strength (17212, float 0..100), edge_jump (17216), auto_jump (17217), fast_stop (17218). Меню espFULL: `msc.strafe`, `msc.bhop`, `msc.edge`, `msc.stop`; слайдера силы в меню нет, берётся 100.

## Публикатор — `sub_25557F0` (named.c :2498xxx)
Читает структуру `{u8 enabled; f32 strength; u8 edge_jump; u8 auto_jump; u8 fast_stop}` и пишет маску `qword_4147478`:
`bit32` = air strafe (только если enabled и strength > 0, младшие 32 бита = float силы, зажатой в 0..100, NaN → 100), `bit33` = edge_jump, `bit34` = auto_jump, `bit35` = fast_stop. Три последних не зависят от `enabled`. Перенесено: `core/movement.cpp: encode()`.

## Хуки (установщик `sub_2554CFC`)
| Регистр | Метод | RVA | Обработчик Nuar | espFULL |
|---|---|---|---|---|
| 45 | `bni.baqa(this, Vector3& velocity, xws, float dt)` | 0xAA04CB4 | `sub_255522C` | `game/movement.cpp: hk_air` |
| 70 | `bni.oaow(this, xws, Vector3& velocity, ExecuteTime)` | 0xA9FBE54 | `sub_2559810` | `game/movement.cpp: hk_jump` |

Разбор оригинала по дизассемблеру libunity: `baqa` идёт воздушной веткой, когда `state+108 != 0 && state+96 == 0`; `oaow` — ветка прыжка: при нажатом `xws+49` на земле ставит `velocity.y = sqrt(2*G*JumpHeight)`. Поля: `bni+16` CharacterController, `+24` объект с флагом `+32`, `+32` состояние (`+96` на земле, `+108` в прыжке), `+40` `PlayerTranslationParameters` (`+16` G, `+92` AirAcceleration, `+96` AirSpeed, `+100` BunnyJumpMaxSpeed, `+104` JumpHeight). `xws`: `+16` tick, `+40` Vector2 движения, `+48` байт (в Nuar участвует как «присед»), `+49` прыжок, `+50` атака.

## Air strafe — ПЕРЕНЕСЕНО (математика точная, в игре не проверено)
`sub_2559308` → `core/movement.cpp: air_strafe()`. Скорость переводится в систему тела (`to_body_frame`, кватернион CharacterController должен быть чистым yaw), затем подбирается проекция скорости на направление ввода: целевая = `min(|v|, AirSpeed − AirAcceleration·dt)`; при силе < 100 между текущей и целевой проекциями идёт сглаженная (smoothstep) интерполяция по приросту скорости с бисекцией (число шагов — обфусцированная константа, взято 32). Из двух направлений ±θ от скорости выбирается то, чей результирующий вектор ближе к вводу игрока. Результат записывается в `xws+40` (move) перед оригинальным `baqa`. Условия Nuar: в воздухе, прыжок зажат (`xws+49 == 1`) либо активен автопрыжок (нет приседа, флаг `bni+24→+32` пуст), движение ввода ≥ 1e-4.

## Auto jump — ПЕРЕНЕСЕНО
В `sub_2559810`: на земле (`+96 == 1`, `+108 == 0`), `xws+48 == 0`, `xws+49 == 0`, флаг `+32` пуст, `0 < dt ≤ 0.1`, `G`, `JumpHeight` конечны и неотрицательны → `xws+49 = 1` до оригинального `oaow`. `core/movement.cpp: jump_ready()`.

## Контекст «это моя команда»
Nuar сверяет команду с TLS-записью, которую заполняет его хук локальной команды. В espFULL это `game::movement_observe_command(command)` из `hk_aim_command` (kjn.bvdw): хуки действуют только на тот же объект команды с тем же tick (`xws+16`). Если `kjn.bvdw` не установлен, мувмент не срабатывает (безопасный отказ). В логе: `movement: air strafe first applied` / `auto jump first applied`; счётчики — `game::movement_stats()`.

## Edge jump — ПЕРЕНЕСЕНО (в игре не проверено)
`sub_2559810` → `sub_2559CAC`, `sub_255A948`, `sub_255B44C`, `sub_255B5D4`, `sub_255C1C0` → `core/movement.{h,cpp}` (`predict_horizontal_step`, `edge_jump_should_trigger`), `game/movement.cpp` (`try_edge_jump`, вызывается до `orig_jump` в `hk_jump`), `tests/test_movement.cpp`.
Используются 19 проверенных 16-байтных прологов и RVA Unity/BCL в `build_config.h` (`Component.get_transform`, `Component.GetComponentInParent`, `Transform.*`, `CharacterController.*`, `Physics.RaycastNonAlloc`/`OverlapSphereNonAlloc`/`OverlapCapsuleNonAlloc`, `Object.FindObjectFromInstanceID`, `AnimationCurve.Evaluate`), буферы `RaycastHit[64]`/`Collider[64]` закрепляются через `GCHandle`, самоколлайдеры игрока отсеиваются по `"Axlebolt.Standoff.Gameplay.Player.PlayerBindings, Axlebolt.Standoff.Gameplay.Player"` и `Transform.IsChildOf`.

## Fast stop и Auto stop — ПЕРЕНЕСЕНО (в игре не проверено)
* **Fast stop** (`bit35`): `sub_25559D0` → `sub_2558944` + `sub_2557CAC` + `sub_2557ED4` + `sub_25590A4` → `core/movement.{h,cpp}` (`clamp_move_to_speed`, `scale_move_input`, `fast_stop_solve`), `game/movement.cpp` (`hk_jump` после `orig_jump`). При отпущенном вводе пользователя (`|user_move| < 0.05`, захватывается в `movement_observe_command`) подаёт встречный тормозной импульс в системе тела (`0.002` на земле при `CounterDecel > StopDecel` или `0.99999` в воздухе).
* **Auto stop** (`auto.stop`, `mode`, `react`, `on_target`, `on_shot`, `lead`, `jump`, `between`, `crouch`): `sub_25559D0` + `sub_2558874` (`auto_stop_walk_speed`) → `core/movement.{h,cpp}` (`auto_stop_solve`), `ui/nuar/aim_bind.cpp`, `main.cpp` (`publish_auto_stop`), `game/aim_runtime.cpp` + `game/trigger_{runtime,unity}.cpp` (`movement_report_aim`, `movement_report_trigger`), `game/movement.cpp` (`hk_jump` после `orig_jump`). Целевая скорость: `0.34 * walk_cap` (режим `Шагом`) либо `0` (`Стоп`), включает `xws+0x30 = 1` при `crouch` на земле и воздушное торможение при `jump`.
* Побочные вызовы Nuar в тех же хуках: `sub_2524C44` (коррекция движения под анти-аим, уже в `core/anti_aim.cpp`), `sub_251B4F0` (учёт углов для анти-аима).

## Что нужно проверить на устройстве
1. `kjn.bvdw`-команда действительно тот же объект, что приходит в `bni.baqa` / `bni.oaow` (счётчики `air_calls` / `jump_calls` должны расти).
2. Знак и система координат ввода: `xws+40` = (вправо, вперёд) в системе тела.
3. Что `xws+49` — прыжок, а `+48` — присед (по логике Nuar и дизассемблеру `oaow`; «присед» — вывод, не факт).
4. Число шагов бисекции при силе < 100 (в Nuar обфусцированная константа; 32 — оценка, на результат влияет в пределах точности double).
