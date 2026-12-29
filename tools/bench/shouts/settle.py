"""Settles the constants of Source/DSP/Shouts.h against recorded people: tries values around the best ones so far, and keeps those with which
the figures of our shouts and cries are spread as those of recorded ones. python3 -I settle.py RECORDINGS minutes [name=value ...]"""
import os, sys, time; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from multiprocessing import Pool
import tell
START = dict(kBreathy=0.043, kLipsOff=0.666, kFirstUp=0.395, kJaw=0.578, kSecondUp=0.00322, kCut=6460, kShelf=12, kPresses=0.35, kFalseHz=30.6, kRushes=0.121, kJitter=0.0176, kWanders=0.9, kQuivers=0.35, kGives=0.25, kShut=0.193, kPulls=0.132, kUneven=0.786, kWiden=0.903, kFold=0.318, kGate=0.592, kAirTop=2000, kTop=7520, travel=0.5, kEndings=.9)
MOST = dict(kGives=.96, kPresses=1., kFold=.36, kGate=.8, kFirstUp=.8, kSecondUp=.3, kJaw=1., kShut=.6, travel=.9, kFalseHz=120, kPulls=.15, kCut=12000, kShelf=12, kAirTop=6000); WEIGHT = dict(b80=.3, b6500=.6, seconds=.1, voiced=1.5, rough=1.5, roughest=1.5, leaps=.3, decay=.3)
LEAST = dict(kFalseHz=30, kGives=.25, kPresses=.35)
Q = (10, 25, 40, 50, 60, 75, 90)
if __name__ == '__main__':
    os.makedirs(tell.TMP, exist_ok=True); R = tell.recorded(sys.argv[1]); g = np.random.default_rng(int(os.environ.get('SEED', 1))); keys = [k for k in R[0] if k not in ('who', 'felt', 'much', 'path')]
    sets = {}
    for name in ('shout', 'bellow', 'cry'):
        kind, felt, (a, b) = tell.KINDS[name]; A = [d for d in R if d['felt'] in felt and d['much'] in ('strong', 'peak') and a <= d['seconds'] <= b and d['who'] not in tell.KEPT and d['voiced'] > .45]
        sets[name] = kind, {k: np.nanpercentile([d[k] for d in A], Q) for k in keys}, [d['peak'] for d in A if np.isfinite(d['peak'])], [d['seconds'] for d in A]
    jobs = []
    for name, (kind, _, peaks, long) in sets.items():
        for i in range(36): jobs.append((name, (i, kind, float(np.clip(g.choice(peaks), 45, 93)), float(g.uniform(.6, 1)), float(max(.1, g.choice(long) - .3)), {'oneShot': int(kind == 1), 'says': i % 10, 'force': g.uniform(.6, 1), 'rough': g.uniform(.2, 1)})))
    def far(pool, v):
        B = pool.map(tell.ours, [(a[0], a[1], a[2], a[3], a[4], dict(a[5], **v)) for _, a in jobs], 4); all = 0
        for name, (_, want, *_r) in sets.items():
            mine = [b for (n, _), b in zip(jobs, B) if n == name]
            for k in keys:
                x = np.array([d[k] for d in mine], float)
                if np.isfinite(x).sum() < 8: all += 3; continue
                all += WEIGHT.get(k, 1.) * min(3., np.mean(np.abs(np.nanpercentile(x, Q) - want[k])) / (want[k][-1] - want[k][0] + 1e-3))
        return all / len(sets)
    best = dict(START, **{a.split('=')[0]: float(a.split('=')[1]) for a in sys.argv[3:]}); until = time.time() + 60 * float(sys.argv[2]); wide = .35
    with Pool(4) as pool:
        least = far(pool, best); print(f'{least:.2f} at first', flush=True); n = 0
        while time.time() < until:
            v = dict(best); n += 1
            for k in g.choice(list(START), g.integers(1, 5), replace=False): v[k] = float(np.clip(v[k] * np.exp(wide * g.standard_normal()), LEAST.get(k, .001), MOST.get(k, 1e9)))
            f = far(pool, v)
            if f < least: least, best = f, v; print(f'{least:.2f} after {n}:', ' '.join(f'{k}={x:.3g}' for k, x in best.items()), flush=True)
            wide = max(.12, wide * .995)
