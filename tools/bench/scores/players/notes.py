# The notes of a piece as its players played them: python3 -I notes.py piece.json colour:part.json ...   (the files of follow.py)
import sys, json, numpy as np
out = sys.argv[1]; parts = [(int(a.split(':')[0]), json.load(open(a.split(':')[1]))) for a in sys.argv[2:]]
together = {}
for c, d in parts:
    for n in d['notes']: together.setdefault(round(n['at'] * 8) / 8, []).append(n['on'])
first = min(n['on'] for c, d in parts for n in d['notes'])
notes = []; kept = 0; mended = []
for c, d in parts:
    ns = d['notes']
    for i, n in enumerate(ns): n['touch'] = i + 1 < len(ns) and ns[i + 1]['on'] - n['off'] < 0.04
    i = 0
    while i < len(ns):                                      # a row of the same note in the same length (portato): its strokes are evenly apart, give or take 70 ms
        j = i
        while j + 1 < len(ns) and ns[j + 1]['keys'] == ns[i]['keys'] and ns[j + 1]['len'] == ns[i]['len'] and abs(ns[j + 1]['at'] - ns[j]['at'] - ns[i]['len']) < 1e-3: j += 1
        if j - i >= 2:
            row = ns[i:j + 1]; a, b = np.polyfit([x['at'] for x in row], [x['on'] for x in row], 1); mid = float(np.median([x['off'] - x['on'] for x in row]))
            for x in row:
                fit = a * x['at'] + b; ln = x['off'] - x['on']
                if abs(x['on'] - fit) > 0.07: x['on'] = float(fit); x['off'] = x['on'] + ln; mended.append(x['at'])
                if x['off'] - x['on'] < 0.6 * mid: x['off'] = x['on'] + mid
            for x, y in zip(row, row[1:]): x['off'] = min(x['off'], y['on'] - 0.04); x['touch'] = False
        i = j + 1
    for n in ns:                                            # players who have the same beat are within 35 ms of each other's middle
        mid = float(np.median(together[round(n['at'] * 8) / 8])); was = n['on']
        if len(together[round(n['at'] * 8) / 8]) > 1: n['on'] = float(np.clip(n['on'], mid - 0.035, mid + 0.035))
        n['off'] += n['on'] - was; kept += was != n['on']
    for i, n in enumerate(ns):
        nxt = ns[i + 1] if i + 1 < len(ns) else None
        on, off = n['on'], max(n['off'], n['on'] + 0.08)
        if nxt is not None:
            off = min(off, nxt['on'])
            if n['touch']: off = nxt['on'] + 0.06 if nxt['keys'] != n['keys'] else nxt['on'] - 0.04     # a slur overlaps; the same note again is a new stroke
        rel = n['mean']
        vel = 0.85 + (rel / 40.0 if rel < 0 else rel * 0.02)
        for k in n['keys']: notes.append([round(on - first, 4), round(off - on, 4), k, round(float(np.clip(vel, 0.3, 1.0)), 2), c])
notes.sort()
json.dump(dict(first=first, notes=notes, levels=[]), open(out, 'w'))
print(len(mended), 'strokes of portato rows set evenly;', len(notes), 'notes,', kept, 'starts drawn to the others; lasts', round(max(n[0] + n[1] for n in notes), 2), 's; velocities', min(n[3] for n in notes), 'to', max(n[3] for n in notes))
