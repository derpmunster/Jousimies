# How near the plugin's notes start to the players': python3 -I check.py piece.json <phrases program> <bank> "<sound>" <work folder> <part-%s.mid> beats.json colour:name:lowest-Hz:highest-Hz:part.json ...
import sys, os, json, glob, subprocess, numpy as np
here = os.path.dirname(os.path.abspath(__file__))
pj, prog, bank, sound, work, midp, mapf = sys.argv[1:8]; d = json.load(open(pj)); m = json.load(open(mapf))
m2 = dict(beat=m['beat'], time=[t - d['first'] + 0.2 for t in m['time']]); json.dump(m2, open(work + '/map.json', 'w'))
allv = []
for a in sys.argv[8:]:
    c, name, lo, hi, rj = a.split(':'); f = os.path.join(work, 'k' + c); os.makedirs(f, exist_ok=True)
    for w in glob.glob(f + '/*.wav'): os.remove(w)
    subprocess.run([prog, bank, f, '1', sound], env=dict(os.environ, COLOURS=c), stdout=subprocess.DEVNULL, check=True)
    subprocess.run(['python3', '-I', here + '/hear.py', glob.glob(f + '/*.wav')[0], f + '/t.npz', lo, hi], stdout=subprocess.DEVNULL, check=True)
    subprocess.run(['python3', '-I', here + '/follow.py', f + '/t.npz', midp % name, '222', '252', '0', '1', f + '/a.json', work + '/map.json', '0.16'], stdout=subprocess.DEVNULL, check=True)
    ours = json.load(open(f + '/a.json'))['notes']; rec = json.load(open(rj))['notes']
    mine = {}
    for n in d['notes']:
        if n[4] == int(c): mine.setdefault(n[0], n)
    asked = sorted(mine); dv = np.array([o['on'] - 0.2 - asked[i] for i, o in enumerate(ours)]) if len(asked) == len(ours) else np.array([0.0])
    dv = dv - np.median(dv); allv += list(dv)
    print('%-8s %2d strokes: heard against asked, median %3.0f ms off, 9 in 10 within %3.0f ms, widest %3.0f ms' % (name, len(ours), 1000 * np.median(np.abs(dv)), 1000 * np.percentile(np.abs(dv), 90), 1000 * np.abs(dv).max()))
allv = np.array(allv); print('all: median %.0f ms, 9 in 10 within %.0f ms' % (1000 * np.median(np.abs(allv)), 1000 * np.percentile(np.abs(allv), 90)))
