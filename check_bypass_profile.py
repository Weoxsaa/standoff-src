#!/usr/bin/env python3

# ================================================================================
# Telegram: @imguisource_bot | Join ImGui Source (t.me/ImGui_Source_FIXNEY) & shit src 🧨 (t.me/il2cpp_src)
# ================================================================================

"""Read-only verification of the preserved bypass.zip against an ELF64 image.

Does not load or execute supplied code. ELF RVAs are translated through PT_LOAD.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import zipfile


def inspect(archive,game):
    archive_data=archive.read_bytes()
    with zipfile.ZipFile(archive) as z:
        source=z.read('bp/bypass/bypass.cpp').decode()
    raw=game.read_bytes()
    if len(raw)<64 or raw[:7]!=b'\x7fELF\x02\x01\x01':raise ValueError('Expected little-endian ELF64')
    offset=struct.unpack_from('<Q',raw,32)[0];size,count=struct.unpack_from('<HH',raw,54)
    if size<56 or count>4096 or offset+size*count>len(raw):raise ValueError('Invalid ELF program headers')
    loads=[struct.unpack_from('<IIQQQQQQ',raw,offset+size*i) for i in range(count)]
    def read(address,length):
        segment=next((x for x in loads if x[0]==1 and x[3]<=address and address+length<=x[3]+x[5]),None)
        if segment is None:raise ValueError(f'No file-backed PT_LOAD for {address:#x}')
        start=segment[2]+address-segment[3]
        if start+length>len(raw):raise ValueError('Truncated segment')
        return raw[start:start+length]
    result={'archive_sha256':hashlib.sha256(archive_data).hexdigest(),'game_sha256':hashlib.sha256(raw).hexdigest(),'machine':struct.unpack_from('<H',raw,18)[0],'patches':[],'anchors':[],'code_writes':0}
    patches=source.split('constexpr Patch patches[] = {',1)[1].split('};',1)[0]
    for rva,before,after,words in re.findall(r'\{(0x[0-9a-f]+),\s*\{([^}]+)\},\s*\{([^}]+)\},\s*(\d+)\}',patches):
        address=int(rva,16);n=int(words)*4
        expected=struct.pack('<2I',*[int(w.strip(),0) for w in before.split(',')])[:n]
        target=struct.pack('<2I',*[int(w.strip(),0) for w in after.split(',')])[:n]
        actual=read(address,n)
        result['patches'].append(dict(rva=rva,expected=expected.hex(),actual=actual.hex(),replacement=target.hex(),matches=expected==actual))
    anchors=source.split('constexpr Anchor anchors[] = {',1)[1].split('};',1)[0]
    for rva,words in re.findall(r'\{(0x[0-9a-f]+),\s*\{([^}]+)\}\}',anchors):
        expected=struct.pack('<3I',*[int(w.strip(),0) for w in words.split(',')]);actual=read(int(rva,16),12)
        result['anchors'].append(dict(rva=rva,expected=expected.hex(),actual=actual.hex(),matches=expected==actual))
    note=source.split('constexpr unsigned char build_note[] = {',1)[1].split('};',1)[0]
    parts=[p.strip() for p in note.replace('\n','').split(',') if p.strip()]
    expected=bytes(ord(p[1]) if p.startswith("'") else int(p,0) for p in parts)
    actual=read(0x270,len(expected));result['build_note']={'expected':expected.hex(),'actual':actual.hex(),'matches':expected==actual}
    result['compatible']=result['machine']==183 and result['build_note']['matches'] and all(x['matches'] for x in result['patches']+result['anchors'])
    return result


def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('archive',type=Path);parser.add_argument('game',type=Path);parser.add_argument('--out',type=Path);args=parser.parse_args()
    result=inspect(args.archive,args.game)
    if args.out:args.out.write_text(json.dumps(result,indent=2)+'\n')
    print('compatible=',result['compatible'],'patches=',sum(x['matches'] for x in result['patches']),'/',len(result['patches']),'anchors=',sum(x['matches'] for x in result['anchors']),'/',len(result['anchors']),'code_writes=0')


if __name__=='__main__':main()
