# One set of settings for an instrument that comes nearest to several recorded players at once, in tone (closeness.py) and in
# what the notes do (fingerprint.py), and how it does on the bars that were left out.
# python3 -I joint.py <match program> <bank> "<sound>" <instrument 1..4> <part.json,track.npz,recording.wav,seconds to fit,seconds in all,dry 0|1> ... [-- parameter=value ...]
import os, sys, json, warnings, numpy as np
from multiprocessing import Pool
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from matching import *; from fingerprint import notes; import re; warnings.simplefilter('ignore')
SPREAD = {'pitch slow': 1, 'pitch hand': 3, 'pitch fast': .4, 'hand rate': .4, 'overtones 2 to 4 slow': .4, 'overtones 5 to 9 slow': .5, 'overtones 10 to 20 slow': .5, 'overtones 2 to 4 fast': .3, 'overtones 5 to 9 fast': .5,
          'overtones 10 to 20 fast': .5, 'between 5 to 9': 8, 'between 10 to 20': 6, 'level fast': .2, 'start low': 40, 'start middle': 30, 'start high': 20}
TRY = dict(acSoftStarts=(0, .5, 1), acBow=(.15, .3, .45, .6, .75), acPosition=(.15, .3, .45, .6, .75), acViolin=(0, 1, 2), acStrings=(0, 1, 2, 3), acBody=(0, .3, .6, 1), acRosin=(0, .15, .3, .45, .6), acTexture=(0, .33, .66),
           acSolo=(0, .4, .8, 1), acMovement=(0, .25, .5, .75, 1), acHuman=(.3, .6, .8, 1), acSize=(-.5, 0, .5), acMute=(0, .15, .3), acVibrato=(.2, .3, .4, .5, .65), acAlive=(0, .5, 1, 1.4), acAttack=(0, .1, .25, .5))
parts = []
def split(p, a, b):
    import copy; q = copy.copy(p); q.notes = [dict(n, good=n['good'] and a <= n['on'] < b) for n in p.notes]; return q
def look(p, x, f0, cl):
    for i, n in enumerate(p.notes): n['touched'] = i > 0 and n['on'] - p.notes[i - 1]['off'] < 0.05
    r = p.score(x, pitch=False); a, b = notes(p.rec, p.notes, p.f0, p.cl), notes(x.astype(np.float64), p.notes, f0, cl); d = {}
    md = lambda rows, k: np.nanmedian([v for q in rows for kk, v in q.items() if kk.startswith(k)] or [np.nan])
    for k, s in SPREAD.items():
        if not p.dry and (k.startswith(('between', 'overtones', 'level')) or k == 'pitch fast'): continue      # (players in one room are heard in each other's microphones: what moves there is not one player's)
        u, v = md(a, k), md(b, k)
        if np.isfinite(u) and np.isfinite(v): d[k] = (v - u) / s
    return r, d
def go(a):
    v, whole = a; C = []; out = []
    for p in parts:
        q = split(p, 0, p.fit); q.dry = p.dry
        if not whole:
            q.notes = [n for n in q.notes if n['on'] < p.fit]; q.end = min(p.end, p.fit + 1.0); q.inn = p.inn[:int(q.end / 0.01)]
        x = q.matched(v, 1 if not whole else 2); f0, cl, db = track(x.astype(np.float64), RATE, q.lo, q.hi); r, d = look(q, x, f0, cl)
        C.append(r['rest'] + 0.6 * r['colour'] + 2.0 * np.mean(np.minimum(np.abs(list(d.values())), 4))); out.append((r, d))
        if whole and p.all > p.fit + 5: q = split(p, p.fit, 1e9); q.dry = p.dry; out.append(look(q, x, f0, cl))
    return float(np.mean(C)), out
def tell(out):
    i = 0
    for p in parts:
        for nm in ('fitted', 'left out') if p.all > p.fit + 5 else ('fitted',):
            r, d = out[i]; i += 1; print('   %-10s %-8s tone %.1f rest %.1f colour %.1f, playing %.2f  ' % (p.name, nm, r['tone'], r['rest'], r['colour'], np.mean(np.minimum(np.abs(list(d.values())), 4))), ' '.join('%s %+.1f' % (k.replace('overtones ', 'o').replace(' to ', '-'), v) for k, v in d.items() if abs(v) > 1), flush=True)
            print('              colour:', ' '.join('%+.0f' % b for b in r['bands']))
if __name__ == '__main__':
    a = sys.argv[1:]; tail = a[a.index('--') + 1:] if '--' in a else []; a = a[:a.index('--')] if '--' in a else a; held = {q.split('=')[0]: float(q.split('=')[1]) for q in tail}; fixed = held.pop('fixed', 0)
    for s in a[4:]:
        j, n, w, fit, al, dry = s.split(','); p = Part(a[0], a[1], a[2], j, n, w, float(al)); p.fit, p.all, p.dry, p.name = float(fit), float(al), dry == '1', os.path.basename(j)[:-5]; parts.append(p)
    v = dict(acInstrument=int(a[3]), acStage=0, acSoftStarts=1, acAlive=1, acRosin=.3, acBow=.45, acPosition=.45, acTexture=.33, acVibrato=.5); v.update(held)
    with Pool(int(os.environ.get('JOBS', 4))) as pool:
        best, out = go((v, True)); print('at first %.2f' % best); tell(out)
        if not fixed:
            best = go((v, False))[0]
            for turn in range(2):
                was = best
                for k in [k for k in TRY if k not in held and not (k == 'acViolin' and v['acInstrument'] != 1)]:
                    c = [{**v, k: x} for x in TRY[k] if x != v.get(k)]; got = [g[0] for g in pool.map(go, [(q, False) for q in c])]; i = int(np.argmin(got))
                    if got[i] < best - 0.02: best, v = got[i], c[i]
                print('turn', turn + 1, '%.2f' % best, ' '.join('%s=%g' % kv for kv in v.items()), flush=True)
                if was - best < 0.1: break
            best, out = go((v, True)); print('in the end %.2f' % best); tell(out)
