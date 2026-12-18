# Chams: композиция дыма (статический разбор, 07.12.2026)

Источник: `deobf/named.c`. Не реализовано в espFULL: нужен живой рендер для сверки пайплайна.

## Что есть в Nuar
- `sub_25A6824` (0x228): однократная регистрация идентификаторов шейдера (`sub_259E4B8(name,&id)`) и временных RT:
  `_RBSmokeWhiteRT`, `_RBSmokeTargetDepthRT`, `_RBSmokeDepthHorizontal`, `_RBSmokeDepthDilated`, `_RBSmokeSceneDepth`,
  `_RBSmokeDepthParams`, `_RBSmokeOutlineWidth` (+ `_RBSmokeBlack`/`_RBSmokeWhite` в шейдере Surface, флаг `_RBSmokeEnabled`).
- `sub_25A8628` (0x1050, `(cmdbuf, a2, a3, a4, a5, float a6, float a7)`): построитель CommandBuffer:
  1. `sub_25A8314` готовит параметры, `sub_259FEB0(RT, w, h)` выделяет RT, `sub_25A0EF8/25A1A00` — данные дыма (объём из SmokeService);
  2. `_RBSmokeSceneDepth` ← глубина сцены (`off_417F738`), далее белый/чёрный RT по `dword_41849A0/A4`;
  3. горизонтальное размытие глубины → `_RBSmokeDepthHorizontal` (проход 2 материала, `DrawMesh(..., pass=2)`),
     дилатация → `_RBSmokeDepthDilated` (pass 3), композиция в `_RBSmokeWhiteRT`/Black (pass 4, дважды: для чёрного и белого фона);
  4. `_RBSmokeDepthParams = (1/width, 1/height)`, `_RBSmokeOutlineWidth` из настройки.
  Результат: Surface/Wire/Glow читают `_RBSmokeBlack/_RBSmokeWhite`, чтобы окрашивать/скрывать чамсы за дымом.
- `sub_25A8080` (0x294) — вспомогательное освобождение/подготовка тех же RT.

## Что нужно для переноса
1. Материал с проходами 2/3/4 (горизонталь, дилатация, композиция). В извлечённом bundle (Surface/Wire/ChamsGlow/BacktrackSkeleton)
   такого шейдера нет — искать в остальных bundle Nuar (`libro/dump/bundle_*`), либо восстановить по GLSL.
2. Источник объёма дыма: `SmokeService` (`src/game/smoke_service.h`) уже находит `VolumeQuery`/`Clear`.
3. Проверка на GPU: порядок RT, ориентация, формат; без устройства/матча проверить нельзя.

## Обновление: шейдер найден (07.12.2026, статически)
- `data/chams_original.bundle` уже содержит все 13 оригинальных шейдеров, в т.ч. `Hidden/RB/ChamsSmoke` (материал **m10**,
  `assets/generated/m10.mat`; экспорт шейдера: `artifacts/chams-trigger/20261207/ChamsSmoke.shader.txt`).
  Т.е. ресурсов хватает, нехватает только кода проходов.
- Проходы `ChamsSmoke` (индексы для `DrawMesh(..., pass)`): 0 «Target depth», 1 «Outline depth» (Cull Front),
  2 «Depth dilate horizontal», 3 «Depth dilate vertical» (оба ZTest Always, ZWrite Off, Cull Off), 4 «Install private depth» (ZTest Always).
  Свойства: `_RBSmokeSceneDepth` (sampler), `_RBSmokeTargetDepth`, `_RBSmokeDepthParams` (1/w, 1/h), `_RBSmokeOutlineWidth`.
- Порядок в `sub_25A8628` (cmdbuf a1; a4/a5 — флаги; a6 — ширина контура ≤12; a7 — радиус ≤32):
  1. `GetTemporaryRT` ×N (`sub_259FEB0`: ширина/высота экрана), список объёмов дыма (`a2` × 80 байт: радиус, позиция, флаг).
  2. `SetGlobalTexture(_RBSmokeSceneDepth, глубина сцены)`; RT Target/Scene/White (`dword_41849A8/A0/A4`) создаются с форматами `dword_2F7D330/334/338`.
  3. Если радиус > 0: горизонтальный (`_RBSmokeDepthHorizontal`) и вертикальный (`_RBSmokeDepthDilated`) RT; `_RBSmokeDepthParams = (1/w,1/h)`,
     `_RBSmokeOutlineWidth = clamp(a6,0,12)`.
  4. SetRenderTarget(Target) → Clear(depth) → для каждого объёма DrawMesh (`xmmword_416C6F0`) — «Target depth» (pass 0) и «Outline depth» (pass 1, если контур).
  5. Дилатация: SetRenderTarget(Horizontal) + `DrawMesh(quad, pass 2)`; SetRenderTarget(Dilated) + `DrawMesh(quad, pass 3)`; `_RBSmokeTargetDepth` = результат.
  6. Композиция в `_RBSmokeWhiteRT`/`_RBSmokeBlackRT`: SetRenderTarget(White/Black, Clear) → `DrawMesh(quad, pass 4)` («Install private depth»)
     → затем отрисовка рендереров персонажей (`off_5EBA6E0` по списку `qword_417F948`) для каждой из двух целей.
  7. Глобальные текстуры `dword_418498C`/`dword_4184990` ← Black/White RT; в конце восстановление цели (`dword_2EC51EC/F0`).
- Осталось для порта: точные форматы RT (`dword_2F7D330..338`), флаги Clear, порядок `SetViewport` и матрицы; всё это — сверка с кадром
  на устройстве. Без неё включать `_RBSmokeEnabled=1` нельзя.

## Обновление: форматы RT для дыма найдены (статически)
`dword_2F7D330/334/338` разрешаются по имени при первом вызове (`sub_25A63E4`): **ARGBHalf (=2)**, **RFloat (=14)**, **RenderTextureReadWrite.Linear (=1)**.
`off_417F720` = `CommandBuffer.GetTemporaryRT(nameID, width, height, depthBuffer, filter(=0 Point), format, readWrite, antiAliasing(=0))`;
глубина RT = 24 бита у RT, который не совпадает по id с «целевым» (`dword_41849A8`), иначе 0; RT глубины/расстояния (`_RBSmokeTargetDepthRT`,
горизонтальный/расширенный `dword_4184998/418499C` при флаге `byte_41849B8`) — всегда RFloat/Linear/depth 0; RT белого/чёрного фона — ARGBHalf/Linear.
`_RBSmokeDepthParams = (1/width, 1/height, outlineWidth?)` пишется через `off_416C648` (SetGlobalVector). Порядок проходов — как в разделе выше.
Остаётся то, что видно только на GPU: ориентация/viewport, точные флаги Clear (в IL `Clear(depth, color, bg)`), поэтому `_RBSmokeEnabled` остаётся выключенным.
