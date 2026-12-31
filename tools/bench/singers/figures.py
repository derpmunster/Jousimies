# What a singer does with the notes of a line, in figures: one row for every held note, every join and every start and end.
# The same figures are taken from a recorded singer and from the plugin that sings the same notes (tell.py).
import numpy as np
RATE = 48000; HOP = 0.005
BANDS = (('low', 80, 1000), ('middle', 1000, 2300), ('high', 2300, 4200), ('top', 4200, 9000))

def pitch(x, lo=70.0, hi=1400.0, hop=HOP, win=0.040):
    """Hz and clearness every 5 ms (autocorrelation, the whole sound at once)."""
    d = 4; k = np.sinc(np.arange(-48, 49) / d) * np.hanning(97); k /= k.sum(); y = np.convolve(x, k, 'same')[::d]; r = RATE / d
    H = int(round(hop * r)); W = int(round(win * r)); y = np.pad(y, (W // 2, W)); n = int(len(x) / RATE / hop); w = np.hanning(W); N = 2 * W
    idx = np.arange(n)[:, None] * H + np.arange(W)[None, :]; s = y[idx]; s = (s - s.mean(1, keepdims=True)) * w
    ac = np.fft.irfft(np.abs(np.fft.rfft(s, N, axis=1)) ** 2, axis=1)[:, :W]; env = np.correlate(w, w, 'full')[W - 1:]; ac = ac / (ac[:, :1] + 1e-12) / (env / env[0] + 1e-3)
    a, b = int(r / hi), min(int(r / lo) + 1, int(0.8 * W)); seg = ac[:, a:b]; best = seg.max(1, keepdims=True)
    peak = np.zeros_like(seg, bool); peak[:, 1:-1] = (seg[:, 1:-1] >= seg[:, :-2]) & (seg[:, 1:-1] >= seg[:, 2:]) & (seg[:, 1:-1] > 0.88 * best); j = np.where(peak.any(1), peak.argmax(1), seg.argmax(1)); t = j + a; i = np.arange(n)
    l, m, q = ac[i, t - 1], ac[i, t], ac[i, np.minimum(t + 1, W - 1)]; dd = l - 2 * m + q; t = t + np.where(np.abs(dd) > 1e-9, 0.5 * (l - q) / np.where(np.abs(dd) > 1e-9, dd, 1), 0)
    return r / np.maximum(t, 1), np.clip(m, 0, 1)

def bands(x, win=0.024):
    """The level of the whole and of four bands every 5 ms, dB."""
    W = int(win * RATE); H = int(HOP * RATE); n = int(len(x) / H); y = np.pad(x, (W // 2, W)); S = np.abs(np.fft.rfft(y[np.arange(n)[:, None] * H + np.arange(W)[None, :]] * np.hanning(W), axis=1)) ** 2; f = np.fft.rfftfreq(W, 1 / RATE)
    out = {nm: 10 * np.log10(S[:, (f >= a) & (f < b)].sum(1) + 1e-9) for nm, a, b in BANDS}; out['all'] = 10 * np.log10(S[:, (f >= 80) & (f < 9000)].sum(1) + 1e-9); return out

def smooth(v, L): return np.convolve(np.pad(v, L // 2, 'edge'), np.ones(L) / L, 'valid')[:len(v)]

def held(x, notes, f0, cl, E, least=0.55):
    """One row for every note that is held long enough."""
    W = int(0.064 * RATE); N = 8192; han = np.hanning(W); rows = []
    for n in notes:
        ln = n['off'] - n['on']
        if ln < least: continue
        a, b = int((n['on'] + 0.08) / HOP), int((n['off'] - 0.05) / HOP); c = 1200 * np.log2(np.maximum(f0[a:b], 1) / n['hz']); ok = (np.abs(c) < 180) & (cl[a:b] > 0.5)
        if len(c) < 60 or ok.sum() < 0.8 * len(c): rows.append(None); continue
        i = np.arange(len(c)); c = np.interp(i, i[ok], c[ok]); r = {}; h = np.hanning(len(c)); F = np.abs(np.fft.rfft((c - np.polyval(np.polyfit(i, c, 1), i)) * h, 4096)) ** 2 / (h ** 2).sum() * 2 / 4096; fr = np.fft.rfftfreq(4096, HOP)
        p = lambda lo, hi: float(np.sqrt(F[(fr >= lo) & (fr < hi)].sum())); r['pitch slow (cents)'] = p(0.5, 3.5); r['vibrato (cents)'] = p(3.5, 8.5); r['pitch fast (cents)'] = p(9, 30)
        j = (fr >= 3.5) & (fr < 8.5); rate = fr[j][np.argmax(F[j])]; r['vibrato narrow (%)'] = float(100 * F[np.abs(fr - rate) < 0.7].sum() / (F[(fr > 1.5) & (fr < 12)].sum() + 1e-9))
        if r['vibrato (cents)'] > 12: r['vibrato rate (Hz)'] = float(rate)
        r['pitch drifts (cents)'] = float(np.polyfit(i / max(1, len(i) - 1), c, 1)[0]); half = len(c) // 2; q = c - smooth(c, 41); r['vibrato grows (dB)'] = float(20 * np.log10((q[half:].std() + 1) / (q[:half].std() + 1)))
        # overtone by overtone, 20 ms steps
        T = np.arange(a, b, 4); T = T[(T * HOP * RATE - W // 2 >= 0) & (T * HOP * RATE + W < len(x))]; S = np.abs(np.fft.rfft(x[(T * HOP * RATE).astype(int)[:, None] - W // 2 + np.arange(W)] * han, N, axis=1)) ** 2; bw = RATE / N
        q = n['hz'] * 2 ** (np.interp(T - a, i, c) / 1200); top = int(min(20, 7500 / n['hz'])); ks = np.arange(1, top + 1); A = np.zeros((len(T), top)); Z = np.zeros((len(T), top)); at = np.arange(len(T))[:, None]
        for m in ks:
            z = np.rint(m * q / bw).astype(int); d = max(2, int(m * n['hz'] * 0.012 / bw)); A[:, m - 1] = S[at, z[:, None] + np.arange(-d, d + 1)].max(1); z = np.rint((m + 0.5) * q / bw).astype(int); d = max(1, int(0.1 * n['hz'] / bw)); Z[:, m - 1] = S[at, z[:, None] + np.arange(-d, d + 1)].mean(1)
        A = 10 * np.log10(A + 1e-9); Z = 10 * np.log10(Z + 1e-9); all_ = 10 * np.log10((10 ** (A / 10)).sum(1)); D = A - all_[:, None]; D = D - D.mean(0); slow = np.apply_along_axis(smooth, 0, D, 13); fast = D - slow; hz = ks * n['hz']
        for nm, lo, hi in BANDS[:3]:
            u = (hz >= lo) & (hz < hi)
            if u.sum() < 1: continue
            r['overtones %s slow (dB)' % nm] = float(slow[:, u].std(0).mean()); r['overtones %s fast (dB)' % nm] = float(fast[:, u].std(0).mean()); r['between %s (dB)' % nm] = float((10 * np.log10((10 ** (Z[:, u] / 10)).sum(1)) - 10 * np.log10((10 ** (A[:, u] / 10)).sum(1))).mean())
        L = smooth(E['all'][a:b], 9); k = max(3, len(L) // 5); mid = np.sort(L)[-max(3, len(L) // 3):].mean(); r['swells (dB)'] = float(mid - L[:k].mean()); r['falls (dB)'] = float(mid - L[-k:].mean()); r['loudest at (%)'] = float(100 * np.argmax(smooth(E['all'][a:b], 41)) / len(L)); r['level fast (dB)'] = float((L - smooth(L, 41)).std())
        for nm in ('middle', 'high', 'top'):
            t = E[nm][a:b] - E['low'][a:b]; r['%s against low (dB)' % nm] = float(np.median(t)); r['%s against low, last fifth against middle (dB)' % nm] = float(t[-k:].mean() - t[k:-k].mean()); r['%s against low, first fifth against middle (dB)' % nm] = float(t[:k].mean() - t[k:-k].mean())
        rows.append(r)
    return rows

def joins(x, notes, f0, cl, E):
    """One row for every note that a sounding one leads into."""
    rows = []; T = np.arange(len(f0)) * HOP
    for p, n in zip(notes, notes[1:]):
        o = n['key'] - p['key']
        if n['on'] - p['off'] > 0.03 or o == 0 or min(p['off'] - p['on'], n['off'] - n['on']) < 0.2: continue
        s = 1200 * np.log2(n['hz'] / p['hz']); at = n['on']; z = (T > at - 0.2) & (T < at + 0.25) & (cl > 0.4); g = np.clip(1200 * np.log2(np.maximum(f0[z], 1) / p['hz']), -300, 1500) if s > 0 else np.clip(1200 * np.log2(np.maximum(f0[z], 1) / p['hz']), -1500, 300); g = g / s; t = T[z] - at
        if z.sum() < 50: rows.append(None); continue
        up = np.nonzero((g > 0.5) & (t > -0.13))[0]
        if not len(up): rows.append(None); continue
        m = t[up[0]]; a = np.nonzero((t < m) & (g < 0.12))[0]; b = np.nonzero((t > m) & (g > 0.88))[0]
        if not len(a) or not len(b): rows.append(None); continue
        r = {'on the way (ms)': float(1000 * (t[b[0]] - t[a[-1]])), 'first half against second (ms)': float(1000 * ((m - t[a[-1]]) - (t[b[0]] - m)))}; after = (t > t[b[0]]) & (t < t[b[0]] + 0.12); r['past the note (cents)'] = float((g[after].max() - 1) * abs(s)) if after.any() else 0.0
        bf = (t < t[a[-1]]) & (t > t[a[-1]] - 0.1); r['leans the other way before (cents)'] = float(-g[bf].min() * abs(s)) if bf.any() else 0.0
        c = at + m; N = lambda u, v: (T > c + u) & (T < c + v)
        for nm in ('all', 'low', 'middle', 'high'):
            e = smooth(E[nm], 5)[:len(T)]; before, later, near = e[N(-0.2, -0.07)], e[N(0.07, 0.2)], e[N(-0.07, 0.07)]
            if len(before) and len(later) and len(near): r['dip %s (dB)' % nm] = float(min(np.median(before), np.median(later)) - near.min()); r['step %s (dB)' % nm] = float(np.median(later) - np.median(before)) * (1 if o > 0 else -1)
        rows.append(r)
    return rows

def edges(x, notes, f0, cl, E):
    """One row for every phrase: how its first note begins and how its last one ends."""
    rows = []; T = np.arange(len(f0)) * HOP
    for i, n in enumerate(notes):
        first = i == 0 or n['on'] - notes[i - 1]['off'] > 0.15; last = i == len(notes) - 1 or notes[i + 1]['on'] - n['off'] > 0.15; r = {}
        if n['off'] - n['on'] < 0.4: continue
        inn = (T > n['on'] + 0.1) & (T < n['off'] - 0.05)
        for nm in ('all', 'low', 'middle', 'high'):
            e = smooth(E[nm], 3)[:len(T)]; top = np.median(e[inn])
            if first:
                w = (T > n['on'] - 0.25) & (T < n['on'] + 0.35); u = np.nonzero(e[w] > top - 5)[0]; v = np.nonzero(e[w] > top - 20)[0]
                if len(u) and len(v): r['starts %s, 20 to 5 dB under (ms)' % nm] = float(1000 * HOP * (u[0] - v[0]))
            if last:
                w = (T > n['off'] - 0.4) & (T < n['off'] + 0.4); u = np.nonzero(e[w] > top - 4)[0]; v = np.nonzero(e[w] > top - 20)[0]
                if len(u) and len(v): r['ends %s, 4 to 20 dB under (ms)' % nm] = float(1000 * HOP * (v[-1] - u[-1]))
        if first:
            w = (T > n['on'] - 0.02) & (T < n['on'] + 0.06) & (cl > 0.5); q = (T > n['on'] + 0.15) & (T < n['on'] + 0.35) & (cl > 0.5)
            if w.sum() > 4 and q.sum() > 10: r['begins from (cents)'] = float(np.clip(1200 * np.log2(np.median(f0[w]) / np.median(f0[q])), -400, 400))
        if last:
            w = (T > n['off'] - 0.05) & (T < n['off'] + 0.03) & (cl > 0.5); q = (T > n['off'] - 0.35) & (T < n['off'] - 0.1) & (cl > 0.5)
            if w.sum() > 4 and q.sum() > 10: r['ends at (cents)'] = float(np.clip(1200 * np.log2(np.median(f0[w]) / np.median(f0[q])), -400, 400))
        if r: rows.append(r)
    return rows

def all_of(x, notes):
    f0, cl = pitch(x, 0.7 * min(n['hz'] for n in notes), 1.6 * max(n['hz'] for n in notes)); E = bands(x); n = min(len(f0), len(E['all'])); f0, cl = f0[:n], cl[:n]; E = {k: v[:n] for k, v in E.items()}
    return {'held': held(x, notes, f0, cl, E), 'joins': joins(x, notes, f0, cl, E), 'edges': edges(x, notes, f0, cl, E)}
