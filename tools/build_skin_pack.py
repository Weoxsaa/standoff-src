#!/usr/bin/env python3

# ================================================================================
# Telegram:
# - Bot: https://t.me/imguisource_bot
# - ImGui Source: https://t.me/ImGui_Source_FIXNEY
# - shit src 🧨: https://t.me/il2cpp_src
# ================================================================================

"""Builds espfull_skins.pak (read by src/ui/nuar/skin_data.cpp) from the parsed catalog.

Input JSON: {"weapons":[{"name":..., "thumb":"path.jpg", "skins":[{"name","st","bar":[r,g,b],"bg":[r,g,b],"icon":"path.jpg"}]}]}
Usage: build_skin_pack.py input.json out.pak [skin_ids.json]
Format (little endian): "SKN2", u32 weapons; per weapon: u8 len + name, u32 slot_off (payload-relative), u32 thumb_len + png, u16 skins;
per skin: u8 len + name, u8 st, u32 definition id, 3 bytes bar rgb, 3 bytes bg rgb, u32 jpeg_len + jpeg.
"""
import io, json, struct, sys, pathlib
from PIL import Image
src, out = sys.argv[1], sys.argv[2]
data = json.load(open(src))
ids = json.load(open(sys.argv[3])) if len(sys.argv) > 3 else {}
buf = bytearray(b'SKN2')
buf += struct.pack('<I', len(data['weapons']))
def s8(s):
    b = s.encode('utf8')[:255]
    return struct.pack('<B', len(b)) + b
for w in data['weapons']:
    buf += s8(w['name'])
    wid = ids.get(w['name'], {})
    slot = int(next((v['slot'] for v in wid.values() if 'slot' in v), '0x0'), 16) - 0 if wid else 0
    buf += struct.pack('<I', slot)
    th = b''
    if w.get('thumb') and pathlib.Path(w['thumb']).exists():
        # catalog thumbnail: remove the cell background so the weapon sits directly on the card (PNG with alpha)
        im = Image.open(w['thumb']).convert('RGB')
        px = im.load(); W, H = im.size
        bg = px[3, H // 2]
        out_im = Image.new('RGBA', (W, H))
        po = out_im.load()
        for y in range(H):
            for x in range(W):
                r, g, b = px[x, y]
                dist = max(abs(r - bg[0]), abs(g - bg[1]), abs(b - bg[2]))
                a = max(0.0, min(1.0, (dist - 5) / 28.0))
                po[x, y] = (r, g, b, int(a * 255))
        bio = io.BytesIO(); out_im.save(bio, 'PNG', optimize=True); th = bio.getvalue()
    buf += struct.pack('<I', len(th)) + th
    buf += struct.pack('<H', len(w['skins']))
    for k in w['skins']:
        did = wid.get(f"{k['name']}|{1 if k['st'] else 0}", {}).get('id', 0)
        if not did and k['st']:   # StatTrack id = normal id + 1,000,000 (measured)
            base_id = wid.get(f"{k['name']}|0", {}).get('id', 0)
            did = base_id + 1000000 if base_id else 0
        buf += s8(k['name']) + struct.pack('<B', 1 if k['st'] else 0) + struct.pack('<I', did) + bytes(k['bar']) + bytes(k['bg'])
        ic = pathlib.Path(k['icon']).read_bytes()
        buf += struct.pack('<I', len(ic)) + ic
open(out, 'wb').write(buf)
print(len(data['weapons']), 'weapons,', sum(len(w['skins']) for w in data['weapons']), 'skins,', len(buf), 'bytes ->', out)
