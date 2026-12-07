"""Test Your Sight on the TEST saves, played from the mod's words: from a tower card (or "Continue? Retry"), start,
press Select at each prompt until the shuffle, take the mod's "sight: the followed <cup> rests at <place>" log line,
then move the spotlight with Left/Right until the mod reads that place, and pick it.
python tower_sight.py"""
import sys, os, time, re
sys.path.insert(0, os.path.dirname(__file__))
import mk9, drive

ORDER = ['far left', '2nd from the left', '3rd from the left', 'middle', '3rd from the right', '2nd from the right', 'far right']

mk9.attach(); mk9.lock(); mk9.focus()
pos = drive.log_size()
mk9.key('j')
seen = pos; t0 = time.time(); rest = None; spot = None; picked = False; begun = 0
while time.time() - t0 < 90:
    with open(drive.LOG, 'rb') as f:
        f.seek(seen); data = f.read(); seen += len(data)
    for line in data.decode('utf-8', 'replace').splitlines():
        if ' SAY' in line or 'sight:' in line:
            print('%5.1f %s' % (time.time() - t0, line[13:].strip()[:150]), flush=True)
        m = re.search(r'sight: the followed \w+ rests at (.+)$', line)
        if m: rest = m.group(1).strip()
        if ' SAY' in line:
            s = line.split('SAY', 1)[1].lstrip('+: ').strip().lower().rstrip('.')
            for w in ORDER:
                if s == w or s.endswith(' ' + w) or s.startswith(w): spot = w
            if 'begin' in s and not begun: begun = time.time()
            if s.startswith('success') or s.startswith('failure'): t0 = -1e9
    if begun and begun > 0 and time.time() - begun > 0.8:
        mk9.key('j', check=False); begun = -1
    if rest and spot and not picked:
        if spot == rest:
            time.sleep(0.4); mk9.key('j', check=False); picked = True; print('pick', rest, flush=True)
        else:
            ri = next((i for i, w in enumerate(ORDER) if w in rest), 3)
            si = ORDER.index(spot)
            mk9.key('right' if ri > si else 'left', check=False); spot = None; time.sleep(0.5)
    time.sleep(0.05)
time.sleep(2); print(drive.said_since(pos)[-4:])
