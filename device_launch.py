#!/usr/bin/env python3

# ================================================================================
# Бот с сурсами: @imguisource_bot
# Основной канал (ImGui Source): @ImGui_Source_FIXNEY
# Дополнительный канал (shit src 🧨): @il2cpp_src
# ================================================================================

"""Start the game on a rooted phone with espFULL loaded and Nuar's servers unreachable (process-local), then follow the logs.

  tools/device_launch.py [--seconds N] [--no-block-nuar]

What it does (nothing outside the game process and the app's own files is modified):
  1. force-stops the game, spawns it through frida-server, hooks getaddrinfo in that process so *.nuar.cc cannot be resolved
     (Nuar then never receives its payload, so it does not hook the same game methods as espFULL);
  2. after the game has started, dlopen()s files/libespfull.so inside the process (Module.load);
  3. prints logcat lines of tag espFULL and the Frida messages.
Control files live in the app's files dir (written with `su 0 sh -c`): espfull.debug, espfull.selftest, espfull.cfg.
"""
import argparse, subprocess, sys, threading, time
import frida

PKG = 'com.axlebolt.standoff2.huawei'
LIB = '/data/data/%s/files/libespfull.so' % PKG
ADB = __import__('os').path.expanduser('~/platform-tools/adb')

JS = r'''
const block = %BLOCK%;
if (block) {
  for (const name of ['getaddrinfo', 'android_getaddrinfofornet', 'android_getaddrinfofornetcontext']) {
    const a = Process.getModuleByName('libc.so').findExportByName(name);
    if (!a) continue;
    const orig = new NativeFunction(a, 'int', ['pointer', 'pointer', 'pointer', 'pointer', 'pointer', 'pointer']);
    Interceptor.replace(a, new NativeCallback(function (n, s, h, x, y, z) {
      const host = n.isNull() ? '' : n.readUtf8String();
      if (/(^|\.)nuar\.cc$/i.test(host)) { send({t: 'blocked', host: host}); return 8; }  // EAI_NONAME
      return orig(n, s, h, x, y, z);
    }, 'int', ['pointer', 'pointer', 'pointer', 'pointer', 'pointer', 'pointer']));
  }
}
setTimeout(function () {
  try { Module.load('%LIB%'); send({t: 'loaded'}); } catch (e) { send({t: 'load_error', e: String(e)}); }
}, %DELAY%);
'''

def sh(cmd): return subprocess.run([ADB, 'shell', cmd], capture_output=True, text=True).stdout

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--seconds', type=int, default=60)
    ap.add_argument('--delay', type=int, default=6000, help='ms after spawn before the library is loaded')
    ap.add_argument('--no-block-nuar', action='store_true')
    ap.add_argument('--attach', help='resume an already spawned (paused) pid instead of spawning')
    a = ap.parse_args()
    if not a.attach:
        sh('su 0 sh -c "am force-stop %s"' % PKG)
    sh('logcat -c')
    dev = frida.get_usb_device(timeout=10)
    pid = int(a.attach) if a.attach else dev.spawn([PKG])
    sess = dev.attach(pid)
    js = JS.replace('%BLOCK%', 'false' if a.no_block_nuar else 'true').replace('%LIB%', LIB).replace('%DELAY%', str(a.delay))
    sc = sess.create_script(js)
    sc.on('message', lambda m, d: print('[frida]', m.get('payload', m), flush=True))
    sc.load()
    dev.resume(pid)
    print('spawned pid', pid, flush=True)
    stop = threading.Event()
    def tail():
        p = subprocess.Popen([ADB, 'logcat', '-v', 'time', '-s', 'espFULL:V'], stdout=subprocess.PIPE, text=True)
        while not stop.is_set():
            line = p.stdout.readline()
            if not line: break
            print('[log]', line.rstrip(), flush=True)
        p.kill()
    t = threading.Thread(target=tail, daemon=True); t.start()
    time.sleep(a.seconds)
    stop.set()
    try: sess.detach()
    except Exception: pass

if __name__ == '__main__':
    main()
