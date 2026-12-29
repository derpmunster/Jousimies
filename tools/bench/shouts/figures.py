"""What a cry, a shout or a gasp is made of, in figures: how high it goes and along which way, how rough it is, how bright,
how long. The same figures for recorded people and for ours (see tell.py). Recordings are measured and never go into the plugin."""
import numpy as np
from scipy.io import wavfile
from scipy.signal import resample_poly, stft, butter, sosfiltfilt

RATE = 22050
HOP = 220                                   # 10 ms

def load(path):
    sr, x = wavfile.read(path)
    x = x.astype(np.float64)
    if x.ndim > 1: x = x.mean(1)
    if sr != RATE:
        g = np.gcd(sr, RATE); x = resample_poly(x, RATE // g, sr // g)
    return x / (np.abs(x).max() + 1e-9)

def trim(x, db=-32):
    """Without the silence around it."""
    n = len(x) // HOP
    e = 10 * np.log10(np.array([np.mean(x[i * HOP:(i + 1) * HOP] ** 2) for i in range(n)]) + 1e-12)
    on = np.where(e > e.max() + db)[0]
    return x[on[0] * HOP:(on[-1] + 1) * HOP]

def pitch(x, low=70, high=1800, size=1024):
    """Hz and how periodic it is (0..1) every 10 ms: normalized differences (YIN), the first dip that is deep enough."""
    x = np.pad(x, (size, size)); frames = np.arange(size, len(x) - 2 * size, HOP)
    if not len(frames): return np.zeros(0), np.zeros(0)
    most = RATE // low; least = max(4, RATE // high)
    f0, per = [], []
    for s in frames:
        a = x[s - size // 2:s + size // 2]; b = x[s - size // 2:s + size // 2 + most]
        n = 2048
        c = np.fft.irfft(np.conj(np.fft.rfft(a, n)) * np.fft.rfft(b, n), n)[:most]
        p = np.concatenate([[0], np.cumsum(b * b)]); e = p[size:size + most] - p[:most]
        d = e[0] + e - 2 * c; d[0] = 0
        cum = d * np.arange(most) / np.maximum(np.cumsum(d), 1e-12); cum[:least] = 1
        dips = np.where((cum[1:-1] < cum[:-2]) & (cum[1:-1] <= cum[2:]))[0] + 1
        if not len(dips): f0.append(0); per.append(0); continue
        good = dips[cum[dips] < max(.12, cum[dips].min() * 1.25)]
        k = good[0]
        y0, y1, y2 = cum[k - 1:k + 2]; z = y0 - 2 * y1 + y2
        f0.append(RATE / (k + (.5 * (y0 - y2) / z if z > 1e-12 else 0))); per.append(max(0., 1 - cum[k]))
    return np.array(f0), np.array(per)

BANDS = [(80, 300), (300, 600), (600, 1000), (1000, 1600), (1600, 2500), (2500, 4000), (4000, 6500), (6500, 10000)]

def spectrum(x):
    f, _, z = stft(x, RATE, nperseg=1024, noverlap=1024 - HOP, padded=True)
    p = np.abs(z) ** 2
    return f, p

def flutter(x):
    """How much its loudness flutters 30 to 150 times a second against how loud it is (what makes a voice rough), every 100 ms."""
    sos = butter(4, [500, 5000], 'band', fs=RATE, output='sos')
    y = np.abs(sosfiltfilt(sos, x))
    env = np.maximum(resample_poly(sosfiltfilt(butter(4, 400, fs=RATE, output='sos'), y), 1, 20), 0); r = RATE / 20
    out = []
    n = int(.2 * r)
    for s in range(0, max(1, len(env) - n), n // 2):
        w = env[s:s + n]
        if len(w) < n or w.mean() < .02 * env.max(): continue
        q = np.abs(np.fft.rfft((w - w.mean()) * np.hanning(n))) * 4 / n / w.mean(); fr = np.fft.rfftfreq(n, 1 / r)
        out.append(np.sqrt(np.sum(q[(fr >= 30) & (fr <= 150)] ** 2) / 1.5))
    return np.array(out) if out else np.zeros(1)

def figures(x):
    x = trim(x); f0, per = pitch(x); n = len(f0)
    e = 10 * np.log10(np.array([np.mean(x[max(0, i * HOP - HOP // 2):i * HOP + HOP] ** 2) for i in range(n)]) + 1e-12); e -= e.max()
    sung = (per > .8) & (e > -25); loud = e > -10
    f, p = spectrum(x); m = min(p.shape[1], n); p = p[:, :m]; sung = sung[:m]; f0 = f0[:m]; per = per[:m]; e = e[:m]; loud = loud[:m]
    if loud.sum() < 2: loud = e > -20
    P = p[:, loud].mean(1); bands = 10 * np.log10(np.array([P[(f >= a) & (f < b)].sum() for a, b in BANDS]) + 1e-12); bands -= 10 * np.log10(P.sum() + 1e-12)
    d = {'seconds': len(x) / RATE, 'voiced': sung.mean()}
    st = 69 + 12 * np.log2(np.maximum(f0, 1) / 440)
    v = st[sung]
    if len(v) >= 6:
        k = np.where(sung)[0]; peak = np.percentile(v, 95)
        d |= {'peak': peak, 'middle': np.median(v), 'span': peak - np.percentile(v, 5), 'peakAt': k[np.argmax(v)] / n,
              'rises': peak - np.median(v[:4]), 'falls': peak - np.median(v[-4:]), 'strays': np.std(np.diff(v)[np.abs(np.diff(v)) < 3]),
              'leaps': np.mean(np.abs(np.diff(st)[sung[1:] & sung[:-1]]) > 4)}
    else: d |= dict.fromkeys(['peak', 'middle', 'span', 'peakAt', 'rises', 'falls', 'strays', 'leaps'], np.nan)
    fl = flutter(x)
    top = np.where(e > -3)[0]
    d |= {'rough': np.median(fl), 'roughest': np.percentile(fl, 90), 'periodic': np.median(per[loud]), 'unclear': np.mean(per[loud] < .8),
          'attack': (np.argmax(e > -6)) * .01, 'loudAt': top[0] / n, 'decay': (n - 1 - np.where(e > -10)[0][-1]) * .01, 'eSwing': np.std(e[e > -20])}
    d |= {f'b{a}': b for (a, _), b in zip(BANDS, bands)}
    d['center'] = np.sum(f * P) / P.sum()
    return d
