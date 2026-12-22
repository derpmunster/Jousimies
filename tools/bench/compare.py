# Is the sound the same? Plays the same notes on two benches and compares them sample for sample: held notes, chords
# and lines on all three violins and every instrument, dry, and then a chord through every Acoustic Strings preset.
#   python3 tools/bench/compare.py <old bench> <new bench> [limit in dB, default -100]
# (An old bench: `git worktree add /tmp/old <commit>`, then build this folder's bench.cpp with -I/tmp/old.)
from benchlib import *

if len(sys.argv) < 3: raise SystemExit("usage: compare.py <old bench> <new bench> [limit]")
OLD, NEW = sys.argv[1], sys.argv[2]; LIMIT = float(sys.argv[3]) if len(sys.argv) > 3 else -100.0
held = lambda notes, length: [(.15, length, n, .75) for n in notes]
SOFT = dict(ACOUSTIC, spread=.6, cutoff=12000, keyTrack=.3, ampAttack=.15, ampRelease=.35); ONE = dict(SOFT, acPlayers=1)
pad = [(.15 + 4 * i, 4.0, n, .75) for i, chord in enumerate(([48, 55, 60, 64], [48, 57, 60, 65], [50, 55, 59, 67], [48, 55, 64, 67])) for n in chord]
CASES = [("one violin, A4", ONE, held([69], 5.0), 6.2), ("one violin, A4, Vibrato 25 %", dict(ONE, acVibrato=.25), held([69], 5.0), 6.2),
         ("one violin, a line", ONE, [(.15 + 1.1 * i, 1.06, n, .75) for i, n in enumerate((55, 62, 71, 79, 86, 83, 79, 74))], 9.6),
         ("four violins, A4", SOFT, held([69], 5.0), 6.2), ("a pad", dict(SOFT, ampAttack=.5, ampRelease=.9), pad, 17.8),
         ("cellos, low C", dict(SOFT, acInstrument=3), held([36], 3.0), 4.0), ("basses, low E", dict(SOFT, acInstrument=4), held([28], 3.0), 4.0),
         ("two violas, a line", dict(SOFT, acInstrument=2, acPlayers=2), [(.1 + .5 * i, .45, 48 + 3 * i, .5 + .05 * i) for i in range(8)], 5.0),
         ("hard and soft, everything high", dict(ONE, acInstrument=1, acVibrato=1, acMovement=1, acTexture=1, acBow=.9), [(.1, 1.2, 55, 1.0), (1.5, 1.2, 76, .2)], 3.5),
         ("near the bridge, small, muted", dict(SOFT, acInstrument=1, acPosition=.9, acSize=-.6, acMute=.7, acHuman=.8), held([62, 69, 78], 2.0), 3.0)]
jobs  = [(f"{name} ({violin})", dict(over, acViolin=k), notes, seconds, BASE) for name, over, notes, seconds in CASES for k, violin in enumerate(("Full", "Smooth", "Bright"))]
jobs += [(name, {}, held([48, 55, 64], 1.6), 2.4, name) for name, _ in acoustic_presets()]

def difference(job):
    name, over, notes, seconds, preset = job
    a, b = (play(notes, seconds, over, preset, bow=preset != BASE, bench=bench) for bench in (OLD, NEW))
    return name, -999.0 if np.array_equal(a, b) else float(db(np.abs(a - b).max()) - db(np.abs(a).max()))
found = side_by_side(difference, jobs); other = [r for r in found if r[1] > -999.0]; bad = [r for r in other if r[1] > LIMIT]
for name, under in sorted(other, key=lambda r: -r[1]): print(f"  {name:44s} the largest difference is {under:7.1f} dB of the sound's peak")
print(f"{len(found)} sounds: {len(found) - len(other)} the same samples, {len(other) - len(bad)} within {LIMIT:g} dB, {len(bad)} different")
sys.exit(bool(bad))
