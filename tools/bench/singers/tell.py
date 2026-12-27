# Can a program tell the plugin's singer from recorded ones? The same notes, the same figures (figures.py), and a line drawn through them
# that parts the two as well as it can, tried on a singer and vowels it has not met. 50 % right is a guess. The yardstick is how often the same
# test tells one recorded singer from the others: python3 tell.py yard     Ours: python3 tell.py ours [parameter=value ...]
# KEPT=1 judges on the singers and the exercise that nothing is chosen on. SHOW=1 prints every figure. MATCH, BANK: the program (match.cpp) and the bank.
import os, sys, json, hashlib, pickle, warnings, numpy as np
from multiprocessing import Pool
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE]; warnings.simplefilter('ignore')
import song, figures
ROOT = os.path.join(HERE, '..', '..', '..'); MATCH = os.environ.get('MATCH', ROOT + '/build/match'); BANK = os.environ.get('BANK', ROOT + '/Presets/Factory.jbank'); CACHE = os.environ.get('CACHE', '/home/user/work/cache')
KEPT = ('f4', 'f9', 'm7', 'm11'); KINDS = ('held', 'joins', 'edges'); COLOR = ('middle against low (dB)', 'high against low (dB)', 'top against low (dB)')
def chosen(kept=False):
    S = song.songs(); out = {}
    for k, s in S.items():
        if s['technique'] not in song.KINDS or not s['fits'] or s['music'] != 'Arpeggio' or s['vowel'] not in song.VOWEL or not os.path.exists(song.REF + '/wav/' + k + '.wav'): continue
        if ((s['who'] in KEPT) or '_f_' in k) == kept: out[k] = s
    return out
def cached(key, make):
    f = CACHE + '/' + hashlib.md5(repr(key).encode()).hexdigest() + '.pkl'
    if os.path.exists(f): return pickle.load(open(f, 'rb'))
    v = make(); pickle.dump(v, open(f + str(os.getpid()), 'wb')); os.replace(f + str(os.getpid()), f); return v
STAMP = os.path.getmtime(HERE + '/figures.py'), os.path.getmtime(HERE + '/song.py')
def floor(x):
    """The noise of a recording: its spectrum in the quietest tenth of a second or so."""
    W = 2048; S = np.abs(np.fft.rfft(np.lib.stride_tricks.sliding_window_view(x, W)[::W // 2] * np.hanning(W), axis=1)) ** 2; e = S.sum(1); return S[e <= np.percentile(e[e > 0], 6)].mean(0) ** .5
def rec(a):
    k, s = a
    def make():
        x = song.heard(s, k); m = max(n['off'] for n in s['notes'])
        if len(x) < m * 48000: return None
        lv = np.sqrt(np.mean(np.concatenate([x[int(n['on'] * 48000):int(n['off'] * 48000)] for n in s['notes']]) ** 2)); x = x / lv; return figures.all_of(x[:int((m + 1) * 48000)], s['notes']), floor(x)
    return cached(('rec', k, STAMP), make)
def our(a):
    k, s, values, who = a
    def make():
        x = song.sung(MATCH, BANK, s, values, who); N = np.concatenate([x[int(n['on'] * 48000):int(n['off'] * 48000)] for n in s['notes']]); x = x / np.sqrt(np.mean(N ** 2)); fl = rec((k, s))[1]
        g = np.random.default_rng(1); n = len(x); R = np.fft.rfft(g.standard_normal(n)); sh = np.interp(np.linspace(0, 1, len(R)), np.linspace(0, 1, len(fl)), fl) / np.sqrt((np.hanning(2048) ** 2).sum()); return figures.all_of(x + np.fft.irfft(R * sh, n), [dict(m, hz=440 * 2 ** ((m['key'] - 69) / 12)) for m in s['notes']])      # (what the recording hides under its noise is hidden here too)
    return cached(('our', k, sorted(values.items()), who, sorted((a, b) for a, b in os.environ.items() if a[0] == 'k' and a[1:2].isupper()), STAMP, os.path.getmtime(MATCH)), make)
def fit(X, y, c=0.3):
    w = np.zeros(X.shape[1] + 1); Z = np.hstack([X, np.ones((len(X), 1))]); v = np.where(y == 1, .5 / (y == 1).mean(), .5 / (y == 0).mean())
    for _ in range(25):
        q = 1 / (1 + np.exp(-np.clip(Z @ w, -30, 30))); R = np.eye(len(w)) * c * len(X) / 20; R[-1, -1] = 0; w -= np.linalg.solve((Z * (v * q * (1 - q))[:, None]).T @ Z + R + 1e-9 * np.eye(len(w)), Z.T @ (v * (q - y)) + R @ w)
    return w
def table(rows, keys): return np.array([[r.get(k, np.nan) for k in keys] for r in rows], float)
def test(A, B, color=False):
    """A: recorded, B: the other one; lists of (singer, vowel, row). How often right on a singer and a vowel not met; and what gives B away."""
    keys = list(dict.fromkeys(k for q in A + B for k in q[2])); keys = [k for k in keys if color or k not in COLOR]; X = table([q[2] for q in A + B], keys); y = np.array([0] * len(A) + [1] * len(B)); who = np.array([q[0] for q in A + B]); vo = np.array([q[1] for q in A + B])
    m = np.nanmedian(X, 0); X = np.where(np.isfinite(X), X, m); s = np.percentile(X, 84, 0) - np.percentile(X, 16, 0) + 1e-6; X = np.clip((X - m) / s * 2, -4, 4); X = np.hstack([X, np.abs(X) - 1]); ok = [[], []]
    one = len(set(who[y == 1])) == 1
    for w in sorted(set(who[y == 0])):
        for v in sorted(set(vo)):
            te = (vo == v) & ((who == w) | ((y == 1) & one)); tr = (vo != v) & (who != w)
            if (te & (y == 0)).sum() < 2 or (te & (y == 1)).sum() < 2: continue
            W = fit(X[tr], y[tr]); q = (X[te] @ W[:-1] + W[-1] > 0) == y[te]
            for l in (0, 1): ok[l].append(q[y[te] == l].mean())
    W = fit(X, y)[:-1]; K = keys + ['spread of ' + k for k in keys]; return 50 * (np.mean(ok[0]) + np.mean(ok[1])), [(K[j], W[j]) for j in np.argsort(-np.abs(W))[:8]]
def rows_of(S, got, kind): return [(s['who'], s['vowel'], r) for (k, s), g in zip(S.items(), got) for r in g[kind] if r]
def sex(q, c): return [r for r in q if r[0][0] == c]
if __name__ == '__main__':
    kept = os.environ.get('KEPT') == '1'; S = chosen(kept); values = {a.split('=')[0]: float(a.split('=')[1]) for a in sys.argv[2:]}
    with Pool(4) as pool:
        G = dict(zip(S, pool.map(rec, S.items(), chunksize=4))); good = lambda g: g is not None and sum(q is not None for q in g[0]['held']) >= 0.7 * max(1, len(g[0]['held'])); n = len(S); S = {k: s for k, s in S.items() if good(G[k])}; R = [G[k][0] for k in S]; print('%d of %d recordings fit what is written down of them, %d singers' % (len(S), n, len(set(s['who'] for s in S.values()))))
        O = pool.map(our, [(k, s, values, i % 7) for i, (k, s) in enumerate(S.items())], chunksize=4) if sys.argv[1] == 'ours' else None
        for kind in KINDS:
            r = rows_of(S, R, kind); o = rows_of(S, O, kind) if O else None
            for c, name in (('m', 'men  '), ('f', 'women')):
                a = sex(r, c)
                if O is None:
                    W = sorted(set(q[0] for q in a)); g = pool.starmap(test, [([q for q in a if q[0] != w], [q for q in a if q[0] == w]) for w in W]); print(kind, name, 'one recorded singer against the others: middle %.0f %%  (' % np.median([v[0] for v in g]) + ' '.join('%s %.0f' % (w, v[0]) for w, v in zip(W, g)) + ')')
                else:
                    b = sex(o, c); p, why = test(a, b); pc, _ = test(a, b, True); print(kind, name, 'told apart %.0f %% (with the color of the voice %.0f), %d notes: ' % (p, pc, len(b)) + ', '.join('%s %+.1f' % v for v in why))
                    if os.environ.get('SHOW'):
                        for k in dict.fromkeys(k for q in a for k in q[2]):
                            u, v = (np.nanpercentile([q[2].get(k, np.nan) for q in z], [15, 50, 85]) for z in (a, b)); print('    %-58s recorded %7.1f %7.1f %7.1f | ours %7.1f %7.1f %7.1f' % (k, *u, *v))
