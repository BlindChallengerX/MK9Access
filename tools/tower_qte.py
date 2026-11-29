"""Challenge Tower 33 "Pulling My Strings" on the TEST saves: from its "Continue? Retry" menu (or --now in the fight),
retry, get past the intro, then press each button the mod speaks, like a player would. Prints what was said.
Keys: U I J K = FP BP FK BK, L block, O throw, P tag, ; flip stance."""
import sys, os, time
sys.path.insert(0, os.path.dirname(__file__))
import mk9, drive

KEYS = {'front punch': 'u', 'back punch': 'i', 'front kick': 'j', 'back kick': 'k', 'block': 'l', 'throw': 'o',
        'tag': 'p', 'flip stance': 0xBA, 'up': 'w', 'down': 's'}
WRONG = '--wrong' in sys.argv       # press a wrong button instead, to hear the failure side

mk9.attach(); mk9.lock(); mk9.focus()
pos = drive.log_size()
if '--now' not in sys.argv:
    if '--started' not in sys.argv: drive.press('j', 1)     # Retry (or Select on the card)
    # the intro lines wait for Select: Kano's line, then Quan Chi's "I command you now"
    if '--started' not in sys.argv and not drive.wait_say('Nice haircut', pos, 40): raise SystemExit('no intro')
    for _ in range(4):
        if drive.wait_say('I command you now', pos, 1): break
        drive.press('j', 2.0)
    time.sleep(0.8); mk9.key('j')                           # close the last intro line
seen = drive.log_size()
t0 = time.time()
while time.time() - t0 < 30:
    new = drive.said_since(seen); seen = drive.log_size()
    for s in new:
        print('%5.2f SAY %s' % (time.time() - t0, s), flush=True)
        b = s.lower().rstrip('.')
        if b in KEYS:
            k = KEYS[b]
            if WRONG: k = 'k' if k != 'k' else 'u'
            time.sleep(0.25)                                 # a player's reaction time
            if isinstance(k, int):
                mk9._send(k, False); time.sleep(0.08); mk9._send(k, True)
            else:
                mk9.key(k, check=False)
        if s in ('Success', 'Failure'): t0 = -1e9
    time.sleep(0.03)
time.sleep(4)
print(drive.said_since(seen))
