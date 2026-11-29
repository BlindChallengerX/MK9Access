"""Challenge Tower 286 "Puppet Master" (Quan Chi against Goro) on the TEST saves, from its card (or --started after
the intro): hit Goro until the task count is done, keeping Quan Chi's health up (test only), then answer whatever the mod
speaks (buttons, forward/back). Prints what was said."""
import sys, os, time
sys.path.insert(0, os.path.dirname(__file__))
import mk9, drive, cmd

KEYS = {'front punch': 'u', 'back punch': 'i', 'front kick': 'j', 'back kick': 'k', 'block': 'l', 'throw': 'o',
        'tag': 'p', 'flip stance': 0xBA, 'up': 'w', 'down': 's'}
def obj(p): return mk9.g32(0x833C6C54 + p * 0xC8C + 0xDF4)
def x(p): return mk9.gf(mk9.g32(obj(p) + 8) + 0xE0)

mk9.attach(); mk9.lock(); mk9.focus()
pos = drive.log_size()
if '--started' not in sys.argv:
    print(drive.press('j', 8))
    for _ in range(3): print(drive.press('j', 2.5))
seen = drive.log_size(); t0 = time.time(); prompts = 0; last = 0
while time.time() - t0 < float(os.environ.get("SECS", "90")):
    for s in drive.said_since(seen):
        print('%5.1f SAY %s' % (time.time() - t0, s), flush=True)
        b = s.lower().rstrip('.')
        k = KEYS.get(b)
        if ',' in b:                                   # a motion: "mind control: back, forward, front kick"
            toward = 'd' if x(1) > x(0) else 'a'; away = 'a' if toward == 'd' else 'd'
            seq = [w.strip() for w in b.split(':')[-1].split(',')]
            time.sleep(0.3)
            for w in seq:
                kk = toward if w == 'forward' else away if w == 'back' else KEYS.get(w)
                if kk: mk9.key(kk, hold=0.05, gap=0.03, check=False)
            prompts += 1; continue
        if b in ('forward', 'back'):
            toward = 'd' if x(1) > x(0) else 'a'
            k = toward if b == 'forward' else ('a' if toward == 'd' else 'd')
        if k is not None:
            prompts += 1; time.sleep(0.25)
            if isinstance(k, int): mk9._send(k, False); time.sleep(0.08); mk9._send(k, True)
            else: mk9.key(k, check=False)
        if s in ('Success', 'Failure'): t0 = -1e9
    seen = drive.log_size()
    if mk9.gf(obj(0) + 0x78C0) < 0.5: cmd.cmd('poke %x 0x3f800000' % (obj(0) + 0x78C0), wait=0.02)
    if prompts == 0 and time.time() - last > 0.3:
        last = time.time()
        if abs(x(1) - x(0)) > 120: mk9.key('d' if x(1) > x(0) else 'a', hold=0.15, check=False)
        else: mk9.key('u', check=False)
    time.sleep(0.03)
time.sleep(3)
print(drive.said_since(seen))
