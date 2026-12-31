# Makes the chants of the choir equally loud: sings each of them, and either syllable of it alone, from the basses to the
# sopranos, by one singer and by a group on the stage, reads how loud they are to the ear, and writes what is missing into
# Source/DSP/ChantTrims.h.
#   JOUSIMIES_BENCH=build/bench python3 tools/bench/chant_trims.py            measures and writes
#   JOUSIMIES_BENCH=build/bench python3 tools/bench/chant_trims.py --check    only measures: how far they are apart
#   python3 tools/bench/chant_trims.py --new                                  a row of noughts for every chant that has none yet (nothing builds without)
# Run it after a change to the chants or their sounds; build the bench again; run it once more (what it finds comes on top of
# what the header holds). It takes about a minute.
import re, sys
from benchlib import *

HEADER = REPO / "Source" / "DSP" / "ChantTrims.h"
if "--new" in sys.argv:
    text = HEADER.read_text(encoding="utf-8"); have = len(re.findall(r"^        \{", text, re.M))
    HEADER.write_text(text.replace("\n    };\n};", "".join(f"\n        {{ 0.0f, 0.0f, 0.0f }},     // {name}" for name, _ in CHANTS[have:]) + "\n    };\n};"), encoding="utf-8")
    raise SystemExit(f"{len(CHANTS) - have} new rows")
LEADS  = [int(k) for k in re.findall(r'^    \{ "[^"]+",\s+(\d),', (REPO / "Source/DSP/ChantDirections.h").read_text(encoding="utf-8"), re.M)]      # which syllable of each chant leads
LIGHT  = float(re.search(r"kLightAlone = ([\d.]+)f", (REPO / "Source/DSP/VoicesChoir.h").read_text(encoding="utf-8"))[1])      # ... and how much softer the other one is meant to be, alone
assert len(LEADS) == len(CHANTS)
NOTES  = [40, 48, 56, 64, 72, 80]                       # the notes of the curve in the header
LEVEL  = -23.0                                          # where the middle of all chants stands, sung by the group
TIMES, GAP, SR = 2, .8, 48000
WHO    = {"one singer": dict(voiceSingers=1), "a group": dict(voiceSingers=4, voiceSection=4, voiceStage=.6)}
JOBS   = [(who, n, alone) for who in WHO for n, (_, sounds) in enumerate(CHANTS) for alone in ((False, True) if "-" in sounds else (False,))]      # alone: one syllable a key

def loudest(x):
    """The loudest fifth of a second, as the ear weighs it."""
    p = np.r_[0, np.cumsum((as_heard(x) ** 2).sum(1))]; w = int(.2 * SR)
    return 10 * np.log10((p[w:] - p[:-w]).max() / w + 1e-12)

def measure(job):
    """How loud it is on every note. Syllables alone take turns: the first, the second, the first again."""
    who, chant, alone = job
    order = [n for _ in range(1 if alone else TIMES) for n in NOTES for _ in range(1 + alone)]
    lasts = .1 if len(CHANTS[chant][1]) > 1 else .5     # (a word is over by itself; a vowel without one lasts as long as the key)
    x = play([(.05 + GAP * k, lasts, n, .8) for k, n in enumerate(order)], .1 + GAP * len(order), dict(CHOIR, **WHO[who], voiceChant=chant + 1, voiceChantKeys=int(alone)), sr=SR)
    v = np.array([loudest(x[int((.05 + GAP * k) * SR):int((.03 + GAP * (k + 1)) * SR)]) for k in range(len(order))])
    return [v[k::2] + (LIGHT if k != LEADS[chant] else 0) for k in (0, 1)] if alone else [v.reshape(TIMES, -1).mean(0)]

got = {}                                                # (who, chant, 0 the whole of it, 1 its first syllable, 2 the second): a level for every note
for (who, n, alone), v in zip(JOBS, side_by_side(measure, JOBS)): got.update({(who, n, k + alone): row for k, row in enumerate(v)})
curve  = {who: np.median([got[who, n, 0] for n in range(len(CHANTS))], 0) for who in WHO}
apart  = {who: np.array([got[who, n, 0] - curve[who] for n in range(len(CHANTS))]) for who in WHO}
for who in WHO:
    d = apart[who]
    print(f"{who}: over the notes {np.round(curve[who], 1)}, chants {d.mean(1).min():+.1f} to {d.mean(1).max():+.1f} dB around it (sd {d.mean(1).std():.1f}), one note of one chant 95 % within {np.percentile(abs(d), 95):.1f}")
    s = np.array([got[who, n, w] - curve[who] for w in (1, 2) for n in range(len(CHANTS)) if (who, n, w) in got]); print(f"    syllables alone: {s.mean(1).min():+.1f} to {s.mean(1).max():+.1f} dB")
if "--check" in sys.argv: raise SystemExit

trims = np.zeros((len(CHANTS), 3)); slope = np.zeros(len(NOTES))
if HEADER.exists():
    text = HEADER.read_text(encoding="utf-8"); old = [[float(v) for v in re.findall(r"-?\d+\.\d+", row)] for row in re.findall(r"^        \{(.*?)\},", text, re.M)]
    for n, row in enumerate(old[:len(CHANTS)]): trims[n] = row
    slope[:] = [float(v) for v in re.search(r"kOverNotes\[kNotes\] = \{(.*?)\}", text)[1].replace("f", "").split(",")]
middle = np.mean([curve[who] - curve[who].mean() for who in WHO], 0)
slope -= middle; slope += (LEVEL - curve["a group"].mean())
for n in range(len(CHANTS)):
    for way in (0, 1, 2):
        if (list(WHO)[0], n, way) in got: trims[n, way] -= np.mean([(got[who, n, way] - curve[who]).mean() for who in WHO])
        else: trims[n, way] = trims[n, 0]
rows = "\n".join("        { " + ", ".join(f"{v:.1f}f" for v in trims[n]) + " },     // " + name for n, (name, _) in enumerate(CHANTS))
HEADER.write_text(f"""/*
  ==============================================================================
    Jousimies - ChantTrims.h

    How much louder (in dB) every chant of Chants.h has to be sung for all of them
    to be equally loud: the whole chant, its first syllable alone, its second one
    alone, and what the height of the note adds. An open vowel is louder than a
    narrow one, and a word with a long L than one that is cut short by a K.

    Written by tools/bench/chant_trims.py. Do not edit by hand.
  ==============================================================================
*/
#pragma once

namespace jousimies::dsp
{{

struct ChantTrims
{{
    static constexpr int   kNotes = {len(NOTES)}, kFrom = {NOTES[0]}, kStep = {NOTES[1] - NOTES[0]};             // a figure for every eighth semitone
    static constexpr float kOverNotes[kNotes] = {{ {", ".join(f"{v:.1f}f" for v in slope)} }};
    static constexpr float kDb[][3] = {{
{rows}
    }};
}};

}} // namespace jousimies::dsp
""", encoding="utf-8")
print("written:", HEADER.relative_to(REPO))
