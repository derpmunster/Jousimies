# Looks for the settings of the plugin's player that come nearest to a recorded one: one setting at a time, the best kept.
# python3 -I settle.py <match program> <bank> "<sound>" part.json track.npz recording.wav <seconds> <instrument 1..4> [parameter=value held ...]
import os, sys, json, numpy as np
from multiprocessing import Pool
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from matching import *
TRY = dict(acBow=(0, .15, .3, .45, .6, .75, .9), acPosition=(0, .15, .3, .45, .6, .75, .9), acViolin=(0, 1, 2), acStrings=(0, 1, 2, 3), acBody=(0, .3, .6, 1), acRosin=(0, .2, .4, .6, .8, 1),
           acTexture=(0, .33, .66, 1), acStage=(0, .15, .35, .6), acSolo=(0, .4, .8, 1), acMovement=(0, .25, .5, .75, 1), acHuman=(0, .3, .6, .8, 1), acSize=(-.5, -.25, 0, .25, .5), acMute=(0, .15, .3, .5), atVibrato=(10,))
part = None
def cost(v):
    r = part.score(part.matched(v, 1), pitch=False); return r['rest'] + 0.6 * r['colour'] + abs(r['moveA'] - r['moveB']), r
def go(a): return cost(a)
if __name__ == '__main__':
    part = Part(*sys.argv[1:7], float(sys.argv[7])); held = {a.split('=')[0]: float(a.split('=')[1]) for a in sys.argv[9:]}
    v = dict(acInstrument=int(sys.argv[8]), **held); keys = [k for k in TRY if k not in held and not (k == 'acViolin' and v['acInstrument'] != 1)]
    with Pool(4) as pool:
        best, r = cost(v); print('at first', round(best, 2), say(r), flush=True)
        for turn in range(2):
            was = best
            for k in keys:
                c = [{**v, k: x} for x in TRY[k]]; got = pool.map(go, c); i = int(np.argmin([g[0] for g in got]))
                if got[i][0] < best - 0.01: best, r, v = got[i][0], got[i][1], c[i]
            print('turn', turn + 1, round(best, 2), json.dumps(v), flush=True)
            if was - best < 0.05: break
    r = part.score(part.matched(v)); print(say(r)); print('   colour:', ' '.join('%+.0f' % b for b in r['bands']))
