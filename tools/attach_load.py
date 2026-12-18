#!/usr/bin/env python3

# ================================================================================
# Телеграм экосистема:
# - Бот: t.me/imguisource_bot
# - Канал 1: t.me/ImGui_Source_FIXNEY (ImGui Source)
# - Канал 2: t.me/il2cpp_src (shit src 🧨)
# ================================================================================

"""Attach (not spawn) to the running game and dlopen espFULL inside it, then follow logcat tag espFULL.

Spawning the game through Frida crashes it a few seconds after start on this phone (SIGSEGV in the main thread, with or without
espFULL), so the game is started normally and Frida attaches to the live process.

  tools/attach_load.py [--seconds N] [--lib PATH]
"""
import argparse, os, subprocess, threading, time
import frida

PKG = 'com.axlebolt.standoff2.huawei'
LIB = '/data/data/%s/files/libespfull.so' % PKG
ADB = os.path.expanduser('~/platform-tools/adb')

def find_pid(dev):
    for p in dev.enumerate_processes():
        if p.name in ('Standoff 2', PKG):
            return p.pid
    return None

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--seconds', type=int, default=40)
    ap.add_argument('--lib', default=LIB)
    a = ap.parse_args()
    dev = frida.get_usb_device(timeout=10)
    pid = find_pid(dev)
    if not pid:
        raise SystemExit('game is not running')
    sess = dev.attach(pid)
    sc = sess.create_script("""
      const already = Process.findModuleByName('libespfull.so');
      if (already) send({t: 'already_loaded', base: already.base.toString()});
      else { try { const m = Module.load('%s'); send({t: 'loaded', base: m.base.toString()}); } catch (e) { send({t: 'load_error', e: String(e)}); } }
    """ % a.lib)
    sc.on('message', lambda m, d: print('[frida]', m.get('payload', m), flush=True))
    sc.load()
    print('attached pid', pid, flush=True)
    p = subprocess.Popen([ADB, 'logcat', '-v', 'time', '-s', 'espFULL:V'], stdout=subprocess.PIPE, text=True)
    t0 = time.time()
    def stop():
        time.sleep(a.seconds); p.kill()
    threading.Thread(target=stop, daemon=True).start()
    for line in p.stdout:
        print('[log]', line.rstrip(), flush=True)
    try: sess.detach()
    except Exception: pass

if __name__ == '__main__':
    main()
