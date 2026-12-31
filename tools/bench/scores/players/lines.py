# The dynamics line of every part: what makes the plugin's part as loud, moment by moment, as its player was.
# python3 -I lines.py piece.json <phrases program> <bank> "<sound>" <work folder> colour:track.npz ...   (run it two or three times)
import sys, os, json, glob, subprocess, numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from hear import read
pj, prog, bank, sound, work = sys.argv[1:6]; parts = [(int(a.split(':')[0]), a.split(':')[1]) for a in sys.argv[6:]]
d = json.load(open(pj)); hop = 0.01; smooth = 15
def level(x, sr):
    W = int(0.064 * sr); H = int(hop * sr); n = (len(x) - W) // H
    c = np.concatenate([[0], np.cumsum(x * x)]); i = np.arange(n) * H
    return 10 * np.log10((c[i + W] - c[i]) / W + 1e-12)
def sm(v): return np.convolve(np.pad(v, smooth // 2, 'edge'), np.ones(smooth) / smooth, 'valid')
old = {}
for at, c, l in d['levels']: old.setdefault(c, []).append((at, 40 * np.log10(max(l, 1e-3))))
new = []; want = {}; have = {}; rows = []
for c, npz in parts:
    f = os.path.join(work, 'c%d' % c); os.makedirs(f, exist_ok=True)
    for w in glob.glob(f + '/*.wav'): os.remove(w)
    subprocess.run([prog, bank, f, '1', sound], env=dict(os.environ, COLOURS=str(c)), stdout=subprocess.DEVNULL, check=True)
    x, sr = read(glob.glob(f + '/*.wav')[0]); ours = sm(level(x, sr)); rec = sm(np.load(npz)['db'])
    T = int(max(n[0] + n[1] for n in d['notes']) / hop) + 1
    t = np.arange(T) * hop                                   # seconds of the piece
    r = np.interp(t + d['first'] - 0.032, np.arange(len(rec)) * hop, rec); o = np.interp(t + 0.2 - 0.032, np.arange(len(ours)) * hop, ours)
    inn = np.zeros(T, bool)
    for at, ln, k, v, cc in d['notes']:
        if cc == c: inn[int((at + 0.06) / hop):int((at + ln) / hop)] = True
    want[c] = (r, np.percentile(r[inn], 95)); have[c] = (o, inn, t)
lead = parts[0][0]
for c, npz in parts:
    r, rtop = want[c]; o, inn, t = have[c]
    was = np.interp(t, [p[0] for p in old[c]], [p[1] for p in old[c]]) if c in old else np.zeros(len(t))
    # how loud the part is to be against the first one: as on the recording, but never more than 4 dB from where the plugin's own parts stand
    rel = np.clip((rtop - want[lead][1]) - (np.percentile((o - was)[inn], 95) - np.percentile((have[lead][0])[have[lead][1]], 95)), -4, 4) if c != lead else 0.0
    target = (r - rtop) + np.percentile((o - was)[inn], 95) + rel
    line = np.where(inn, was + float(os.environ.get('STEP', '1')) * (target - o), np.nan)      # (STEP=.5 where a sound follows the line by more than it says: it would swing about the player's level for ever)
    idx = np.nonzero(inn)[0]; line = np.interp(np.arange(len(t)), idx, line[idx])
    rows.append((c, t, line, float(np.sqrt(np.mean(((r - rtop) - (o - np.percentile(o[inn], 95)))[inn] ** 2)))))
top = max(np.percentile(l[have[c][1]], 97) for c, t, l, e in rows)
for c, t, line, err in rows:
    line = np.clip(sm(line - top), -30, 0); last = None
    for i in range(0, len(t), 5):
        if last is None or abs(line[i] - last) > 0.25: new.append([round(float(t[i]) - 0.05, 2), c, round(float(10 ** (line[i] / 40)), 3)]); last = line[i]
    print('colour %2d: before this run its level was %.1f dB (rms) from the player\'s; line from %.1f to %.1f dB' % (c, err, line[have[c][1]].min(), line[have[c][1]].max()))
new.sort(); d['levels'] = new; json.dump(d, open(pj, 'w')); print(len(new), 'points')
