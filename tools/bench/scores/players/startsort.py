# Can a program tell our stroke starts from the player's? python3 -I startsort.py <phrases program> <bank> "<sound>" piece.json colour=recording.wav ...
# Around every note of the piece the level of eight bands is followed from 60 ms before to 240 ms after, in steps of 10 ms,
# every band against its own level a moment later (so that rooms and microphones do not count), and beside it how much every
# band flickers. A line parts ours from the players' on all parts but one and is tried on that one: 50 % is a guess.
# (LEAD: our notes are begun so many seconds before the beat, as a bow lands before the note is counted.) Then the
# mean difference, ours less the player's, in dB, band by band; and the spread from note to note, ours (the player's).
import os, sys, json, glob, subprocess, tempfile, numpy as np
from multiprocessing import Pool
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from hear import read
BLEED = float(os.environ.get('BLEED', 0)); LEAD = float(os.environ.get('LEAD', 0)); T = np.arange(-0.06, 0.245, 0.01); EDGE = [60, 250, 500, 1000, 1700, 2800, 4500, 7000, 11000]; B = len(EDGE) - 1
def courses(x, sr, times):
    w = int(0.02 * sr); h = np.hanning(w); q = np.fft.rfftfreq(w, 1 / sr); m = [(q >= a) & (q < b) for a, b in zip(EDGE, EDGE[1:])]; out = []
    for t in times:
        C = np.full((len(T), B), 1e-12)
        for i, u in enumerate(T):
            a = int((t + u) * sr) - w // 2
            if a >= 0 and a + w <= len(x): S = np.abs(np.fft.rfft(x[a:a + w] * h)) ** 2; C[i] = [S[k].sum() + 1e-12 for k in m]
        C = 10 * np.log10(C); out.append(np.maximum(C - C[T > 0.02].max(0), -36))
    return np.array(out)
def one(a):
    prog, bank, sound, piece, c, wav = a; d = json.load(open(piece)); N = [n for n in d['notes'] if n[4] == int(c)]; f = tempfile.mkdtemp()
    subprocess.run([prog, bank, f, '1', sound], env=dict(os.environ, COLOURS=c), stdout=subprocess.DEVNULL, check=True); o = glob.glob(f + '/*.wav')[0]
    x, sr = read(o)
    if BLEED:                                      # (the microphones of a quartet in one room hear the neighbors: ours do too, so many dB under)
        subprocess.run([prog, bank, f, '1', sound], env={k: v for k, v in os.environ.items() if k != 'COLOURS'}, stdout=subprocess.DEVNULL, check=True); u, _ = read(o); n = min(len(x), len(u))
        others = u[:n] - x[:n]; x = x[:n] + others * (10 ** (-BLEED / 20) * x[:n].std() / (others.std() + 1e-12))
    y, rr = read(wav, d['first'] + N[-1][0] + 2); os.remove(o); os.rmdir(f)
    N = [n for i, n in enumerate(N) if i == 0 or n[0] - N[i - 1][0] > 0.12]
    return courses(x, sr, [n[0] + 0.2 + LEAD for n in N]), courses(y, rr, [n[0] + d['first'] for n in N])
def figures(C):
    z = T > 0.05; fl = np.stack([[np.std(c[z, b] - np.polyval(np.polyfit(T[z], c[z, b], 2), T[z])) for b in range(B)] for c in C]); return np.hstack([C.reshape(len(C), -1), fl * 3])
if __name__ == '__main__':
    prog, bank, sound, piece = sys.argv[1:5]; L = [a.split('=', 1) for a in sys.argv[5:]]
    with Pool(4) as pool: G = pool.map(one, [(prog, bank, sound, piece, c, w) for c, w in L])
    F = [(figures(a), figures(b)) for a, b in G]; right = []
    for i in range(len(F)):
        X = np.vstack([np.vstack(f) for j, f in enumerate(F) if j != i]); y = np.concatenate([np.r_[np.ones(len(f[0])), -np.ones(len(f[1]))] for j, f in enumerate(F) if j != i])
        m, s = X.mean(0), X.std(0) + 1; Z = (X - m) / s; K = Z @ Z.T; al = np.linalg.solve(K + 0.3 * np.trace(K) / len(K) * np.eye(len(K)), y)
        p = lambda Q: ((Q - m) / s) @ Z.T @ al; right.append(50 * ((p(F[i][0]) > 0).mean() + (p(F[i][1]) < 0).mean()))
    print('told apart: ' + ' '.join('%.0f' % r for r in right) + ' | mean %.0f %%' % np.mean(right))
    if not os.environ.get('SHORT'):
        print('ms          ' + ' '.join('%5.0f' % (1000 * t) for t in T[::2]) + ' | flicker (player)')
        for b in range(B):
            D = np.mean([a[:, :, b].mean(0) - r[:, :, b].mean(0) for a, r in G], 0); fa, fr = [np.mean([figures(g[k])[:, len(T) * B + b].mean() / 3 for g in G]) for k in (0, 1)]
            print('%5d Hz up ' % EDGE[b] + ' '.join('%+5.1f' % v for v in D[::2]) + ' | %.1f (%.1f)' % (fa, fr))
        print('spread      ' + ' '.join('%5s' % ('%.0f(%.0f)' % tuple(np.mean([g[k][:, i, :].std(0).mean() for g in G]) for k in (0, 1))) for i in range(0, len(T), 2)))
