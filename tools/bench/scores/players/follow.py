# Where a player's notes start and end: the notes of the score against the pitch and level of the player's own track.
# python3 -I follow.py track.npz part.mid beat0 beat1 t0 t1 out.json [beats.json [seconds]]
# (track.npz: hear.py; t0, t1: seconds at which beat0 and beat1 are played, roughly; beats.json: beats.py, for a second and a third
# pass, in which a start may lie so many seconds from the time of its beat)
import sys, os, json, numpy as np
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')); import midi
npz, mid, b0, b1, t0, t1, out = sys.argv[1], sys.argv[2], float(sys.argv[3]), float(sys.argv[4]), float(sys.argv[5]), float(sys.argv[6]), sys.argv[7]
tmap = json.load(open(sys.argv[8])) if len(sys.argv) > 8 else None
d = np.load(npz); f0, cl, db = d['f0'], d['cl'], d['db']
tr, te, si = midi.read(mid); tr = [t for t in tr if t[1]]
raw = sorted([n for n in tr[0][1] if b0 - 1e-6 <= n[0] < b1 - 1e-6])
ev = []                                                    # notes that start together are one stroke
for n in raw:
    if ev and abs(ev[-1]['at'] - n[0]) < 1e-4: ev[-1]['keys'].append(n[2]); ev[-1]['len'] = max(ev[-1]['len'], n[1])
    else: ev.append(dict(at=n[0], len=n[1], keys=[n[2]]))
N = len(ev); T = len(f0); hop = 0.01
loud = np.percentile(db, 97); sounding = db > loud - 30
pitch = np.where((f0 > 0) & (cl > 0.45), 69 + 12 * np.log2(np.maximum(f0, 1) / 440), -100.0)
sm = np.convolve(db, np.ones(3) / 3, 'same')
rise = np.zeros(T); rise[2:-4] = np.clip(sm[6:] - sm[:-6], 0, 12)[: T - 6] / 12.0
spb = (t1 - t0) / (b1 - b0)
def score_frames(keys):
    s = np.full(T, -0.6)
    for k in keys:
        for o in (0, 12, -12):                             # (an octave slip of the tracker is the same note)
            s = np.maximum(s, np.where(np.abs(pitch - k - o) < 0.8, 1.0 if o == 0 else 0.6, -0.6))
    s = np.where(sounding, s, -0.15)                       # (silence is neither)
    return s
cum = [np.concatenate([[0], np.cumsum(score_frames(e['keys']))]) for e in ev]
restc = np.concatenate([[0], np.cumsum(np.where(sounding, -0.5, 0.3))])
W = int((float(sys.argv[9]) if len(sys.argv) > 9 else 0.3 if tmap else 0.9) / hop)                                        # how far from the even tempo a start may be
best = []; back = []
when = (lambda b: float(np.interp(b - b0, tmap['beat'], tmap['time']))) if tmap else (lambda b: t0 + (b - b0) * spb)
exp = [int(round(when(e['at']) / hop)) for e in ev]
least = [max(4, int(0.4 * (when(e['at'] + e['len']) - when(e['at'])) / hop)) for e in ev]
def seg(i, a, b):                                         # note i sounds from frame a, the next starts at b: its written length, then rest
    L = int(round(ev[i]['len'] * spb / hop)); gap = (ev[i + 1]['at'] - ev[i]['at'] - ev[i]['len']) if i + 1 < N else 1.0
    if gap < 1e-3: return cum[i][b] - cum[i][a]
    e = np.minimum(b, a + np.maximum(L, 3))                # (a rest follows: the note may end anywhere before it; here at its written length or the next start)
    return cum[i][e] - cum[i][a] + restc[b] - restc[e]
prev = None
for i in range(N):
    cand = np.arange(max(1, exp[i] - W), min(T - 2, exp[i] + W))
    pri = -(60.0 if len(sys.argv) > 9 else 20.0 if tmap else 2.0) * ((cand - exp[i]) * hop) ** 2 + 3.0 * rise[cand]
    if i == 0: val = pri + restc[cand]; bk = np.zeros(len(cand), int)
    else:
        pc, pv = prev; val = np.full(len(cand), -1e9); bk = np.zeros(len(cand), int)
        for j, c in enumerate(cand):
            ok = pc <= c - least[i - 1]
            if not ok.any(): continue
            v = pv[ok] + seg(i - 1, pc[ok], c); k = int(np.argmax(v)); val[j] = v[k] + pri[j]; bk[j] = np.nonzero(ok)[0][k]
    best.append((cand, val)); back.append(bk); prev = (cand, val)
cand, val = best[-1]; val = val + np.array([seg(N - 1, c, min(T - 1, c + int(round((ev[-1]['len'] + 1) * spb / hop)))) for c in cand])
j = int(np.argmax(val)); on = [0] * N
for i in range(N - 1, -1, -1): on[i] = int(best[i][0][j]); j = int(back[i][j])
res = []
for i, e in enumerate(ev):
    a = on[i]; b = on[i + 1] if i + 1 < N else min(T - 1, a + int(round((e['len'] + 1.0) * spb / hop)))
    # the start, to the frame: where the level begins to rise (for a note after silence or the same pitch) 
    pk = float(sm[a:b].max()); end = b
    tied = (i + 1 < N) and (ev[i + 1]['at'] - e['at'] - e['len'] < 1e-3)
    p = a + int(np.argmax(sm[a:b])); below = np.nonzero(sm[p:b] < pk - 12)[0]
    if len(below): end = p + int(below[0])
    res.append(dict(at=e['at'] - b0, len=e['len'], keys=e['keys'], on=round(a * hop + 0.032, 3), off=round(end * hop + 0.032, 3), peak=round(pk - loud, 1),
                    mean=round(float(10 * np.log10(np.mean(10 ** (db[a:end] / 10)))) - loud, 1), fits=round(float(np.mean(np.abs(pitch[a:end] - e['keys'][0]) < 0.8)), 2)))
json.dump(dict(notes=res, loud=float(loud), spb=spb), open(out, 'w'))
dev = np.array([r['on'] - 0.032 - when(r['at'] + b0) for r in res])
print(mid.split('/')[-1], N, 'strokes, pitch fits', round(float(np.mean([r['fits'] for r in res])), 2), 'starts against an even tempo: sd %.0f ms, widest %.0f ms' % (1000 * dev.std(), 1000 * np.abs(dev - dev.mean()).max()))
