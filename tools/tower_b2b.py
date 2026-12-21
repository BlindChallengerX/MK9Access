# Challenge 101 Back To Back from the mod's cue log alone, REACT seconds after each cue; start on its tower card or Retry.
# python tower_b2b.py SECS LO-HI [--miss N] [--rec] [--v]
import os, sys, time, re, random
sys.path.insert(0, os.path.dirname(__file__))
import mk9, drive, cmd
mk9.attach(); mk9.lock(); mk9.focus()
T=float(sys.argv[1]); lo,hi=(float(v) for v in sys.argv[2].split('-')); miss=int(sys.argv[sys.argv.index('--miss')+1]) if '--miss' in sys.argv else 0

if '--rec' in sys.argv: cmd.cmd('audiorec 40',wait=0)
pos=lp=drive.log_size(); t0=time.time(); cont=0; q=[]; n=0; buf=b''; last=time.time()
mk9.key('j',check=False,gap=0)
K={'left air':'u','right air':'i','left ground':'j','right ground':'k'}
while time.time()-t0<T:
    now=time.time()
    with open(drive.LOG,'rb') as g: g.seek(lp); new=g.read(); lp+=len(new)
    buf=(buf+new); lines=buf.split(b'\n'); buf=lines.pop()
    for l in lines:
        m=re.search(rb'back to back: (left|right) (air|ground)',l)
        if m:
            n+=1; r=random.uniform(lo,hi); last=now
            if n!=miss: q.append((now+r,K[m.group(1).decode()+' '+m.group(2).decode()],r))
        if b'navAnim.gotoAndPlay (%s) BuildOn' in l or b'BACK_TO_BACK_NARRATOR' in l: cont=now; last=now
        if b'SAY: Success' in l or b'SelectMenuState (%d) 3' in l: print('END',l.decode('utf-8','replace')[:120]); T=time.time()-t0+1.5; q=[]
    if cont and now-cont>0.9: mk9.key('j',check=False,gap=0); cont=0
    if q and now>=q[0][0]: mk9.key(q[0][1],hold=0.05,gap=0,check=False); q.pop(0)
    if now-last>16: print('idle'); break
    time.sleep(0.004)
with open(drive.LOG,'rb') as g: g.seek(pos); t=g.read().decode('utf-8','replace')
print('\n'.join(l[:330] for l in t.splitlines() if ('SAY: Succ' in l or 'defeated' in l) or '--v' in sys.argv and ' SAY' in l or 'back to back' in l or 'QUIET' in l or 'fight: cue' in l))
