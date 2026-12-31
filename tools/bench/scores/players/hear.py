# The pitch and the level of one player's own track, a hundred times a second.
# python3 -I hear.py in.wav out.npz lowest-Hz highest-Hz [seconds]
import sys, wave, numpy as np
def read(fn, seconds=None):
    w = wave.open(fn, 'rb'); n = w.getnframes(); ch = w.getnchannels(); sw = w.getsampwidth(); sr = w.getframerate()
    if seconds: n = min(n, int(seconds * sr))
    raw = w.readframes(n)
    if sw == 3:
        a = np.frombuffer(raw, dtype=np.uint8).reshape(-1, 3).astype(np.int32)
        x = (a[:, 0] | (a[:, 1] << 8) | (a[:, 2] << 16)); x = np.where(x >= 1 << 23, x - (1 << 24), x).astype(np.float64) / (1 << 23)
    elif sw == 2: x = np.frombuffer(raw, dtype=np.int16).astype(np.float64) / 32768
    else: x = np.frombuffer(raw, dtype=np.float32).astype(np.float64)
    x = x.reshape(-1, ch).mean(axis=1)
    return x, sr
def track(x, sr, lo, hi, hop=0.01, win=0.064):
    d = 4; k = np.sinc(np.arange(-64, 65) / d) * np.hanning(129); k /= k.sum()
    y = np.convolve(x, k, 'same')[::d]; r = sr / d
    H = int(round(hop * r)); W = int(round(win * r)); n = (len(y) - W) // H
    f0 = np.zeros(n); cl = np.zeros(n); db = np.zeros(n)
    tmin = int(r / hi); tmax = int(r / lo) + 1; wdw = np.hanning(W)
    for i in range(n):
        s = y[i * H:i * H + W]; db[i] = 10 * np.log10(np.mean(s * s) + 1e-12)
        s = (s - s.mean()) * wdw; F = np.fft.rfft(s, 2 * W); ac = np.fft.irfft(F * np.conj(F))[:W]
        if ac[0] <= 0: continue
        env = np.correlate(wdw, wdw, 'full')[W - 1:]; ac = ac / (env + 1e-9) * env[0] / ac[0]
        seg = ac[tmin:tmax]; j = int(np.argmax(seg)); best = seg[j]
        # the shortest period that is nearly as good (against octave errors downwards)
        for q in range(len(seg)):
            if seg[q] > 0.9 * best and (q == 0 or seg[q] >= seg[q - 1]) and (q == len(seg) - 1 or seg[q] >= seg[q + 1]): j = q; break
        t = j + tmin
        if 0 < t < W - 1:
            a, b, c = ac[t - 1], ac[t], ac[t + 1]; dd = a - 2 * b + c
            if dd != 0: t = t + 0.5 * (a - c) / dd
        f0[i] = r / t; cl[i] = seg[j]
    return f0, cl, db
if __name__ == '__main__':
    x, sr = read(sys.argv[1], float(sys.argv[5]) if len(sys.argv) > 5 else None)
    f0, cl, db = track(x, sr, float(sys.argv[3]), float(sys.argv[4]))
    np.savez(sys.argv[2], f0=f0, cl=cl, db=db, sr=sr)
    print(sys.argv[1].split('/')[-1], len(f0), 'frames', 'level', round(float(np.percentile(db, 95)), 1), 'quiet', round(float(np.percentile(db, 5)), 1))
