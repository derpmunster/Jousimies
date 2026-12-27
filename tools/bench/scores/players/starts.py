# How every stroke begins, ours against the player who played it: python3 -I starts.py <phrases program> <bank> "<sound>"
# piece.json colour=recording.wav ... The sound plays the piece colour by colour; around every note both levels are followed
# in steps of 5 ms (0.1 s before to 0.3 s after, each against its own loudest moment, below 1 kHz and above 2 kHz).
# Per colour: how far the two curves are apart (dB, rms, floor -30), how far the player is from the player's own note before
# (the yardstick), when half and all of the note is there, and how deep the gap in front of it is.
import os, sys, json, glob, subprocess, tempfile, numpy as np
from multiprocessing import Pool
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from hear import read
T = np.arange(-0.1, 0.3, 0.005)
def curves(x, sr, times):
    w = int(0.016 * sr); h = np.hanning(w); q = np.fft.rfftfreq(w, 1 / sr); out = []
    for t in times:
        C = []
        for u in T:
            a = int((t + u) * sr) - w // 2; s = x[a:a + w] if a >= 0 and a + w <= len(x) else np.zeros(w); S = np.abs(np.fft.rfft(s * h)) ** 2; C.append((S[(q > 60) & (q < 1000)].sum(), S[(q > 2000) & (q < 9000)].sum()))
        C = 10 * np.log10(np.array(C) + 1e-12); C = np.maximum(C - C[T > 0].max(0), -30); out.append(C)
    return np.array(out)
def when(c, db):
    z = np.nonzero((T > -0.05) & (c > -db))[0]; return 1000 * T[z[0]] if len(z) else np.nan
def one(a):
    prog, bank, sound, piece, c, wav = a; d = json.load(open(piece)); N = [n for n in d['notes'] if n[4] == int(c)]; f = tempfile.mkdtemp()
    subprocess.run([prog, bank, f, '1', sound], env=dict(os.environ, COLOURS=c), stdout=subprocess.DEVNULL, check=True); o = glob.glob(f + '/*.wav')[0]
    x, sr = read(o); y, rr = read(wav, d['first'] + N[-1][0] + 2); os.remove(o); os.rmdir(f)
    keep = [i for i, n in enumerate(N) if i == 0 or n[0] - N[i - 1][0] > 0.12]; N = [N[i] for i in keep]
    A = curves(x, sr, [n[0] + 0.2 for n in N]); B = curves(y, rr, [n[0] + d['first'] for n in N]); return c, N, A, B
if __name__ == '__main__':
    prog, bank, sound, piece = sys.argv[1:5]; L = [a.split('=', 1) for a in sys.argv[5:]]
    with Pool(4) as pool: G = pool.map(one, [(prog, bank, sound, piece, c, w) for c, w in L])
    for c, N, A, B in G:
        z = (T > -0.06) & (T < 0.15); far = lambda P, Q: np.sqrt(((P - Q)[:, z] ** 2).mean((1, 2))); ln = np.array([n[1] for n in N]); m = lambda v: np.nanmedian(v)
        flat = lambda P: m([np.std(p[k, 0] - np.polyval(np.polyfit(T[k], p[k, 0], 2), T[k])) for p, n in zip(P, N) for k in [(T > 0.05) & (T < min(n[1], 0.3) - 0.02)] if k.sum() > 10])
        when3 = lambda P: m([when(p[:, 0], 3) for p in P]); gap = lambda P: m([-p[(T > -0.06) & (T < 0.03), 0].min() for p in P])
        print('colour %s, %d notes: ours to the player %.1f dB, the player to the note before %.1f dB | flutter %.1f dB (player %.1f) | there after %.0f ms (%.0f) | gap %.0f dB (%.0f)' % (c, len(N), m(far(A, B)), m(far(B[1:], B[:-1])), flat(A), flat(B), when3(A), when3(B), gap(A), gap(B)))
        if os.environ.get('SHORT'): continue
        for nm, k in (('under 0.31 s', ln < 0.31), ('0.31 to 0.6 s', (ln >= 0.31) & (ln < 0.6)), ('longer', ln >= 0.6)):
            if k.sum() < 2: continue
            g = lambda P, j: (m([when(p[:, j], 10) for p in P[k]]), m([when(p[:, j], 3) for p in P[k]]), m([-p[(T > -0.06) & (T < 0.03), j].min() for p in P[k]]), m([p[-12:, j].mean() for p in P[k]]))
            print('   %-14s %2d: low, 10 dB and 3 dB under at %3.0f %3.0f ms (player %3.0f %3.0f), gap %2.0f dB (%2.0f), after 0.27 s %3.0f dB (%3.0f) | high %3.0f %3.0f ms (%3.0f %3.0f), gap %2.0f (%2.0f), after %3.0f (%3.0f)' % ((nm, k.sum()) + sum(zip(g(A, 0), g(B, 0)), ()) [0:0] + tuple(v for v in (g(A,0)[0], g(A,0)[1], g(B,0)[0], g(B,0)[1], g(A,0)[2], g(B,0)[2], g(A,0)[3], g(B,0)[3], g(A,1)[0], g(A,1)[1], g(B,1)[0], g(B,1)[1], g(A,1)[2], g(B,1)[2], g(A,1)[3], g(B,1)[3]))))
        if os.environ.get('SHOW'):
            for i in range(min(14, len(N))): print('     %.2f s key %d len %.2f: low ours %s | player %s' % (N[i][0], N[i][2], N[i][1], ' '.join('%.0f' % v for v in A[i][8::6, 0]), ' '.join('%.0f' % v for v in B[i][8::6, 0])))
