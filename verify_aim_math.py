#!/usr/bin/env python3

# ================================================================================
# Powered by @imguisource_bot | Channels: @ImGui_Source_FIXNEY, @il2cpp_src
# ================================================================================

"""Compare recovered C++ math with the supplied ARM64 payload under Unicorn.

Requires pyelftools and unicorn==2.1.4. No target process is started.
Only math import callbacks are admitted. This does not verify game integration.
"""
import argparse
import ctypes
import hashlib
import math
from pathlib import Path
import random
import struct
import subprocess
import tempfile

from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM64, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm64_const import (
    UC_ARM64_REG_X0, UC_ARM64_REG_X1, UC_ARM64_REG_X2,
    UC_ARM64_REG_LR, UC_ARM64_REG_PC, UC_ARM64_REG_SP,
    UC_ARM64_REG_S0, UC_ARM64_REG_S1, UC_ARM64_REG_S2,
    UC_ARM64_REG_S3, UC_ARM64_REG_S4, UC_ARM64_REG_TPIDR_EL0,
    UC_ARM64_REG_S5, UC_ARM64_REG_S6,
)

EXPECTED = "4007f1d2fa6bfc41a81e15eb0f7fb712fe7f36224df91fc02ab8ef41dd8d3eef"
S_REGS = [UC_ARM64_REG_S0, UC_ARM64_REG_S1, UC_ARM64_REG_S2, UC_ARM64_REG_S3, UC_ARM64_REG_S4, UC_ARM64_REG_S5, UC_ARM64_REG_S6]
STUBS, TLS, STACK, STOP, DATA = 0x10000000, 0x20000000, 0x30000000, 0x40000000, 0x50000000


def f32(value):
    return ctypes.c_float(value).value


def bits(value):
    return struct.unpack("<I", struct.pack("<f", value))[0]


class Reference:
    def __init__(self, path):
        if hashlib.sha256(path.read_bytes()).hexdigest() != EXPECTED:
            raise ValueError("Unexpected payload SHA-256")
        self.uc = Uc(UC_ARCH_ARM64, UC_MODE_ARM)
        self.imports = {}
        self.failure = None
        with path.open("rb") as source:
            elf = ELFFile(source)
            segments = [s for s in elf.iter_segments() if s["p_type"] == "PT_LOAD"]
            end = max(s["p_vaddr"] + s["p_memsz"] for s in segments)
            self.uc.mem_map(0, (end + 4095) & ~4095)
            for segment in segments:
                self.uc.mem_write(segment["p_vaddr"], segment.data())
            self.uc.mem_map(STUBS, 0x10000)
            for section in elf.iter_sections():
                if section["sh_type"] != "SHT_RELA":
                    continue
                symbols = elf.get_section(section["sh_link"])
                for relocation in section.iter_relocations():
                    kind = relocation["r_info_type"]
                    address = relocation["r_offset"]
                    if kind == 1027:  # R_AARCH64_RELATIVE, module base zero
                        self.uc.mem_write(address, struct.pack("<Q", relocation["r_addend"]))
                    elif kind in (1025, 1026):  # GLOB_DAT / JUMP_SLOT
                        symbol = symbols.get_symbol(relocation["r_info_sym"])
                        if symbol["st_shndx"] == "SHN_UNDEF":
                            stub = STUBS + 16 * len(self.imports)
                            if stub >= STUBS + 0x10000:
                                raise ValueError("Too many imported symbols")
                            self.imports[stub] = symbol.name
                            self.uc.mem_write(address, struct.pack("<Q", stub))
                        else:
                            self.uc.mem_write(address, struct.pack("<Q", symbol["st_value"] + relocation["r_addend"]))
        # sub_256E58C and sub_256E710 use initially empty runtime slots named
        # imp_hypotf in the saved analysis. Supply this math dependency explicitly.
        hypot_stub = next((address for address, name in self.imports.items() if name == "hypotf"), None)
        if hypot_stub is None:
            hypot_stub = STUBS + 16 * len(self.imports)
            self.imports[hypot_stub] = "hypotf"
        for slot in (0x2C83448, 0x2C83450):
            self.uc.mem_write(slot, struct.pack("<Q", hypot_stub))
        for base, size in [(TLS, 0x1000), (STACK, 0x100000), (STOP, 0x1000), (DATA, 0x10000)]:
            self.uc.mem_map(base, size)
        self.uc.reg_write(UC_ARM64_REG_TPIDR_EL0, TLS)
        self.uc.mem_write(TLS + 0x28, struct.pack("<Q", 0x12345678))
        self.uc.hook_add(UC_HOOK_CODE, self.math_import, begin=STUBS, end=STUBS + 0xFFFF)

    def scalar(self, index):
        return struct.unpack("<f", struct.pack("<I", self.uc.reg_read(S_REGS[index])))[0]

    def math_import(self, uc, address, size, data):
        try:
            name = self.imports[address]
            x, y = self.scalar(0), self.scalar(1)
            unary = {"asinf": math.asin, "sqrtf": math.sqrt, "sinf": math.sin, "cosf": math.cos, "expf": math.exp}
            binary = {"fmodf": math.fmod, "hypotf": math.hypot, "atan2f": math.atan2, "fminf": min, "fmaxf": max}
            if name in unary:
                result = unary[name](x)
            elif name in binary:
                result = binary[name](x, y)
            elif name == "sincosf":
                uc.mem_write(uc.reg_read(UC_ARM64_REG_X0), struct.pack("<f", math.sin(x)))
                uc.mem_write(uc.reg_read(UC_ARM64_REG_X1), struct.pack("<f", math.cos(x)))
                result = x
            else:
                raise RuntimeError(f"Reference called an unapproved import: {name}")
            uc.reg_write(UC_ARM64_REG_S0, bits(result))
            uc.reg_write(UC_ARM64_REG_PC, uc.reg_read(UC_ARM64_REG_LR))
        except Exception as error:
            self.failure = error
            uc.emu_stop()

    def call(self, address, pointers=(), floats=()):
        self.failure = None
        self.uc.reg_write(UC_ARM64_REG_SP, STACK + 0xFFFF0)
        self.uc.reg_write(UC_ARM64_REG_LR, STOP)
        for register, value in zip([UC_ARM64_REG_X0, UC_ARM64_REG_X1, UC_ARM64_REG_X2], pointers):
            self.uc.reg_write(register, value)
        for index, value in enumerate(floats):
            self.uc.reg_write(S_REGS[index], bits(value))
        self.uc.emu_start(address, STOP, count=100000)
        if self.failure:
            raise self.failure
        if self.uc.reg_read(UC_ARM64_REG_PC) != STOP:
            raise RuntimeError("Reference exceeded its instruction limit")
        return self.uc.reg_read(UC_ARM64_REG_X0)

    def solve(self, frame, direction):
        self.uc.mem_write(DATA, struct.pack("<51f", *frame))
        self.uc.mem_write(DATA + 0x100, struct.pack("<3f", *direction))
        self.uc.mem_write(DATA + 0x200, struct.pack("<2f", 17, 23))
        status = self.call(0x2586934, [DATA, DATA + 0x100, DATA + 0x200])
        output = struct.unpack("<2f", bytes(self.uc.mem_read(DATA + 0x200, 8)))
        return status, output

    def manual(self, manual, target, gain):
        self.uc.mem_write(DATA, bytes(8))
        status = self.call(0x256E58C, [DATA, DATA + 4], [*manual, *target, gain])
        output = struct.unpack("<2f", bytes(self.uc.mem_read(DATA, 8)))
        return status, output

    def steering(self, state, target, arguments):
        self.uc.mem_write(DATA, state)
        value = self.call(0x256E710, [DATA, target], arguments)
        result = struct.unpack("<2f", struct.pack("<Q", value))
        return self.uc.reg_read(UC_ARM64_REG_X1), result, bytes(self.uc.mem_read(DATA, 32))


WRAPPER = r'''
#include "core/aim_math.h"
#include <cstring>
#include <cstddef>
static_assert(sizeof(aim::InertialState)==32);
static_assert(offsetof(aim::InertialState, initialized)==28);
extern "C" int solve(const float* f, const float* d, float* out) {
    aim::SolveFrame frame;
    for (int i = 0; i < 6; ++i) frame.rows[i] = {f[i*3], f[i*3+1], f[i*3+2]};
    frame.reference_direction = {f[33], f[34], f[35]};
    frame.current = {f[38], f[39]}; frame.minimum_pitch=f[48]; frame.maximum_pitch=f[49];
    aim::Angles value{17,23};
    auto status = aim::solve_angles(frame, {d[0],d[1],d[2]}, value);
    out[0]=value.pitch; out[1]=value.yaw; return int(status);
}
extern "C" int manual(float p, float y, float tp, float ty, float gain, float* out) {
    aim::Angles value;
    bool status=aim::assisted_manual_delta({p,y},{tp,ty},gain,value);
    out[0]=value.pitch; out[1]=value.yaw; return status;
}
extern "C" int steering(void* state, unsigned long long target, float p, float y,
                         float dt, float smooth, float inertia, float overshoot, float fov, float* out) {
    aim::InertialState value;
    std::memcpy(&value,state,sizeof value);
    aim::Angles result;
    bool ok=aim::inertial_delta(value,target,{p,y},dt,smooth,inertia,overshoot,fov,result);
    std::memcpy(state,&value,sizeof value);
    out[0]=result.pitch; out[1]=result.yaw; return ok;
}
'''


def check(reference, native, count):
    rng = random.Random(308)
    array = lambda values: (ctypes.c_float * len(values))(*values)
    original_state = bytes(32)
    native_state = ctypes.create_string_buffer(32)
    for index in range(count):
        frame = [0.0] * 51
        # Two orthonormal bases, with the second rotated about world Y.
        yaw = rng.uniform(-math.pi, math.pi)
        c, s = math.cos(yaw), math.sin(yaw)
        frame[:18] = [1,0,0, 0,1,0, 0,0,1, c,0,-s, 0,1,0, s,0,c]
        frame[33:36] = [rng.uniform(-1,1) for _ in range(3)]
        frame[38:40] = [rng.uniform(-180,180), rng.uniform(-180,180)]
        frame[48:50] = [rng.uniform(-180,-1), rng.uniform(1,180)]
        direction = [rng.uniform(-1,1) for _ in range(3)]
        if index % 20 == 0:
            direction = [1,0,0]
        expected, expected_angles = reference.solve(frame, direction)
        out = array([17,23])
        actual = native.solve(array(frame), array(direction), out)
        if actual != expected or any(abs(a-b) > 0.005 for a,b in zip(out, expected_angles)):
            raise AssertionError(("solver", index, expected, actual, expected_angles, list(out)))
        manual = [f32(rng.uniform(-30,30)), f32(rng.uniform(-30,30))]
        target = [f32(rng.uniform(-60,60)), f32(rng.uniform(-60,60))]
        gain = f32(rng.uniform(-0.2,1.2))
        expected, expected_angles = reference.manual(manual, target, gain)
        actual = native.manual(*manual, *target, gain, out)
        if actual != expected or any(abs(a-b) > 0.0001 for a,b in zip(out, expected_angles)):
            raise AssertionError(("manual", index, expected, actual, expected_angles, list(out)))
        arguments = [rng.uniform(-20,20), rng.uniform(-20,20), rng.uniform(0.001,0.07),
                     rng.uniform(1,20), rng.uniform(0,100), rng.uniform(0,100), rng.uniform(1,30)]
        target_id = index//20+1
        expected, expected_angles, original_state = reference.steering(original_state, target_id, arguments)
        actual = native.steering(native_state, target_id, *arguments, out)
        if actual != expected or any(abs(a-b) > 0.0005 for a,b in zip(out, expected_angles)):
            raise AssertionError(("inertia", index, expected, actual, expected_angles, list(out), arguments))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cases", type=int, default=1000)
    args = parser.parse_args()
    if args.cases < 1:
        parser.error("--cases must be positive")
    root = Path(__file__).resolve().parents[1]
    reference = Reference(root.parent / "deobf/libq7m4t8k2.so")
    with tempfile.TemporaryDirectory(prefix="aim-native-reference-") as temporary:
        directory = Path(temporary)
        (directory / "wrapper.cpp").write_text(WRAPPER)
        library = directory / "libaim_check.dylib"
        subprocess.run(["clang++", "-std=c++20", "-O1", "-dynamiclib", "-Isrc",
                        str(directory / "wrapper.cpp"), "src/core/aim_math.cpp", "-o", str(library)],
                       cwd=root, check=True)
        native = ctypes.CDLL(str(library))
        pointer = ctypes.POINTER(ctypes.c_float)
        native.solve.argtypes = [pointer, pointer, pointer]
        native.manual.argtypes = [ctypes.c_float] * 5 + [pointer]
        native.steering.argtypes = [ctypes.c_void_p, ctypes.c_ulonglong] + [ctypes.c_float] * 7 + [pointer]
        check(reference, native, args.cases)
    print(f"ARM64 differential checks passed: {args.cases} solver, {args.cases} manual-steering and {args.cases} inertia cases")
    print("Math imports used host libm callbacks. Game integration was not exercised.")


if __name__ == "__main__":
    main()
