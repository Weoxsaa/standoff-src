#!/usr/bin/env python3

# ================================================================================
# TG Project: @imguisource_bot
# Main: @ImGui_Source_FIXNEY - ImGui Source
# Additional: @il2cpp_src - shit src 🧨
# ================================================================================

"""Probe the stock game (no Nuar) for the shot-spread / damage methods found statically.

  tools/probe_spread.py [--seconds N]

Needs: rooted device/emulator with frida-server, the official Huawei APK, you logged in and inside a match (training works).
Hooks (RVAs from il2cpp_dump/out/dump.cs, libunity.so base + RVA), logs args/returns for 30 calls each, nothing is modified:
  ahl.ofhe(WeaponContext, float, float) -> ValueTuple<float,float>   0x9663D28   spread offsets candidate
  ahl.hsgz(WeaponContext, float, float) -> Vector3                   0x9663DA0   direction-with-spread candidate (Nuar gm_idx_129)
  WeaponDamage.get_PenetrationPower() -> int                         0x9663C78
  WeaponDamage.get_ArmorPenetration() -> int                         0x965AE10
  jcj.oeys(fzr, float) -> float                                      0x965BDC0   Nuar off_33EBCF8 (HASH-VERIFIED: base spread)
  rax.ofug(ref WeaponContext, bool)                                  0x965B074   Nuar off_33EBD18 candidate (recoil advance)
  ahl.hsht(beg, ref Span<Ray>, ref WeaponContext)                    0x965A570   Nuar off_33EBD10 candidate (pellet rays)
  ShotGunParameters.get_BulletsPerShot() -> int                      0x966086C
Output goes to tools/probe_spread.log. Use it to confirm semantics before porting hit chance / min damage.
"""
import argparse, subprocess, time, frida
PKG = 'com.axlebolt.standoff2.huawei'
JS = r'''
const HOOKS = [
  ['ahl.ofhe', 0x9663D28, 'ctx,f,f'], ['ahl.hsgz', 0x9663DA0, 'ctx,f,f'],
  ['WeaponDamage.get_PenetrationPower', 0x9663C78, 'this'], ['WeaponDamage.get_ArmorPenetration', 0x965AE10, 'this'],
  ['jcj.oeys', 0x965BDC0, 'this'], ['rax.ofug', 0x965B074, 'ctx,f,f'], ['ahl.hsht', 0x965A570, 'this'], ['ShotGun.get_BulletsPerShot', 0x966086C, 'this'],
];
function attach() {
  const m = Process.findModuleByName('libunity.so'); if (!m) return false;
  for (const [name, rva, sig] of HOOKS) {
    let n = 0;
    Interceptor.attach(m.base.add(rva), {
      onEnter(a) { this.a = a; },
      onLeave(r) {
        if (n++ >= 30) return;
        const a = this.a; const o = {name, n};
        if (sig === 'ctx,f,f') { o.ctx = a[0].toString(); o.f1 = a[1]; o.f2 = a[2]; try { o.ctxBytes = hexdump(a[0], {length: 168, header: false, ansi: false}); } catch (e) {} }
        else { o.this = a[0].toString(); }
        o.ret = r.toString(); try { o.s0 = this.context.s0; o.s1 = this.context.s1; o.x0 = this.context.x0; } catch (e) {}
        send(o);
      }});
  }
  return true;
}
const t = setInterval(() => { if (attach()) { clearInterval(t); send({t: 'attached'}); } }, 500);
'''
def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--seconds', type=int, default=300); a = ap.parse_args()
    dev = frida.get_usb_device(timeout=5)
    pid = dev.get_process(PKG).pid if any(p.name == PKG or p.identifier == PKG for p in dev.enumerate_applications()) and dev.get_frontmost_application() else None
    pid = dev.get_frontmost_application().pid if dev.get_frontmost_application() and dev.get_frontmost_application().identifier == PKG else pid
    if pid is None: raise SystemExit('start the game and enter a match first')
    s = dev.attach(pid); sc = s.create_script(JS)
    log = open('tools/probe_spread.log', 'w')
    def on(m, d):
        if m['type'] == 'send': print(m['payload']); log.write(repr(m['payload']) + '\n'); log.flush()
        else: print(m)
    sc.on('message', on); sc.load(); time.sleep(a.seconds); s.detach()
if __name__ == '__main__': main()
