# How a hand gets from note to note on a string. A slide that is heard is seldom one line: the finger that is down slides
# a part of the way and the next one falls (OLD), or the next one falls short and slides in (NEW), or one finger goes all
# the way (ONE). For every such join: which, how far and how long each part goes, and how loud the way is.
#   python3 -I shifts.py recording.wav:lowest:highest:seconds:notes.csv ...      (SHOW=1: every one; LEAST=2.5 semitones; TRACKS=folder keeps the tracks)
import sys, os, numpy as np; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from hear import read, track
from multiprocessing import Pool
least = float(os.environ.get('LEAST', 2.5)); H = 0.005
def one(a):
    q = a.split(':'); keep = os.environ.get('TRACKS'); c = keep and os.path.join(keep, a.replace('/', '_') + '.npz')
    if c and os.path.exists(c): d = np.load(c); f0, cl, db = d['f0'], d['cl'], d['db']
    else:
        x, sr = read(q[0], float(q[3])); f0, cl, db = track(x, sr, float(q[1]), float(q[2]), hop=H, win=0.03 if float(q[1]) >= 150 else 0.045)
        if c: np.savez(c, f0=f0, cl=cl, db=db)
    top = np.percentile(db, 95); p = 69 + 12 * np.log2(np.maximum(f0, 1) / 440); ok = (cl > 0.45) & (db > top - 35); n = len(p); rows = []; joins = 0
    # an octave wrong for a few steps, where the pitch is moving: put back beside its neighbours
    for i in range(1, n):
        for o in (12, -12, 24, 19.02, -19.02):
            if ok[i] and ok[i - 1] and abs(p[i] - p[i - 1]) > 6 and abs(p[i] + o - p[i - 1]) < 1.5: p[i] += o; break
    N = [tuple(map(float, l.split(',')[:3])) for l in open(q[4]).read().split()[1:]]                        # onset, end, key
    tune = np.median([np.median(p[int((o + 0.05) / H):int((e - 0.03) / H)]) - k for o, e, k in N if e - o > 0.2]); out = []; shift = int(0.015 / H)
    for m, ((o0, e0, x), (o1, e1, y)) in enumerate(zip(N, N[1:])):
        k = y - x
        if abs(k) < least or abs(k) > 14 or o1 - e0 > 0.03 or e0 - o0 < 0.1 or e1 - o1 < 0.12: continue
        a, b = int((max(o0 + 0.5 * (e0 - o0) if e0 - o0 < 0.6 else o1 - 0.3, 0)) / H) - shift, int(min(o1 + 0.3, e1 - 0.02) / H) - shift; t = np.arange(max(a, 0), min(b, n - 1)); g = (p[t] - tune - x) / k; good = ok[t]
        if len(t) < 20 or good.mean() < 0.75: continue
        near = 0.35 / abs(k); g = np.where(good, g, np.nan); at = int(o1 / H) - shift - t[0]       # (near: within the vibrato of a held note)
        home = np.nonzero(np.abs(g) < near)[0]; home = home[home < at + 24]; s = home[-1] + 1 if len(home) else None
        if s is None: continue
        land = np.nonzero(np.abs(g[s:] - 1) < near)[0]
        if not len(land): continue
        e = s + land[0]; joins += 1; w = np.concatenate([[0.0], g[s:e], [1.0]]); w = np.interp(np.arange(len(w)), np.nonzero(np.isfinite(w))[0], w[np.isfinite(w)])
        if e - s < 7 or w.min() < -0.35 or w.max() > 1.4: out.append((k, 0) + (np.nan,) * 8); continue
        st = np.array([w[min(i + 2, len(w) - 1)] - w[i] for i in range(len(w))]); j = int(np.argmax(st)); lo, hi = w[j], w[min(j + 2, len(w) - 1)]
        v = db[t]; before = np.median(v[max(0, s - 12):max(1, s - 2)]); lev = v[s:e + 1].min() - before; aft = np.median(v[min(e + 4, len(v) - 1):e + 16]) - before if e + 5 < len(v) else np.nan
        kind = 1 if hi - lo < 0.3 else 2 if hi > 0.82 else 3 if lo < 0.18 else 4       # ONE, OLD, NEW, both
        out.append((k, kind, 1000 * H * (e - s), 1000 * H * j, 1000 * H * (len(w) - 1 - j), 100 * lo, 100 * hi, lev, aft, 1000 * H * (s + (j if kind != 1 else e - s) - at)))
        if os.environ.get('SHOW'): rows.append('%-10s %6.2f s %+3d %s %3.0f ms | %s | %s' % (os.path.basename(q[0])[:-4], t[s] * H, k, ' one old new both'.split(' ')[kind], 1000 * H * (e - s), ' '.join('%.0f' % (100 * z) for z in g[max(0, s - 2):e + 3][::2]), ' '.join('%.0f' % (z - before) for z in v[max(0, s - 2):e + 3][::2])))
    return out, rows, len(p) * H
if __name__ == '__main__':
    with Pool(4) as pool: G = pool.map(one, sys.argv[1:])
    for g in G: print('\n'.join(g[1]), end='\n' if g[1] else '')
    R = [r for g in G for r in g[0]]; S = [r for r in R if r[1]]; print('%d joins of %.1f semitones and more in %.0f s, %d of them slid (%.0f %%)' % (len(R), least, sum(g[2] for g in G), len(S), 100 * len(S) / max(1, len(R))))
    A = np.array(S, float).reshape(-1, 10)
    for kd, nm in ((1, 'ONE finger all the way'), (2, 'OLD finger slides, the next one falls'), (3, 'NEW finger falls short and slides in'), (4, 'both slide, a leap between')):
        B = A[A[:, 1] == kd]
        if not len(B): continue
        print('%s: %d (%.0f %%), %d up' % (nm, len(B), 100 * len(B) / len(A), (B[:, 0] > 0).sum()))
        for t, j in (('takes (ms)', 2), ('before the leap (ms)', 3), ('after the leap (ms)', 4), ('leap from (%)', 5), ('leap to (%)', 6), ('lowest level on the way (dB)', 7), ('new note, louder by (dB)', 8), ('leap (or arrival) after the note begins (ms)', 9)): print('    %-46s %s' % (t, ' '.join('%5.0f' % z for z in np.nanpercentile(B[:, j], [10, 25, 50, 75, 90]))))
