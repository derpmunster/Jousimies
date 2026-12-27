#!/usr/bin/env python3
"""
Writes Source/DSP/BowshotsLibraryData.h: the Bowshots phrase library.

    python3 tools/make_bowshots.py            # writes the header
    python3 tools/make_bowshots.py --stats    # and prints what is in it

1,200 phrases for any sound: 200 classical, 200 cinematic, 100 jazz, 100 soul, 100 gospel,
200 trance, 200 house and 100 hip-hop, each in four roles (Swell, Progression,
Sequence, Line) and five moods (Beautiful, Dark, Transcendent, Groovy,
Melancholic). The first four phrases are the hand-written ones of 0.3; their
numbers never change, and new phrases are only ever added at the END, because
songs and presets store a phrase by its number.

How a phrase is made
  - A chord progression from the genre's bank, written in Roman numerals
    ("minor: i bVI bIII bVII"). The bank is the musical idea: the cadences,
    vamps and turnarounds each style is known for.
  - Swell: the chords as long, voice-led notes (common tones tied, suspensions,
    pedal notes, a moving inner voice).
  - Progression: the chords in one of the genre's rhythms, with a bass part.
  - Sequence: the chords taken apart: cascades, Alberti figures, arpeggios,
    ostinato cells.
  - Line: one note at a time: a melody that aims for chord tones on the strong
    beats and walks between them, a walking or pattern bass, or a riff.
  Everything is worked out in semitones above the key note and then spelled as
  scale degrees, the form Bowshots plays from any key and turns major or minor.

After them come the phrases for players and singers, written by hand in tools/bowshots_parts.py: in parts, every note with
a note colour, for the strings that read their notes and the choirs whose words go by colour.

The same input always gives the same file (fixed random seeds).
"""
import itertools
import math
import os
import random
import re
import sys
from collections import Counter

import bowshots_parts

TPB, BAR = 12, 48

SCALE_NAMES = ["minor", "major", "dorian", "phrygian", "mixolydian", "lydian", "harmonic", "melodic"]
SC = {n: i for i, n in enumerate(SCALE_NAMES)}
STEPS = [[0, 2, 3, 5, 7, 8, 10], [0, 2, 4, 5, 7, 9, 11], [0, 2, 3, 5, 7, 9, 10], [0, 1, 3, 5, 7, 8, 10],
         [0, 2, 4, 5, 7, 9, 10], [0, 2, 4, 6, 7, 9, 11], [0, 2, 3, 5, 7, 8, 11], [0, 2, 3, 5, 7, 9, 11]]

GENRES = ["Classical", "Cinematic", "Jazz", "Soul", "Gospel", "Trance", "House", "Hip-hop"]
ALL_GENRES = GENRES + ["Pop", "Folk", "Ambient"]           # (the last three only for players and singers, so far)
MOODS = ["Beautiful", "Dark", "Transcendent", "Groovy", "Melancholic"]
ROLES = ["Swell", "Progression", "Sequence", "Line"]
ALL_ROLES = ROLES + ["Players", "Singers"]
SWELL, PROG, SEQ, LINE = 0, 1, 2, 3
B, D, T, G, M = 0, 1, 2, 3, 4

# ------------------------------------------------------------------------------------------
# Spelling: semitones above the key note -> scale degree + alteration, as Bowshots stores notes

FLAT_PCS = {1, 3, 8, 10}


def semis_of(deg, scale, alt=0):
    q, r = divmod(deg, 7)
    return STEPS[scale][r] + 12 * q + alt


def spell(semi, scale):
    octave, pc = divmod(semi, 12)
    steps = STEPS[scale]
    if pc in steps:
        return steps.index(pc) + 7 * octave, 0
    for alt in ((-1, 1, 2) if pc in FLAT_PCS else (1, -1, 2)):
        for o in (octave, octave - 1, octave + 1):
            for r in range(7):
                if steps[r] + 12 * o + alt == semi:
                    return r + 7 * o, alt
    raise ValueError(f"cannot spell {semi} in {SCALE_NAMES[scale]}")


# ------------------------------------------------------------------------------------------
# Chords in Roman numerals (as in jazz charts: b and # are against the major scale)

ROMAN = {"i": 0, "ii": 2, "iii": 4, "iv": 5, "v": 7, "vi": 9, "vii": 11}
CHORD_RE = re.compile(r"^([b#]?)(VII|VI|IV|V|III|II|I|vii|vi|iv|v|iii|ii|i)([^/]*)(?:/(.+))?$")


class Chord:
    def __init__(self, sym):
        m = CHORD_RE.match(sym)
        if not m:
            raise ValueError(f"bad chord {sym}")
        acc, num, suffix, slash = m.groups()
        upper = num.isupper()
        self.sym = sym
        self.root = (ROMAN[num.lower()] + {"b": -1, "#": 1, "": 0}[acc]) % 12
        third = 4 if upper else 3
        table = {
            "": [0, third, 7], "5": [0, 7], "6": [0, third, 7, 9], "7": [0, third, 7, 10],
            "maj7": [0, third, 7, 11], "9": [0, third, 7, 10, 14], "maj9": [0, third, 7, 11, 14],
            "add9": [0, third, 7, 14], "69": [0, third, 7, 9, 14],
            "11": [0, 3, 7, 10, 14, 17] if not upper else [0, 7, 10, 14, 17],
            "13": [0, 4, 7, 10, 14, 21], "sus2": [0, 2, 7], "sus4": [0, 5, 7], "7sus4": [0, 5, 7, 10],
            "9sus4": [0, 5, 7, 10, 14], "dim": [0, 3, 6], "dim7": [0, 3, 6, 9], "m7b5": [0, 3, 6, 10],
            "aug": [0, 4, 8], "7b9": [0, 4, 7, 10, 13], "7#9": [0, 4, 7, 10, 15], "7#5": [0, 4, 8, 10],
        }
        if suffix not in table:
            raise ValueError(f"bad chord quality {sym}")
        self.tones = table[suffix]
        self.bass = self.root
        if slash == "3":
            self.bass = (self.root + self.tones[1]) % 12
        elif slash == "5":
            self.bass = (self.root + self.fifth()) % 12
        elif slash == "7":
            self.bass = (self.root + self.tones[3]) % 12
        elif slash == "T":
            self.bass = 0                       # the key note stays in the bass (a pedal)
        elif slash:
            raise ValueError(f"bad slash {sym}")

    def fifth(self):
        return next((t for t in self.tones if t in (6, 7, 8)), 7)

    def third(self):
        return self.tones[1] if len(self.tones) > 2 else 7

    def seventh(self):
        return next((t for t in self.tones if t in (9, 10, 11) and self.tones.index(t) >= 3), None)

    def pcs(self):
        out = []
        for t in self.tones:
            pc = (self.root + t) % 12
            if pc not in out:
                out.append(pc)
        return out


def parse_prog(text):
    scale, body = text.split(":")
    bars = [[Chord(c) for c in bar.split(",")] for bar in body.split()]
    return SC[scale.strip()], bars, body.strip()


def units_of(bars, stretch=1):
    """[(start, length, chord)] and the total length in ticks."""
    out, t = [], 0
    for bar in bars:
        d = BAR * stretch // len(bar)
        for ch in bar:
            out.append((t, d, ch))
            t += d
    return out, t


def unit_at(units, t, total):
    t %= total
    for i, (s, d, _) in enumerate(units):
        if s <= t < s + d:
            return i
    return len(units) - 1


def bass_semi(ch, low=False):
    """The bass note: around the key note, or (low) in the octave below it. Never lower: in A that is A1."""
    if low:
        return ch.bass - 12
    return ch.bass if ch.bass <= 4 else ch.bass - 12


def voice(ch, n, lo, hi, prev=None, centre=None, span=14):
    """n upper voices for a chord, close to the voices before (smooth voice leading)."""
    pcs = ch.pcs()
    order = []
    for i in [1, 3] + list(range(4, len(ch.tones))) + [2, 0]:      # third, seventh, extensions, fifth, root
        if i < len(ch.tones):
            pc = (ch.root + ch.tones[i]) % 12
            if pc not in order:
                order.append(pc)
    need = set(order[:min(n, len(order))])
    cands = [s for s in range(lo, hi + 1) if s % 12 in pcs]
    centre = (lo + hi) / 2 if centre is None else centre
    best, best_cost = None, 1e9
    for combo in itertools.combinations(cands, n):
        if combo[-1] - combo[0] > span or not need <= {x % 12 for x in combo}:
            continue
        cost = 0.35 * abs(sum(combo) / n - centre)
        if prev is not None and len(prev) == n:
            cost += sum(abs(a - b) for a, b in zip(combo, prev)) + 0.6 * abs(combo[-1] - prev[-1])
        for k, (a, b) in enumerate(zip(combo, combo[1:])):          # a semitone at the bottom of a chord is mud
            cost += (6.0 if k == 0 else 2.5) if b - a == 1 else 0.5 if b - a == 2 else 0.0
        if combo[1] - combo[0] < 4 and combo[0] < lo + 3:
            cost += 2.0
        if len({x % 12 for x in combo}) < min(n, len(pcs)):
            cost += 3.0                                              # a doubling where a new note was possible
        if cost < best_cost - 1e-9:
            best, best_cost = combo, cost
    if best is None:                                                 # a narrow window: let the span go
        return voice(ch, n, lo, hi + 4, prev, centre, span + 6) if span < 30 else tuple(cands[:n])
    return best


def bar_pcs(scale, ch, pentatonic=False):
    """The notes a line may use over a chord: the scale, bent to the chord where the chord leaves it."""
    steps = STEPS[scale]
    if pentatonic:
        pcs = [0, 3, 5, 7, 10] if steps[2] == 3 else [0, 2, 4, 7, 9]
    else:
        pcs = list(steps)
    chord = set(ch.pcs())
    for pc in chord:
        if pc not in pcs:
            for cand in (((pc + 1) % 12, (pc - 1) % 12) if pc in FLAT_PCS else ((pc - 1) % 12, (pc + 1) % 12)):
                if cand in pcs and cand not in chord:
                    pcs[pcs.index(cand)] = pc
                    break
            else:
                pcs.append(pc)
    return sorted(set(pcs))


def ladder(pcs, lo, hi):
    return [s for s in range(lo, hi + 1) if s % 12 in pcs]


def nearest(lad, semi):
    return min(range(len(lad)), key=lambda i: (abs(lad[i] - semi), i))


# ------------------------------------------------------------------------------------------
# Step strings: one character per step of a bar (8, 12 or 16 steps), bars separated by |
#   chords:  X accent, x hit, o soft, p a hit that already plays the NEXT chord (a push), - hold, . rest
#   bass:    R root, r soft root, 3 third, 5 fifth, 7 seventh, 8 octave, a / A a semitone below / above the next root
#   arps:    0-9 the chord's notes from the bottom, - hold, . rest; a capital-letter accent is written with ^ before it

def parse_steps(pattern, total):
    """[(at, length, char, held)] over `total` ticks; the pattern repeats to fill them."""
    out, bar_no = [], 0
    bars = pattern.split("|")
    while bar_no * BAR < total:
        bar = bars[bar_no % len(bars)]
        accent = False
        chars = []
        for c in bar:
            if c == "^":
                accent = True
                continue
            chars.append((c, accent))
            accent = False
        if len(chars) not in (4, 8, 12, 16):
            raise ValueError(f"a bar of {len(chars)} steps: {bar}")
        step = BAR // len(chars)
        i = 0
        while i < len(chars):
            c, acc = chars[i]
            if c not in ".-":
                j = i + 1
                while j < len(chars) and chars[j][0] == "-":
                    j += 1
                out.append((bar_no * BAR + i * step, (j - i) * step, c, j - i > 1, acc, step))
                i = j
            else:
                i += 1
        bar_no += 1
    return out


def short(step):
    return max(2, round(step * 0.75))


# ------------------------------------------------------------------------------------------
# The bank: progressions per genre and mood

P = {
    "Classical": {
        B: ["major: I V/3 vi iii/5 IV I/3 IV V", "major: I IV V I", "major: I vi IV V", "major: I ii/3 V7 I",
            "major: I,V/3 vi,iii/5 IV,I/3 ii/3,V7", "major: I IV/T V7/T I", "major: I vi ii/3 V7", "major: I V vi IV"],
        D: ["harmonic: i iv V7 i", "harmonic: i bVI iv V", "harmonic: i iv bII/3 V7", "harmonic: i bVII bVI V",
            "harmonic: i viidim7 i V", "harmonic: i iv/3 V7 i", "harmonic: i,iv/3 V i,bVI iidim/3,V7"],
        T: ["major: I I7 IV iv", "major: I iii IV V", "major: vi IV I V", "major: IV I/3 ii7 V7sus4",
            "major: I iii vi IV", "major: I vi/T IV/T V/T", "lydian: I II/T I II/T"],
        G: ["harmonic: i V i bVII bIII bVII i V", "harmonic: bIII bVII i V bIII bVII i,V i",
            "harmonic: i bVII i V bIII bVII i,V i", "major: I V I V", "major: I,IV V,I I,IV V,I",
            "dorian: i IV i bVII", "major: I IV I V7", "mixolydian: I bVII I bVII"],
        M: ["harmonic: i iv bVII bIII bVI iidim V i", "minor: i bVI bIII bVII", "harmonic: i v/3 iv/3 V",
            "harmonic: i iv i V", "minor: i v bVI bIII", "harmonic: i bVI iidim/3 V7", "minor: i bVII bVI bVII",
            "minor: i iv bVII bIII"],
    },
    "Cinematic": {
        B: ["major: I V vi IV", "major: IV I V vi", "lydian: I II I II", "major: I iii IV iv", "major: I V/3 vi IV",
            "major: Iadd9 vi7 IVmaj7 V", "major: IVadd9 Iadd9/3 V vi"],
        D: ["minor: i bVI i bVI", "phrygian: i bII i bII", "harmonic: i bvi i bvi", "minor: i iv i v",
            "phrygian: i bII bvii i", "harmonic: i iv bVI V", "phrygian: i bIII bVI bII", "minor: i5 bVI5 bVII5 i5"],
        T: ["mixolydian: I bVII IV I", "minor: bVI bVII I I", "dorian: i IV i IV", "major: vi IV I V",
            "minor: bVI bVII i i", "minor: i bVII bVI bVII", "lydian: I II iii II", "major: I bVI I bVI",
            "major: IVadd9 V vi Iadd9/3"],
        G: ["minor: i i bVI bVII", "dorian: i bVII IV i", "minor: i bIII bVII iv", "phrygian: i i bII i",
            "minor: i5 i5 bIII5 bVII5", "minor: i bVI bVII i"],
        M: ["minor: i bVI bIII bVII", "minor: i v bVI iv", "dorian: i v bVII IV", "minor: bVI iv i v",
            "minor: i bIII bVII bVI", "minor: iadd9 bVImaj7 bIII bVII", "minor: i bVII/T bVI/T bVII/T"],
    },
    "Jazz": {
        B: ["major: ii7 V7 Imaj7 Imaj7", "major: Imaj7 vi7 ii7 V7", "major: iii7 vi7 ii7 V7", "major: Imaj7 I7 IVmaj7 iv6",
            "major: Imaj7 IVmaj7 iii7 vi7 ii7 V7 Imaj7 Imaj7", "major: Imaj9 ii9 iii7 IVmaj7"],
        D: ["harmonic: iim7b5 V7b9 i6 i6", "dorian: i7 IV7 i7 IV7", "phrygian: i7 bIImaj7 i7 bIImaj7",
            "harmonic: i6 iim7b5 V7#5 i6", "minor: i7 bVI7 V7#9 i7"],
        T: ["lydian: Imaj7 II7 Imaj7 II7", "dorian: i11 i11 bIIImaj7 IV7", "major: Imaj7 bVIImaj7 Imaj7 bVIImaj7",
            "major: Imaj9 bIIImaj7 bVImaj7 bIImaj7", "dorian: i9 IV13 i9 IV13"],
        G: ["mixolydian: I7 IV7 I7 I7", "mixolydian: I7 IV7 I7 V7", "dorian: i7 IV9 i7 IV9", "major: I6 vi7 ii7 V7",
            "major: Imaj7 Imaj7 ii7 V7", "mixolydian: I13 I13 IV9 IV9", "major: Imaj7,vi7 ii7,V7 iii7,VI7 ii7,V7"],
        M: ["minor: iv7 bVII7 bIIImaj7 bVImaj7 iim7b5 V7 i7 i7", "minor: i7 iv7 bVII7 bIIImaj7",
            "minor: i7 bVImaj7 iim7b5 V7", "minor: i imaj7 i7 i6", "major: Imaj7 iii7 vi7 ii7,V7", "minor: i9 iv9 iim7b5 V7b9"],
    },
    "Soul": {
        B: ["major: Imaj7 IVmaj7 Imaj7 IVmaj7", "major: Imaj7 vi7 IVmaj7 V7", "major: IVmaj7 iii7 ii7 Imaj7",
            "major: Imaj7 iii7 IVmaj7 V9sus4", "major: Imaj9 vi9 ii9 V13", "major: I IV/T I IV/T"],
        D: ["minor: i7 iv7 i7 iv7", "minor: i7 bVI7 V7 i7", "dorian: i9 i9 IV9 IV9", "minor: i7 bVImaj7 V7#9 i7",
            "minor: i9 iv9 bVI9 V7#5"],
        T: ["major: IVmaj7 V7 iii7 vi7", "major: ii7 iii7 IVmaj7 V7sus4", "major: IVmaj7 V7 vi7 I/3",
            "major: bVImaj7 bVII9 Imaj9 Imaj9", "major: Imaj7 II7 IVmaj7 Imaj7"],
        G: ["dorian: i7 IV7 i7 IV7", "mixolydian: I7 bVII IV I7", "major: I7 IV7 I7 V7", "mixolydian: I9 I9 IV9 IV9",
            "dorian: i7 i7 IV9 bVII", "major: ii7 V7 ii7 V7", "mixolydian: I7#9 I7#9 IV9 IV9"],
        M: ["minor: i7 bVImaj7 bIIImaj7 bVII7", "major: vi7 ii7 V7 Imaj7", "minor: i7 v7 iv7 v7", "major: Imaj7 iii7 vi7 IVmaj7",
            "minor: i9 bVII9 bVImaj7 V7", "major: IVmaj7 iv6 iii7 vi7"],
    },
    "Gospel": {
        B: ["major: I IV I V", "major: I,I7/3 IV,#ivdim7 I/5,V7 I", "major: I vi IV V", "major: IV I/3 ii7 V7sus4",
            "major: I iii7 IV V7sus4", "major: I IV/T I IV/T", "major: Iadd9 V/3 vi7 IVadd9"],
        D: ["harmonic: i iv i V7", "harmonic: i bVI iv V7", "minor: i7 iv7 bVII7 bIIImaj7", "harmonic: i,i/3 iv,V7 i,bVI iim7b5,V7",
            "harmonic: i iv/3 V7/3 i"],
        T: ["major: IV V vi vi", "major: I I/3 IV V", "major: IV,V iii,vi ii7,V7 I", "major: bVI bVII I I",
            "major: IV V/3 vi I/5", "major: ii7 I/3 IV V7sus4", "major: I,I/3 IV,V vi,V/3 I"],
        G: ["mixolydian: I7 I7 IV7 IV7", "major: I7 IV7 I7 V7", "major: iii7 VI7 ii7 V7", "major: viim7b5,III7 vi7,II7 ii7,V7 I",
            "major: I,IV I,V7 I,IV I,V7", "mixolydian: I7 IV7 I7 bVII", "major: I6 #idim7 ii7 V7"],
        M: ["major: vi IV I V", "harmonic: i bVII bVI V7", "major: I V/3 vi IV", "major: I iii vi IV",
            "major: vi7 V/3 IVmaj7 I/3", "minor: i bVI bIII bVII", "major: I I7/3 IV iv6"],
    },
    "Trance": {
        B: ["major: I V vi IV", "major: vi IV I V", "major: IV I V vi", "major: I iii vi IV", "major: IV V vi I/3",
            "major: Iadd9 V vi IVadd9", "major: I vi IV V"],
        D: ["minor: i i bVI bVII", "phrygian: i bII i bvii", "minor: i bVI iv v", "harmonic: i bVI bVII V",
            "minor: i iv bVI v", "phrygian: i i bII bII", "minor: i bvii bVI bVI", "harmonic: i i bVI V"],
        T: ["minor: bVI bVII i i", "minor: bVI bVII i bIII", "minor: i bIII bVII bVI", "minor: i bVII bVI bVII",
            "minor: bVI bVII v i", "major: IV V vi iii", "minor: bVI bVII i bVII/T", "minor: bVI bIII bVII i"],
        G: ["dorian: i i IV IV", "minor: i bVII i bVII", "minor: i bIII iv bVII", "dorian: i bVII IV i",
            "minor: i i iv bVI", "dorian: i7 IV i7 bVII", "mixolydian: I bVII I IV"],
        M: ["minor: i bVI bIII bVII", "minor: i v bVI iv", "minor: bVI bIII bVII i", "minor: i bIII bVI v",
            "minor: iv bVI i bVII", "minor: i bVI bVII v", "minor: i bVII bVI iv", "minor: iadd9 bVI bIII bVIIsus4"],
    },
    "House": {
        B: ["major: Imaj7 vi7 Imaj7 vi7", "major: Imaj7 IVmaj7", "major: I V vi IV", "major: IV I V vi",
            "major: Imaj9 IVmaj9 vi9 V", "major: IVmaj7 V6 vi7 iii7", "major: ii7 V7 Imaj7 vi7"],
        D: ["minor: i7 i7 bVImaj7 bVII", "minor: i9 iv9", "phrygian: i7 bIImaj7", "minor: i7 bvii7 bVImaj7 v7",
            "minor: i9 biii9 iv9 i9", "harmonic: i7 iv7 bVImaj7 V7#5", "minor: i7 bVImaj7"],
        T: ["minor: bVImaj7 bVII i7 i7", "major: IVmaj7 V vi7 V", "dorian: i9 IV13", "minor: bVImaj7 bVII6 i9 bIIImaj7",
            "major: IVmaj9 iii7 ii9 Imaj9", "lydian: Imaj7 II Imaj7 II"],
        G: ["dorian: i7 IV7 i7 IV7", "mixolydian: I7 bVII I7 bVII", "minor: i7 iv7 i7 v7", "minor: i7 bIIImaj7 iv7 v7",
            "dorian: i9 i9 IV9 IV9", "mixolydian: I7 IV7", "dorian: i7 bVII IV7 i7", "major: I6 IV6 I6 V7sus4"],
        M: ["minor: i7 bVImaj7 bIIImaj7 bVII", "minor: i9 bVImaj9", "major: vi7 IVmaj7 Imaj7 V", "minor: i7 v7 bVImaj7 iv7",
            "minor: iv9 bVII9 bIIImaj7 bVImaj7", "minor: i9 iv9 bVImaj7 v7"],
    },
    "Hip-hop": {
        B: ["major: Imaj7 vi7 ii7 V7", "major: IVmaj7 iii7 vi7 vi7", "major: Imaj9 IVmaj9", "major: IVmaj7 V7 iii7 vi7",
            "major: Imaj7 iii7 IVmaj7 iv6"],
        D: ["phrygian: i bII", "minor: i bVI", "harmonic: i V7", "minor: i iv", "harmonic: i bVI V i",
            "phrygian: i i bII bvii", "harmonic: i iidim/3 V7 i", "minor: i5 bVI5 i5 bVII5", "phrygian: i bII bIII bII"],
        T: ["lydian: Imaj7 II", "dorian: i9 IV9", "minor: bVImaj7 bVII i7 i7", "major: IVmaj7 V6 vi9 vi9",
            "minor: bVImaj9 v7 i9 i9"],
        G: ["dorian: i7 IV7", "mixolydian: I7 bVII", "minor: i7 iv7 bVII7 bIIImaj7", "dorian: i7 i7 IV9 IV9",
            "minor: i7 bIIImaj7 iv7 bVI7", "mixolydian: I9 IV9"],
        M: ["minor: i9 iv9 bVII7 bIIImaj7", "major: ii7 V7 Imaj7 vi7", "minor: i7 bVImaj7 iim7b5 V7#5",
            "major: IVmaj7 iii7 ii7 Imaj7", "minor: i7 v7 bVImaj7 bVII", "minor: i9 bVImaj7 iv9 v7", "minor: i imaj7 i7 i6"],
    },
}

# ------------------------------------------------------------------------------------------
# Rhythms for the Progression role: (chords, bass, swing)

PROG_RHYTHMS = {
    "Classical": [("X-------x-------", "R---------------", 0), ("X---x---x---x---", "R-------R-------", 0),
                  ("X-------x---x---", "R-----------5---", 0), ("X-----x-X-------", "R---------------", 0),
                  ("X-o-o-o-x-o-o-o-", "R-------R-------", 0), ("....x---x---x---", "R---............", 0),
                  ("x---X-------x---", "R---R-------R---", 0), ("X--xx---X--xx---", "R-------5-------", 0),
                  ("X-x-x-X-x-x-", "R-----R-----", 0), ("X-----x---x-", "R-----5-----", 0)],
    "Cinematic": [("X.x.x.X.x.x.X.x.", "R-----R-----R---", 0), ("XooXooXoXooXooXo", "R---------------", 0),
                  ("X-----X-----X---", "R-----R-----R---", 0), ("X--.x--.x--.x--.", "R---------------", 0),
                  ("X-----------x---", "R-----------R---", 0), ("X--.x.x.X--.x.x.", "R---....R---....", 0),
                  ("X.x.....X.x.....", "R-......R-......", 0), ("X.xxx.xxX.xxx.xx", "R-------R-------", 0),
                  ("X-----x-----|X---x---x-x-", "R-----------|R-----R-----", 0), ("X.oox.ooX.oox.oo", "R-----5-R-----5-", 0)],
    "Jazz": [("X--x-...", "R-3-5-a-", 60), ("x.x.x.x.", "R-3-5-a-", 58), (".x-..x-.", "R-5-R-a-", 62),
             ("X--x--x-|..x--x-.", "R--r5--5", 0), ("X-------", "R---5---", 55), ("x.x.x.p-", "R-3-5-a-", 60),
             (".x-.x-..|x-..x.x-", "R-3-5-a-", 64), ("X-.x-.x-.x-.", "R--5--R--a--", 0), ("x-...x-.|..x-.x-.", "R---5-a-", 58)],
    "Soul": [("....X--.....X--.", "R-----..R---5-a-", 12), ("x-..x-..x-..x-..", "R-----5-R-----a-", 0),
             ("X-----------x-p-", "R-----------5---", 10), ("X..x..x..x..", "R-----R--5--", 0),
             ("X..x.x...x.x..x.", "R..R..R...R.R...", 16), ("X-----.x-.....p-", "R-----......R-..", 22),
             ("X.xx.xx.xx.x", "R-----5--R-a", 0), ("x-.x-.x-x-.x-.p-", "R--R--5-R--R--a-", 14),
             ("..x-..x-..x-..x-", "R---R---R---R-a-", 0), ("X---..x-X---..p-", "R---..5-R---..a-", 18)],
    "Gospel": [("X-------x-------", "R---------------", 0), ("X.xX.xX.xX.x", "R--R--5--5-a", 0),
               ("..x...x...x...x.", "R...5...R...5...", 0), ("X--x..x-X--x..p-", "R--R..5-R--R..a-", 30),
               ("X-----------x---", "R-------3---5-a-", 0), ("x---x---x---x---", "R---3---5---a---", 0),
               ("X--X--x--x-p", "R-----5--5-a", 0), ("X-x-..x-X-x-..x-", "R-----5-R-----a-", 40),
               ("X---x-x-X---x-p-", "R---R-3-5---5-a-", 35), ("x-xx-xx-xx-x", "R--3--5--a--", 0)],
    "Trance": [("X--x--x-X--x--x-", "..R-..R-..R-..R-", 0), ("..X-..x-..X-..x-", ".RRR.RRR.RRR.RRR", 0),
               ("X.x.x.x.X.x.x.x.", "..R...R...R...R.", 0), ("X.xxX.xxX.xxX.xx", "R...R...R...R...", 0),
               ("X---------------", ".RRR.RRR.RRR.RRR", 0), ("X--x--x--x--x-x-", "..R-..R-..R-..R-", 0),
               ("X-x.x-x.X-x.x-x.", "R.8.R.8.R.8.R.8.", 0), ("x..x..x.x..x..x.", ".R-R.R-R.R-R.R-R", 0),
               ("X-----x---x-x---", "..R-..R-..R-..R-", 0), ("XxxxxxxxXxxxxxxx", "R-------R-------", 0)],
    "House": [("X--x--x---x--x--", "R-....R-..R-....", 0), ("..x...x...x...x.", "R.....R.R.....R.", 0),
              ("x.....x..x......", "R-.....R-..R-...", 0), ("X..x..x.x..x..x.", "R--.....R-..R-..", 0),
              (".x-..x-..x-..x-.", "R...R...R...R...", 0), ("x-x..x-.x-x..x-.", "R.8.R.8.R.8.R.8.", 0),
              ("X---------x---p-", "R--R..R-R--R..a-", 0), ("x..x....x..x..x.", ".R.R.R.R.R.R.R.R", 0),
              ("..x-..x-.x-...p-", "R.....8.R...R.8.", 10), ("X.x..x.x..x.x...", "R-..R-..R-..R-a-", 0)],
    "Hip-hop": [("X-----..x---....", "R-----....R-....", 20), ("X-----------..x.", "R---------..R-R-", 0),
                ("x--.x--..x--x-..", "R---....R---....", 35), ("x.x...x.x...x...", "R-......R-...R-.", 25),
                ("X---------------|x-----------x---", "R-----------R---|R-------R-----a-", 0),
                ("X..x.x..x...", "R-....R-....", 0), ("X-------..x-x---", "R-----R-........", 30),
                ("..x-....x-..x-..", "R-....R-..R-....", 40), ("X-----x-........", "R-----......R-R-", 15)],
}

# Arpeggio and ostinato figures for the Sequence role: (name, steps, ring, bass, swing)
#   ring: notes sound until the chord changes (a harp); otherwise they are short
SEQ_FIGURES = {
    "Classical": [("alberti", "0212021202120212", False, "", 0), ("alberti8", "02120212", False, "R-------", 0),
                  ("up", "01230123", True, "", 0), ("updown", "012321012321", False, "", 0),
                  ("bariolage", "3031323130313231", False, "", 0), ("broken", "0213", True, "", 0),
                  ("tripletup", "012012012012", False, "R-----R-----", 0), ("wave", "0123432101234321", False, "", 0),
                  ("thirds", "02132435", False, "R-------", 0), ("pedal", "0102030201020302", False, "", 0)],
    "Cinematic": [("cell332", "^0.1.2.^1.2.3.^2.3.", False, "R-----R-----R---", 0), ("ostinato", "^012^312^01^312^012^31", False, "R---------------", 0),
                  ("rise", "0-1-2-3-", True, "", 0), ("clock", "0.2.1.2.0.2.1.3.", False, "R---------------", 0),
                  ("pulse", "^0.0.^2.0.^3.0.^2.0.", False, "R-------R-------", 0), ("wide", "0-2-4-2-", True, "R-------", 0),
                  ("bells", "4.2.3.1.", True, "R-------", 0), ("runner", "^0123^2123^0123^4321", False, "R-------R-------", 0),
                  ("triplets", "^012^012^012^012", False, "R-----R-----", 0), ("tolling", "3---2---1---2---", True, "R---------------", 0)],
    "Jazz": [("updown", "01232101", False, "R---5---", 60), ("up7", "0123", True, "", 0), ("shell", "0.3.2.3.", False, "R-------", 58),
             ("triplet", "012312312312", False, "R-----5-----", 0), ("guide", "1-3-2-3-", True, "R---5---", 55),
             ("enclose", "02134321", False, "R---5---", 62), ("bossa", "0.23.2.30.23.2.3", False, "R--r5--5", 0)],
    "Soul": [("rhodes", "0-1-2-3-", True, "", 10), ("slow68", "012321012321", False, "R-----R-----", 0),
             ("pick", "0.2.3.2.1.2.3.2.", False, "R-------5-------", 14), ("roll", "0123", True, "R-------", 0),
             ("lazy", "0..2.3..1..2.3..", True, "R-------R-------", 20), ("sweet", "3-2-1-2-", True, "R-------", 0),
             ("triplet", "0.23.23.23.2", False, "R--5--R--a--", 0)],
    "Gospel": [("slow68", "012321012321", False, "R-----R-----", 0), ("harp", "0123", True, "R-------", 0),
               ("upper", "1.2.3.2.1.2.3.2.", False, "R-------5-------", 30), ("organ", "0-2-3-2-", True, "R---5---", 0),
               ("roll68", "012301230123", False, "R-----5--5-a", 0), ("lift", "0-1-2-3-4-3-2-1-", True, "", 0)],
    "Trance": [("arp1", "^0242^4242^0242^4245", False, "", 0), ("arp2", "^0240^2402^4024^0242", False, "", 0),
               ("arp3", "^0123^2101^2345^4321", False, "", 0), ("pedal", "^0424^0434^0424^0454", False, "", 0),
               ("gate", "^0.2^2.4^4.2^2.4^4.^2.", False, "..R-..R-..R-..R-", 0), ("octave", "^03^03^13^13^23^23^13^13", False, "", 0),
               ("dotted", "^0--2--4-^3--2--4-", True, ".RRR.RRR.RRR.RRR", 0), ("saw", "^0123^4567^6543^2101", False, "", 0),
               ("pluck", "^0.2.4.^3.2.4.^5.4.", False, "R...R...R...R...", 0), ("rain", "^5432^4321^3210^2101", False, "", 0),
               ("skip", "^0.24.2^4.3.24.2^4.", False, "..R-..R-..R-..R-", 0), ("rise", "^0122^1233^2344^3455", False, "", 0)],
    "House": [("pluck", "0..2..4.3..2..0.", False, "R-....R-..R-....", 0), ("organ", "..2.3...2.3...2.", False, "R.....R.R.....R.", 0),
              ("garage", "0.2..3.2.0.2..3.", False, "R--.....R-..R-..", 0), ("keys", "0.23.2.30.23.2.3", False, "R...R...R...R...", 0),
              ("deep", "3..2..1.3..2..0.", True, "R-------R-------", 0), ("stabs", "^1.3.^2.3.^1.3.^2.4.", False, ".R.R.R.R.R.R.R.R", 0),
              ("bounce", "0.3.1.3.2.3.1.3.", False, "R.8.R.8.R.8.R.8.", 0), ("wash", "0-2-3-4-", True, "R-------", 0),
              ("skank", ".2.3.2.3.2.3.2.4", False, "R...R...R...R...", 10)],
    "Hip-hop": [("musicbox", "4.3.2.3.4.3.2.1.", True, "R-------........", 20), ("lazy", "0..2..3...2..1..", True, "R-----....R-....", 35),
                ("keys", "0.2.3.....2.3...", False, "R-----..R-......", 25), ("triplet", "0.23.2......", True, "R-....R-....", 0),
                ("dark", "0-----3-2-------", True, "R---------..R-R-", 0), ("bells", "4...3...4...2...", True, "R-----------R---", 0),
                ("roll", "0123........3210", False, "R-------R-------", 30), ("sparse", "3.....2.3.......", True, "R-----....R-....", 40)],
}

# Rhythms for melodies (Line): bars of 8, 12 or 16 steps; the last bar of a phrase takes an ending
LINE_RHYTHMS = {
    "Classical": (["x-x-x-x-", "x---x-x-", "x--xx-x-", "x-xxx-x-", "xxxxx-x-", "x-----x-", "x-x-xxxx", "x--xx--x",
                   "x-xxxxxx", "xxxxx---", "x-xxx-xx", "x-x-x-x-x-x-"], ["x-------", "x-----..", "x---x---"], 0),
    "Cinematic": (["x-------", "x---x---", "x-----x-", "x--x--x-", "x-----xx", "x---x-x-", "x-x-x---", "x--x----"],
                  ["x-------", "x-----.."], 0),
    "Jazz": (["xxxxxxxx", ".xxxxxx-", "x-xxxx.x", "xx.xx-x-", "x--xx-xx", ".xx-xxxx", "xxx-.xxx", "x-.x-xxx", "xxxxx-..", "x-xx-xx-xx-x"],
             ["x--x----", "x-----..", "xxx-----"], 60),
    "Soul": (["x-.x-x-.x-x-x---", ".x-x-.x-x---....", "x--x--x-x---x-x-", "x-x-.xx-x-----..", "x---..x-x-x-x-..", "..x-x-x-x--x--x-",
              "x-xx-xx-xx-x", "x--.x--.x-x-x---"], ["x-------........", "x--x--------....", "x-x-x-------...."], 14),
    "Gospel": (["x-x-x-x-", "x--xx-x-", "x-xx-xx-xx-x", "xxxxxxx-----", "x---x-xx", "x-xxx---", "x--x--x-x-x-x---", "x-----xxxxxx"],
               ["x-------", "x---x---", "xxx-------.."], 30),
    "Trance": (["x--x--x-x--x--x-", "x-x-x--x--x-x---", "..x-x-x-..x-x-x-", "x-xx-xx-x-xx-xx-", "x---x-x-x---x-x-", "x--x--x--x--x-x-",
                "x-x-..x-x-x-..x-", "xx-xx-x-xx-xx-x-", "x-------x-x-x-x-", "x--x-x--x--x-x--"], ["x-----------....", "x---x-------...."], 0),
    "House": (["x..x..x.x..x..x.", "..x...x...x...x.", ".x.x..x..x.x..x.", "x-.x-.x-x-.x-.x-", "x.x..x.x..x.x...", "x--x--x-..x-x-..",
               "..x-x-..x-x-..x-", "x.xx.x..x.xx.x.."], ["x--x--x-----....", "x-----------...."], 0),
    "Hip-hop": (["x--.x-..x--.x---", "x-....x-x-......", "x.x...x.....x.x.", "x-x-x-......", "x---..x-..x-....", "..x-x-..x---....",
                 "x-.x-.x-........", "x--x--x-x-......", "x.x.x.x---......"], ["x-------........", "x---x---........"], 28),
}

# Bass lines and riffs for the Line role
BASS_FIGURES = {
    "Classical": [("R-3-5-3-", 0), ("R-5-8-5-", 0), ("R---5---", 0), ("R-R-3-5-", 0), ("R3585358", 0), ("R-----5-3---", 0)],
    "Cinematic": [("R-------", 0), ("R.R.R.R.R.R.R.R.", 0), ("R--R--R-", 0), ("R.rrR.rrR.rrR.rr", 0), ("R-----5-", 0), ("R..R..R.R..R..R.", 0)],
    "Jazz": [("walk", 60), ("walk", 56), ("R--r5--5", 0), ("R---5---", 55), ("walk", 64), ("R-5-R-a-", 58)],
    "Soul": [("R--R-5-7", 12), ("R-.R-.5-R-.R-.a-", 14), ("R---..R-5---..a-", 16), ("R-5-8-5-", 0), ("R--5-7-8R--5-a--", 10), ("R..R.5..R..R.7.a", 18)],
    "Gospel": [("R-3-5-a-", 0), ("R--R--5--5-a", 0), ("R---3---5---a---", 0), ("R-R-3-5-", 30), ("R--5--8--5-a", 0), ("R-----3-5-a-", 0)],
    "Trance": [(".RRR.RRR.RRR.RRR", 0), ("..R-..R-..R-..R-", 0), ("R.8.R.8.R.8.R.8.", 0), (".R-R.R-R.R-R.R-R", 0), ("R.RRR.RRR.RRR.RR", 0),
               (".R8R.R8R.R8R.R8R", 0), ("..R...R...R.R.8.", 0), ("RRRRRRRRRRRRRRRR", 0)],
    "House": [(".R.R.R.R.R.R.R.R", 0), ("R..R..R.R..R..R.", 0), ("R.8.R.8.R.8.R.8.", 0), ("R..8..R...R.8...", 0), ("R-....R-..R-..a-", 0),
              ("R.R..8.R..R.5.8.", 0), ("..R-..R-.R-...8-", 0), ("R..R.7..R..R.8.a", 10), ("R-..8-..R-.5-.8.", 0)],
    "Hip-hop": [("R-----..R-...R--", 0), ("R---------..R-R-", 0), ("R-......R-..8-..", 20), ("R-----R-....5-a-", 25), ("R---....R-R-....", 30),
                ("R-....R-....", 0), ("R-------....R-a-", 0), ("R-..R-......8-R-", 35)],
}
RIFF_FIGURES = {
    "Cinematic": ["^0.2.4.^2.4.5.^4.2.", "0.4.2.4.0.4.2.5.", "^024^524^02^524^024^52", "0-----2-4-------", "^0.0.2.^0.2.4.^2.0."],
    "Trance": ["^0242^4245^0242^5424", "0.2.4.2.5.4.2.4.", "^0--2--4-^5--4--2-", "..4-2-4-..5-4-2-", "^02^42^02^52^02^42^02^64", "4.42.4.24.45.4.2"],
    "House": ["0..2..4.3..2..0.", "..4...2...4...5.", ".2.4..2..4.5..4.", "4-.2-.4-5-.4-.2-", "0.2..4.2..0.2...", "4.4..2.4..5.4..."],
    "Hip-hop": ["4--.2-..4--.5---", "0-....2-4-......", "4.2...4.....5.4.", "2---..4-..2-....", "4-.2-.0-........", "0.2.4.2---......"],
}

# How each genre voices its chords: upper voices, their window in semitones above the key note,
# a low bass, the bass doubled an octave up, the top voice doubled an octave up
VOICING = {
    "Classical": dict(n=3, lo=7, hi=24, low=False, octave=False, top=False),
    "Cinematic": dict(n=4, lo=7, hi=27, low=True, octave=True, top=False),
    "Jazz":      dict(n=4, lo=5, hi=22, low=False, octave=False, top=False),
    "Soul":      dict(n=4, lo=6, hi=23, low=False, octave=False, top=False),
    "Gospel":    dict(n=4, lo=6, hi=25, low=False, octave=True, top=False),
    "Trance":    dict(n=3, lo=7, hi=24, low=True, octave=True, top=True),
    "House":     dict(n=4, lo=7, hi=24, low=False, octave=False, top=False),
    "Hip-hop":   dict(n=3, lo=7, hi=24, low=False, octave=False, top=False),
}

# How many phrases per role (Swell, Progression, Sequence, Line), in parts of 20
ROLE_SHARE = {
    "Classical": (4, 5, 5, 6), "Cinematic": (6, 5, 4, 5), "Jazz": (2, 7, 3, 8), "Soul": (3, 8, 3, 6),
    "Gospel": (4, 8, 2, 6), "Trance": (3, 5, 7, 5), "House": (2, 8, 4, 6), "Hip-hop": (3, 7, 3, 7),
}
COUNT = {"Classical": 198, "Cinematic": 199, "Jazz": 100, "Soul": 100, "Gospel": 100, "Trance": 200, "House": 200, "Hip-hop": 99}

# ------------------------------------------------------------------------------------------
# Names

ADJECTIVES = {
    B: ["Golden", "Gentle", "Radiant", "Tender", "Silver", "Morning", "Clear", "Warm", "Open", "Graceful", "Sunlit", "Soft",
        "Blooming", "Bright", "Crystal", "Velvet", "Quiet", "Glowing", "Pearl", "Summer", "Serene", "Sweet", "Amber", "Lucid", "Honey"],
    D: ["Black", "Iron", "Midnight", "Hollow", "Ashen", "Grim", "Buried", "Cold", "Shadow", "Obsidian", "Stone", "Raven",
        "Smoke", "Thorn", "Ember", "Crimson", "Storm", "Grave", "Night", "Frozen", "Heavy", "Silent", "Burnt", "Wolf", "Lead"],
    T: ["Celestial", "Rising", "Infinite", "Sacred", "Astral", "Eternal", "Weightless", "Luminous", "Ascending", "Boundless", "Aurora",
        "Distant", "Floating", "Solar", "Lunar", "Starlit", "Endless", "Higher", "Glass", "Northern", "Dawn", "Skyward", "Halo", "Zenith", "Horizon"],
    G: ["Rolling", "Swinging", "Dancing", "Striding", "Bouncing", "Restless", "Driving", "Skipping", "Loose", "Electric", "Running",
        "Hot", "Sliding", "Late", "Quick", "Crooked", "Easy", "Lively", "Shuffling", "Neon", "Pocket", "Uptown", "Downtown", "Friday", "Tight"],
    M: ["Faded", "Lonely", "Blue", "Autumn", "Rainy", "Distant", "Grey", "Last", "Fallen", "Winter", "Empty", "Paper", "Dusty",
        "Slow", "Pale", "Lost", "Evening", "Wilted", "Quiet", "November", "Old", "Hazy", "Broken", "Withered", "Fading"],
}
NOUNS = {
    "Classical": (["Adagio", "Largo", "Chorale", "Hymn", "Andante", "Lento", "Cantus", "Pavane", "Nocturne", "Vespers"],
                  ["Sarabande", "Minuet", "Chaconne", "Passacaglia", "Gavotte", "Bourree", "Courante", "Allemande", "Processional", "Folia"],
                  ["Prelude", "Arpeggio", "Canon", "Toccata", "Etude", "Fantasia", "Invention", "Ricercar", "Partita", "Caprice"],
                  ["Aria", "Cantilena", "Lament", "Arioso", "Romance", "Elegy", "Serenade", "Recitative", "Ground Bass", "Melody"]),
    "Cinematic": (["Horizon", "Vista", "Aftermath", "Skyline", "Tundra", "Ocean", "Cathedral", "Nebula", "Daybreak", "Vigil"],
                  ["March", "Pursuit", "Siege", "Countdown", "Voyage", "Uprising", "Convoy", "Standoff", "Exodus", "Rally"],
                  ["Cascade", "Clockwork", "Starfield", "Machinery", "Migration", "Current", "Orbit", "Signal", "Mosaic", "Ripples"],
                  ["Theme", "Motif", "Farewell", "Memory", "Oath", "Homecoming", "Wanderer", "Legend", "Prophecy", "Lullaby"]),
    "Jazz": (["Ballad", "Haze", "Afterglow", "Lounge", "Twilight", "Reverie"],
             ["Changes", "Comp", "Vamp", "Turnaround", "Bossa", "Shuffle", "Stomp", "Blues", "Standard", "Set"],
             ["Voicings", "Arpeggios", "Guide Tones", "Shells", "Cluster", "Runs"],
             ["Walk", "Solo", "Head", "Chorus", "Bop Line", "Stroll", "Riff", "Lick", "Bass Walk", "Scat"]),
    "Soul": (["Slow Jam", "Glow", "Embrace", "Devotion", "Satin", "Candlelight"],
             ["Groove", "Backbeat", "Vamp", "Session", "Strut", "Two-Step", "Pocket", "Revue", "Jam", "Hook"],
             ["Rhodes", "Keys", "Shimmer", "Ripple", "Sway", "Drizzle"],
             ["Bassline", "Melody", "Hook Line", "Croon", "Refrain", "Verse", "Riff", "Sweet Talk", "Promise", "Call"]),
    "Gospel": (["Benediction", "Amen", "Sanctuary", "Grace", "Stillness", "Blessing"],
               ["Praise", "Shout", "Revival", "Hymn", "Testimony", "Jubilee", "Offering", "Processional", "Hallelujah", "Chorus"],
               ["Organ", "Harp", "Bells", "Waters", "Wings", "Candles"],
               ["Walk-Up", "Spiritual", "Solo", "Call", "Refrain", "Psalm", "Run", "Altar Call", "Bass Walk", "Response"]),
    "Trance": (["Atmosphere", "Breakdown", "Plateau", "Aura", "Mirage", "Stratosphere"],
               ["Anthem", "Stabs", "Gate", "Drive", "Uplift", "Pulse", "Surge", "Momentum", "Rush", "Peak"],
               ["Arp", "Pluck", "Sequence", "Spiral", "Prism", "Lasers", "Helix", "Circuit", "Stream", "Crystals"],
               ["Lead", "Bassline", "Hook", "Melody", "Riff", "Call", "Flight", "Chase", "Rolling Bass", "Signal"]),
    "House": (["Pad", "Sunrise", "Haze", "Terrace", "Afterhours", "Balcony"],
              ["Piano", "Stabs", "Organ", "Chords", "Groove", "Jack", "Workout", "Garage", "Warehouse", "Loft"],
              ["Pluck", "Keys", "Bounce", "Loop", "Shuffle", "Mallets", "Marimba", "Chimes"],
              ["Bassline", "Riff", "Hook", "Organ Line", "Lead", "Sub", "Walk", "Lick", "Stab Line", "Call"]),
    "Hip-hop": (["Haze", "Smoke", "Dusk", "Fog", "Glow", "Static"],
                ["Loop", "Chops", "Keys", "Boom Bap", "Bounce", "Cipher", "Tape", "Sample", "Stomp", "Verse"],
                ["Music Box", "Bells", "Arp", "Keys", "Plucks", "Chimes"],
                ["808", "Hook", "Melody", "Bassline", "Riff", "Whistle", "Flute Line", "Lead", "Sub", "Motif"]),
}


# ------------------------------------------------------------------------------------------
# Builders. Notes are (at, length, semitone, velocity 1..16).

def add(notes, at, length, semi, vel):
    if length >= 1:
        notes.append((int(at), int(length), int(semi), int(max(1, min(16, round(vel))))))


def chord_voicings(genre, units, cfg=None, n=None):
    """Upper voices and bass for every chord, each close to the one before."""
    v = dict(VOICING[genre])
    if cfg:
        v.update(cfg)
    if n:
        v["n"] = n
    out, prev = [], None
    centre = (v["lo"] + v["hi"]) / 2
    for (_, _, ch) in units:
        count = min(v["n"], max(2, len(ch.pcs())) if len(ch.pcs()) < 3 else v["n"])
        up = voice(ch, count, v["lo"], v["hi"], prev, centre)
        out.append((up, bass_semi(ch, v["low"])))
        prev = up
    return out, v


def build_swell(genre, prog, rng):
    scale, bars, _ = prog
    stretch = 2 if len(bars) <= 4 and all(len(b) == 1 for b in bars) and rng.random() < 0.4 else 1
    units, total = units_of(bars, stretch)
    voicings, v = chord_voicings(genre, units)
    variant = rng.choice(["plain", "tied", "tied", "sus", "pedal top", "pedal bass", "passing", "bloom"])
    base = rng.choice([10, 11, 12])
    notes = []
    for i, (start, dur, ch) in enumerate(units):
        up, bass = voicings[i]
        nxt = voicings[(i + 1) % len(units)][0]
        if not (variant == "pedal bass" and units[0][2].bass == 0):
            add(notes, start, dur, bass, base + 1)
            if v["octave"]:
                add(notes, start, dur, bass + 12, base - 1)
        for k, s in enumerate(up):
            top = k == len(up) - 1
            vel = base + (1 if top else 0)
            lad = ladder(bar_pcs(scale, ch), s - 3, s + 3)
            if variant == "sus" and top and dur >= BAR:
                above = [x for x in lad if 0 < x - s <= 2 and x % 12 not in ch.pcs()]
                if above:                                   # the top voice hangs above its note, then settles
                    add(notes, start, dur // 2, above[0], vel)
                    add(notes, start + dur // 2, dur - dur // 2, s, vel - 1)
                    continue
            if variant == "passing" and k == len(up) - 2 and k < len(nxt) and dur >= BAR and abs(nxt[k] - s) in (3, 4):
                between = [x for x in lad if min(s, nxt[k]) < x < max(s, nxt[k])]
                if between:                                 # an inner voice walks to its next note
                    add(notes, start, dur - TPB, s, vel)
                    add(notes, start + dur - TPB, TPB, between[0], vel - 1)
                    continue
            delay = 6 * k if variant == "bloom" and dur >= BAR else 0     # the chord opens from the bottom
            add(notes, start + delay, dur - delay, s, vel)
        if v["top"]:
            add(notes, start, dur, up[-1] + 12, base - 2)
    if variant == "pedal top":                              # one high note held over everything, where one fits
        def fits(pc):
            return sum(1 if pc in ch.pcs() else -2 if any((pc - x) % 12 in (1, 11) for x in ch.pcs()) else 0 for (_, _, ch) in units)
        pc = max((7, 0, STEPS[scale][2]), key=fits)
        top = max(up[-1] for (up, _) in voicings)
        if fits(pc) > 0:
            add(notes, 0, total, next(s for s in range(top + 2, top + 15) if s % 12 == pc), base - 1)
    if variant == "pedal bass" and units[0][2].bass == 0:   # the key note stays in the bass
        add(notes, 0, total, -12 if v["low"] else 0, base + 1)
    if variant in ("tied", "pedal top", "pedal bass", "passing"):
        notes = tie(notes)
    return notes, total, 0, variant


def tie(notes):
    """A note that the next chord keeps is one long note."""
    by_pitch = {}
    for n in sorted(notes):
        by_pitch.setdefault(n[2], []).append(list(n))
    out = []
    for runs in by_pitch.values():
        cur = runs[0]
        for n in runs[1:]:
            if n[0] == cur[0] + cur[1]:
                cur[1] += n[1]
                cur[3] = max(cur[3], n[3])
            else:
                out.append(tuple(cur))
                cur = n
        out.append(tuple(cur))
    return sorted(out)


def bass_note(c, ch, nxt, low):
    b = bass_semi(ch, low)
    top = 0 if low else 6                                   # chord notes stay under the chords above

    def above(interval):
        return b + interval if b + interval <= top else b + interval - 12

    if c in "Rr":
        return b
    if c == "8":
        return b + 12
    if c == "a":
        return bass_semi(nxt, low) - 1
    if c == "A":
        return bass_semi(nxt, low) + 1
    if ch.bass != ch.root:
        return b
    if c == "3":
        return above(ch.third())
    if c == "5":
        return above(ch.fifth())
    if c == "7":
        return above(ch.seventh() or 10)
    raise ValueError(c)


def add_bass(notes, pattern, units, total, low, vel=12, legato=True):
    low = low or "8" in pattern                             # room for the octave above the root
    for (at, length, c, held, acc, step) in parse_steps(pattern, total):
        i = unit_at(units, at, total)
        ch, nxt = units[i][2], units[(i + 1) % len(units)][2]
        length = length if held or legato and step >= 6 else short(step)
        add(notes, at, min(length, total - at), bass_note(c, ch, nxt, low), vel - (2 if c == "r" else 0) + (1 if acc else 0))


def build_progression(genre, prog, rng):
    scale, bars, _ = prog
    units, total = units_of(bars)
    chords, bass, swing = rng.choice(PROG_RHYTHMS[genre])
    voicings, v = chord_voicings(genre, units)
    notes = []
    vel = {"X": 14, "x": 12, "o": 9, "p": 13}
    for (at, length, c, held, acc, step) in parse_steps(chords, total):
        i = unit_at(units, at, total)
        if c == "p":
            i = (i + 1) % len(units)                        # the push: the next chord, early
        else:
            length = min(length, units[i][0] + units[i][1] - at)
        length = length if held else short(step)
        up = voicings[i][0]
        for k, s in enumerate(up):
            add(notes, at, min(length, total - at), s, vel[c] + (1 if k == len(up) - 1 else 0) - 1)
        if v["top"] and c == "X":
            add(notes, at, min(length, total - at), up[-1] + 12, vel[c] - 3)
    add_bass(notes, bass, units, total, v["low"], legato=genre not in ("Trance", "House"))
    return notes, total, swing, chords


def chord_ladder(ch, base, count=10):
    """The chord's notes from the bottom: 0 is its lowest note at or above `base`."""
    out, s = [], base
    pcs = set(ch.pcs())
    while len(out) < count:
        if s % 12 in pcs:
            out.append(s)
        s += 1
    return out


def figure_notes(notes, figure, units, total, base, ring, vel=11, accent=3):
    events = parse_steps(figure, total)
    for idx, (at, length, c, held, acc, step) in enumerate(events):
        i = unit_at(units, at, total)
        ch = units[i][2]
        lad = chord_ladder(ch, base + (ch.root if ch.root <= 6 else ch.root - 12))
        s = lad[min(int(c), len(lad) - 1)]
        if ring:
            end = units[i][0] + units[i][1]
            for (at2, _, c2, _, _, _) in events[idx + 1:]:     # until the same note comes again
                if at2 >= end:
                    break
                if c2 == c:
                    end = at2
                    break
            length = max(length, end - at)
        elif not held:
            length = short(step) if step <= 6 else step
        add(notes, at, min(length, total - at), s, vel + (accent if acc else 0) + (1 if at % BAR == 0 else 0))


def build_sequence(genre, prog, rng):
    scale, bars, _ = prog
    units, total = units_of(bars)
    kind = rng.random()
    notes = []
    v = VOICING[genre]
    if kind < 0.28:                                         # the chord enters note by note and rings
        voicings, _ = chord_voicings(genre, units)
        order = rng.choice(["up", "up", "down", "pyramid", "inside"])
        step = rng.choice([6, 12, 12]) if genre not in ("Trance", "House") else rng.choice([3, 6, 9])
        base = rng.choice([10, 11])
        for i, (start, dur, ch) in enumerate(units):
            up, bass = voicings[i]
            parts = [bass] + list(up)
            if order == "down":
                parts = parts[::-1]
            elif order == "pyramid":
                parts = [parts[0], parts[-1]] + parts[1:-1]
            elif order == "inside":
                parts = parts[1:-1] + [parts[0], parts[-1]]
            st = step if step * len(parts) <= dur else max(2, dur // len(parts))
            for k, s in enumerate(parts):
                add(notes, start + k * st, dur - k * st, s, base + k * 0.5)
        return notes, total, 0, "cascade " + order
    name, figure, ring, bass, swing = rng.choice(SEQ_FIGURES[genre])
    reach = max(int(c) for c in figure if c.isdigit())
    reach = 12 * (reach // 3) + (0, 4, 7)[reach % 3]         # how far above its lowest note the figure climbs
    bases = [7, 12] if genre in ("Trance", "House", "Hip-hop") else [0, 7]
    base = rng.choice([b for b in bases if b + 6 + reach <= 38] or [0])
    if bass:
        add_bass(notes, bass, units, total, v["low"], legato=genre not in ("Trance", "House"))
    elif base >= 7 and rng.random() < 0.5:
        for (start, dur, ch) in units:                      # a long bass under the figure
            add(notes, start, dur, bass_semi(ch, v["low"]), 11)
    figure_notes(notes, figure, units, total, base, ring)
    return notes, total, swing, name


def contour(kind, x):
    return {"arch": math.sin(math.pi * x) - 0.35, "fall": 0.7 - 1.3 * x, "rise": -0.6 + 1.2 * x,
            "wave": 0.7 * math.sin(2 * math.pi * x), "valley": 0.4 - math.sin(math.pi * x)}[kind]


def build_melody(genre, prog, rng):
    scale, bars, _ = prog
    units, total = units_of(bars)
    nbars = total // BAR
    rhythms, endings, swing = LINE_RHYTHMS[genre]
    a, b, c = (rng.choice(rhythms) for _ in range(3))
    form = rng.choice([[a, b, a, c], [a, a, b, c], [a, b, a, b], [a, b, c, b]])
    pattern = "|".join([form[i % 4] for i in range(nbars - 1)] + [rng.choice(endings)])
    slots = parse_steps(pattern, total)
    pent = genre in ("Soul", "Gospel", "Hip-hop") and rng.random() < 0.75
    lo, hi = (0, 19) if genre in ("Classical", "Cinematic", "Gospel") else (2, 21) if genre in ("Trance", "House") else (0, 17)
    centre, amp = (lo + hi) / 2, (hi - lo) * 0.38
    shape = rng.choice(["arch", "arch", "fall", "rise", "wave", "valley"])
    sevenths = genre in ("Jazz", "Soul", "Gospel", "House", "Hip-hop")

    def is_anchor(k):
        at, length = slots[k][0], slots[k][1]
        return (k == 0 or at % 24 == 0 or length >= 18 or slots[k - 1][0] // BAR != at // BAR
                or at - (slots[k - 1][0] + slots[k - 1][1]) >= 6 or k == len(slots) - 1)

    pitches = [None] * len(slots)
    prev, before = None, None
    for k in range(len(slots)):
        if not is_anchor(k):
            continue
        at = slots[k][0]
        ch = units[unit_at(units, at, total)][2]
        tones = [0, ch.third(), ch.fifth()] + ([ch.seventh()] if sevenths and ch.seventh() else [])
        pcs = {(ch.root + t) % 12 for t in tones}
        want = centre + amp * contour(shape, at / total)
        last = k == len(slots) - 1
        best, cost_best = None, 1e9
        for s in range(lo, hi + 1):
            if s % 12 not in pcs:
                continue
            cost = abs(s - want) + rng.random() * 1.5
            if prev is not None:
                cost += 2.0 * max(0, abs(s - prev) - 5) + (3.0 if s == prev else 0.0) + (1.5 if s == before else 0.0)
            if last:
                cost += 0.0 if s % 12 == ch.root else 1.5     # come to rest on the chord's own note
            if cost < cost_best:
                best, cost_best = s, cost
        pitches[k] = best
        before, prev = prev, best

    anchors = [k for k in range(len(slots)) if pitches[k] is not None]
    bulge = {}
    for n, k in enumerate(anchors):
        nk = anchors[n + 1] if n + 1 < len(anchors) else None
        m = (nk if nk is not None else len(slots)) - k - 1
        if m <= 0:
            continue
        a_semi, b_semi = pitches[k], pitches[nk] if nk is not None else pitches[k]
        key = (slots[k][0] % BAR, m)                         # the same figure where the rhythm returns
        sign = bulge.setdefault(key, rng.choice([1, 1, -1]))
        last_idx = None
        for j in range(1, m + 1):
            at = slots[k + j][0]
            ch = units[unit_at(units, at, total)][2]
            lad = ladder(bar_pcs(scale, ch, pent), lo - 3, hi + 3)
            ia, ib = nearest(lad, a_semi), nearest(lad, b_semi)
            d, x = ib - ia, j / (m + 1)
            pos = ia + d * x
            extra = (m + 1) - abs(d)
            if extra > 0:
                pos += sign * min(2.0, extra / 2 + 0.5) * math.sin(math.pi * x)
            idx = int(round(pos))
            if idx == (last_idx if last_idx is not None else ia) and genre not in ("Trance", "House", "Hip-hop"):
                idx += sign if 0 <= idx + sign < len(lad) else -sign
            if j == m and idx == ib and nk is not None:
                idx = ib - (1 if d > 0 else -1 if d < 0 else sign)
            idx = max(0, min(len(lad) - 1, idx))
            pitches[k + j] = lad[idx]
            last_idx = idx
        if genre == "Jazz" and nk is not None and slots[nk - 1][1] <= 6 and rng.random() < 0.4:
            pitches[nk - 1] = b_semi - 1                     # the bebop approach: a semitone from below

    notes = []
    legato = genre in ("Classical", "Cinematic", "Jazz", "Soul", "Gospel")
    for k, (at, length, _, held, _, step) in enumerate(slots):
        x = at / total
        vel = 11 + (1 if at % BAR == 0 else 0) + (1 if at % 24 == 0 else 0) + 1.5 * max(0.0, contour(shape, x))
        add(notes, at, length if held or legato else short(step), pitches[k], vel)
    return notes, total, swing, "melody " + shape


def build_walk(genre, prog, rng, swing):
    """A walking bass: the root, a step, a chord note, and a semitone into the next root."""
    scale, bars, _ = prog
    units, total = units_of(bars)
    notes, lo, hi = [], -10, 9
    prev = None
    for i, (start, dur, ch) in enumerate(units):
        nxt = units[(i + 1) % len(units)][2]
        root = min((s for s in range(lo, hi + 1) if s % 12 == ch.bass), key=lambda s: abs(s - (prev if prev is not None else 0)))
        target = min((s for s in range(lo - 2, hi + 3) if s % 12 == nxt.bass), key=lambda s: abs(s - root))
        beats = dur // TPB
        lad = ladder(bar_pcs(scale, ch), lo - 4, hi + 4)
        chord_tones = [s for s in lad if s % 12 in ch.pcs()]
        line = [root]
        up = target >= root if target != root else rng.random() < 0.5
        for bt in range(1, beats):
            cur = line[-1]
            if bt == beats - 1:
                line.append(target - 1 if rng.random() < 0.6 or target + 1 > hi + 2 else target + 1)
            elif bt == beats // 2 and beats >= 4:
                opts = [s for s in chord_tones if s != cur and abs(s - cur) <= 7 and (s > cur) == up] or [s for s in chord_tones if s != cur]
                line.append(min(opts, key=lambda s: abs(s - cur) + rng.random()))
            else:
                idx = nearest(lad, cur) + (1 if up else -1)
                line.append(lad[max(0, min(len(lad) - 1, idx))])
        for bt, s in enumerate(line):
            add(notes, start + bt * TPB, TPB, s, 12 + (1 if bt == 0 else 0) - (1 if bt % 2 else 0))
        prev = line[-1]
    return notes, total, swing, "walk"


def build_line(genre, prog, rng):
    scale, bars, _ = prog
    units, total = units_of(bars)
    kind = rng.random()
    riffs = RIFF_FIGURES.get(genre)
    share = {"Classical": 0.75, "Cinematic": 0.6, "Jazz": 0.55, "Soul": 0.6, "Gospel": 0.65, "Trance": 0.45, "House": 0.3, "Hip-hop": 0.45}[genre]
    if kind < share:
        return build_melody(genre, prog, rng)
    if riffs and kind < share + (1 - share) * 0.45:
        notes = []
        figure_notes(notes, rng.choice(riffs), units, total, rng.choice([0, 7]), False, vel=12, accent=2)
        return mono(notes), total, 0, "riff"
    figure, swing = rng.choice(BASS_FIGURES[genre])
    if figure == "walk":
        return build_walk(genre, prog, rng, swing)
    notes = []
    add_bass(notes, figure, units, total, False, vel=13, legato=genre not in ("Trance", "House"))
    return mono(notes), total, swing, "bass"


def mono(notes):
    """One note at a time: a note ends where the next begins."""
    notes = sorted(set(notes))
    out = []
    for i, (at, length, s, v) in enumerate(notes):
        if i + 1 < len(notes):
            if notes[i + 1][0] == at:
                continue
            length = min(length, notes[i + 1][0] - at)
        out.append((at, length, s, v))
    return out


BUILDERS = [build_swell, build_progression, build_sequence, build_line]


# ------------------------------------------------------------------------------------------

def fit(notes, role):
    """Keeps a phrase in the range Bowshots writes (and lines to one note at a time)."""
    if role == LINE:
        notes = mono(notes)
    lo = min(n[2] for n in notes)
    hi = max(n[2] for n in notes)
    shift = 0
    while lo + shift < -24:
        shift += 12
    while hi + shift > 40:
        shift -= 12
    return sorted((at, length, s + shift, v) for (at, length, s, v) in notes)


def make_library():
    phrases, seen, names = [], set(), set()
    for genre in GENRES:
        share = ROLE_SHARE[genre]
        counts = [COUNT[genre] * s // 20 for s in share]
        counts[1] += COUNT[genre] - sum(counts)
        for role, count in enumerate(counts):
            rng = random.Random(f"{genre}/{ROLES[role]}/v1")
            made, attempt = 0, 0
            decks = {m: [] for m in range(5)}
            while made < count:
                attempt += 1
                if attempt > count * 60:
                    raise RuntimeError(f"cannot find {count} different phrases for {genre} {ROLES[role]}")
                mood = made % 5
                if not decks[mood]:
                    decks[mood] = P[genre][mood][:]
                    rng.shuffle(decks[mood])
                text = decks[mood].pop()
                prog = parse_prog(text)
                notes, total, swing, how = BUILDERS[role](genre, prog, rng)
                notes = fit(notes, role)
                if len(notes) < 3 or len(notes) > 300:
                    continue
                key = tuple(notes)
                if key in seen:
                    continue
                seen.add(key)
                for _ in range(400):
                    name = f"{rng.choice(ADJECTIVES[mood])} {rng.choice(NOUNS[genre][role])}"
                    if name not in names:
                        break
                else:
                    raise RuntimeError("out of names")
                names.add(name)
                phrases.append(dict(name=name, genre=GENRES.index(genre), mood=mood, role=role, bars=total // BAR,
                                    scale=prog[0], swing=swing, chords=prog[2].replace(",", " - "), notes=notes, how=how))
                made += 1
    return phrases


# The four hand-written phrases of 0.3 (numbers 0 to 3; already in degrees)
FIRST = [
    dict(name="Melancholy", genre=1, mood=M, role=SWELL, bars=4, scale=0, swing=0, chords="i bVI bIII bVII", written=[
        (0, 48, 0, 0, 13), (0, 48, 4, 0, 12), (0, 48, 7, 0, 12), (0, 48, 9, 0, 13),
        (48, 48, -2, 0, 12), (48, 48, 2, 0, 12), (48, 48, 5, 0, 12), (48, 48, 7, 0, 13),
        (96, 48, -5, 0, 12), (96, 48, 2, 0, 12), (96, 48, 4, 0, 12), (96, 48, 6, 0, 13),
        (144, 48, -1, 0, 13), (144, 48, 3, 0, 12), (144, 48, 6, 0, 13), (144, 48, 8, 0, 14)]),
    dict(name="Rising Harmonics", genre=0, mood=T, role=SEQ, bars=4, scale=1, swing=0, chords="I vi IV V", written=[
        (0, 48, 0, 0, 11), (12, 36, 4, 0, 11), (24, 24, 9, 0, 12), (36, 12, 8, 0, 13),
        (48, 48, -2, 0, 11), (60, 36, 2, 0, 11), (72, 24, 7, 0, 12), (84, 12, 6, 0, 13),
        (96, 48, -4, 0, 11), (108, 36, 0, 0, 11), (120, 24, 5, 0, 12), (132, 12, 4, 0, 13),
        (144, 48, -3, 0, 12), (156, 36, 1, 0, 12), (168, 24, 6, 0, 13), (180, 12, 5, 0, 14)]),
    dict(name="Dark Pulse", genre=7, mood=D, role=PROG, bars=2, scale=3, swing=30, chords="i bII", written=[
        (0, 9, 0, 0, 14), (0, 9, 2, 0, 12), (0, 9, 4, 0, 12), (0, 9, 7, 0, 13),
        (18, 6, 0, 0, 10), (18, 6, 2, 0, 9), (18, 6, 4, 0, 9), (18, 6, 7, 0, 10),
        (30, 15, 0, 0, 12), (30, 15, 2, 0, 11), (30, 15, 4, 0, 11), (30, 15, 7, 0, 12),
        (48, 9, 1, 0, 14), (48, 9, 3, 0, 12), (48, 9, 5, 0, 12), (48, 9, 8, 0, 13),
        (66, 6, 1, 0, 10), (66, 6, 3, 0, 9), (66, 6, 5, 0, 9), (66, 6, 8, 0, 10),
        (78, 18, 1, 0, 12), (78, 18, 3, 0, 11), (78, 18, 5, 0, 11), (78, 18, 8, 0, 12)]),
    dict(name="Lament", genre=0, mood=M, role=LINE, bars=4, scale=6, swing=0, chords="", written=[
        (0, 24, 4, 0, 12), (24, 12, 3, 0, 11), (36, 12, 2, 0, 11), (48, 36, 1, 0, 12), (84, 12, 2, 0, 10),
        (96, 24, 0, 0, 12), (120, 12, -1, 0, 11), (132, 12, 0, 0, 11), (144, 18, 2, 0, 12), (162, 6, 1, 0, 10), (168, 24, -1, 0, 12)]),
]


def in_parts():
    """The phrases for players and singers, spelled in degrees as the others are."""
    phrases = []
    for p in bowshots_parts.PHRASES:
        scale = SC[p["scale"]]
        written, touches = [], []
        for (at, length, semi, vel, colour, touch) in p["notes"]:
            deg, alt = spell(semi, scale)
            assert -24 <= deg <= 39 and -1 <= alt <= 2 and semis_of(deg, scale, alt) == semi, (p["name"], semi, deg, alt)
            assert 0 <= at and length >= 1 and at + length <= p["bars"] * BAR, (p["name"], at, length)
            written.append((at, length, deg, alt, vel, colour))
            touches.append(touch)
        phrases.append(dict(p, genre=ALL_GENRES.index(p["genre"]), mood=MOODS.index(p["mood"]), role=ALL_ROLES.index(p["role"]), scale=scale, written=written, touches=touches))
    return phrases


def write_header(phrases, path):
    rows, infos, moves, touches, touch_from, first = [], [], [], [], None, 0
    for number, p in enumerate(FIRST + phrases):
        if p.get("auto"):
            assert len(p["auto"]) <= 4 and all(-1 <= amount <= 1 for *_, amount in p["auto"]), p["name"]
            moves.append("    { %d, { %s } },   // %s" % (number, ", ".join("{ %d, %d, %d, %.2ff }" % (
                bowshots_parts.MOVES.index(what), bowshots_parts.SHAPES.index(how), bowshots_parts.TIMES.index(over), amount) for what, how, over, amount in p["auto"]), p["name"]))
        if "written" in p:
            written = p["written"]
        else:
            written = []
            for (at, length, semi, vel) in p["notes"]:
                deg, alt = spell(semi, p["scale"])
                assert -24 <= deg <= 39 and -1 <= alt <= 2 and semis_of(deg, p["scale"], alt) == semi, (p["name"], semi, deg, alt)
                assert 0 <= at < p["bars"] * BAR and length >= 1 and at + length <= p["bars"] * BAR, (p["name"], at, length)
                written.append((at, length, deg, alt, vel))
        if "touches" in p:
            touch_from = first if touch_from is None else touch_from
            touches.append("    " + " ".join("{%d,%d,%d,%d}," % t for t in p["touches"]))
        rows.append("    " + " ".join("{" + ",".join("%d" % v for v in w) + "}," for w in written))
        infos.append('    { "%s", "%s", %d, %d, %d, %d, %d, %d, %d, %d },' % (
            p["name"], p["chords"], p["genre"], p["mood"], p["role"], p["bars"], p["scale"], p["swing"], first, len(written)))
        first += len(written)
    text = f"""/*
  ==============================================================================
    Jousimies - BowshotsLibraryData.h

    GENERATED by tools/make_bowshots.py - do not edit by hand. Edit the script
    and run it again. {len(infos)} phrases, {first} notes.

    Phrases are stored by number in songs and presets: the script only ever
    adds new ones at the end.
  ==============================================================================
*/
#pragma once

namespace jousimies::dsp
{{

namespace bowdata
{{
// at, len (ticks, 12 per beat), scale degree, alteration, loudness 1..16 (for players and singers 1..127, and then the
// note colour and what part it is: see BowWritten)
inline const BowWritten kNotes[] = {{
{chr(10).join(rows)}
}};

// How the notes of the phrases for players and singers are played (see BowTouch), from the first of them on
constexpr int kTouchFrom = {touch_from};
inline const BowTouch kTouches[] = {{
{chr(10).join(touches)}
}};
}} // namespace bowdata

// name, chords, genre, mood, role, bars, scale, swing, first note, number of notes
inline const BowInfo kBowPhrases[] = {{
{chr(10).join(infos)}
}};

// The few phrases with automation written into them: its number, and up to four lanes (target, shape, time, amount)
inline const BowAutomation kBowAutomation[] = {{
{chr(10).join(moves)}
}};

}} // namespace jousimies::dsp
"""
    with open(path, "w", newline="\n") as f:
        f.write(text)
    return first


def main():
    phrases = make_library()
    names = {p["name"] for p in FIRST + phrases}
    for p in in_parts():
        assert p["name"] not in names, f"the name {p['name']} is taken"
        names.add(p["name"])
        phrases.append(p)
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    path = os.path.join(root, "Source", "DSP", "BowshotsLibraryData.h")
    total_notes = write_header(phrases, path)
    print(f"wrote {path}: {len(FIRST) + len(phrases)} phrases, {total_notes} notes")
    if "--stats" in sys.argv:
        everything = FIRST + phrases
        print("by genre:", dict(Counter(ALL_GENRES[p["genre"]] for p in everything)))
        print("by role: ", dict(Counter(ALL_ROLES[p["role"]] for p in everything)))
        print("by mood: ", dict(Counter(MOODS[p["mood"]] for p in everything)))
        print("by bars: ", dict(sorted(Counter(p["bars"] for p in everything).items())))
        sizes = [len(p["notes"]) for p in phrases]
        print(f"notes per phrase: {min(sizes)} to {max(sizes)}, {sum(sizes) / len(sizes):.0f} on average")
        for g in GENRES:
            print(g, dict(Counter(p["how"].split()[0] for p in phrases if "how" in p and GENRES[p["genre"] % 8] == g)))


if __name__ == "__main__":
    main()
