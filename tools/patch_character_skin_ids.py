#!/usr/bin/env python3

# ================================================================================
# Telegram community:
# Bot: @imguisource_bot
# ImGui Source: @ImGui_Source_FIXNEY
# shit src 🧨: @il2cpp_src
# ================================================================================

"""Populates verified GlovesDefinition and AgentContentEntry definition_id values
into data/espfull_skins.pak from data/skin_definitions.tsv.

Only modifies the 4-byte def_id fields of non-default entries in:
  - Перчатки (64 skins -> GlovesDefinition 3000..3070)
  - Агент Т (7 skins -> AgentContentEntry team=1 10002..10013)
  - Агент СТ (6 skins -> AgentContentEntry team=2 10001..10011)
"""
import pathlib
import re
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
PAK_PATH = ROOT / "data" / "espfull_skins.pak"
TSV_PATH = ROOT / "data" / "skin_definitions.tsv"

# Verified 1-to-1 aliases where catalog display name differs from asset_name in skin_definitions.tsv:
# - Fireborn1..6 verified by pixel match against assets/BoltDLC/fireborncollection_content_ui.bundle
GLOVE_ALIASES = {
    "Phoenix Risen": 3000,   # GlovesPhoenix
    "Punk": 3007,            # GlovesPun
    "Templar": 3017,         # Gloves_Fireborn1
    "X-Ray": 3018,           # Gloves_Fireborn2
    "Оnyx": 3019,            # Gloves_Fireborn3 (note Cyrillic О in catalog)
    "Onyx": 3019,
    "Tan Hide": 3020,        # Gloves_Fireborn4
    "Dragon Scale": 3021,    # Gloves_Fireborn5
    "Royal Rose": 3022,      # Gloves_Fireborn6
    "Mortal Veil": 3027,     # Gloves_AcidVeil
    "White Camo": 3051,      # Gloves_WhiteCammo
}

AGENT_T_ALIASES = {
    '"Scratch" Raven': 10012,      # AgentTScratchRaven
    '"Scratch" Red Viper': 10013,  # AgentTScratchRedViper
}


def norm(s: str) -> str:
    s = s.replace("О", "O").replace("о", "o")
    return re.sub(r"[^a-z0-9]", "", s.lower())


def load_tsv():
    gloves_by_norm = {}
    gloves_ids = set()
    agents_t_by_norm = {}
    agents_t_ids = set()
    agents_ct_by_norm = {}
    agents_ct_ids = set()
    for line in TSV_PATH.read_text(encoding="utf-8").splitlines()[1:]:
        kind, asset, did_s, wid, team, *_ = line.split("\t")
        did = int(did_s)
        if kind == "GlovesDefinition":
            short = re.sub(r"^gloves_?", "", asset, flags=re.I)
            gloves_by_norm[norm(short)] = did
            gloves_ids.add(did)
        elif kind == "AgentContentEntry":
            if team == "1":
                short = re.sub(r"^agentt", "", asset, flags=re.I)
                agents_t_by_norm[norm(short)] = did
                agents_t_ids.add(did)
            elif team == "2":
                short = re.sub(r"^agentct", "", asset, flags=re.I)
                agents_ct_by_norm[norm(short)] = did
                agents_ct_ids.add(did)
    return gloves_by_norm, gloves_ids, agents_t_by_norm, agents_t_ids, agents_ct_by_norm, agents_ct_ids


def main():
    gloves_by_norm, gloves_ids, agents_t_by_norm, agents_t_ids, agents_ct_by_norm, agents_ct_ids = load_tsv()
    buf = bytearray(PAK_PATH.read_bytes())
    assert buf[:4] == b"SKN2", f"Expected SKN2, got {buf[:4]!r}"
    i = 4
    nw = struct.unpack_from("<I", buf, i)[0]
    i += 4
    patched = {"Перчатки": 0, "Агент Т": 0, "Агент СТ": 0}
    for _ in range(nw):
        l = buf[i]
        i += 1
        gname = buf[i : i + l].decode("utf-8")
        i += l
        i += 4  # obsolete u32
        icon_len = struct.unpack_from("<I", buf, i)[0]
        i += 4 + icon_len
        ns = struct.unpack_from("<H", buf, i)[0]
        i += 2
        for _ in range(ns):
            sl = buf[i]
            i += 1
            sname = buf[i : i + sl].decode("utf-8")
            i += sl
            i += 1  # st
            def_off = i
            cur_def = struct.unpack_from("<I", buf, def_off)[0]
            i += 4
            i += 6  # bar + bg
            jlen = struct.unpack_from("<I", buf, i)[0]
            i += 4 + jlen
            if gname not in patched or sname == "Стандартный":
                continue
            new_def = 0
            if gname == "Перчатки":
                new_def = GLOVE_ALIASES.get(sname) or gloves_by_norm.get(norm(sname), 0)
                assert new_def in gloves_ids, f"Unmatched glove: {sname!r} -> {new_def}"
            elif gname == "Агент Т":
                new_def = AGENT_T_ALIASES.get(sname) or agents_t_by_norm.get(norm(sname), 0)
                assert new_def in agents_t_ids, f"Unmatched Agent T: {sname!r} -> {new_def}"
            elif gname == "Агент СТ":
                new_def = agents_ct_by_norm.get(norm(sname), 0)
                assert new_def in agents_ct_ids, f"Unmatched Agent CT: {sname!r} -> {new_def}"
            struct.pack_into("<I", buf, def_off, new_def)
            patched[gname] += 1
    assert i == len(buf), f"Parser desync: {i} != {len(buf)}"
    assert patched == {"Перчатки": 64, "Агент Т": 7, "Агент СТ": 6}, f"Unexpected counts: {patched}"
    PAK_PATH.write_bytes(buf)
    print(f"Patched {sum(patched.values())} character skin IDs in {PAK_PATH.name}: {patched}")


if __name__ == "__main__":
    main()
