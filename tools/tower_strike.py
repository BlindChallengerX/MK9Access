"""Test Your Strike on the TEST saves (Challenge Tower 78 Severed Heads and the others): from the challenge's
"Continue? Retry" menu, retry and hold the meter at a chosen fill frame by pressing whenever the fill (read from
the menudebug Invoke log) is below it; press the trigger on "Charged".
python tower_strike.py LEVEL [--started] [--notrigger]
Needs menudebug on (MK9Access\\menudebug.txt or `menudebug on`): the fill frames come from the INVOKE lines."""
import sys, os, time, re
sys.path.insert(0, os.path.dirname(__file__))
import mk9, drive

AUTO = sys.argv[1] == 'auto'        # from the mod's "strike band lo-hi" line: 2.4 s over the band, then its middle
levels = [0] if AUTO else [int(x) for x in sys.argv[1].split(',')]
STEP = 2.4                      # seconds per level when several are given (a staircase; charging takes about 1.5 s)
level = levels[0]
mk9.attach(); mk9.lock(); mk9.focus()
pos = drive.log_size()
if '--started' not in sys.argv:
    mk9.key('j')
    if not drive.wait_say('Break', pos, 20): raise SystemExit('no start')

fill_h = None; fill = 0; seen = pos; keys = [ord('U'), ord('I'), ord('J'), ord('K')]; k = 0
TRIG_KEYS = [int(sys.argv[sys.argv.index('--trig') + 1], 16)] if '--trig' in sys.argv else [0x20]
stop_mash = False; might_t = 0
t0 = time.time(); trig = None; last_press = 0; peak = 0; hist = []
while time.time() - t0 < 25:
    with open(drive.LOG, 'rb') as f:
        f.seek(seen); data = f.read(); seen += len(data)
    for line in data.decode('utf-8', 'replace').splitlines():
        m = re.search(r'minigame: strike band (\d+)-(\d+)', line)
        if m and AUTO:
            lo, hi = int(m.group(1)), int(m.group(2)); levels = [hi + 20, (lo + hi) // 2]; level = levels[0]
            print('band', lo, hi, '-> levels', levels, flush=True)
        m = re.search(r'RESOLVE (\w+) = \w+ \. meter\.fill$', line)
        if m: fill_h = m.group(1)
        if fill_h:
            m = re.search(r'INVOKE %s gotoAndStop \(%%d\) (\d+)' % fill_h, line)
            if m: fill = int(m.group(1)); peak = max(peak, fill)
        if ' SAY' in line or 'minigame' in line or ('meter' in line and 'idle' not in line and 'normal' not in line
                                                     and 'varTime' not in line and 'INVOKE' in line):
            print('%5.2f fill %3d | %s' % (time.time() - t0, fill, line[13:].strip()), flush=True)
        if 'Charged' in line and ' SAY' in line and '--notrigger' not in sys.argv: trig = time.time()
        m = re.search(r'pointPosition\.gotoAndStop \(%d\) (\d+)', line)
        if m and '--might' in sys.argv: might_t = int(m.group(1))
        if ' SAY' in line and ('Success' in line or 'Failure' in line): t0 = -1e9
    now = time.time()
    if '--might' in sys.argv and might_t and fill > might_t + 8 and not stop_mash: trig = now - 1   # above the marker: lock in
    if fill_h and fill > 0 and 'meter_t' not in dir(): meter_t = now
    if 'meter_t' in dir():
        i = min(int((now - meter_t) / STEP), len(levels) - 1)
        if levels[i] != level: level = levels[i]; print('%5.2f level %d' % (now - t0, level), flush=True)
    if trig and now - trig > 0.25:
        tk = TRIG_KEYS[0]
        mk9._send(tk, False); time.sleep(0.3); mk9._send(tk, True)    # right trigger (L / Space) or left (;)
        print('%5.2f trigger key %#x at fill %d' % (now - t0, tk, fill), flush=True)
        trig = None; stop_mash = True
    elif fill_h and fill < level and not stop_mash and now - last_press > 0.07:
        if '--chord' in sys.argv:       # all four face buttons at once: four presses per tap
            for v in keys: mk9._send(v, False)
            time.sleep(0.02)
            for v in keys: mk9._send(v, True)
        else:
            v = keys[k % 4]; k += 1
            mk9._send(v, False); time.sleep(0.02); mk9._send(v, True)
        last_press = now
    if int(now * 4) != int((now - 0.02) * 4): hist.append(fill)
    time.sleep(0.02)
print('peak', peak, 'samples', hist[-40:])
time.sleep(2); said = drive.said_since(pos); print(said)
if '--back' in sys.argv:        # leave the result: Success moves on to the next challenge, so come back to this card
    time.sleep(1)
    if 'Success' in said:
        drive.press('j', 8)
    for _ in range(4):              # the next challenge's intro lines take Select before the pause menu opens
        if any('Pause' in x for x in drive.press('esc', 2)): break
        drive.press('j', 2)
    for _ in range(8):
        if any('Return To Tower' in x for x in drive.press('down', 1)): break
    drive.press('j', 2); out = drive.press('j', 6)
    from tower import card_number
    c = card_number(out); card = int(sys.argv[sys.argv.index('--back') + 1]) if len(sys.argv) > sys.argv.index('--back') + 1 else c
    while c and card and c != card:
        out = drive.press('down' if c > card else 'up', 0.9 if abs(c - card) > 3 else 1.5); c = card_number(out) or c
    print('back:', out)
