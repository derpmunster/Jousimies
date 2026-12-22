# The hiss of the bow under one steady player, against the tone, for every instrument.
#   python3 tools/bench/noise.py [rosin, default 0.5] [id=value ...]
from benchlib import *

rosin = float(next((a for a in sys.argv[1:] if "=" not in a), .5)); over = dict(a.split("=") for a in sys.argv[1:] if "=" in a)
def under(job):
    instrument, note = job
    x = play([(.1, 8.0, note, .75)], 8.4, {**ACOUSTIC, **dict(acPlayers=1, acHuman=0, acVibrato=0, acInstrument=instrument, spread=0, acRosin=rosin), **over})
    return 10 * np.log10(np.mean([10 ** (noise_under_tone(x[72000:360000, c], hz(note)) / 10) for c in (0, 1)]))
RANGES = ((4, (28, 33, 40, 45, 52)), (3, (36, 43, 48, 55, 60, 67)), (2, (48, 55, 60, 67, 72, 79)), (1, (55, 62, 69, 76, 81, 88)))
found = dict(zip([(i, n) for i, notes in RANGES for n in notes], side_by_side(under, [(i, n) for i, notes in RANGES for n in notes])))
for i, notes in RANGES: print(f"{INSTRUMENTS[i]:8s} Rosin {100 * rosin:.0f} %:  " + "   ".join(f"note {n}: {found[i, n]:.1f} dB" for n in notes))
