# Can a machine tell the plugin from the recorded players? For every held note the figures of fingerprint.py; a line is drawn
# through them that parts the plugin's notes from the players' as well as it can, on all players and pieces but one, and is tried on that player in that piece.
# 50 % right is a guess: nothing is left that tells them apart (in these figures). It also says which figures give the plugin away.
# python3 -I tell.py <match program> <bank> "<sound>" <part.json,track.npz,recording.wav,seconds,parameter=value,...> ...
import os, sys, warnings, numpy as np
from multiprocessing import Pool
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from matching import *; from fingerprint import notes, strokes; warnings.simplefilter('ignore')
def one(a):
    program, bank, sound, s = a; q = s.split(','); p = Part(program, bank, sound, q[0], q[1], q[2], float(q[3])); v = {k.split('=')[0]: float(k.split('=')[1]) for k in q[4:]}
    for i, n in enumerate(p.notes): n['touched'] = i > 0 and n['on'] - p.notes[i - 1]['off'] < 0.05
    x = p.matched(v); f0, cl, db = track(x.astype(np.float64), RATE, p.lo, p.hi); kind = os.environ.get('KIND', 'held')      # (held, short or joins)
    look = notes if kind == 'held' else lambda *a: strokes(*a, joins=kind == 'joins')
    return (os.path.basename(q[0])[:-5], os.path.basename(os.path.dirname(q[0]))), look(p.rec, p.notes, p.f0, p.cl), look(x.astype(np.float64), p.notes, f0, cl)
def fit(X, y, c=0.3):
    w = np.zeros(X.shape[1] + 1); Z = np.hstack([X, np.ones((len(X), 1))])
    for _ in range(60):
        q = 1 / (1 + np.exp(-np.clip(Z @ w, -30, 30))); R = np.eye(len(w)) * c * len(X) / 20; R[-1, -1] = 0; w -= np.linalg.solve((Z * (q * (1 - q))[:, None]).T @ Z + R + 1e-9 * np.eye(len(w)), Z.T @ (q - y) + R @ w)
    return w
if __name__ == '__main__':
    with Pool(4) as pool: got = pool.map(one, [(*sys.argv[1:4], s) for s in sys.argv[4:]])
    keys = [k for k in dict.fromkeys(k for g in got for r in g[1] + g[2] for k in r) if not k.startswith('start') and not k.startswith('between')] if os.environ.get('NOTES') != '1' else list(dict.fromkeys(k for g in got for r in g[1] + g[2] for k in r))
    X, y, who = [], [], []
    for i, (nm, a, b) in enumerate(got):
        for lab, rows in ((0, a), (1, b)):
            for r in rows: X.append([r.get(k, np.nan) for k in keys]); y.append(lab); who.append(i)
    X, y, who = np.array(X, float), np.array(y), np.array(who); m = np.nanmedian(X, 0); X = np.where(np.isfinite(X), X, m); s = np.percentile(X, 84, 0) - np.percentile(X, 16, 0) + 1e-6; X = np.clip((X - m) / s * 2, -4, 4); keys = keys + ['spread of ' + k for k in keys]; X = np.hstack([X, np.minimum(np.abs(X), 4) - 1.0])      # (how far from the usual, either way: notes that are all alike give a machine away too)

    pieces = list(dict.fromkeys(g[0][1] for g in got)); by = {}
    for i in range(len(got)):
        (nm, piece) = got[i][0]; near = [k for k, g in enumerate(got) if g[0][0] == nm or (len(pieces) > 1 and g[0][1] == piece)]; tr = ~np.isin(who, near)      # (neither this player nor this piece has been met)
        if (who == i).sum() < 2 or len(set(y[who == i])) < 2: continue
        w = fit(X[tr], y[tr]); p = X[who == i] @ w[:-1] + w[-1]; by.setdefault(piece, []).append([((p > 0) == y[who == i])[y[who == i] == l].sum() for l in (0, 1)] + [(y[who == i] == l).sum() for l in (0, 1)])
    ok = []
    for piece, v in by.items(): v = np.sum(v, 0); ok.append(50 * (v[0] / v[2] + v[1] / v[3])); print('%-8s told apart: %.0f %% right (%d notes)' % (piece, ok[-1], v[2]))
    if os.environ.get('SHOW'):
        for j, k in enumerate(keys): print('  %-34s' % k, '  '.join('%7.1f / %7.1f' % tuple(np.nanmedian([r.get(k, np.nan) for g in got if g[0][0] == nm for r in g[w]] or [np.nan]) for w in (1, 2)) for nm in dict.fromkeys(g[0][0] for g in got)))
    w = fit(X, y); o = np.argsort(-np.abs(w[:-1])); print('mean %.0f %%; what gives the plugin away (+: more of it than players): ' % np.mean(ok) + ', '.join('%s %+.1f' % (keys[j], w[j]) for j in o[:7]))
