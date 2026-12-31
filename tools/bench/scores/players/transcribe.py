# The notes of a player's own track without a score: python3 -I transcribe.py track.npz out.json <lowest key> <highest key>
# (as follow.py gives them. For slow music: a change of pitch under 90 ms is an ornament and belongs to the note after it, and the same note bowed again is found by its dip.)
import sys, json, numpy as np
d = np.load(sys.argv[1]); f0, cl, db = d['f0'], d['cl'], d['db']; lo, hi = int(sys.argv[3]), int(sys.argv[4]); hop = 0.01; loud = np.percentile(db, 97)
p = np.where((f0 > 0) & (cl > 0.5) & (db > loud - 38), 69 + 12 * np.log2(np.maximum(f0, 1) / 440), np.nan)
m = np.full(len(p), -1); k = -1; free = 0
for i, v in enumerate(p):
    if np.isnan(v): free += 1; m[i] = k if free < 6 else -1; k = k if free < 6 else -1; continue
    free = 0
    if k >= 0 and min(abs(v - k), abs(v - k - 12), abs(v - k + 12)) < 0.62: m[i] = k; continue       # (vibrato, or the tracker an octave off)
    k = int(round(v)); m[i] = k
runs = []; s = 0
for i in range(1, len(m) + 1):
    if i == len(m) or m[i] != m[s]: runs.append([s, i, int(m[s])]); s = i
out = []
for a, b, k in runs:
    if k < 0: out.append([a, b, k]); continue
    if b - a < 9: 
        if out and out[-1][2] >= 0: out[-1][1] = b
        continue
    q = np.nanmedian(p[a:b]); k = int(round(q))
    if out and out[-1][2] in (k, k + 12, k - 12) and a - out[-1][1] < 3: out[-1][1] = b
    else: out.append([a, b, k])
sm = np.convolve(db, np.ones(3) / 3, 'same'); notes = []
for a, b, k in out:
    if k < lo or k > hi or b - a < 9: continue
    cuts = [a]; i = a + 25                                   # the same note again: a dip of 6 dB under both sides
    while i < b - 25:
        if sm[i] == sm[i - 8:i + 9].min() and sm[i] < min(sm[i - 25:i].max(), sm[i:i + 25].max()) - 9: cuts.append(i); i += 25
        i += 1
    for x, y in zip(cuts, cuts[1:] + [b]):
        q = p[x:y]; near = np.abs(q - k); mean = 10 * np.log10(np.mean(10 ** (db[x:y] / 10)))
        notes.append(dict(at=round(x * hop, 3), len=round((y - x) * hop, 3), keys=[k], on=round(x * hop + 0.032, 3), off=round(y * hop + 0.032, 3), peak=round(float(sm[x:y].max() - loud), 1), mean=round(float(mean - loud), 1), fits=round(float(np.mean(near < 0.8)), 2)))
json.dump(dict(notes=notes, loud=float(loud), spb=1.0), open(sys.argv[2], 'w')); print(len(notes), 'notes;', sum(n['fits'] > 0.7 and n['len'] > 0.6 for n in notes), 'long and sure;', ' '.join('%d/%.1f' % (n['keys'][0], n['len']) for n in notes[:30]))
