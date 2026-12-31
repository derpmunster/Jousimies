# What happens inside held notes: python3 -I held.py piece.json colour:wav-or-npz:offset ...   (offset: seconds at which the piece begins there, or "first" for the recording)   (prints the level's course through notes of 0.8 s and longer)
import sys, os, json, numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from hear import read
d = json.load(open(sys.argv[1])); hop = 0.01
def level(x, sr):
    W = int(0.064 * sr); H = int(hop * sr); n = (len(x) - W) // H; c = np.concatenate([[0], np.cumsum(x * x)]); i = np.arange(n) * H
    return 10 * np.log10((c[i + W] - c[i]) / W + 1e-12)
shapes = []; rng = []
for a in sys.argv[2:]:
    c, f, off = a.split(':'); c = int(c); off = d['first'] if off == 'first' else float(off)
    db = np.load(f)['db'] if f.endswith('.npz') else level(*read(f)); db = np.convolve(db, np.ones(7) / 7, 'same')
    for at, ln, k, v, cc in d['notes']:
        if cc != c or ln < 0.8: continue
        i0 = int((at + off - 0.032) / hop); i1 = int((at + off + ln - 0.032) / hop); seg = db[i0:i1]
        if len(seg) < 20: continue
        s = np.interp(np.linspace(0, 1, 11), np.linspace(0, 1, len(seg)), seg); shapes.append(s - s.max())
        mid = seg[int(0.15 * len(seg)):int(0.85 * len(seg))]; rng.append(mid.max() - mid.min())
sh = np.median(np.array(shapes), axis=0); rng = np.array(rng)
print('%d held notes: level moves %.1f dB in the middle of a note (median; quarter of them over %.1f); course in tenths: %s' % (len(rng), np.median(rng), np.percentile(rng, 75), ' '.join('%.0f' % v for v in sh)))
