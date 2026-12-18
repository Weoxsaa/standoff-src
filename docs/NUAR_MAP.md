# Соответствие функций Nuar и файлов espFULL (RVA нагрузки `libq7m4t8k2.so`)

| Nuar | роль | espFULL |
|---|---|---|
| `0x24FAB48` | детур `eglSwapBuffers` | `src/main.cpp: hk_swap` |
| `0x27BC7CC` | кадр ImGui 1.92.8 | `src/main.cpp: render_overlay` |
| `0x263A9C0` | диспетчер мирового оверлея, снимок из тройного буфера | `src/esp/renderer.cpp`, `snapshot.h` |
| `0x26FF200` | проекция точки | `core/projection.cpp: project_point` |
| `0x26FFC24` | запись игрока на экране | `core/projection.cpp: build_player_screen_record` |
| `0x26FF3E4` | 3D-бокс | `core/projection.cpp: build_box3d` |
| `0x267EE38` | трассеры | `esp/draw_tracers.cpp` |
| `0x2685D60`, `0x2684694` | рамка, полосы, подписи игрока | `esp/draw_players.cpp` (поведение) |
| `0x2694618` | выпавшее оружие | `esp/draw_world.cpp: draw_dropped` (поведение) |
| `0x2694C70` | бомба | `esp/draw_world.cpp: draw_bomb` (частично точно) |
| `0x273745C` | загрузчик конфигурации (ключ → смещение) | `esp/visuals_config.gen.h` |
| `0x256BD00` / `apr.ouni` | хук аима, производитель данных | `game/world_source.cpp: on_local_player` |
| `0x2683500`, `0x268408C`, `0x267F22C`, `0x267F89C`, `0x2696294`, `0x2680F90`, `0x25FEE58` | остальные проходы | не восстановлены |

Подробные разборы: `reference/ESP_DRAW_MAP.md`, `reference/ESP_OFFSETS.md`, `reference/DEOBF_REPORT.md`.
