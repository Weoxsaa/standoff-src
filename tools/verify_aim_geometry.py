#!/usr/bin/env python3

# ================================================================================
# Telegram community:
# Bot: @imguisource_bot
# ImGui Source: @ImGui_Source_FIXNEY
# shit src 🧨: @il2cpp_src
# ================================================================================

"""Differential check of recovered geometry against the exact ARM64 payload.

Uses the bounded Unicorn loader and allowed libm callbacks from verify_aim_math.
Only valid shape inputs are compared. Stricter invalid-input guards are covered
by host tests; this script does not execute Unity or prove game integration.
"""
import argparse
import ctypes
import math
from pathlib import Path
import random
import struct
import subprocess
import tempfile

from verify_aim_math import Reference, DATA
from unicorn.arm64_const import UC_ARM64_REG_X3, UC_ARM64_REG_X4, UC_ARM64_REG_S0

ROOT=Path(__file__).resolve().parents[1]
WRAPPER=r'''
#include "core/aim_geometry.h"
#include <cstring>
using namespace aim::geometry;
extern "C" int build(int kind,const float* p,void* out) {
    Shape value; bool ok=false;
    const esp::Vec3 c{p[0],p[1],p[2]},scale{p[7],p[8],p[9]},size{p[10],p[11],p[12]};
    const Quaternion q{p[3],p[4],p[5],p[6]};
    if(kind==0) ok=make_box(c,q,scale,size,value);
    if(kind==1) ok=make_sphere(c,scale,p[13],value);
    if(kind==2) ok=make_capsule(c,q,scale,p[13],p[14],int(p[15]),value);
    if(ok) std::memcpy(out,&value,84);
    return ok;
}
extern "C" int points(const void* p,float coverage,const float* eye,int view,float* out) {
    Shape shape; std::memcpy(&shape,p,84);
    Points values{};
    const auto count=view ? view_points(shape,{eye[0],eye[1],eye[2]},coverage,values) : static_points(shape,coverage,values);
    if(count) std::memcpy(out,values.data(),count*12);
    return int(count);
}
extern "C" float radius(const void* p,const float* direction) {
    Shape shape; std::memcpy(&shape,p,84);
    return ray_radius(shape,{direction[0],direction[1],direction[2]});
}
extern "C" int bounds_match(const void* p,const float* bounds) {
    Shape shape; std::memcpy(&shape,p,84);
    return matches_bounds(shape,{bounds[0],bounds[1],bounds[2]},{bounds[3],bounds[4],bounds[5]});
}
'''


def near(actual,expected,label):
    if not math.isfinite(actual) or not math.isfinite(expected) or abs(actual-expected)>2e-5+2e-6*max(abs(actual),abs(expected)):
        raise AssertionError(f"{label}: native={expected}, recovered={actual}")


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cases",type=int,default=1000)
    parser.add_argument("--payload",type=Path,default=ROOT.parent/"deobf/libq7m4t8k2.so")
    args=parser.parse_args()
    reference=Reference(args.payload)
    rng=random.Random(20261205)
    stats=dict(builders=0,static_generators=0,view_generators=0,ray_radii=0,bounds_matches=0)
    with tempfile.TemporaryDirectory(prefix="aim-geometry-") as temporary:
        wrapper=Path(temporary)/"wrapper.cpp"; library=Path(temporary)/"geometry.dylib"
        wrapper.write_text(WRAPPER)
        subprocess.run(["clang++","-std=c++20","-O1","-dynamiclib","-Isrc",str(wrapper),"src/core/aim_geometry.cpp","-o",str(library)],cwd=ROOT,check=True)
        native=ctypes.CDLL(str(library))
        fp=ctypes.POINTER(ctypes.c_float)
        native.build.argtypes=[ctypes.c_int,fp,ctypes.c_void_p]
        native.points.argtypes=[ctypes.c_void_p,ctypes.c_float,fp,ctypes.c_int,fp]
        native.radius.argtypes=[ctypes.c_void_p,fp]; native.radius.restype=ctypes.c_float
        native.bounds_match.argtypes=[ctypes.c_void_p,fp]
        for case in range(args.cases):
            kind=case%3
            center=[rng.uniform(-100,100) for _ in range(3)]
            q=[rng.uniform(-1,1) for _ in range(4)]; norm=math.sqrt(sum(v*v for v in q)); amplitude=rng.uniform(0.6,1.7)
            q=[v/norm*amplitude for v in q]
            scale=[rng.uniform(0.1,3)*rng.choice([-1,1]) for _ in range(3)]
            size=[rng.uniform(0.02,8) for _ in range(3)]
            radius=rng.uniform(0.01,1); height=rng.uniform(0.01,4); direction=(case//3)%3
            parameters=(ctypes.c_float*16)(*center,*q,*scale,*size,radius,height,direction)
            parameter_bytes=bytes(parameters)
            reference.uc.mem_write(DATA,parameter_bytes)
            out=DATA+0x200
            reference.uc.mem_write(out,bytes([0xA5])*88)
            reference.uc.reg_write(UC_ARM64_REG_X3,DATA+40 if kind==0 else direction)
            reference.uc.reg_write(UC_ARM64_REG_X4,out)
            if kind==0: status=reference.call(0x264CEE4,[DATA,DATA+12,DATA+28])
            elif kind==1: status=reference.call(0x264CD1C,[DATA,DATA+28,out],[parameters[13]])
            else: status=reference.call(0x264D204,[DATA,DATA+12,DATA+28],[parameters[13],parameters[14]])
            expected=bytes(reference.uc.mem_read(out,84))
            actual=ctypes.create_string_buffer(84)
            ok=native.build(kind,parameters,actual)
            if not ok or not status&1:
                raise AssertionError(f"Valid builder rejected case {case}, kind={kind}, ARM64={status:#x}, C++={ok}")
            if actual.raw[:3]!=expected[:3] or actual.raw[8:16]!=expected[8:16]:
                raise AssertionError(f"Descriptor header mismatch {case}: {actual.raw[:16].hex()} vs {expected[:16].hex()}")
            for index,(a,b) in enumerate(zip(struct.unpack("<17f",actual.raw[16:]),struct.unpack("<17f",expected[16:]))):
                near(a,b,f"builder {kind} case {case} float {index}")
            stats["builders"]+=1
            # Use the same native descriptor on both sides to isolate generators.
            actual=ctypes.create_string_buffer(expected,84)
            reference.uc.mem_write(DATA,expected)
            coverage=[0,0.001,0.049,0.05,0.1,0.5,0.8,0.97,1,2][case%10]
            eye=(ctypes.c_float*3)(*(parameters[i]+rng.uniform(-20,20) for i in range(3)))
            if case%37==0: eye=(ctypes.c_float*3)(parameters[0],parameters[1]+5,parameters[2])
            output=(ctypes.c_float*45)()
            for view in (0,1):
                reference.uc.mem_write(out,bytes(45*4))
                count=reference.call(0x26EA4AC if view else 0x26EA938,[DATA,out],
                    [*eye,coverage] if view else [coverage])
                actual_count=native.points(actual,coverage,eye,view,output)
                if actual_count!=count: raise AssertionError(f"Point count mismatch case={case}, view={view}, ARM64={count}, C++={actual_count}")
                expected_points=struct.unpack(f"<{count*3}f",bytes(reference.uc.mem_read(out,count*12)))
                for index,value in enumerate(expected_points): near(output[index],value,f"points case {case} view {view} coordinate {index}")
                stats["view_generators" if view else "static_generators"]+=1
            vector=[rng.uniform(-1,1) for _ in range(3)]; length=math.sqrt(sum(v*v for v in vector))
            vector=(ctypes.c_float*3)(*(v/length for v in vector))
            reference.call(0x26EAFF8,[DATA],vector)
            expected_radius=struct.unpack("<f",struct.pack("<I",reference.uc.reg_read(UC_ARM64_REG_S0)))[0]
            near(native.radius(actual,vector),expected_radius,f"ray radius case {case}")
            stats["ray_radii"]+=1
            data=struct.unpack("<17f",expected[16:])
            axes=[data[3+i*3:6+i*3] for i in range(3)]
            if kind==0: extents=[sum(abs(axes[a][i])*data[12+a] for a in range(3)) for i in range(3)]
            elif kind==1: extents=[data[15]]*3
            else: extents=[data[15]+abs(axes[1][i])*data[16] for i in range(3)]
            bounds=(ctypes.c_float*6)(*data[:3],*extents)
            # Cover both matching and discrepant geometry, including tolerance.
            if case%3==0: bounds[0]+=rng.choice([0.01,0.02,0.1])
            if case%4==0: bounds[4]*=rng.choice([0.99,1.02,1.04])
            reference.uc.mem_write(out,bytes(bounds))
            matched=reference.call(0x2614904,[DATA,out])&1
            if matched!=native.bounds_match(actual,bounds): raise AssertionError(f"Bounds agreement mismatch case {case}")
            stats["bounds_matches"]+=1
    print("Recovered geometry differential checks passed:",stats)


if __name__=="__main__": main()
