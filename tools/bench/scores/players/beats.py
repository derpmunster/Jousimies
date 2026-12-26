# The time of every beat of the bars, from the starts that are sure (all players).
# python3 -I beats.py out.json:<beats> a.json b.json ...   (the files of follow.py)
import sys, json, numpy as np
pts = {}
for f in sys.argv[2:]:
    n = json.load(open(f))['notes']
    for i, x in enumerate(n):
        if x['fits'] >= 0.8 and (i == 0 or n[i - 1]['keys'] != x['keys']): pts.setdefault(round(x['at'] * 4) / 4, []).append(x['on'] - 0.032)
b = sorted(pts); t = np.array([np.median(pts[k]) for k in b]); b = np.array(b)
for _ in range(4):
    sl = np.gradient(t, b); keep = (sl > 0.5) & (sl < 2.0); keep[0] = keep[-1] = True; b, t = b[keep], t[keep]
spb = np.polyfit(b, t, 1)[0]; total = float(sys.argv[1].split(':')[1]); out = sys.argv[1].split(':')[0]
grid = np.arange(0, total + 0.26, 0.25); tg = np.interp(grid, b, t); tg = np.where(grid > b.max(), t[-1] + (grid - b.max()) * spb, tg); tg = np.where(grid < b.min(), t[0] - (b.min() - grid) * spb, tg)
json.dump(dict(beat=grid.tolist(), time=tg.tolist()), open(out, 'w'))
bars = np.arange(0, grid.max(), 3); tb = np.interp(bars, grid, tg)
print('bars last', ' '.join('%.2f' % x for x in np.diff(tb)), 's; quarter =', ' '.join('%.0f' % (180 / x) for x in np.diff(tb)))
