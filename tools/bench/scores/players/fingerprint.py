# What tells a person from the plugin: a list of figures of held notes, for the recorded players and for the plugin in their
# place on the same notes. Two people on the same note are farther apart in tone than the plugin is from either, so a distance
# alone does not say it (closeness.py); what the notes DO does.
# python3 -I fingerprint.py <match program> <bank> "<sound>" <folder of the parts> <seconds> <name>:<instrument>[,parameter=value ...] ... [-- parameter=value for all ...]
# (the folder holds name.json, name.npz, front_name.wav)
import os, sys, numpy as np
from multiprocessing import Pool
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from matching import *
HOP = 0.01; WIN = 0.064
def notes(x, ns, f0, cl):
    """One row of figures for every held note that is long enough."""
    w = int(WIN * RATE); h = np.hanning(w); N = 16384; bw = RATE / N; t = np.arange(len(f0)) * 0.01 + 0.032; rows = []
    for n in ns:
        ln = n['off'] - n['on']
        if not n['good'] or ln < float(os.environ.get('LEAST', 0.9)): continue
        k = n['keys'][0]; f = 440 * 2 ** ((k - 69) / 12); c = 1200 * np.log2(np.maximum(f0, 1) / f); at = (t > n['on'] + 0.12) & (t < n['off'] - 0.1); ok = at & (np.abs(c) < 80) & (cl > 0.5)
        if ok.sum() < 0.7 * at.sum(): continue
        c = np.interp(t[at], t[ok], c[ok]); T = t[at]; r = {}
        # pitch: the hand (3.5 to 8 Hz), what is slower, what is faster
        F = np.fft.rfft((c - c.mean()) * np.hanning(len(c)), 2048); fr = np.fft.rfftfreq(2048, 0.01); P = np.abs(F) ** 2 / (np.hanning(len(c)) ** 2).sum() * 2 / 2048 * 1.0
        b = lambda lo, hi: float(np.sqrt(P[(fr >= lo) & (fr < hi)].sum()))
        r['pitch slow (cents)'] = b(0.3, 3.5); r['pitch hand (cents)'] = b(3.5, 8); r['pitch fast (cents)'] = b(9, 25)
        j = (fr >= 3.5) & (fr < 8); r['hand rate (Hz)'] = float(fr[j][np.argmax(P[j])]); r['hand narrow (%)'] = float(100 * P[(np.abs(fr - r['hand rate (Hz)']) < 0.6)].sum() / P[j].sum())
        # overtones
        H = []; Z = []
        for s, cc in zip(T, c):
            a = int((s - WIN / 2) * RATE)
            if a < 0 or a + w > len(x): continue
            S = np.abs(np.fft.rfft(x[a:a + w] * h, N)) ** 2; q = f * 2 ** (cc / 1200); row = []; low = []
            for m in range(1, 21):
                if m * q > 11000: row.append(np.nan); low.append(np.nan); continue
                i = int(m * q / bw); d = max(3, int(m * q * 0.012 / bw)); row.append(S[i - d:i + d + 1].max())
                i = int((m + 0.5) * q / bw); d = max(2, int(0.12 * q / bw)); low.append(np.mean(S[i - d:i + d + 1]))
            H.append(row); Z.append(low)
        H = 10 * np.log10(np.array(H) + 1e-14); Z = 10 * np.log10(np.array(Z) + 1e-14); E = 10 * np.log10(np.nansum(10 ** (H / 10), 1)); D = H - E[:, None]; D = D - D.mean(0)
        g = lambda v, L: np.apply_along_axis(lambda y: np.convolve(np.pad(y, L // 2, 'edge'), np.ones(L) / L, 'valid')[:len(y)], 0, v)
        S = g(D, 25); Q = D - S
        for nm, a, b2 in (('2 to 4', 1, 4), ('5 to 9', 4, 9), ('10 to 20', 9, 20)):
            r['overtones %s slow (dB)' % nm] = float(np.nanmean(S.std(0)[a:b2])); r['overtones %s fast (dB)' % nm] = float(np.nanmean(Q.std(0)[a:b2]))
            r['between %s (dB)' % nm] = float(np.nanmean((Z - H).mean(0)[a:b2])) if f > 170 else np.nan
        es = g(E[:, None], 25)[:, 0]; r['level fast (dB)'] = float((E - es).std())
        # the start: how long the low and the high part take to come within 6 dB of the note
        a0 = int((n['on'] - 0.06) * RATE); seg = x[max(0, a0):a0 + int(0.5 * RATE)]; ww = int(0.02 * RATE); hh = int(0.0025 * RATE); m = (len(seg) - ww) // hh
        G = np.abs(np.fft.rfft(np.lib.stride_tricks.sliding_window_view(seg, ww)[::hh][:m] * np.hanning(ww), axis=1)) ** 2; q = np.fft.rfftfreq(ww, 1 / RATE)
        if not n.get('touched'):
            for nm, lo, hi in (('low', 100, 900), ('middle', 900, 2500), ('high', 2500, 8000)):
                e = 10 * np.log10(G[:, (q >= lo) & (q < hi)].sum(1) + 1e-14); top = np.median(e[int(0.2 / 0.0025):]); u = np.nonzero(e > top - 6)[0]; v = np.nonzero(e > top - 20)[0]
                r['start %s, 20 to 6 dB under (ms)' % nm] = float((u[0] - v[0]) * 2.5) if len(u) and len(v) else np.nan
        rows.append(r)
    return rows
def strokes(x, ns, f0, cl, joins=False):
    """One row of figures for every short note (or, joins: for every note that a sounding one leads into)."""
    ww = int(0.0213 * RATE); hh = int(0.0025 * RATE); q = np.fft.rfftfreq(ww, 1 / RATE); rows = []; bands = (('low', 100, 900), ('middle', 900, 2500), ('high', 2500, 8000)); han = np.hanning(ww)
    for i, n in enumerate(ns):
        ln = n['off'] - n['on']
        if not n['good'] or n.get('touched', False) != joins or (not joins and ln > 0.45) or ln < 0.1: continue
        a0 = int((n['on'] - 0.1) * RATE); a1 = int((min(n['off'], n['on'] + 0.5) + 0.12) * RATE)
        if a0 < 0 or a1 + ww > len(x): continue
        G = np.abs(np.fft.rfft(np.lib.stride_tricks.sliding_window_view(x[a0:a1], ww)[::hh] * han, axis=1)) ** 2; t = np.arange(len(G)) * 0.0025 - 0.1 + ww / RATE / 2; f = 440 * 2 ** ((n['keys'][0] - 69) / 12); r = {}
        E = {nm: 10 * np.log10(G[:, (q >= max(lo, 0.7 * f if nm == 'low' else lo)) & (q < hi)].sum(1) + 1e-12) for nm, lo, hi in bands}; A = 10 * np.log10(G[:, (q >= 0.7 * f) & (q < 9000)].sum(1) + 1e-12); inn = (t >= -0.02) & (t < min(ln, 0.5)); top = A[inn].max()
        L = np.array([10 ** (v / 10) for v in A]); T = t[inn]; r['loudest at (ms)'] = float(1000 * T[np.argmax(A[inn])]); mid = (t > 0.02) & (t < min(ln, 0.5) - 0.02)
        if mid.sum() < 10: continue
        if not joins:
            for nm in E:
                e = E[nm]; tp = e[inn].max(); u = t[(t < T[-1]) & (e > tp - 6)]; v = t[(t > -0.06) & (e > tp - 20)]
                if len(u) and len(v): r['rise %s (ms)' % nm] = float(1000 * (u[0] - v[0]))
            w = t[(t > T[np.argmax(A[inn])]) & (A < top - 10)]; r['10 dB down after (ms)'] = float(1000 * (w[0] - T[np.argmax(A[inn])])) if len(w) else 400.0
        else:
            near = (t > -0.06) & (t < 0.07); before = A[(t > -0.09) & (t < -0.04)].max(); r['dip (dB)'] = float(min(before, A[(t > 0.03) & (t < 0.12)].max()) - A[near].min())
            for nm in E: e = E[nm]; r['dip %s (dB)' % nm] = float(min(e[(t > -0.09) & (t < -0.04)].max(), e[(t > 0.03) & (t < 0.12)].max()) - e[near].min())
            tt = np.arange(len(f0)) * 0.01 + 0.032 - n['on']; c = 12 * np.log2(np.maximum(f0, 1) / f); o = ns[i - 1]['keys'][0] - n['keys'][0]; z = (tt > -0.12) & (tt < 0.12)
            if o != 0: g = np.clip(c[z] / o, -0.5, 1.5); r['on the way (ms)'] = float(10 * ((g > 0.15) & (g < 0.85)).sum())
        first = (t > 0.0) & (t < 0.04); later = (t > 0.06) & (t < min(ln, 0.4))
        for nm in ('middle', 'high'):
            rel = E[nm] - E['low']; r['%s against low (dB)' % nm] = float(np.median(rel[mid]))
            if later.sum() > 4: r['%s, start against later (dB)' % nm] = float(np.median(rel[first]) - np.median(rel[later]))
        # what is not flat: how uneven the note is on its way (dB), and what sounds between the overtones at its start
        k = np.polyfit(t[mid], A[mid], 2); r['uneven (dB)'] = float((A[mid] - np.polyval(k, t[mid])).std()); r['falls (dB in 100 ms)'] = float(np.polyfit(t[mid], A[mid], 1)[0] / 10)
        if f > 220:
            s0 = int((n['on'] + 0.005) * RATE); seg = x[s0:s0 + int(0.064 * RATE)]; S = np.abs(np.fft.rfft(seg * np.hanning(len(seg)), 16384)) ** 2; bw = RATE / 16384; hi = []; lo2 = []
            for m in range(1, 9): j = int(m * f / bw); d = int(0.2 * f / bw); hi.append(S[j - d:j + d].max()); j = int((m + 0.5) * f / bw); d = int(0.1 * f / bw); lo2.append(S[j - d:j + d].mean())
            r['between at the start (dB)'] = float(10 * np.log10(np.sum(lo2) / np.sum(hi)))
        rows.append(r)
    return rows
def one(a):
    program, bank, sound, folder, seconds, name, ins, kv = a; f = lambda s: os.path.join(folder, s)
    p = Part(program, bank, sound, f(name + '.json'), f(name + '.npz'), f('front_%s.wav' % name), seconds)
    for i, n in enumerate(p.notes): n['touched'] = i > 0 and n['on'] - p.notes[i - 1]['off'] < 0.05
    x = p.matched(dict(acInstrument=ins, **kv)); f0, cl, db = track(x.astype(np.float64), RATE, p.lo, p.hi)
    return name, notes(p.rec, p.notes, p.f0, p.cl), notes(x.astype(np.float64), p.notes, f0, cl), p.score(x, pitch=False)
if __name__ == '__main__':
    a = sys.argv[1:]; tail = a[a.index('--') + 1:] if '--' in a else []; a = a[:a.index('--')] if '--' in a else a; kv = lambda v: {q.split('=')[0]: float(q.split('=')[1]) for q in v}
    jobs = []
    for p in a[5:]:
        q = p.split(','); nm, ins = q[0].split(':'); jobs.append((*a[:4], float(a[4]), nm, int(ins), {**kv(q[1:]), **kv(tail)}))
    with Pool(4) as pool: got = pool.map(one, jobs)
    md = lambda rows, k: np.nanmedian([r.get(k, np.nan) for r in rows]) if rows else np.nan
    keys = [k for k in got[0][1][0]]
    for r in got[0][1] + got[0][2]:
        for k in r:
            if k not in keys: keys.append(k)
    print('%-38s' % 'recorded / plugin (median of the notes)' + ''.join('%16s' % g[0] for g in got) + '   outside'); import warnings; warnings.simplefilter('ignore'); far = []
    for k in keys:
        rec = np.array([md(g[1], k) for g in got]); our = np.array([md(g[2], k) for g in got]); lo, hi = np.nanmin(rec), np.nanmax(rec); sd = max((hi - lo), 0.08 * abs(np.nanmean(rec)), 1e-6)
        z = np.nanmean((our - rec) / sd); far.append(abs(z)); print('%-38s' % k + ''.join('%16s' % ('%.1f / %.1f' % (u, v)) for u, v in zip(rec, our)) + '   %+.1f' % z)
    print('mean distance in spreads of the players: %.2f; tone %s; rest %s; colour %s' % (np.nanmean(far), *(' '.join('%.1f' % g[3][k] for g in got) for k in ('tone', 'rest', 'colour'))))
