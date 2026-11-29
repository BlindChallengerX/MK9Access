"""Challenge Tower on the TEST saves: skip challenges with test koins until challenge N is open, then start it.
python tower_skip.py N [--noplay]
Skips do not survive closing the game (the test profile is not saved on exit), so this runs from a fresh start."""
import sys, os, time
sys.path.insert(0, os.path.dirname(__file__))
import mk9, drive
from drive import press
from tower import open_tower, card_number

target = int(sys.argv[1])
if '--here' in sys.argv:                      # already on a tower card
    mk9.attach(); mk9.lock(); mk9.focus()
else:
    open_tower()
    time.sleep(1.5)
cur = None
for s in drive.said_since(0)[-8:]:
    cur = card_number([s]) or cur
print('at', cur)
for _ in range(600):
    if cur is not None and cur >= target: break
    out = press('u', 1.3)                     # skip this challenge?
    print('u', out, flush=True)
    if any('skip' in s.lower() for s in out):
        out = press('j', 3.2)                 # Yes: the tower moves on to the next card by itself
        print('j', out, flush=True)
    else:
        out = press('up', 1.6)
        print('up', out, flush=True)
    c = card_number(out)
    if c: cur = c
print('now at', cur)
if cur != target:
    from tower import goto
    goto(target)
if '--noplay' not in sys.argv:
    print('start', press('j', 6))
