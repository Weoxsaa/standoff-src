#!/usr/bin/env python3

# ================================================================================
# Telegram Hub: @imguisource_bot / ImGui Source @ImGui_Source_FIXNEY / shit src 🧨 @il2cpp_src
# ================================================================================

"""Export existing Aim decompilation and its unresolved boundaries reproducibly."""
import argparse
import csv
import hashlib
import io
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile


ROOTS = {
    "local_player_tick": "0x256bd00",
    "configuration_reader": "0x255fbe0",
    "command_entry": "0x251630c",
    # The saved graph misses this edge across the command thunk's BR.
    # llvm-objdump confirms BL 0x2577164 at RVA 0x2516378.
    "command_body": "0x2577164",
    "playback_entry": "0x2576fb8",
    "silent_selection": "0x2577dc8",
    "silent_preparation": "0x257cea4",
    "scoped_original_call": "0x2576360",
    "angle_solver": "0x2586934",
    "silent_solver": "0x2582234",
}
EXPECTED_PAYLOAD = "4007f1d2fa6bfc41a81e15eb0f7fb712fe7f36224df91fc02ab8ef41dd8d3eef"
HEADER = re.compile(r"^// ==== (0x[0-9a-f]+) size=(0x[0-9a-f]+) ====", re.M)


def sha256(path):
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def write_tsv(path, fields, rows):
    with path.open("w", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=fields, delimiter="\t")
        writer.writeheader()
        writer.writerows(rows)


def export(project, destination, objdump):
    named_path = project / "deobf/named.c"
    graph_path = project / "deobf/graph_named.json"
    payload = project / "deobf/libq7m4t8k2.so"
    if sha256(payload) != EXPECTED_PAYLOAD:
        raise ValueError("Payload SHA-256 differs from the analyzed Nuar build")
    if destination.exists():
        raise FileExistsError(f"Choose a new output directory: {destination}")
    text = named_path.read_text(encoding="utf-8", errors="strict")
    matches = list(HEADER.finditer(text))
    sections = {}
    previous_end = 0
    line = 1
    for index, match in enumerate(matches):
        line += text.count("\n", previous_end, match.start())
        end = matches[index + 1].start() if index + 1 < len(matches) else len(text)
        address = match.group(1).lower()
        if address in sections:
            raise ValueError(f"Duplicate function section: {address}")
        sections[address] = (line, match.group(2), text[match.start():end])
        previous_end = match.start()
    graph = json.loads(graph_path.read_text())
    owners = {}
    for role, root in ROOTS.items():
        pending = [root]
        seen = set()
        while pending:
            address = pending.pop()
            if address in seen:
                continue
            seen.add(address)
            owners.setdefault(address, []).append(role)
            pending.extend(graph.get(address, []))
    addresses = sorted(owners, key=lambda value: int(value, 16))
    destination.parent.mkdir(parents=True, exist_ok=True)
    staging = Path(tempfile.mkdtemp(prefix=".aim-export-", dir=destination.parent))
    try:
        rows = []
        unresolved = []
        output_line = 3
        with (staging / "functions.c").open("w", encoding="utf-8") as output:
            output.write("// Decompiled evidence. This file is not compilable source.\n")
            output.write("// Addresses are Nuar payload RVAs, distinct from game module RVAs.\n")
            for address in addresses:
                if address not in sections:
                    unresolved.append({"rva": address, "reason": "no_saved_function_section"})
                    continue
                source_line, size, body = sections[address]
                rows.append({"rva": address, "reported_size": size,
                             "named_c_line": source_line, "export_line": output_line,
                             "roots": ",".join(owners[address])})
                output.write(body)
                output_line += body.count("\n")
                jumpouts = sorted(set(re.findall(r"JUMPOUT\((0x[0-9A-Fa-f]+)\)", body)))
                slots = sorted(set(re.findall(r"\b(off_[0-9A-Fa-f]+)\s*\(", body)))
                warnings = [value for value in ("positive sp", "decompilation failed") if value in body]
                if jumpouts or slots or warnings:
                    unresolved.append({"rva": address, "jumpouts": jumpouts,
                                       "directly_named_indirect_calls": slots, "warnings": warnings})
        write_tsv(staging / "functions.tsv", ["rva", "reported_size", "named_c_line", "export_line", "roots"], rows)
        schema_path = project / "deobf/esp_export/config_schema.tsv"
        schema = list(csv.DictReader(io.StringIO(schema_path.read_text()), delimiter="\t"))
        aim_schema = [row for row in schema if row["key"].startswith("aim.")]
        write_tsv(staging / "config_schema.tsv", list(schema[0]), aim_schema)
        offsets_path = project / "deobf/cfg_key_offsets.json"
        offsets = json.loads(offsets_path.read_text())
        aim_offsets = {key: value for key, value in offsets.items() if key.startswith("aim.")}
        (staging / "config_offsets.json").write_text(json.dumps(aim_offsets, indent=2) + "\n")
        menu_rows = []
        for relative in ("espFULL/src/ui/nuar/pages.cpp", "espFULL/src/ui/nuar/details.cpp"):
            for number, content in enumerate((project / relative).read_text().splitlines(), 1):
                for key in re.findall(r'"((?:aim|trigger|auto)\.[^"\n]+)"', content):
                    menu_rows.append({"key": key, "source": relative, "line": number})
        write_tsv(staging / "menu_keys.tsv", ["key", "source", "line"], menu_rows)
        critical = [("command entry and missing tail", 0x251630C, 0x25163BC),
                    ("dot product thunk and tail", 0x255C774, 0x255C7A8),
                    ("angle normalization", 0x255C688, 0x255C6E4),
                    ("manual steering and boolean return", 0x256E58C, 0x256E710),
                    ("silent solver", 0x2582234, 0x25823BC)]
        with (staging / "critical_assembly.txt").open("w") as output:
            for label, start, end in critical:
                result = subprocess.run([str(objdump), "-d", "--no-show-raw-insn",
                                         f"--start-address={start}", f"--stop-address={end}",
                                         str(payload)], text=True, capture_output=True, check=True)
                output.write(f"\n{label}\n{result.stdout}")
        (staging / "unresolved.json").write_text(json.dumps(unresolved, indent=2) + "\n")
        manifest = {
            "payload_sha256": EXPECTED_PAYLOAD, "address_convention": "payload_RVA",
            "roots": ROOTS, "saved_sections_total": len(sections),
            "reachable_addresses": len(addresses), "exported_sections": len(rows),
            "aim_schema_rows": len(aim_schema),
            "unique_menu_keys": len({row["key"] for row in menu_rows}),
            "inputs": {str(path.relative_to(project)): sha256(path)
                       for path in (named_path, graph_path, schema_path, offsets_path)},
            "limitations": [
                "Saved call graph omits unresolved indirect calls and orphaned tails.",
                "Reported section sizes may exclude function chunks.",
                "Cleaned pseudocode contains unverified constant folding and recovered types.",
                "Schema word+24 values are not established defaults.",
                "This extraction does not establish runtime compatibility or feature completion.",
            ],
        }
        manifest["outputs"] = {path.name: sha256(path) for path in sorted(staging.iterdir())}
        (staging / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
        staging.rename(destination)
    except BaseException:
        shutil.rmtree(staging)
        raise
    print(json.dumps({key: manifest[key] for key in (
        "reachable_addresses", "exported_sections", "aim_schema_rows", "unique_menu_keys")}))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--project", type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument("--out", type=Path)
    parser.add_argument("--objdump", type=Path, required=True)
    args = parser.parse_args()
    project = args.project.resolve()
    export(project, args.out or project / "deobf/aim_export", args.objdump)


if __name__ == "__main__":
    main()
