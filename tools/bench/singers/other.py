# A second opinion on tell.py: figures nobody chose the engine's constants by. How twenty narrow bands of a held note move (slowly, with the
# vibrato, quickly, and with one another), whatever color they have. Half a second at a time; a forest of trees tells ours from the recorded.
# python3 other.py [parameter=value ...]     KEPT=1, MATCH, BANK as in tell.py
import os, sys, numpy as np
from multiprocessing import Pool
from sklearn.ensemble import ExtraTreesClassifier
import tell, song      # (song looks among the tools of the strings, where there is a tell.py too)
HZ = np.geomspace(150, 7000, 21); RATE = 48000; WHAT = 'slow', 'with the vibrato', 'quick', 'quicker', 'with the next', 'with the fourth'
def rows(x, notes):
    W, H = 1536, 480; out = []; f = np.fft.rfftfreq(W, 1 / RATE)
    for n in notes:
        a, b = int((n['on'] + .1) * RATE), int((n['off'] - .05) * RATE)
        for t in range(a, b - RATE // 2, RATE // 2):
            i = np.arange(t, t + RATE // 2 - W, H)[:, None] + np.arange(W)
            if i[-1, -1] >= len(x): break
            S = np.abs(np.fft.rfft(x[i] * np.hanning(W), axis=1)) ** 2; L = 10 * np.log10(np.array([S[:, (f >= u) & (f < v)].sum(1) for u, v in zip(HZ, HZ[1:])]) + 1e-7 * S.sum(1).mean()); L = L - L.mean(1, keepdims=True)
            F = np.abs(np.fft.rfft(L * np.hanning(L.shape[1]), 128, axis=1)) ** 2; g = np.fft.rfftfreq(128, H / RATE); m = [np.log(F[:, (g >= u) & (g < v)].mean(1) + 1e-3) for u, v in ((.5, 3.5), (3.5, 8.5), (8.5, 20), (20, 50))]
            C = np.corrcoef(L + 1e-6 * np.random.default_rng(0).standard_normal(L.shape)); out.append(np.concatenate(m + [np.diag(C, 1), np.diag(C, 4)]))
    return out
def room(x, who):
    """A small room around ours (ROOM: how far under the voice, dB; ROOMS: how long, seconds): the singers were recorded in one."""
    if 'ROOM' not in os.environ: return x
    n = int(.4 * RATE); g = np.random.default_rng(who); t = np.arange(n) / RATE; h = g.standard_normal(n) * 10 ** (-3 * t / float(os.environ.get('ROOMS', .25))) * (t > .002); h *= 10 ** (-float(os.environ['ROOM']) / 20) / np.sqrt((h ** 2).sum()); h[0] = 1; N = len(x) + n
    return np.fft.irfft(np.fft.rfft(x, N) * np.fft.rfft(h, N), N)[:len(x)]
def level(x, s): return np.sqrt(np.mean(np.concatenate([x[int(n['on'] * RATE):int(n['off'] * RATE)] for n in s['notes']]) ** 2))
def one(a):
    k, s, values, who = a; me = tell.STAMP, os.path.getmtime(__file__)
    def recorded(): h = song.heard(s, k); return rows(h / level(h, s), s['notes'])
    def ours(v):
        fl = tell.rec((k, s))[1]; x = room(song.sung(tell.MATCH, tell.BANK, s, v, who), who); x = x / level(x, s); n = len(x); R = np.fft.rfft(np.random.default_rng(1).standard_normal(n))
        return rows(x + np.fft.irfft(R * np.interp(np.linspace(0, 1, len(R)), np.linspace(0, 1, len(fl)), fl) / np.sqrt((np.hanning(2048) ** 2).sum()), n), s['notes'])
    env = sorted((a, b) for a, b in os.environ.items() if (a[0] == 'k' and a[1:2].isupper()) or a[:4] == 'ROOM')
    return s['who'], [tell.cached(('other', k, me), recorded)] + [tell.cached(('other', k, sorted(v.items()), who, env, me, os.path.getmtime(tell.MATCH)), lambda: ours(v)) for v in values]
def told(A, wa, B, wb):
    """Judged on singers not met: a fifth of them at a time."""
    ok = [[], []]; by = []; W = sorted(set(wa)); one = len(set(wb)) == 1
    for i in range(min(5, len(W))):
        out = W[i::5]; ta = np.isin(wa, out); tb = np.arange(len(B)) % 5 == i if one else np.isin(wb, out)
        X, Y = A[~ta], B[~tb]; n = min(len(X), len(Y)); g = np.random.default_rng(i); X, Y = (Z[g.permutation(len(Z))[:n]] for Z in (X, Y))       # (as many of the one as of the other, or a singer with few notes is a rare case and passes)
        t = ExtraTreesClassifier(300, min_samples_leaf=2, random_state=0, n_jobs=1).fit(np.r_[X, Y], np.r_[np.zeros(n), np.ones(n)]); ok[0].append((t.predict(A[ta]) == 0).mean()); ok[1].append((t.predict(B[tb]) == 1).mean()); by.append(t.feature_importances_)
    return 50 * (np.mean(ok[0]) + np.mean(ok[1])), np.mean(by, 0)
def leads(i): return ', '.join('%s %d Hz' % (WHAT[j // 20 if j < 99 else 5], HZ[j % 20 if j < 80 else (j - 80) if j < 99 else j - 99]) for j in np.argsort(-i)[:9])
if __name__ == '__main__':
    S = tell.chosen(os.environ.get('KEPT') == '1'); S = {k: s for k, s in S.items() if tell.rec((k, s)) is not None}; S = dict(list(S.items())[::2]); V = [dict((q.split('=')[0], float(q.split('=')[1])) for q in a.split(',')) for a in sys.argv[1:]]
    with Pool(4) as p:
        R = p.map(one, [(k, s, V, i % 7) for i, (k, s) in enumerate(S.items())], chunksize=2); jobs = []; names = []
        for c, nm in (('m', 'men'), ('f', 'women')):
            get = lambda j: (np.array([r for w, q in R if w[0] == c for r in q[j]]), np.array([w for w, q in R if w[0] == c for r in q[j]])); A, wa = get(0)
            for w in sorted(set(wa)):
                if (wa == w).sum() > 40: jobs.append((A[wa != w], wa[wa != w], A[wa == w], wa[wa == w])); names.append((nm, 'one recorded singer'))
            for j, v in enumerate(V): jobs.append((A, wa, *get(j + 1))); names.append((nm, str(v)))
        P = p.starmap(told, jobs, chunksize=1)
        for n in dict.fromkeys(names):
            print(*n, '%.0f %%' % np.median([x[0] for x, m in zip(P, names) if m == n]), end='  ')
            print(leads(np.mean([x[1] for x, m in zip(P, names) if m == n], 0)) if '{' in n[1] else '')
