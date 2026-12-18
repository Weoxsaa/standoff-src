#!/usr/bin/env python3

# ================================================================================
# ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
# Telegram Bot: t.me/imguisource_bot
# ImGui Source: t.me/ImGui_Source_FIXNEY
# shit src 🧨: t.me/il2cpp_src
# ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
# ================================================================================

"""Extract all 15 hitsound MP3s from Nuar (libro.so) and emit 44.1 kHz mono PCM C++ header."""

from __future__ import annotations

import hashlib
import os
import struct
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LIBRO_PATH = ROOT.parent / "libro" / "libro.so"
PAYLOAD_PATH = ROOT.parent / "libro" / "payload" / "libq7m4t8k2.so"
OUT_PATH = ROOT / "src" / "core" / "hit_sound_data.gen.h"

# Expected off_2A51CD8 table + libro.so contiguous MP3 container [0x1d78fa4..0x1da4a44].
MP3_SPECS = [
    (1, 7, "hit", 0x1D78FA4, 3897, "4267066becf8c3debb61a863384aa4aa386b6a3f7b231d3b082bf7f8a82004c6"),
    (2, 8, "xp", 0x1D79EE0, 7984, "75b9a6bf52658fb51d9c11a55743d9da76a2bed23b7037a857d94ece18aea862"),
    (3, 9, "applepay", 0x1D7BE10, 15089, "911312145f869a607c4c92cd2f1237eac54748489d7d405bf1ea4598836d231c"),
    (4, 10, "oof", 0x1D7F904, 6355, "10cfcb325ff963d8c635d77283669d8308125961f444ee06527f2f4d3773adfb"),
    (5, 11, "oof2", 0x1D811D8, 5894, "554a9e306969245f274bb850596fed1c224ac9aa06bb8b4c02a523f7c561a3c8"),
    (6, 12, "error", 0x1D828E0, 14253, "48d51311eccff5e6d0a67eaf2d6e9f9ffe82f6a4c14e2fb111c6dabe7bf857b0"),
    (7, 13, "hitmarker", 0x1D86090, 3804, "c06f555b651afca03fad4727cb758773f2b4a3772e0dfd0a584624c3aacd5eef"),
    (8, 14, "hit2", 0x1D86F6C, 7148, "dd128c05fab5bb7bf50206fe54bd1812b8666cdd873a014a4bf0032872bf7b0c"),
    (9, 15, "headshot", 0x1D88B58, 27210, "4e4275b580748151edce921222882499f1982109ac26726977b08d38e6c9762f"),
    (10, 16, "osu", 0x1D8F5A4, 3386, "0be18c175d30aff897115cbf6ba95fceda14261d21cc09c059afd44db01d5c08"),
    (11, 17, "discord", 0x1D902E0, 5894, "bcf04f7d2676b2e9847d5f871a834d4294555669df2b48f5da87fdaa39150954"),
    (12, 18, "sonic", 0x1D919E8, 14253, "21fe2a1c58eaf58743e1c2d7cecffbc3fa23ee77de40352c47f6ba62bc70e06c"),
    (13, 19, "ping", 0x1D95198, 22612, "66b7fd13d64f8c7b8b33c263b663e13368562e4d0f4697266a9d77f9887d81bd"),
    (14, 20, "coin", 0x1D9A9EC, 15925, "ddb0ca59f5df2250024c848203c9e00963b49e888e96ac47740e3e02ea224539"),
    (15, 21, "cash", 0x1D9E824, 25120, "ada0901d2da4ff4e4e586bbf0f2030b8973e9f5ecec1d6d5151c93bfab39e84f"),
]


def verify_payload_tables(elf: bytes) -> tuple[list[int], list[int], list[str]]:
    phoff = struct.unpack_from("<Q", elf, 32)[0]
    phentsize, phnum = struct.unpack_from("<HH", elf, 54)
    segs = []
    for i in range(phnum):
        pt, _, p_off, p_va, _, _, p_msz, _ = struct.unpack_from("<IIQQQQQQ", elf, phoff + i * phentsize)
        if pt == 1:
            segs.append((p_va, p_va + p_msz, p_off))

    def va2off(va: int) -> int:
        for a, b, off in segs:
            if a <= va < b:
                return off + (va - a)
        raise ValueError(f"unmapped VA {hex(va)}")

    shoff = struct.unpack_from("<Q", elf, 40)[0]
    shentsize, shnum = struct.unpack_from("<HH", elf, 58)
    relas: dict[int, int] = {}
    for i in range(shnum):
        sh_type = struct.unpack_from("<I", elf, shoff + i * shentsize + 4)[0]
        if sh_type == 4:  # SHT_RELA
            r_off, r_sz = struct.unpack_from("<QQ", elf, shoff + i * shentsize + 24)
            for p in range(r_off, r_off + r_sz, 24):
                ra, rinfo, radd = struct.unpack_from("<QQq", elf, p)
                if (rinfo & 0xFFFFFFFF) == 1027:  # R_AARCH64_RELATIVE
                    relas[ra] = radd

    def cstr(va: int) -> str:
        off = va2off(va)
        return elf[off : elf.index(0, off)].decode("utf-8")

    q3361c60 = struct.unpack_from("<Q", elf, va2off(0x3361C60))[0]
    max_mode = ((q3361c60 & 0xFFFFFFFF) | 0xA286A4A8) - (q3361c60 & 0xA286A4A8)
    assert max_mode == 15, f"unexpected max_mode={max_mode}"

    for idx, (cfg_id, asset_id, name, *_rest) in enumerate(MP3_SPECS):
        va = 0x2A51CD8 + idx * 16
        assert cstr(relas[va]) == name, f"mismatch at {idx}: {cstr(relas[va])} != {name}"
        elf_aid = struct.unpack_from("<I", elf, va2off(va + 8))[0]
        assert elf_aid == asset_id, f"mismatch asset_id for {name}: {elf_aid} != {asset_id}"

    base_map = va2off(0x87CA48)
    combo_to_cfg = list(struct.unpack_from("<16i", elf, base_map + 15 * 8 + 4))
    cfg_to_combo = [0] + list(struct.unpack_from("<15i", elf, base_map + 23 * 8 + 4))
    for i in range(16):
        assert cfg_to_combo[combo_to_cfg[i]] == i
        assert combo_to_cfg[cfg_to_combo[i]] == i

    combo_labels = []
    for combo_i, cfg_i in enumerate(combo_to_cfg):
        va = 0x2A6FDF8 + cfg_i * 16
        combo_labels.append(cstr(relas[va + 8]))

    return combo_to_cfg, cfg_to_combo, combo_labels


def decode_mp3_pcm(mp3_bytes: bytes, tmpdir: str, name: str) -> list[int]:
    mp3p = os.path.join(tmpdir, f"{name}.mp3")
    wavp = os.path.join(tmpdir, f"{name}.wav")
    with open(mp3p, "wb") as f:
        f.write(mp3_bytes)
    subprocess.check_call(
        ["/usr/bin/afconvert", "-f", "WAVE", "-d", "LEI16@44100", "-c", "1", mp3p, wavp]
    )
    raw = Path(wavp).read_bytes()
    pos = 12
    while pos + 8 <= len(raw):
        cid = raw[pos : pos + 4]
        csz = struct.unpack_from("<I", raw, pos + 4)[0]
        if cid == b"data":
            samples = list(struct.unpack_from(f"<{csz // 2}h", raw, pos + 8))
            assert samples and max(abs(x) for x in samples) > 0, f"silent decoded wav for {name}"
            return samples
        pos += 8 + csz + (csz & 1)
    raise RuntimeError(f"missing WAV data chunk for {name}")


def main() -> None:
    libro_bytes = LIBRO_PATH.read_bytes()
    payload_bytes = PAYLOAD_PATH.read_bytes()
    libro_sha = hashlib.sha256(libro_bytes).hexdigest()
    payload_sha = hashlib.sha256(payload_bytes).hexdigest()

    combo_to_cfg, cfg_to_combo, combo_labels = verify_payload_tables(payload_bytes)

    all_samples: list[int] = []
    entries = []
    with tempfile.TemporaryDirectory() as tmpdir:
        for cfg_id, asset_id, name, off, sz, expected_sha in MP3_SPECS:
            blob = libro_bytes[off : off + sz]
            assert blob[:3] == b"ID3", f"missing ID3 header at {hex(off)} ({name})"
            sha = hashlib.sha256(blob).hexdigest()
            assert sha == expected_sha, f"sha mismatch for {name}: {sha} != {expected_sha}"
            pcm = decode_mp3_pcm(blob, tmpdir, name)
            entries.append((cfg_id, asset_id, name, len(all_samples), len(pcm), off, sz, sha))
            all_samples.extend(pcm)

    lines = [
        "#pragma once",
        "",
        "// Generated by tools/gen_hit_sounds.py from Nuar 1.1.0.",
        f"// Source libro.so SHA-256: {libro_sha}",
        f"// Source libq7m4t8k2.so SHA-256: {payload_sha}",
        "// Decoded via macOS afconvert (-f WAVE -d LEI16@44100 -c 1).",
        "",
        "#include <cstdint>",
        "",
        "namespace hitsound::data {",
        "",
        "inline constexpr int kSampleRate = 44100;",
        "inline constexpr int kPresetCount = 15;",
        "inline constexpr int kComboCount = 16;",
        "",
        "struct PresetMeta {",
        "    int id;",
        "    uint32_t nuar_asset_id;",
        "    const char* name;",
        "    uint32_t offset;",
        "    uint32_t count;",
        "    uint32_t mp3_offset;",
        "    uint32_t mp3_size;",
        "};",
        "",
        f"inline constexpr int kComboToCfg[kComboCount] = {{{', '.join(map(str, combo_to_cfg))}}};",
        f"inline constexpr int kCfgToCombo[kComboCount] = {{{', '.join(map(str, cfg_to_combo))}}};",
        "inline constexpr const char* kComboLabels[kComboCount] = {",
        "    " + ", ".join(f'"{lbl}"' for lbl in combo_labels),
        "};",
        "",
        f"alignas(16) inline constexpr int16_t kAllSamples[{len(all_samples)}] = {{",
    ]

    per_line = 20
    for i in range(0, len(all_samples), per_line):
        chunk = ", ".join(str(x) for x in all_samples[i : i + per_line])
        suffix = "," if i + per_line < len(all_samples) else ""
        lines.append(f"    {chunk}{suffix}")
    lines.append("};")
    lines.append("")
    lines.append("inline constexpr PresetMeta kPresets[kPresetCount] = {")
    for cfg_id, asset_id, name, soff, scnt, moff, msz, sha in entries:
        lines.append(
            f'    {{{cfg_id}, {asset_id}u, "{name}", {soff}u, {scnt}u, 0x{moff:x}u, {msz}u}},  // sha256={sha[:12]}'
        )
    lines.append("};")
    lines.append("")
    lines.append("}  // namespace hitsound::data")
    lines.append("")

    OUT_PATH.write_text("\n".join(lines), encoding="utf-8")
    print(f"wrote {OUT_PATH} ({len(all_samples)} samples, {len(all_samples) * 2 / 1024:.1f} KiB)")
    for cfg_id, asset_id, name, soff, scnt, moff, msz, sha in entries:
        print(f"  {cfg_id:2d} asset={asset_id:2d} {name:10s} mp3={msz:5d} pcm={scnt:5d} sha={sha}")


if __name__ == "__main__":
    main()
