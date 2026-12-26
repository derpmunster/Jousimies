# Plays a part of a recorded piece with the plugin's own player, as loud as the recorded one from moment to moment, and
# says how close it is (closeness.py). A module, and a program:
# python3 -I matching.py <match program> <bank> "<sound>" part.json track.npz recording.wav <seconds> [parameter=value ...]
import os, sys, json, subprocess, tempfile, numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hear import read, track; from closeness import *
EARLY = float(os.environ.get('EARLY', 0.0))      # (seconds: how long the plugin takes from the key to the note; a player's note is timed where it is heard)
DRY = dict(fxRvOn=0, fxCompOn=0, fxELoCut=20, fxELoG=0, velSens=0.0, acPlayers=1, acSection=0)
def level(x, hop=0.01):
    w = int(0.064 * RATE); h = int(hop * RATE); n = (len(x) - w) // h; c = np.concatenate([[0], np.cumsum(x.astype(np.float64) ** 2)]); i = np.arange(n) * h
    return 10 * np.log10((c[i + w] - c[i]) / w + 1e-12)
class Part:
    def __init__(s, program, bank, sound, part, npz, wav, seconds, lo=60.0, hi=2400.0):
        s.program, s.bank, s.sound = program, bank, sound; ns = [n for n in json.load(open(part))['notes'] if n['off'] < seconds - 1.0]
        x, sr = read(wav, seconds); s.rec = x if sr == RATE else np.interp(np.arange(int(len(x) * RATE / sr)) * sr / RATE, np.arange(len(x)), x)
        s.lo, s.hi = lo, hi; d = np.load(npz); s.f0, s.cl = d['f0'], d['cl']; s.notes = []
        for i, n in enumerate(ns):
            on, off = n['on'], max(n['off'], n['on'] + 0.08); nx = ns[i + 1] if i + 1 < len(ns) else None
            if nx: off = min(off, nx['on'])
            touch = nx is not None and nx['on'] - off < 0.04 and nx['keys'] != n['keys']
            if touch and s.dip(nx['on']) > 5.0: touch = False; off = max(on + 0.06, nx['on'] - float(os.environ.get('GAP', 0.015)))      # (the bow turned there: not a slur)
            s.notes.append(dict(on=on, off=off, keys=n['keys'], held=off - on + (0.06 if touch else 0.0), good=n['fits'] > 0.7 and len(n['keys']) == 1 and off - on > 0.12, vel=float(np.clip(0.85 + n['mean'] / 40.0, 0.3, 1.0))))
        s.end = s.notes[-1]['off'] + 0.6; s.spr = spectra(s.rec[:int((s.end + 0.2) * RATE)]); s.lr = level(s.rec); s.noise = hiss(s.spr); s.inn = np.zeros(int(s.end / 0.01), bool)
        for n in s.notes: s.inn[int((n['on'] + 0.03 - 0.032) / 0.01):int((n['off'] - 0.032) / 0.01)] = True
    def dip(s, at):
        """How far the recorded level falls between the note before and the one that begins at this second (dB)."""
        w = int(0.02 * RATE); h = int(0.0025 * RATE); a = max(0, int((at - 0.1) * RATE)); y = s.rec[a:a + int(0.22 * RATE)].astype(np.float64) ** 2; c = np.concatenate([[0], np.cumsum(y)]); i = np.arange((len(y) - w) // h) * h
        e = 10 * np.log10((c[i + w] - c[i]) / w + 1e-12); t = i / RATE - 0.09; b, m, l = e[t < -0.04], e[(t > -0.06) & (t < 0.07)], e[t > 0.03]
        return float(min(b.max(), l.max()) - m.min()) if len(b) and len(m) and len(l) else 0.0
    def play(s, values, line=None):
        f = tempfile.mkdtemp(); p = os.path.join(f, 'p.txt'); o = os.path.join(f, 'o.f32')
        with open(p, 'w') as h:
            for n in s.notes:
                for k in n['keys']: h.write('n %.4f %.4f %d %.3f\n' % (max(0.0, n['on'] - EARLY), n['held'], k, n['vel']))
            if line is not None:
                for i in range(0, len(line), 2): h.write('l %.3f %.4f\n' % (max(0, i * 0.01 + 0.032 - 0.01), 10 ** (line[i] / 40)))
            h.write('e %.3f\n' % s.end)
        subprocess.run([s.program, s.bank, s.sound, p, o] + ['%s=%g' % kv for kv in {**DRY, **values}.items()], check=True, stdout=subprocess.DEVNULL)
        x = np.fromfile(o, np.float32); os.remove(p); os.remove(o); os.rmdir(f); return x
    def matched(s, values, rounds=2):
        """The part as loud as the recorded player at every moment (the expression of the part does it, 0 to -36 dB)."""
        sm = lambda v: np.convolve(np.pad(v, 4, 'edge'), np.ones(9) / 9, 'valid'); line = None; N = len(s.inn)
        want = sm(s.lr)[:N]; want = np.pad(want, (0, N - len(want)), 'edge')
        for _ in range(rounds):
            x = s.play(values, line); have = sm(level(x)); have = np.pad(have, (0, max(0, N - len(have))), 'edge')[:N]
            was = line if line is not None else np.zeros(N); need = want - (have - was); idx = np.nonzero(s.inn)[0]
            need = np.interp(np.arange(N), idx, need[idx]); line = np.clip(need - np.percentile(need[idx], 98), -36, 0)
        return s.play(values, line)
    def score(s, x, pitch=True):
        sp = spectra(np.pad(x, (0, W))); A = []; B = []; good = [n for n in s.notes if n['good']]
        for n in good: A.append(note_of(sp, n['on'], n['off'] - n['on'])); B.append(note_of(s.spr, n['on'], n['off'] - n['on']))
        r = compare(A, B, s.noise)
        if pitch:
            f0, cl, db = track(x.astype(np.float64), RATE, s.lo, s.hi); v = []
            for n in good:
                ln = n['off'] - n['on']
                if ln < 0.6: continue
                a = vibrato(f0, cl, n['keys'][0], n['on'], ln); b = vibrato(s.f0, s.cl, n['keys'][0], n['on'], ln)
                if a and b: v.append((n, a, b))
            r['vib'] = v
        return r
def say(r):
    t = 'tone %.2f (without the colour that stays %.2f)  colour %.2f  within %.2f (moves %.2f, player %.2f)  level %.2f' % (r['tone'], r['rest'], r['colour'], r['within'], r['moveA'], r['moveB'], r['level'])
    if r.get('vib'):
        q = lambda k, i: np.array([v[i][k] for v in r['vib']])
        t += '\n   vibrato of %d notes: depth %.1f cents (player %.1f), notes unlike by %.1f; rate %.2f (%.2f); wanders %.1f (%.1f); centre %+.1f (%+.1f)' % (len(r['vib']), np.median(q('depth', 1)), np.median(q('depth', 2)), np.median(np.abs(q('depth', 1) - q('depth', 2))), np.median(q('rate', 1)), np.median(q('rate', 2)), np.median(q('drift', 1)), np.median(q('drift', 2)), np.median(q('centre', 1)), np.median(q('centre', 2)))
    return t
if __name__ == '__main__':
    p = Part(*sys.argv[1:7], float(sys.argv[7])); v = {a.split('=')[0]: float(a.split('=')[1]) for a in sys.argv[8:]}
    r = p.score(p.matched(v)); print(say(r)); print('   colour, 100 Hz to 10 kHz:', ' '.join('%+.0f' % b for b in r['bands']))
