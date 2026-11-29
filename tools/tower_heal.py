"""Challenge Tower 40 "Healing Light" on the TEST saves, in the fight: walk Kabal into the light and out again and
measure where health rises. Prints a summary only. Light data address from the log ("light: (?:Healing Light|Seek The Warmth) script
.. data XXXXXXXX")."""
import sys, os, time, re
sys.path.insert(0, os.path.dirname(__file__))
import mk9, drive, cmd

mk9.attach(); mk9.lock(); mk9.focus()
data = None
for l in open(drive.LOG, encoding='utf-8', errors='replace').read().splitlines()[::-1]:
    m = re.search(r'light: (?:Healing Light|Seek The Warmth) script \w+, data (\w+)', l)
    if m: data = int(m.group(1), 16); break
if not data: raise SystemExit('no light data in the log')
OFF = int(os.environ.get('OFF', '0x160'), 16)
def obj(p): return mk9.g32(0x833C6C54 + p * 0xC8C + 0xDF4)
def x(p): return mk9.gf(mk9.g32(obj(p) + 8) + 0xE0)
def hp(p): return mk9.gf(obj(p) + 0x78C0)
cmd.cmd('poke %x 0x3f19999a' % (obj(0) + 0x78C0), wait=0.2)          # my health 0.6: room to heal
heal, noheal = [], []
prev = hp(0); t0 = time.time()
while time.time() - t0 < float(os.environ.get('SECS', '40')):
    sp = mk9.gf(data + OFF); sh = mk9.gf(data + OFF + 8); me = x(0); h = hp(0)
    if h <= 0: print('down'); break
    d = abs(me - sp)
    if h > prev + 0.0003: heal.append(d)
    elif sh > 1 and h >= prev: noheal.append(d)
    prev = h
    # 5 s towards the light (stop inside), 3 s walking away
    if (time.time() - t0) % 8 < 5:
        if d > 30: mk9.key('d' if sp > me else 'a', hold=0.1, check=False)
    else:
        mk9.key('a' if sp > me else 'd', hold=0.1, check=False)
    if h < 0.3: cmd.cmd('poke %x 0x3f19999a' % (obj(0) + 0x78C0), wait=0.05); prev = 0.6
    if int((time.time() - t0) * 2) != int((time.time() - t0 - 0.06) * 2): print('%.1f d %.0f h %.3f sh %.1f' % (time.time() - t0, d, h, sh))
    time.sleep(0.05)
heal.sort(); noheal.sort()
print('heal ticks', len(heal), 'distance min %.0f max %.0f' % (heal[0], heal[-1]) if heal else '')
print('no-heal samples in the light window: nearest', ['%.0f' % v for v in noheal[:8]])
print(drive.said_since(0)[-3:])
