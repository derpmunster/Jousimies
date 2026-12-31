# How a slurred note goes into the next: python3 -I joins.py part.json track.npz   (the files of follow.py and hear.py)
import sys, json, numpy as np
ns = json.load(open(sys.argv[1]))['notes']; d = np.load(sys.argv[2]); f0, cl, db = d['f0'], d['cl'], d['db']; off = float(sys.argv[3]) if len(sys.argv) > 3 else 0.0
p = np.where((f0 > 0) & (cl > 0.4), 69 + 12 * np.log2(np.maximum(f0, 1) / 440), np.nan); took = []; dips = []; ways = []
for a, b in zip(ns, ns[1:]):
    if abs(b['on'] - a['off']) > 0.045 or a['keys'] == b['keys'] or len(a['keys']) > 1 or len(b['keys']) > 1: continue
    k0, k1 = a['keys'][0], b['keys'][0]; i = int((b['on'] + off - 0.032) / 0.01); seg = p[i - 12:i + 14]; lv = db[i - 12:i + 14]
    for o in (12, -12): seg = np.where(np.abs(seg - o - k0) < 1.2, seg - o, np.where(np.abs(seg - o - k1) < 1.2, seg - o, seg))
    x = (seg - k0) / (k1 - k0); between = np.sum((x > 0.2) & (x < 0.8)); unv = np.sum(np.isnan(seg))
    took.append(between * 10); dips.append(np.max(lv[:6]) - np.min(lv[8:18])); ways.append(abs(k1 - k0))
took = np.array(took); dips = np.array(dips)
print('%d slurs (%.1f semitones in the middle): the pitch is on its way for %.0f ms (median; a quarter over %.0f), the level dips %.1f dB at the join (median; a quarter over %.1f)' % (len(took), np.median(ways), np.median(took), np.percentile(took, 75), np.median(dips), np.percentile(dips, 75)))
