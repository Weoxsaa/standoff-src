#!/usr/bin/env python3

# ================================================================================
# Источник: @imguisource_bot | ImGui Source: @ImGui_Source_FIXNEY | shit src 🧨: @il2cpp_src
# ================================================================================

"""Test harness for a phone whose game build already contains Nuar (its payload loads locally, without servers).

Attaches to the running game, puts the ORIGINAL first 16 bytes back at the three places Nuar replaced with trampolines and espFULL
needs (apr.ouni, flt.azbg in libunity.so, eglSwapBuffers in libEGL.so) - each only if it currently contains `br x17` (Nuar's trampoline: `adrp;add;br x17` or `ldr x17,#8;br x17`) -
then dlopen()s a fresh copy of libespfull.so and follows the log. Nothing is persisted: restarting the game undoes everything.

  tools/neutralize_and_load.py [--seconds N] [--shot FILE]
"""
import argparse, json, os, shlex, struct, subprocess, tempfile, threading, time
import frida

PKG = 'com.axlebolt.standoff2.huawei'
ADB = os.path.expanduser('~/platform-tools/adb')
HERE = os.path.dirname(os.path.abspath(__file__))
ORIG = json.load(open(os.path.join(HERE, '..', 'data', 'nuar_originals.json')))
# More than one device attached (phone + emulator): pick one with ANDROID_SERIAL=<adb serial>; Frida uses the same id.
SERIAL = os.environ.get('ANDROID_SERIAL', '')
ADBV = [ADB] + (['-s', SERIAL] if SERIAL else [])

def adb(*a): return subprocess.run([*ADBV, *a], capture_output=True, text=True).stdout

_su_style = None
def su(cmd):
    """Run `cmd` as root on the device. Magisk only understands `su -c '...'`; the userdebug emulator's su wants `su 0 sh -c '...'` (and Magisk
    silently runs nothing for that form), so the form is detected once."""
    global _su_style
    if _su_style is None: _su_style = 'c' if 'uid=0' in adb('shell', 'su -c id') else '0'
    return adb('shell', ('su -c %s' if _su_style == 'c' else 'su 0 sh -c %s') % shlex.quote(cmd))

def egl_site(sess):
    """libEGL.so differs between devices (the RVA in nuar_originals.json is the phone's). Locate eglSwapBuffers in THIS process and take its
    unpatched first 16 bytes from the libEGL.so file of this device. Returns {'rva', 'bytes'} or None when anything does not fit."""
    q = sess.create_script("rpc.exports = {info: function () { const m = Process.getModuleByName('libEGL.so'); const a = m.findExportByName('eglSwapBuffers');"
                           " return {path: m.path, rva: a.sub(m.base).toInt32()}; }};")
    q.load()
    info = q.exports_sync.info()
    q.unload()
    tmp = os.path.join(tempfile.mkdtemp(prefix='espfull_egl_'), 'libEGL.so')
    subprocess.run([*ADBV, 'pull', info['path'], tmp], capture_output=True)
    try:
        d = open(tmp, 'rb').read()
        if d[:4] != b'\x7fELF' or d[4] != 2: return None
        phoff, = struct.unpack_from('<Q', d, 0x20)
        phentsize, phnum = struct.unpack_from('<HH', d, 0x36)
        for i in range(phnum):
            p_type, _, p_off, p_vaddr, _, p_filesz = struct.unpack_from('<IIQQQQ', d, phoff + i * phentsize)
            if p_type == 1 and p_vaddr <= info['rva'] < p_vaddr + p_filesz:
                off = info['rva'] - p_vaddr + p_off
                return {'rva': info['rva'], 'bytes': d[off:off + 16].hex()}
    except OSError:
        pass
    return None

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--seconds', type=int, default=40)
    ap.add_argument('--shot')
    ap.add_argument('--keep-nuar', action='store_true', help='do not restore the original bytes at the hook sites: load espFULL next to a working Nuar (observe-only runs)')
    ap.add_argument('--no-wait', action='store_true', help='do not wait for Nuar trampolines to appear (reload into a process that is already prepared)')
    ap.add_argument('--min-age', type=int, default=20, help='do not attach before the game process is this many seconds old')
    a = ap.parse_args()
    name = 'libespfull_%d.so' % int(time.time())
    stripped = os.path.join(HERE, '..', 'build', 'libespfull.stripped.so')
    unstripped = os.path.join(HERE, '..', 'build', 'libespfull.so')
    src = stripped if (os.path.exists(stripped) and (not os.path.exists(unstripped) or os.path.getmtime(stripped) >= os.path.getmtime(unstripped))) else unstripped
    subprocess.run([*ADBV, 'push', src, '/data/local/tmp/libespfull.so'], capture_output=True)
    # owner of the app's files dir (the uid differs per device: u0_a498 on the phone, u0_a168 on the emulator)
    owner = su('stat -c %%u:%%g /data/data/%s/files' % PKG).strip()
    if not owner.replace(':', '').isdigit(): raise SystemExit('cannot read the owner of the app files dir (no root?): %r' % owner)
    su("cp /data/local/tmp/libespfull.so /data/data/%s/files/%s && chown %s /data/data/%s/files/%s && chmod 755 /data/data/%s/files/%s && restorecon /data/data/%s/files/%s" % (PKG, name, owner, PKG, name, PKG, name, PKG, name))
    lib = '/data/data/%s/files/%s' % (PKG, name)
    if 'libespfull' not in su('ls /data/data/%s/files/%s' % (PKG, name)): raise SystemExit('copy of the library to %s failed' % lib)
    bundle = os.path.join(HERE, '..', 'data', 'chams_original.bundle')
    subprocess.run([*ADBV, 'push', bundle, '/data/local/tmp/chams_original.bundle'], check=True, capture_output=True)
    su("cp /data/local/tmp/chams_original.bundle /data/data/%s/files/chams_original.bundle && chown %s /data/data/%s/files/chams_original.bundle && chmod 644 /data/data/%s/files/chams_original.bundle && restorecon /data/data/%s/files/chams_original.bundle" % (PKG, owner, PKG, PKG, PKG))
    skinpak = os.path.join(HERE, '..', 'data', 'espfull_skins.pak')
    if os.path.exists(skinpak):
        subprocess.run([*ADBV, 'push', skinpak, '/data/local/tmp/espfull_skins.pak'], check=True, capture_output=True)
        su("cp /data/local/tmp/espfull_skins.pak /data/data/%s/files/espfull_skins.pak && chown %s /data/data/%s/files/espfull_skins.pak && chmod 644 /data/data/%s/files/espfull_skins.pak && restorecon /data/data/%s/files/espfull_skins.pak" % (PKG, owner, PKG, PKG, PKG))
    dev = frida.get_device(SERIAL, timeout=10) if SERIAL else frida.get_usb_device(timeout=10)
    pid = next((p.pid for p in dev.enumerate_processes() if p.name in ('Standoff 2', PKG)), None)
    if not pid: raise SystemExit('game is not running')
    sites = {'apr.ouni': ('libunity.so', ORIG['libunity']['aim']), 'flt.azbg': ('libunity.so', ORIG['libunity']['h5']), 'eglSwapBuffers': ('libEGL.so', ORIG['libEGL']), 'nativeInjectEvent': ('libunity.so', ORIG['libunity']['inject']),
             'AudioStart': ('libunity.so', {'rva': 0x8781b78, 'bytes': 'ff4301d1fe1b00f9f44f04a9145802d0'}),
             'AudioParameter': ('libunity.so', {'rva': 0x877d9c8, 'bytes': 'ff8301d1e81b00fdfe1f00f9f65704a9'}),
             'Footstep': ('libunity.so', {'rva': 0xa4a0dec, 'bytes': 'ec0f1afcebab006de9a3016dfe1700f9'}),
             'GunSound': ('libunity.so', {'rva': 0xa49d0c0, 'bytes': 'ffc300d1fe5701a9f44f02a9b46f0190'}),
             'GunParameter': ('libunity.so', {'rva': 0xa49ca70, 'bytes': 'ea0f1cfce9a3006dfe0f00f9f65702a9'}),
             'Camera.FireOnPreRender': ('libunity.so', {'rva': 0x6a5c638, 'bytes': 'fe57bea9f44f01a9d44003d0550003d0'}),
             'Camera.FireOnPostRender': ('libunity.so', {'rva': 0x6A54C94, 'bytes': 'fe57bea9f44f01a9144103d0950003d0'}),
             'taq.Write': ('libunity.so', {'rva': 0x8425944, 'bytes': 'ff4302d1e923046dfe2b00f9f85f06a9'}),
             'xws.ovfa': ('libunity.so', {'rva': 0x84296B0, 'bytes': 'fe57bea9f44f01a9d57202b0f30301aa'}),
             'qnv.owxq': ('libunity.so', {'rva': 0x8366A68, 'bytes': 'fe0f1af8fc6f01a9fa6702a9f85f03a9'}),
             'agk.bzgu': ('libunity.so', {'rva': 0x96B96E8, 'bytes': 'ff0303d1e923066dfe3b00f9fa6708a9'}),
             'kvj.vmal': ('libunity.so', {'rva': 0x96B1E38, 'bytes': 'ff8303d1fd7b08a9fc6f09a9fa670aa9'}),
             'flt.vhzb': ('libunity.so', {'rva': 0xA4CC534, 'bytes': 'ffc300d1fe5701a9f44f02a9610400b4'}),
             'cvt.vhzb': ('libunity.so', {'rva': 0xAA0D3A0, 'bytes': 'ff0301d1fe5702a9f44f03a9354401f0'}),
             'kvj.bzbk': ('libunity.so', {'rva': 0x96B79D4, 'bytes': 'ff4301d1fe0b00f9f85f02a9f65703a9'}),
             'kjn.bvdw': ('libunity.so', {'rva': 0xA3A85C4, 'bytes': 'fe5fbda9f65701a9f44f02a9567701b0'}),
             'ntp.ordq': ('libunity.so', {'rva': 0xA456D78, 'bytes': 'ea0f1dfce9a3006dfe0f00f9f44f02a9'}),
             # ubg.vhzb: Nuar's own skin engine hooks it too; prologue from src/build_config.h (kPrologues, same libunity.so SHA-256)
             'ubg.vhzb': ('libunity.so', {'rva': 0xA3AF04C, 'bytes': 'ff4305d1fd7b0fa9fc6f10a9fa6711a9'}),
             # hooked by espFULL itself (a previous copy must not keep running next to the new one); prologues from src/build_config.h
             'lqg.hmij': ('libunity.so', {'rva': 0xA4CA6E8, 'bytes': 'ff0302d1ed33026deb2b036de923046d'}),
             'lqg.vhzb': ('libunity.so', {'rva': 0xA4CA36C, 'bytes': 'fe0f1ff8410200b4085040f9080200b4'}),
             'lhp.pndn setter': ('libunity.so', {'rva': 0x9667A80, 'bytes': '2280 40ad 2818 40f9 2100 c03d 0824 00f9'.replace(' ', '')}),
             'mvys': ('libunity.so', {'rva': 0xA4D9680, 'bytes': 'fe0f1ef8f44f01a9810b00b4200c40fd'}),
             'set_WeaponSkinId': ('libunity.so', {'rva': 0xA4D9008, 'bytes': '01d400b9c0035fd6005c00bdc0035fd6'}),
             'PenetrationInstall': ('libunity.so', {'rva': 0x965DD50, 'bytes': 'fe0f1df8f65701a9f44f02a975e10190'}),
             'qnv.Write': ('libunity.so', {'rva': 0x83668CC, 'bytes': 'ff8301d1fe6702a9f85f03a9f65704a9'}),
             'pje.gvez': ('libunity.so', {'rva': 0xA971CE4, 'bytes': 'ff4305d1e9230e6dfd7b0fa9fc6f10a9'}),
             'tbs.vfkd': ('libunity.so', {'rva': 0xA940C3C, 'bytes': 'ff8302d1fe5f07a9f65708a9f44f09a9'}),
             'td.OnStart': ('libunity.so', {'rva': 0xAB759BC, 'bytes': 'ff0302d1fe1b00f9fa6704a9f85f05a9'}),
             'td.kwu': ('libunity.so', {'rva': 0xAB71F40, 'bytes': 'ffc302d1fe5f08a9f65709a9f44f0aa9'}),
             'ufb.bkaq': ('libunity.so', {'rva': 0xA3B3648, 'bytes': 'ff8302d1eb2b046de923056dfe6706a9'}),
             'SniperScope.alfg': ('libunity.so', {'rva': 0xA9C98E4, 'bytes': 'fe0f1ef8f44f01a9544601f0f30300aa'}),
             'Collimator.alfg': ('libunity.so', {'rva': 0xA9DA1A4, 'bytes': 'fe0f1ef8f44f01a9d44501d0f30300aa'}),
             'mnx.uoff': ('libunity.so', {'rva': 0xAA0C508, 'bytes': 'ffc301d1ef3b016ded33026deb2b036d'}),
             'zah.LateTick': ('libunity.so', {'rva': 0xAF50518, 'bytes': 'ffc302d1fe5709a9f44f0aa9541a01b0'}),
             'Animator.Play': ('libunity.so', {'rva': 0x84D292C, 'bytes': '08f0bf52020080120001271ec1caff17'}),
             'rjd.umdj': ('libunity.so', {'rva': 0xA4CC5E0, 'bytes': 'ff0303d1ef3b046ded33056deb2b066d'}),
             'rjd.umed': ('libunity.so', {'rva': 0xA4CF184, 'bytes': 'ffc301d1eb2b026de923036dfe5f04a9'}),
             'BlindShow': ('libunity.so', {'rva': 0xA9883A8, 'bytes': 'ff8304d1e9230b6dfd7b0ca9fc6f0da9'}),
             'SmokeShow': ('libunity.so', {'rva': 0xA992FC4, 'bytes': 'ffc302d1fe6707a9f85f08a9f65709a9'}),
             'bni.baqa': ('libunity.so', {'rva': 0xAA04CB4, 'bytes': 'e80f1efcfe0700f9f44f01a9081040f9'}),
             'bni.oaow': ('libunity.so', {'rva': 0xA9FBE54, 'bytes': 'fe0f1ef8f44f01a9081040f9280800b4'}),
             'byn.hnav': ('libunity.so', {'rva': 0xA489654, 'bytes': 'ff8301d1fe5704a9f44f05a954700190'}),
             'mrh.LateTick': ('libunity.so', {'rva': 0xAECF894, 'bytes': 'ff0306d1fd7b12a9fc6f13a9fa6714a9'}),
             'mrh.uusl': ('libunity.so', {'rva': 0xAECFF10, 'bytes': 'ed33b96deb2b016de923026dfe1b00f9'}),
             'DrawArc': ('libunity.so', {'rva': 0xAED7420, 'bytes': '081040f9a80000b4290840f92000c03d'}),
             'OnFullPathDrawed': ('libunity.so', {'rva': 0xAED36B0, 'bytes': 'ea0f1bfce9a3006dfe0f00f9f85f02a9'}),
             'wqv.azts': ('libunity.so', {'rva': 0xA49B0FC, 'bytes': 'ff4302d1e81b00fdfe6f04a9fa6705a9'}),
             'hfu.nzne': ('libunity.so', {'rva': 0xA498BD4, 'bytes': 'e80f1bfcfe6701a9f85f02a9f65703a9'}),
             'wqv.OnTermination': ('libunity.so', {'rva': 0xA4A6C30, 'bytes': 'fe0f1ef8f44f01a9546f01f0f30300aa'})}
    JS = """
      const sites = %s; const neutralize = %s;
      for (const k in sites) {
        const [modName, o] = sites[k];
        const m = Process.getModuleByName(modName);
        const p = m.base.add(o.rva);
        const cur = Array.from(new Uint8Array(p.readByteArray(16))).map(b => ('0' + b.toString(16)).slice(-2)).join('');
        const want = o.bytes;
        if (cur === want) { send({t: 'clean', site: k}); continue; }
        if (!neutralize) { send({t: cur === want ? 'no_nuar_trampoline_seen' : 'nuar_patched_left_alone', site: k, cur: cur}); continue; }
        // Nuar's trampoline (`...; br x17`) or a previous copy of espFULL (shadowhook: the same `br x17` form, or a single `b <trampoline>` followed by the
        // function's own 12 remaining bytes). Anything else is left alone.
        const isNuarForm = [8, 16, 24].indexOf(cur.indexOf('20021fd6')) >= 0;
        const isShadowB = (parseInt(cur.substr(6, 2), 16) & 0xFC) === 0x14 && cur.substr(8) === want.substr(8);
        if (!isNuarForm && !isShadowB) { send({t: 'unexpected_bytes_not_touched', site: k, cur: cur}); continue; }
        Memory.patchCode(p, 16, function (code) { code.writeByteArray(hex2buf(want)); });
        send({t: 'restored', site: k});
      }
      function hex2buf(h) { const b = new Uint8Array(h.length / 2); for (let i = 0; i < b.length; i++) b[i] = parseInt(h.substr(2 * i, 2), 16); return b.buffer; }
      try { const m = Module.load('%s'); send({t: 'loaded', base: m.base.toString()}); } catch (e) { send({t: 'load_error', e: String(e)}); }
    """
    adb('logcat', '-c')
    # Attaching in the first seconds makes the game crash (SIGSEGV in the main thread, reproduced 3 times, also with spawn) - most likely a
    # start-up check of Nuar's loader. Wait until the process is at least --min-age seconds old before touching it.
    while True:
        age = adb('shell', 'ps -o etimes= -p %d' % pid).strip()
        if age.isdigit() and int(age) >= a.min_age: break
        if not age.isdigit(): time.sleep(a.min_age); break
        time.sleep(1)
    # The USB link of some phones drops for a moment right after adb traffic ("device is gone" / "connection is closed"): retry with a fresh device handle.
    sess = None
    for attempt in range(8):
        try:
            dev = frida.get_device(SERIAL, timeout=10) if SERIAL else frida.get_usb_device(timeout=10)
            sess = dev.attach(pid)
            break
        except (frida.InvalidOperationError, frida.TransportError, frida.ServerNotRunningError) as e:
            print('attach attempt %d failed: %s' % (attempt + 1, e), flush=True)
            time.sleep(2)
    if sess is None: raise SystemExit('could not attach to pid %d' % pid)
    # wait until Nuar has installed its trampolines (or give up after 90 s): neutralising earlier would be undone by it
    probe = sess.create_script("""rpc.exports = {cur: function () { const m = Process.findModuleByName('libunity.so'); if (!m) return ''; return Array.from(new Uint8Array(m.base.add(%d).readByteArray(16))).map(b => ('0' + b.toString(16)).slice(-2)).join(''); }};""" % ORIG['libunity']['aim']['rva'])
    probe.load()
    cur = probe.exports_sync.cur()
    for _ in range(0 if a.no_wait else 90):
        cur = probe.exports_sync.cur()
        if cur and cur != ORIG['libunity']['aim']['bytes']: break
        time.sleep(1)
    print('nuar trampoline present' if cur != ORIG['libunity']['aim']['bytes'] else 'no Nuar trampoline seen', flush=True)
    probe.unload()
    egl = egl_site(sess)
    if egl: sites['eglSwapBuffers'] = ('libEGL.so', egl)
    else: print('libEGL.so of this device could not be read; using the RVA/bytes stored for the phone', flush=True)
    js = JS % (json.dumps(sites), 'false' if a.keep_nuar else 'true', lib)
    sc = sess.create_script(js)
    loaded = [False]
    def on_msg(m, d):
        payload = m.get('payload', m)
        if isinstance(payload, dict) and payload.get('t') == 'loaded':
            loaded[0] = True
        print('[frida]', payload, flush=True)
    sc.on('message', on_msg)
    sc.load()
    if loaded[0]:
        su("rm -f /data/local/tmp/libespfull.so /data/data/%s/files/%s" % (PKG, name))
    print('attached pid', pid, 'lib', name, flush=True)
    p = subprocess.Popen([*ADBV, 'logcat', '-v', 'time', '-s', 'espFULL:V'], stdout=subprocess.PIPE, text=True)
    def stop():
        time.sleep(a.seconds)
        if a.shot:
            with open(a.shot, 'wb') as f: f.write(subprocess.run([*ADBV, 'exec-out', 'screencap', '-p'], capture_output=True).stdout)
        p.kill()
    threading.Thread(target=stop, daemon=True).start()
    for line in p.stdout: print('[log]', line.rstrip(), flush=True)
    try: sess.detach()
    except Exception: pass

if __name__ == '__main__': main()
