# Does a held note sound like a phaser? Overtones that come and go one by one are a player; a row of notches that travels
# through them is an effect. Three figures of every held note: how deep the overtones 3 to 20 fall now and then (dB under their
# own middle, the deepest twentieth), how much of what they do is a regular pattern along the row (share of its strongest wave;
# 20 % and less is chance), and how alike an overtone and the next one move. Every player, and the plugin's own rendering.
# Usage: python3 -I sweep.py <match program> <bank> <folder of the movements> [parameter=value,...]
import os, sys, warnings; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); warnings.simplefilter('ignore')
from matching import *; from multiprocessing import Pool
PROGRAM, BANK, R = sys.argv[1], sys.argv[2], sys.argv[3] + '/'; V = {k: float(v) for k, v in (a.split('=') for a in (sys.argv[4] if len(sys.argv) > 4 else 'acStage=0').split(','))}
def rows(x, notes, least=0.8):
    f0, cl, db = track(x.astype(np.float64), RATE, 60, 2400); w = int(0.064 * RATE); h = np.hanning(w); N = 8 * 4096; out = []
    for n in notes:
        ln = n['off'] - n['on']
        if not n['good'] or ln < least: continue
        f = 440 * 2 ** ((n['keys'][0] - 69) / 12); H = []
        for t in np.arange(n['on'] + 0.15, n['off'] - 0.1, 0.02):
            j = int(round((t - 0.032) / 0.01)); q = f0[j] if 0 <= j < len(f0) and abs(np.log2(max(f0[j], 1) / f)) < 0.06 else f; a = int((t - 0.032) * RATE)
            if a < 0 or a + w > len(x): continue
            S = np.abs(np.fft.rfft(x[a:a + w] * h, N)) ** 2; bw = RATE / N; H.append([S[int(m * q / bw) - 6:int(m * q / bw) + 7].max() if m * q < 9000 else np.nan for m in range(3, 21)])
        H = 10 * np.log10(np.array(H) + 1e-14); ok = np.isfinite(H).all(0)
        if len(H) < 15 or ok.sum() < 8: continue
        H = H[:, ok]; D = np.apply_along_axis(lambda y: np.convolve(np.pad(y, 6, 'edge'), np.ones(13) / 13, 'valid'), 0, H); D = D - np.median(D, 0)
        E = D - D.mean(1, keepdims=True); P = np.abs(np.fft.rfft(E * np.hanning(E.shape[1] + 2)[1:-1], 64, axis=1)) ** 2; k = P[:, 6:]; z = E.std(1) > 1.0
        c = [np.corrcoef(E[:, i], E[:, i + 1])[0, 1] for i in range(E.shape[1] - 1)]
        out.append((-np.percentile(D, 5), 100 * np.mean((k.max(1) / P.sum(1))[z]) if z.any() else np.nan, float(np.nanmean(c))))
    return np.array(out)
def one(a):
    p, i, m, s = a; d = R + m + '/'; P = Part(PROGRAM, BANK, 'All-Round Solo Violin', d + p + '.json', d + p + '.npz', d + 'front_%s.wav' % p, s)
    return rows(P.rec, P.notes), rows(P.matched(dict(V, acInstrument=i, acStage=0)), P.notes)
if __name__ == '__main__':
    with Pool(4) as pool: g = pool.map(one, [(p, i, m, s) for p, i in (('Violin1', 1), ('Violin2', 1), ('Viola', 2), ('Cello', 3)) for m, s in (('.', 73), ('mov1', 94))])
    for k, who in ((0, 'players'), (1, 'plugin ')):
        A = np.concatenate([x[k] for x in g if len(x[k])]); q = np.nanpercentile(A, [15, 50, 85], axis=0)
        print(who, len(A), 'notes:', '  '.join('%s %.2f %.2f %.2f' % (nm, *q[:, j]) for j, nm in enumerate(('falls (dB)', 'pattern (%)', 'neighbors alike'))))
