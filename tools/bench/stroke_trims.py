# Evens the short strokes out: plays every second note of every instrument many times (bowed, plucked and struck with
# the wood), reads how loud each comes out, and writes what is missing into Source/DSP/AcousticStrokeTrims.h.
#   JOUSIMIES_BENCH=build/bench python3 tools/bench/stroke_trims.py            measures and writes
#   JOUSIMIES_BENCH=build/bench python3 tools/bench/stroke_trims.py --check    only measures: how far the notes are apart
# Run it after a change to the strings, the boxes or the strokes; build the bench again; run it once more (what it finds
# comes on top of what the header holds). Every note is brought to the level of LEVELS, where its kind of stroke is as
# loud as it should be against the held notes; how loud one stroke is against another stands in AcousticNote::kStrokeLevel.
import re, sys
from benchlib import *

HEADER = REPO / "Source" / "DSP" / "AcousticStrokeTrims.h"
KINDS  = {"bowed": (1, 2), "plucked": (4,), "struck": (8,)}                          # the articulations each is measured on
LEVELS = {"bowed": -27.8, "plucked": -27.9, "struck": -32.0}                         # dB, the loudest 50 ms at velocity .75
RANGES = [("basses", 4, 28, 14), ("cellos", 3, 36, 21), ("violas", 2, 48, 21), ("violins", 1, 55, 23)]      # the lowest note, how many
MOST, TIMES, GAP, SR = 24, 6, 1.0, 48000

def loudest(x, start):
    """The loudest 50 ms of the stroke that starts there, in dB."""
    w = int(.05 * SR); a = int(start * SR); p = np.r_[0, np.cumsum((x[a:a + int(.4 * SR)] ** 2).mean(1))]
    return 10 * np.log10(((p[w:] - p[:-w]) / w).max() + 1e-12)

def measure(job):
    how, players, (_, instrument, low, count) = job
    notes = [low + 2 * i for i in range(count)]
    rows  = [(.05 + GAP * (k * count + i), .3, n, .75) for k in range(TIMES) for i, n in enumerate(notes)]
    x = play(rows, rows[-1][0] + 1.5, dict(ACOUSTIC, acPlayers=players, acInstrument=instrument, acArticulation=how), sr=SR)
    return np.array([loudest(x, r[0]) for r in rows]).reshape(TIMES, count)

jobs = [(how, players, r) for hows in KINDS.values() for how in hows for players in (1, 4) for r in RANGES]
got  = dict(zip([(how, players, r[0]) for how, players, r in jobs], side_by_side(measure, jobs)))
found = {}
for kind, hows in KINDS.items():
    level = {r[0]: np.mean([got[how, players, r[0]].mean(0) for how in hows for players in (1, 4)], 0) for r in RANGES}
    mean  = np.mean([v.mean() for v in level.values()])
    found[kind] = {name: LEVELS[kind] - v for name, v in level.items()}
    own = np.mean([got[how, players, r[0]].std(0).mean() for how in hows for players in (1, 4) for r in RANGES])
    print(f"{kind:8s} mean {mean:6.1f} dB, notes apart by {np.concatenate(list(level.values())).std():.2f} dB (sd), one stroke from the next by {own:.2f}; "
          + ", ".join(f"{n} {v.mean() - mean:+.1f} +- {v.std():.1f}" for n, v in level.items()))
if "--check" in sys.argv: raise SystemExit

old = {}
if HEADER.exists():
    text = HEADER.read_text(encoding="utf-8")
    for kind, block in re.findall(r"\{\s*// (\w+)\n(.*?)\n    \}", text, re.S):
        old[kind] = [[float(v) for v in re.findall(r"-?\d+\.\d+", row)] for row in block.splitlines()]
rows = []
for kind in KINDS:
    lines = []
    for f, (name, _, _, count) in enumerate(RANGES):
        before = np.array(old[kind][f][:count]) if kind in old else np.zeros(count)
        now    = before + found[kind][name]
        now    = np.r_[now, np.full(MOST - count, now[-1])]
        lines.append("        { " + ", ".join(f"{v:.1f}f" for v in now) + " },     // " + name)
    rows.append("    {   // " + kind + "\n" + "\n".join(lines) + "\n    }")
HEADER.write_text(f"""/*
  ==============================================================================
    Jousimies - AcousticStrokeTrims.h

    How much louder (in dB) every second note of an instrument has to be in a
    short stroke for all of them to come out equally loud. No box gives out all
    notes alike; what the rules in AcousticStrokes.h expect of it gets most of the
    way, this is the rest, measured on the finished sound.

    Written by tools/bench/stroke_trims.py. Do not edit by hand.
  ==============================================================================
*/
#pragma once

namespace jousimies::dsp
{{

struct StrokeTrims
{{
    static constexpr int   kNotes = {MOST};                                       // every second semitone, from kFrom on
    static constexpr float kFrom[4] = {{ {", ".join(f"{r[2]}.0f" for r in RANGES)} }};
    static constexpr float kDb[3][4][kNotes] = {{
{(","+chr(10)).join(rows)}
    }};
}};

}} // namespace jousimies::dsp
""", encoding="utf-8")
print("written:", HEADER.relative_to(REPO))
