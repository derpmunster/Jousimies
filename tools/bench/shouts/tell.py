"""Can a program tell our shouts from recorded ones? The figures of figures.py, and a line drawn through them that parts the two as well as
it can, tried on a speaker it has not met. 50 % right is a guess. The yardstick: how well the same test parts one recorded speaker from the others.
    python3 -I tools/bench/shouts/tell.py RECORDINGS [name=value ...]        KEPT=1: judged on the speakers nothing is tuned on
RECORDINGS: the folder full_set of VIVAE (zenodo 4066235). The recordings are measured, never copied into the plugin."""
import os, sys, glob, pickle, subprocess, warnings
from multiprocessing import Pool
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE); warnings.simplefilter('ignore')
import figures
SHOUT = os.environ.get('SHOUT', HERE + '/../../../build/shout'); TMP = os.environ.get('TMP_SHOUTS', '/tmp/shouts'); KEPT = ('S05', 'S08', 'S10')
# which recordings are held against which of ours: what they felt, and how much
KINDS = {'shout': (1, ('anger', 'achievement', 'surprise'), (.2, .95)), 'bellow': (2, ('anger', 'pain'), (.8, 2.6)), 'cry': (3, ('fear', 'pain', 'achievement'), (.45, 1.6)), 'gasp': (5, ('surprise', 'fear', 'pain'), (.1, 1.2))}
def measure(p): return dict(figures.figures(figures.load(p)), path=p)
def recorded(folder):
    keep = folder.rstrip('/') + '.' + str(int(os.path.getmtime(HERE + '/figures.py'))) + '.pkl'
    if os.path.exists(keep): return pickle.load(open(keep, 'rb'))
    ps = sorted(p for p in glob.glob(folder + '/S*.wav') if 'pleasure' not in p)
    with Pool(4) as q: r = q.map(measure, ps, 8)
    for d in r: d['who'], d['felt'], d['much'], _ = os.path.basename(d['path'])[:-4].split('_')
    pickle.dump(r, open(keep, 'wb')); return r
def ours(a):
    i, kind, key, vel, held, values = a; out = f'{TMP}/{kind}{i}.wav'
    subprocess.run([SHOUT, out, str(i + 1), f'{key:.2f}', f'{vel:.2f}', f'{held:.2f}', f'kind={kind}'] + [f'{k}={v}' for k, v in values.items()], check=True, stdout=subprocess.DEVNULL)
    return dict(figures.figures(figures.load(out)), who='ours', path=out)
def fit(X, y, c=.5):
    Z = np.c_[X, np.ones(len(X))]; v = np.where(y, .5 / y.mean(), .5 / (1 - y.mean())); w = np.zeros(Z.shape[1])
    for _ in range(30):
        q = 1 / (1 + np.exp(-np.clip(Z @ w, -30, 30))); R = np.eye(len(w)) * c * len(X) / 20; R[-1, -1] = 1e-9
        w -= np.linalg.solve((Z * (v * q * (1 - q))[:, None]).T @ Z + R, Z.T @ (v * (q - y)) + R @ w)
    return w
def test(A, B, keys):
    """How often right, on people not met; and what gives B away."""
    X = np.array([[d[k] for k in keys] for d in A + B], float); y = np.array([0.] * len(A) + [1.] * len(B)); who = np.array([d['who'] for d in A + B]); half = np.arange(len(X)) % 2
    m = np.nanmedian(X, 0); X = np.where(np.isfinite(X), X, m); s = np.percentile(X, 84, 0) - np.percentile(X, 16, 0) + 1e-6; X = np.clip((X - m) / s * 2, -4, 4); X = np.c_[X, np.abs(X) - 1]
    ok = [[], []]
    for w in sorted(set(who[y == 0])):
        for h in (0, 1):
            te = np.where(y == 0, who == w, half == h); tr = np.where(y == 0, who != w, half != h)
            W = fit(X[tr], y[tr]); q = (X[te] @ W[:-1] + W[-1] > 0) == y[te]
            ok[0].append(q[y[te] == 0].mean()); ok[1].append(q[y[te] == 1].mean())
    W = fit(X, y)[:-1]; names = keys + ['spread of ' + k for k in keys]
    return 50 * (np.mean(ok[0]) + np.mean(ok[1])), [(names[j], round(W[j], 1)) for j in np.argsort(-np.abs(W))[:7]]
if __name__ == '__main__':
    os.makedirs(TMP, exist_ok=True); R = recorded(sys.argv[1]); kept = os.environ.get('KEPT') == '1'; only = os.environ.get('ONLY', '').split(',') if os.environ.get('ONLY') else KINDS
    values = {a.split('=')[0]: float(a.split('=')[1]) for a in sys.argv[2:]}; keys = [k for k in R[0] if k not in ('who', 'felt', 'much', 'path')]
    for name in only:
        kind, felt, (short, long) = KINDS[name]
        A = [d for d in R if d['felt'] in felt and d['much'] in ('strong', 'peak') and short <= d['seconds'] <= long and (d['who'] in KEPT) == kept]
        A = [d for d in A if (d['voiced'] < .35 if name == 'gasp' else d['voiced'] > .45)]
        if len(A) < 8: print(name, 'too few', len(A)); continue
        yard = []
        for w in sorted(set(d['who'] for d in A)):
            a = [d for d in A if d['who'] != w]; b = [d for d in A if d['who'] == w]
            if len(b) >= 6 and len(set(d['who'] for d in a)) > 1: yard.append(test(a, b, keys)[0])
        g = np.random.default_rng(5); peaks = [d['peak'] for d in A if np.isfinite(d['peak'])] or [65.]
        jobs = [(i, kind, float(np.clip(g.choice(peaks) + g.uniform(-1, 1), 45, 93)), float(g.uniform(.6, 1)), float(max(.1, g.choice([d['seconds'] for d in A]) - .3)), dict({'oneShot': 0 if kind in (2, 3) else 1, 'says': int(g.integers(0, 10)), 'force': g.uniform(.6, 1), 'rough': g.uniform(.3, 1)}, **values)) for i in range(80)]
        with Pool(4) as q: B = q.map(ours, jobs, 4)
        got, why = test(A, B, keys)
        print(f'{name}: right {got:.0f} % of the time ({len(A)} recorded; one recorded speaker against the others: {np.mean(yard) if yard else float("nan"):.0f} %)'); print('   ', why)
        if os.environ.get('SHOW'):
            for k in keys:
                a, b = [np.nanpercentile([d[k] for d in S], (10, 50, 90)) for S in (A, B)]; print(f'    {k:9s}', *('%8.2f' % x for x in a), '  |', *('%8.2f' % x for x in b))
