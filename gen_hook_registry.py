#!/usr/bin/env python3

# ================================================================================
# Do not re-upload without credits:
# Bot: @imguisource_bot
# ImGui Source: @ImGui_Source_FIXNEY
# shit src 🧨: @il2cpp_src
# ================================================================================

"""docs/NUAR_HOOK_REGISTRY.md from artifacts/registry/registry_all.json (+hook_installs.json)."""
import json, os
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
rows = json.load(open(os.path.join(root, 'artifacts/registry/registry_all.json')))
users = json.load(open('/dev/null')) if False else {}
hooks = {h[1]: (h[0], h[2]) for h in json.load(open(os.path.join(root, 'artifacts/registry/hook_installs.json'))) if h[1] is not None}
try: users = {int(k): v for k, v in json.load(open(os.path.join(root, 'artifacts/registry/index_users.json'))).items()}
except Exception: users = {}
ok = [r for r in rows if r['state'] == 'ok']
uniq = [r for r in ok if len(r['hits']) == 1]
amb = [r for r in ok if len(r['hits']) > 1]
miss = [r for r in ok if not r['hits']]
empty = [r for r in rows if r['state'] == 'empty']
o = ['# Реестр отпечатков Nuar → методы игры (статически, 2026-12-07)', '',
     'Таблица из 272 дескрипторов в нагрузке (`0x2A36B58`, шаг 408 байт, функция доступа `sub_2717D30(индекс)`, заполняет `sub_2717210`). Каждый хранит FNV-1a64 по 16+ замаскированным инструкциям метода',
     '(алгоритм `sub_270F240`). Резолвер: `tools/resolve_registry_all.py` (метаданные il2cpp + хеш против pinned `libunity.so` sha256 `9a2aaea4…59c7`); результат: `artifacts/registry/registry_all.json`.', '',
     f'* с отпечатком: **{len(ok)}** из 272; однозначно сопоставлено методу: **{len(uniq)}**; неоднозначно (короткие геттеры/сеттеры Unity): {len(amb)}; нет совпадения (в основном `ELF`-индексы 71–73, 123–125, 150–151, 186, 260–262 — это не методы il2cpp): {len(miss)}; **пусто в файле: {len(empty)}** (индексы 209–252, 254, 256–258, 269–271: приходят от загрузчика во время работы).',
     '* Колонка «где используется» — функции `named.c`, которые вызывают `sub_2717D30(индекс)` (то есть резолвят этот метод).', '',
     '| № | метод игры | RVA | сигнатура | функции Nuar, которые его резолвят |', '|---|---|---|---|---|']
for r in uniq:
    h = r['hits'][0]
    sig = h[3] + ' (' + ', '.join(h[4]) + ')'
    u = ', '.join(f'`sub_{x[0][2:].upper()}` (:{x[1]})' for x in users.get(r['index'], [])[:3])
    o.append(f"| {r['index']} | `{h[0]}::{h[1]}` | `{h[2]}` | `{sig[:110]}` | {u} |")
o += ['', '## Неоднозначные (несколько кандидатов с одинаковым хешем)', '']
for r in amb:
    o.append(f"* {r['index']}: " + ', '.join(f'`{x[0]}::{x[1]}`' for x in r['hits'][:4]) + (' …' if len(r['hits']) > 4 else ''))
open(os.path.join(root, 'docs/NUAR_HOOK_REGISTRY.md'), 'w').write('\n'.join(o) + '\n')
print(len(uniq), len(amb), len(miss), len(empty))
