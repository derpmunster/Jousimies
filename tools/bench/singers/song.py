# A line as one recorded singer of VocalSet sang it (zenodo 1442513), with the notes that Annotated VocalSet has written down
# (zenodo 7061507; both CC BY 4.0, measured and never heard in the plugin), and the same notes sung by the plugin.
import csv, os, subprocess, tempfile, zipfile, io, sys, numpy as np
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'scores', 'players'))
from hear import read
RATE = 48000
REF = os.environ.get('SINGERS', '/home/user/ref')
TYPE = dict(m8=1, m10=1, m5=2, m2=2, m7=2, m1=3, m4=3, m3=3, m11=3, m6=3, m9=4, f3=6, f8=6, f4=6, f1=6, f7=7, f9=7, f2=7, f5=7, f6=7)      # (voiceType: by where the ring of the voice lies, docs/V08_CHANT_NOTES.md)
VOWEL = dict(a=97, e=98, i=99, o=100, u=101)
KINDS = {'Slow_Legato_Forte': (.75, 8), 'Slow_Legato_Piano': (.3, 8), 'MoltoVibrato': (.55, 12), 'Slow_MoltoVibrato': (.55, 12), 'StraightTone': (.5, 0), 'Slow_StraightTone': (.5, 0)}      # (how hard, and Choir Vibrato)
SETTINGS = dict(voiceSingers=1, voiceSection=0, voiceStage=0, voiceBreath=.2, voiceHuman=.5, voiceMouth=.55, voiceChantLength=1.0, voiceChantKeys=0, velSens=0, choirVibrato=8, fxRvOn=0, fxDlOn=0, fxEOn=0, fxCompOn=0, voiceRegister=0)
def songs():
    """File name: who, technique, music, vowel, its notes."""
    out = {}
    for r in csv.DictReader(open(REF + '/avs/Annotated VocalSet/extended 1/all files.csv', encoding='utf-8-sig'), skipinitialspace=True):
        s = out.setdefault(r['File Name'], dict(who=r['Singer Name'], technique=r['Technique'], music=r['Music Type'], vowel=r['Vowel'], seconds=float(r['Total Duration']), rows=[])); s['rows'].append(r)
    for k, s in out.items():
        s['name'] = k
        s['notes'] = []; bad = 0
        for i, r in enumerate(s['rows']):
            if r['Type'] != 'Sound': continue
            try: key = float(r['Shifted MIDI code'] or 'nan'); f = float(r['Average F0 in range of STD']); g = 12 * np.log2(f / 440) + 69
            except ValueError: bad += 1; continue
            try: want = int(float(r['Ground Truth MIDI code']))
            except ValueError: bad += 1; continue
            on, off = float(r['Start time']), float(r['End time'])
            if i and s['rows'][i - 1]['Type'] == 'Transition' and s['notes']: mid = (float(s['rows'][i - 1]['Start time']) + float(s['rows'][i - 1]['End time'])) / 2; s['notes'][-1]['off'] = on = mid
            s['notes'].append(dict(on=on, off=off, key=want, hz=f, off_by=g - want))
        s['fits'] = bad == 0 and len(s['notes']) > 0 and np.std([n['off_by'] for n in s['notes']]) < 0.5
    return out
def sung(program, bank, s, values, who=0, early=0.06):
    """The plugin sings the notes of s: mono, 48 kHz. who: another singer of the same kind for every number."""
    f = tempfile.mkdtemp(); p, o = f + '/p.txt', f + '/o.f32'; N = s['notes']
    with open(p, 'w') as h:
        for k in range(who): h.write('n 0 0.05 %d 0.0005\n' % (40 + k))      # (notes nobody hears: they take a voice each, so that somebody else sings)
        for i, n in enumerate(N):
            legato = i + 1 < len(N) and N[i + 1]['on'] - n['off'] < 0.03; h.write('n %.4f %.4f %d 0.8\n' % (max(0, n['on'] - early) + .2, n['off'] - n['on'] + (0.0 if legato else early * .5), n['key']))
        h.write('e %.3f\n' % (N[-1]['off'] + 1.0))
    hard, swing = KINDS[s['technique']]; v = {**SETTINGS, 'voiceType': TYPE[s['who']], 'voiceChant': VOWEL.get(s['vowel'], 97), 'voiceEffort': hard, 'choirVibrato': swing, **values}
    for i in range(2, 17): v['voiceChant%d' % i] = 0
    subprocess.run([program, bank, 'Tenor Fortu', p, o] + ['%s=%g' % kv for kv in v.items()], check=True, stdout=subprocess.DEVNULL, env=dict(os.environ, SEED=str(sum(map(ord, s['name'])) if 'name' in s else 0)))      # (SEED: only a program built to be tuned reads it)
    x = np.fromfile(o, np.float32).astype(np.float64)[int(.2 * RATE):]; os.remove(p); os.remove(o); os.rmdir(f); return x
def heard(s, name):
    x, sr = read(REF + '/wav/' + name + '.wav'); n = int(len(x) * RATE / sr); X = np.fft.rfft(x); m = n // 2 + 1; Y = np.zeros(m, complex); k = min(m, len(X)); Y[:k] = X[:k]; return np.fft.irfft(Y, n) * n / len(x)
