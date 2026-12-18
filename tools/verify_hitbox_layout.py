#!/usr/bin/env python3

# ================================================================================
# Official Telegram Bot: t.me/imguisource_bot
# Official Channels:
# 1. ImGui Source -> t.me/ImGui_Source_FIXNEY
# 2. shit src 🧨 -> t.me/il2cpp_src
# ================================================================================

"""Check build-specific hitbox bindings and emulate Nuar's actual bone classifier.

Needs pyelftools and unicorn==2.1.4. No game/device is started. Only the
self-contained ARM64 block 0x26140AC..0x26140F4 is executed under Unicorn.
"""
import argparse
import ctypes
import hashlib
import json
from pathlib import Path
import random
import re
import struct
import subprocess
import sys
import tempfile

from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM64, UC_MODE_ARM
from unicorn.arm64_const import UC_ARM64_REG_X22, UC_ARM64_REG_W26, UC_ARM64_REG_PC

ROOT=Path(__file__).resolve().parents[1]
EXPECTED_GAME="9a2aaea4bc13a3b91a4175ba24756fd242238be29f2e90c07317310671b059c7"
EXPECTED_PAYLOAD="4007f1d2fa6bfc41a81e15eb0f7fb712fe7f36224df91fc02ab8ef41dd8d3eef"


class Image:
    def __init__(self,path,expected):
        self.path=path.resolve()
        self.digest=hashlib.sha256(self.path.read_bytes()).hexdigest()
        if self.digest!=expected:
            raise ValueError(f"Unexpected input SHA-256: {self.path}")
        self.segments=[]
        with self.path.open("rb") as source:
            elf=ELFFile(source)
            if elf["e_machine"]!="EM_AARCH64":
                raise ValueError("Not an ARM64 ELF")
            for segment in elf.iter_segments():
                if segment["p_type"]=="PT_LOAD":
                    self.segments.append((segment["p_vaddr"],segment.data()))

    def read(self,address,count):
        for start,data in self.segments:
            if start<=address and address+count<=start+len(data):
                return data[address-start:address-start+count]
        raise ValueError(f"Not file-backed: {address:#x}+{count}")


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game",type=Path,default=ROOT.parent/"libunity_check/lib/arm64-v8a/libunity.so")
    parser.add_argument("--payload",type=Path,default=ROOT.parent/"deobf/libq7m4t8k2.so")
    parser.add_argument("--output",type=Path)
    args=parser.parse_args()
    game=Image(args.game,EXPECTED_GAME)
    payload=Image(args.payload,EXPECTED_PAYLOAD)
    config=(ROOT/"src/build_config.h").read_text()
    prologues=[]
    for address,raw in re.findall(r"\{(0x[0-9A-Fa-f]+),\s*\{([^}]+)\}\}",config):
        expected=bytes(int(value,16) for value in re.findall(r"0x[0-9A-Fa-f]+",raw))
        if len(expected)!=16:
            raise ValueError(f"Invalid prologue at {address}")
        if game.read(int(address,16),16)!=expected:
            raise ValueError(f"Prologue mismatch at {address}")
        prologues.append(address)
    if len(prologues)!=51:
        raise ValueError(f"Review changed prologue coverage: {len(prologues)}")

    dump=(ROOT.parent/"il2cpp_dump/out/dump.cs").read_text()
    def class_body(name):
        match=re.search(r"^(?:public|internal) class "+re.escape(name)+r" :[^\n]*\n\{(.*?)^\}",dump,re.M|re.S)
        if not match:
            raise ValueError(f"Class not found: {name}")
        return match.group(1)

    def constant(name):
        return int(re.search(r"\b"+re.escape(name)+r"\s*=\s*(0x[0-9A-Fa-f]+)",config).group(1),16)

    layouts={
        "kZiy_HitboxArray":("ziy","ckvd"),
        "kZiy_GameObject":("ziy","ixvi"),
        "kRvj_HitboxArray":("rvj","bjqf"),
        "kHitbox_Bone":("HitBoxCollider","_hitBox"),
        "kHitbox_Collider":("HitBoxCollider","pphr"),
    }
    for name,(owner,field) in layouts.items():
        field_offset=int(re.search(r"\b"+re.escape(field)+r"; // (0x[0-9A-Fa-f]+);",class_body(owner)).group(1),16)
        if constant(name)!=field_offset:
            raise ValueError(f"Field mismatch: {name}")
    methods={
        "kZiy_Hitboxes":("ziy","huof"),
        "kRvj_Hitboxes":("rvj","huof"),
        "kCollider_get_enabled_Injected":("Collider","get_enabled_Injected"),
        "kCollider_get_bounds_Injected":("Collider","get_bounds_Injected"),
        "kCollider_ClosestPoint_Injected":("Collider","ClosestPoint_Injected"),
        "kComponent_get_transform_Injected":("Component","get_transform_Injected"),
        "kTransform_get_lossyScale_Injected":("Transform","get_lossyScale_Injected"),
        "kTransform_TransformPoint_Injected":("Transform","TransformPoint_Injected"),
        "kBoxCollider_get_center_Injected":("BoxCollider","get_center_Injected"),
        "kBoxCollider_get_size_Injected":("BoxCollider","get_size_Injected"),
        "kSphereCollider_get_center_Injected":("SphereCollider","get_center_Injected"),
        "kSphereCollider_get_radius_Injected":("SphereCollider","get_radius_Injected"),
        "kCapsuleCollider_get_center_Injected":("CapsuleCollider","get_center_Injected"),
        "kCapsuleCollider_get_radius_Injected":("CapsuleCollider","get_radius_Injected"),
        "kCapsuleCollider_get_height_Injected":("CapsuleCollider","get_height_Injected"),
        "kCapsuleCollider_get_direction_Injected":("CapsuleCollider","get_direction_Injected"),
    }
    for name,(owner,method) in methods.items():
        address=int(re.search(r"// RVA: (0x[0-9A-Fa-f]+);[^\n]*\n[^\n]*\b"+re.escape(method)+r"\(",class_body(owner)).group(1),16)
        if constant(name)!=address:
            raise ValueError(f"Method mismatch: {name}")
    # Independent native getters corroborate the two embedded field positions.
    for address,expected in [(0x96A6DD0,"001440f9c0035fd6"),(0x96A6E88,"001040f9c0035fd6"),(0x8D7F958,"002840f9c0035fd6")]:
        if game.read(address,8).hex()!=expected:
            raise ValueError(f"Native getter mismatch: {address:#x}")

    begin,end=0x26140AC,0x26140F4
    emulator=Uc(UC_ARCH_ARM64,UC_MODE_ARM)
    emulator.mem_map(0x2614000,4096)
    emulator.mem_write(begin,payload.read(begin,end-begin))
    emulator.mem_map(0x84D000,4096)
    emulator.mem_write(0x84D71C,payload.read(0x84D71C,55))
    record=0x100000
    emulator.mem_map(record,4096)
    emulator.reg_write(UC_ARM64_REG_X22,record)
    rng=random.Random(20261205)
    values=list(range(-128,257))+[-(1<<31),(1<<31)-1]+[rng.randint(-(1<<31),(1<<31)-1) for _ in range(1000)]
    with tempfile.TemporaryDirectory(prefix="hitbox-classifier-") as temporary:
        wrapper=Path(temporary)/"wrapper.cpp"
        library=Path(temporary)/("reference.dylib" if sys.platform=="darwin" else "reference.so")
        wrapper.write_text('#include "game/hitbox_reader.h"\nextern "C" int classify(int bone) { return game::hitbox::bone_group(bone); }\n')
        shared=["-dynamiclib"] if sys.platform=="darwin" else ["-shared","-fPIC"]
        subprocess.run(["clang++","-std=c++20","-O1",*shared,"-Isrc",str(wrapper),"src/game/hitbox_reader.cpp","src/core/aim_geometry.cpp","src/game/net_world.cpp","-o",str(library)],cwd=ROOT,check=True)
        native=ctypes.CDLL(str(library))
        native.classify.argtypes=[ctypes.c_int]
        native.classify.restype=ctypes.c_int
        for bone in values:
            emulator.mem_write(record+0x20,struct.pack("<i",bone))
            emulator.reg_write(UC_ARM64_REG_W26,0xFFFFFFFF)
            emulator.emu_start(begin,end,count=32)
            if emulator.reg_read(UC_ARM64_REG_PC)!=end:
                raise ValueError("Classifier did not finish in its bounded block")
            actual=emulator.reg_read(UC_ARM64_REG_W26)
            if actual!=native.classify(bone):
                raise ValueError(f"Bone classifier mismatch for {bone}: ARM64={actual}, C++={native.classify(bone)}")
    evidence={
        "game_sha256":game.digest,"payload_sha256":payload.digest,
        "prologues_verified":len(prologues),"fields_verified":len(layouts),"methods_verified":len(methods),
        "classifier_rva":[hex(begin),hex(end)],"classifier_cases":len(values),
        "limits":["No game/device execution","Geometry callbacks and live objects not verified","Menu group mapping is a port decision"],
    }
    if args.output:
        args.output.write_text(json.dumps(evidence,ensure_ascii=False,indent=2)+"\n")
    print(json.dumps(evidence,ensure_ascii=False))


if __name__=="__main__":
    main()
