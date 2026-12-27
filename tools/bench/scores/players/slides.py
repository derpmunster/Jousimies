# The slides of a player: every way from one held pitch to another that is heard as a way. Needs only the track of hear.py,
# so recorded players and ours are measured alike.
#   python3 -I slides.py track.npz ...      (SHOW=1: every slide with its course; LEAST=2.5: the smallest leap in semitones)
# A join: a pitch that is held for a tenth of a second (within its vibrato), and at most .45 s later another one, with a
# clear pitch all the way. Of its way the longest unbroken stretch between 12 and 88 % is taken; under 50 ms it is a finger
# that falls (the ear of hear.py is 64 ms long), from there on a slide.
import sys, os, numpy as np
least = float(os.environ.get('LEAST', 2.5)); show = os.environ.get('SHOW'); joins = 0; rows = []; seconds = 0
for fn in sys.argv[1:]:
    d = np.load(fn); f0, cl, db = d['f0'], d['cl'], d['db']; top = np.percentile(db, 95); seconds += len(f0) * 0.01
    p = 69 + 12 * np.log2(np.maximum(f0, 1) / 440); ok = (cl > 0.5) & (db > top - 35)
    held = np.zeros(len(p), bool); mid = np.zeros(len(p))                # held: ten steps that stay within 0.7 of a semitone of their middle
    for i in range(len(p) - 10):
        if ok[i:i + 10].all():
            m = np.median(p[i:i + 10])
            if np.abs(p[i:i + 10] - m).max() < 0.7: held[i:i + 10] = True
    seg = []; i = 0                                                      # the held pitches, one after another
    while i < len(p):
        if not held[i]: i += 1; continue
        j = i + 1; m = p[i]
        while j < len(p) and held[j] and abs(p[j] - np.median(p[max(i, j - 12):j])) < 0.8: j += 1
        if j - i >= 10: seg.append((i, j, np.median(p[i:j][-15:]), np.median(p[i:j][:15])))
        i = j
    for (a, b, x, _), (c, e, _, y) in zip(seg, seg[1:]):
        k = y - x
        if abs(k) < least or abs(k) > 14 or c - b > 45: continue
        u = np.arange(max(a, b - 25), min(e, c + 25)); g = (p[u] - x) / k
        if (~ok[u]).sum() > 0.25 * len(u): continue
        joins += 1; inn = (g > 0.12) & (g < 0.88) & ok[u]; best = (0, 0); s = None
        for i in range(len(g) + 1):
            if i < len(g) and inn[i]: s = i if s is None else s
            elif s is not None: best = max(best, (i - s, s)); s = None
        L, s = best; w = g[s:s + L]
        if L < 5 or L > 40 or (np.diff(w) < -0.15).any() or w[-1] - w[0] < 0.3: continue
        v = db[u]; lift = np.concatenate([[0], np.diff(w)]) * abs(k)      # semitones a step
        before = v[max(0, s - 6):s].max() if s else np.nan; after = v[s + L:s + L + 8].max() if s + L < len(v) else np.nan
        rows.append((k, L * 10, w.mean() * 100, (np.abs(w - 0.5) < 0.25).sum() * 10, 100 * lift.max(), v[s:s + L].min() - before, after - before, 100 * w[0], 100 * w[-1], (e - c) * 0.01))
        if show: print('%-18s %7.2f s %+5.1f: %3d ms | %s | %s' % (os.path.basename(fn)[:-4], u[s] * 0.01, k, L * 10, ' '.join('%.0f' % (100 * q) for q in g[max(0, s - 2):s + L + 2]), ' '.join('%.0f' % q for q in v[max(0, s - 2):s + L + 2] - before)))
A = np.array(rows).reshape(-1, 10)
print('%d joins of %.1f semitones and more in %.0f s, %d of them slid (%.0f %%)' % (joins, least, seconds, len(A), 100 * len(A) / max(1, joins)))
if len(A):
    for nm, j in (('interval', 0), ('length (ms)', 1), ('where it is on average (%)', 2), ('in the middle half (ms)', 3), ('fastest (cents in 10 ms)', 4), ('lowest level on the way (dB)', 5), ('the new note, louder by (dB)', 6), ('heard from (%)', 7), ('heard to (%)', 8), ('new note lasts (s)', 9)):
        print('  %-30s %s' % (nm, ' '.join('%6.1f' % q for q in np.nanpercentile(A[:, j], [10, 25, 50, 75, 90]))))
