# What a held note does: the players of a recorded quartet against a sound of the plugin playing the same held notes.
# For every note of 0.8 s and longer, over its middle: how far the level moves and its course in eighths, the vibrato
# (how wide, how fast, how uneven), how far the pitch wanders, how far the overtones move against each other, how far
# the brightness moves, and what is not tone between 1 and 5 kHz. The recording is measured and never heard.
#
#   python3 -I drone.py <tracks> <measured> [name=id=value,id=value ...]
#
# <tracks>: the path the four tracks begin with (it is followed by Vl1.wav, Vl2.wav, Vla.wav, Vlc.wav); <measured>: the
# folder with what follow.py found for each of them (Vl1.json ...). Each further argument plays the sound with other
# settings; PRESET names another sound than the Felt Quiet Quartet, JOUSIMIES_BENCH another bench than build/bench.
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')); sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import warnings; warnings.simplefilter("ignore", RuntimeWarning)       # a column with no vibrato found is all empty
import numpy as np
from hear import read, track
import benchlib
if len(sys.argv) < 3: raise SystemExit("python3 -I drone.py <tracks> <measured> [name=id=value,id=value ...]")
Q = sys.argv[1]; M = sys.argv[2].rstrip("/") + "/"
PRESET = os.environ.get("PRESET", "Felt Quiet Quartet")
def held(part):
    return [(n['on'], n['off'], n['keys'][0]) for n in json.load(open(M + part + ".json"))['notes'] if len(n['keys']) == 1 and n['off'] - n['on'] >= 0.8 and n.get('fits', 1) >= 0.8]
def measure(x, sr, on, off, key):
    ln = off - on; a = int((on + 0.15 * ln) * sr); b = int((off - 0.15 * ln) * sr); s = x[a:b]
    if len(s) < 0.5 * sr: return None
    f = 440.0 * 2 ** ((key - 69) / 12)
    f0, cl, db = track(s, sr, 0.75 * f, 1.35 * f)
    ok = (cl > 0.5) & (f0 > 0)
    if ok.sum() < 30: return None
    db = np.convolve(db, np.ones(7) / 7, 'valid'); out = {'range': db.max() - db.min(), 'levelsd': db.std()}
    out['course'] = np.interp(np.linspace(0, 1, 8), np.linspace(0, 1, len(db)), db) - db.max()
    cents = 1200 * np.log2(np.where(ok, f0, np.median(f0[ok])) / np.median(f0[ok]))
    slow = np.convolve(cents, np.ones(35) / 35, 'same'); vib = (cents - slow)[20:-20]; out['drift'] = slow[20:-20].std()
    up = np.where((vib[:-1] < 0) & (vib[1:] >= 0))[0]
    if len(up) >= 4:
        per = np.diff(up) * 0.01; amp = np.array([np.abs(vib[i:j]).max() for i, j in zip(up[:-1], up[1:])])
        good = (per > 0.1) & (per < 0.3)
        out['extent'] = float(np.median(amp))
        F = np.abs(np.fft.rfft(vib * np.hanning(len(vib)), 4096)); fr = np.fft.rfftfreq(4096, 0.01); band = (fr >= 3.5) & (fr <= 9)
        out['rate'] = float(fr[band][np.argmax(F[band])])
        out['periodvar'] = float(per[good].std() / per[good].mean()) if good.sum() > 3 else np.nan
        out['extentvar'] = float(amp.std() / (amp.mean() + 1e-9))
    # the overtones, frame by frame
    N = 4096; H = 1024; w = np.hanning(N); n = (len(s) - N) // H
    if n < 6: return out
    S = np.abs(np.fft.rfft(np.stack([s[i * H:i * H + N] * w for i in range(n)]), axis=1)) ** 2; hz = sr / N
    tf = np.interp(np.arange(n) * H / sr + N / 2 / sr, np.arange(len(f0)) * 0.01 + 0.032, np.where(ok, f0, np.median(f0[ok])))
    top = int(min(12, 0.45 * sr / f)); P = np.zeros((n, top)); tone = np.zeros(n); alln = np.zeros(n)
    for i in range(n):
        lo, hi = int(1000 / hz), int(5000 / hz); alln[i] = S[i, lo:hi].sum(); mask = np.zeros(S.shape[1], bool)
        for h in range(1, int(0.48 * sr / tf[i]) + 1):
            c = h * tf[i] / hz; i0 = int(c * 0.97) - 1; i1 = int(c * 1.03) + 2; i1 = min(i1, S.shape[1]); k = i0 + int(np.argmax(S[i, i0:i1]))
            if h <= top: P[i, h - 1] = S[i, max(0, k - 2):k + 3].sum()
            mask[max(0, k - 3):k + 4] = True
        tone[i] = S[i, lo:hi][mask[lo:hi]].sum()
    L = 10 * np.log10(P + 1e-15); tot = 10 * np.log10(P.sum(axis=1) + 1e-15)
    strong = L.mean(axis=0) > L.mean(axis=0).max() - 40
    rel = L[:, strong] - tot[:, None]
    out['overtones'] = float(np.median(rel.std(axis=0)))                     # how much an overtone moves against the whole, dB
    cen = (P * np.arange(1, top + 1)).sum(axis=1) / (P.sum(axis=1) + 1e-15); out['bright'] = float(1200 * np.log2(cen / cen.mean()).std())
    out['nottone'] = float(10 * np.log10((alln - tone).sum() / (tone.sum() + 1e-15) + 1e-9))
    return out
def table(rows):
    keys = ['range', 'levelsd', 'extent', 'rate', 'periodvar', 'extentvar', 'drift', 'overtones', 'bright', 'nottone']
    return " ".join(f"{np.nanmedian([r.get(k, np.nan) for r in rows]):7.2f}" for k in keys) + "   course " + " ".join(f"{v:.0f}" for v in np.median([r['course'] for r in rows], axis=0))
print(f"{'':44s}   range levelsd extent    rate  per.var ext.var   drift overton. bright  not-tone")
print(f"{'':44s}      dB      dB  cents      Hz                    cents      dB   cents   dB")
notes = {}
for part in ("Vl1", "Vl2", "Vla", "Vlc"):
    x, sr = read(Q + part + ".wav"); notes[part] = held(part)
    rows = [m for m in (measure(x, sr, *n) for n in notes[part]) if m]
    print(f"{'recorded ' + part:44s} {table(rows)}")
    notes[part] = notes[part][:14]
allnotes = [n for part in notes for n in notes[part]]
OFF = dict(fxDlOn=0, fxChOn=0, fxPhOn=0, fxDistOn=0, fxRvOn=0, fxRvMix=0, fxEOn=0, fxCompOn=0, gateOn=0, acStage=0)
def ours(arg):
    name, _, sets = arg.partition("="); over = dict(OFF)
    if sets: over.update({k: float(v) for k, v in (a.split("=") for a in sets.split(","))})
    t = 0.2; seq = []; where = []
    for on, off, key in allnotes: seq.append((t, off - on, key, .7)); where.append((t, t + off - on, key)); t += off - on + 1.0
    x = benchlib.play(seq, t + 0.5, over, PRESET).mean(axis=1)
    rows = [m for m in (measure(x, 48000, *n) for n in where) if m]
    return f"{name[:44]:44s} {table(rows)}"
for line in benchlib.side_by_side(ours, sys.argv[3:] or ["as it is"]): print(line)
