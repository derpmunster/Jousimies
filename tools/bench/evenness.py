# How even is each instrument along its range? The loudest 50 ms of every semitone, one after the other in one engine
# (a new engine for every note would give every note the same players: one draw, not many).
#   python3 tools/bench/evenness.py [ways of playing, default 0,1,2,3,4,5,6,7,8] [players, default 1] [human, default 0]
from benchlib import *

ways = [int(a) for a in (sys.argv[1] if len(sys.argv) > 1 else "0,1,2,3,4,5,6,7,8").split(",")]
players = int(sys.argv[2]) if len(sys.argv) > 2 else 1; human = float(sys.argv[3]) if len(sys.argv) > 3 else 0.0; GAP = 1.3
def levels(job):
    way, (instrument, low, high) = job; notes = range(low, high + 1)
    x = play([(.1 + GAP * i, .7, n, .75) for i, n in enumerate(notes)], .1 + GAP * len(notes),
             dict(ACOUSTIC, acArticulation=way, acInstrument=instrument, acPlayers=players, acHuman=human, acVibrato=0, spread=0, velSens=1, ampAttack=.15))
    return np.array([loudness(x[int((.08 + GAP * i) * 48000):int((.08 + GAP * (i + 1)) * 48000)], window=.05, step=.01).max() for i in range(len(notes))])
SETS = [(4, 28, 60), (3, 36, 76), (2, 48, 84), (1, 55, 100), (0, 28, 96)]; jobs = [(way, s) for way in ways for s in SETS]
for (way, (instrument, low, high)), v in zip(jobs, side_by_side(levels, jobs)):
    m = np.median(v); print(f"{ARTICULATIONS[way]:14s} {INSTRUMENTS[instrument]:9s} notes {low} to {high}: median {m:6.1f} dB, {v.min() - m:+5.1f} .. {v.max() - m:+5.1f}")
