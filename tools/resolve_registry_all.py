
# ================================================================================
# TG Links: bot=t.me/imguisource_bot main=t.me/ImGui_Source_FIXNEY extra=t.me/il2cpp_src
# ================================================================================

"""Resolves ALL 272 Nuar fingerprint-registry rows (payload 0x2A36B58, stride 408) to libunity methods.
Run with espFULL/artifacts/third-person/.venv/bin/python (needs pyelftools). Reuses resolve_registry.Image/normalize; no code is patched or executed."""
import json,struct,sys,hashlib
from pathlib import Path
ROOT=Path('/Users/xxxstux/Documents/nurar')
sys.path.insert(0,str(ROOT/'espFULL/artifacts/third-person'))
import resolve_registry as R
nuar=R.Image(ROOT/'deobf/libq7m4t8k2.so'); game=R.Image(ROOT/'libunity_check/lib/arm64-v8a/libunity.so')
gm=nuar.number(0x3361528,'Q'); m1,m2=(gm^0xa63527c9)&0xffffffff,(gm^0x823527c9)&0xffffffff
model=json.loads((ROOT/'il2cpp_dump/out/model.json').read_text())
types_by_img={}
for t in model['types']: types_by_img.setdefault(t['image'],[]).append(t)
out=[]
for idx in range(272):
    row=0x2a36b58+408*idx
    try:
        profile=row+88
        exp=nuar.number(profile,'Q'); cnt=nuar.number(profile+8,'H')
        if not exp or not (1<=cnt<=4096): out.append({'index':idx,'state':'empty'}); continue
        asm=nuar.string(nuar.number(row,'Q'))
    except Exception as e:
        out.append({'index':idx,'state':'err '+str(e)[:40]}); continue
    prefix=[nuar.number(profile+12+4*i,'I') for i in range(2)]
    params=nuar.number(row+72,'H'); flags,fmask=nuar.number(row+74,'H'),nuar.number(row+76,'H')
    slot=nuar.number(row+80,'i'); static,generic=nuar.number(row+84,'B'),nuar.number(row+85,'B')
    ec=struct.unpack('<8H',nuar.read(row+8,16)); hits=[]
    for t in types_by_img.get(asm,[]):
        td=0x1c4a4c0+0xc264fc+82*t['index']
        try:
            ac=tuple(game.number(td+x,'H') for x in [12,68,58,18,4,48,6,34])
            if any(e!=0xffff and e!=a for e,a in zip(ec,ac)):continue
            if (game.number(td+60,'I')^nuar.number(row+24,'I'))&nuar.number(row+28,'I'):continue
            if (game.number(td+54,'I')^nuar.number(row+32,'I'))&nuar.number(row+36,'I'):continue
        except Exception: continue
        for m in t['methods']:
            a=m.get('RVA')
            if not a: continue
            if params!=0xffff and len(m['parameters'])!=params: continue
            if (m['flags']^flags)&fmask: continue
            if bool(m['flags']&16)!=bool(static): continue
            asl=-1 if m['slot']==0xffff else m['slot']
            if slot!=-2147483648 and slot!=asl: continue
            if generic==1 and m['genericParameters']: continue
            if generic==2 and not m['genericParameters']: continue
            try: data=game.read(a,cnt*4)
            except Exception: continue
            w=[R.normalize(x[0],m1,m2) for x in struct.iter_unpack('<I',data)]
            if any(prefix[i] and len(w)>i and w[i]!=prefix[i] for i in range(2)): continue
            h=0xcbf29ce484222325
            for x in w:
                for by in struct.pack('<I',x): h=(h^by)*0x100000001b3&0xffffffffffffffff
            if h==exp: hits.append((t['fullName'],m['name'],hex(a),m['returnTypeName'],[p['type'] for p in m['parameters']]))
    out.append({'index':idx,'state':'ok','asm':asm,'n':cnt,'hits':hits})
json.dump(out,open(ROOT/'espFULL/artifacts/registry/registry_all.json','w'),indent=1)
ok=[o for o in out if o['state']=='ok']; print(len(ok),'with fingerprint;',sum(1 for o in ok if len(o['hits'])==1),'unique;',sum(1 for o in ok if len(o['hits'])>1),'ambiguous;',sum(1 for o in ok if not o['hits']),'nomatch')
print(sum(1 for o in out if o['state']=='empty'),'empty')
