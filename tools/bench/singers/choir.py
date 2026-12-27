# Four singers of a part: ours against the sections of a recorded choir (Choral Singing Dataset, zenodo 1286570, CC BY 4.0: every singer has a
# microphone, four of them added up are a section). Their long notes are found in the recording itself, ours sing the same notes, and the forest of
# other.py tells the two apart half a second at a time. The yardstick: one recorded section against the others.
# python3 choir.py [parameter=value,... ...]     ONE=1: single singers of the choir instead of sections     MATCH, BANK as in tell.py
import os, sys, glob, soundfile, numpy as np
from multiprocessing import Pool
import tell, song, figures, other
RATE = 48000; WHERE = os.environ.get('CHOIR', '/home/user/ref/csd'); PARTS = {'Soprano': ('f', 1), 'ContraAlt': ('f', 3), 'enor': ('m', 5), 'Bajos': ('m', 7)}
def sections():
    out = {}
    for f in sorted(glob.glob(WHERE + '/*.wav')):
        b = os.path.basename(f); part = next(p for p in PARTS if p in b); out.setdefault((b.split('_')[0], part), []).append(f)
    return out
def singers(files):
    def make():
        x = []
        for f in files:
            y, sr = soundfile.read(f, dtype='float64', always_2d=True); y = y.mean(1); n = int(len(y) * RATE / sr); Y = np.fft.rfft(y); x.append((np.fft.irfft(np.r_[Y, np.zeros(max(0, n // 2 + 1 - len(Y)))][:n // 2 + 1], n) * n / len(y)).astype(np.float32))
        n = min(map(len, x)); return np.array([y[:n] for y in x])
    return tell.cached(('choir', files), make)
def notes_of(files):
    """The long notes: where all of them stay within half a semitone of one key."""
    def make():
        p = np.array([figures.pitch(x.astype(float), 75, 1000) for x in singers(files)]); f0, cl = p[:, 0], p[:, 1]; k = 69 + 12 * np.log2(f0 / 440); mid = np.median(k, 0); out = []; a = None
        z = np.exp(2j * np.pi * mid[np.median(cl, 0) > .8]); tune = np.angle(z.mean()) / 2 / np.pi; key = np.rint(mid - tune); ok = (np.abs(k - tune - key) < .6).mean(0) >= .74; ok &= np.median(cl, 0) > .6
        for i in range(len(key) + 1):
            if a is not None and (i == len(key) or not ok[i] or key[i] != key[a]):
                if (i - a) * .005 > .7: out.append(dict(on=a * .005, off=i * .005, key=int(key[a]), hz=440 * 2 ** ((key[a] + tune - 69) / 12)))
                a = None
            if a is None and i < len(key) and ok[i]: a = i
        return out
    return tell.cached(('choir notes 2', files), make)
def one(a):
    (piece, part), files, values = a; N = notes_of(files); me = os.path.getmtime(__file__), os.path.getmtime(other.__file__); alone = os.environ.get('ONE') == '1'; mix = lambda: singers(files).astype(float)
    def recorded():
        q = []
        for x in (mix() if alone else mix().sum(0, keepdims=True)):
            for n in N: s = x[max(0, int((n['on'] - .1) * RATE)):int((n['off'] + .1) * RATE)]; m = dict(n, on=.1, off=.1 + n['off'] - n['on']); q += other.rows(s / np.sqrt(np.mean(s ** 2)), [m])
        return q
    def ours(v):
        q = []; t = .1; M = []
        for n in N: M.append(dict(n, on=t, off=t + n['off'] - n['on'])); t = M[-1]['off'] + .5
        for w in range(5):
            m = M[w::5]; o = m[0]['on'] - .1; m = [dict(n) for n in m]; t = .1
            for n in m: d = n['off'] - n['on']; n['on'] = t; n['off'] = t + d; t += d + .4
            s = dict(who='f1' if PARTS[part][0] == 'f' else 'm1', technique='StraightTone', vowel='a', notes=m, name='%s %s %d' % (piece, part, w)); x = song.sung(tell.MATCH, tell.BANK, s, {'voiceType': PARTS[part][1], 'voiceChant': 97 + w, 'voiceSingers': 1 if alone else 4, 'voiceEffort': .5, 'choirVibrato': 8, **v}, w)
            for n in m: y = x[int((n['on'] - .1) * RATE):int((n['off'] + .1) * RATE)]; q += other.rows(y / np.sqrt(np.mean(y ** 2)), [dict(n, on=.1, off=.1 + n['off'] - n['on'])])
        return q
    env = sorted((a, b) for a, b in os.environ.items() if (a[0] == 'k' and a[1:2].isupper()))
    return PARTS[part][0], piece + ' ' + part, [tell.cached(('section', files, alone, me), recorded)] + [tell.cached(('our section', piece, part, alone, sorted(v.items()), env, me, tell.STAMP, os.path.getmtime(tell.MATCH)), lambda: ours(v)) for v in values]
def clean(q, c):
    """Under the lowest note of a woman her microphone hears the basses next to her: those bands are left out."""
    if c == 'f': q = q.copy(); q[:, [j for j in range(q.shape[1]) if (j % 20 if j < 80 else j - 80 if j < 99 else j - 99) < 5]] = 0
    return q
if __name__ == '__main__':
    V = [dict((q.split('=')[0], float(q.split('=')[1])) for q in a.split(',') if q) for a in sys.argv[1:] or ['']]; S = sections()
    with Pool(4) as p:
        p.map(notes_of, S.values(), chunksize=1); R = p.map(one, [(k, f, V) for k, f in S.items()], chunksize=1); jobs = []; names = []
        for c, nm in (('m', 'men'), ('f', 'women')):
            get = lambda j: (clean(np.array([r for s, w, q in R if s == c for r in q[j]]), c), np.array([w for s, w, q in R if s == c for r in q[j]])); A, wa = get(0)
            for w in sorted(set(wa)): jobs.append((A[wa != w], wa[wa != w], A[wa == w], wa[wa == w])); names.append((nm, 'one recorded section'))
            for j, v in enumerate(V): jobs.append((A, wa, *get(j + 1))); names.append((nm, str(v)))
            print(nm, len(A), 'half seconds')
        P = p.starmap(other.told, jobs, chunksize=1)
        for n in dict.fromkeys(names): i = np.mean([x[1] for x, m in zip(P, names) if m == n], 0); print(*n, '%.0f %%  ' % np.median([x[0] for x, m in zip(P, names) if m == n]), other.leads(i) if '{' in n[1] else '')
