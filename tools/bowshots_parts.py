"""
The Bowshots phrases for players and singers (roles Players and Singers): written by hand, in parts, one for the job of
each sound that reads its notes, and nine for Intelligent Strings. tools/make_bowshots.py puts them at the end of the
library. They are stored by number: add new ones at the END of PHRASES only.

How a part is written (`part`)
  c4/1.5   a note and its beats; [c4 e4 g4]/2 a chord; r/1 a rest. A bar line | is checked against the count.
  ~        slurred into the next note (a tick of overlap: one bow, the finger slides)
  .        short    > accented    < lighter    ' room to breathe after it    :5 in note colour 5 from here on
Every other note is held for its length less the time a bow needs to turn (a voice: for all of its length).

Colours for players. Performance Strings: 1 plays the first stroke of the sound, 2 and 3 its other strokes, all the rest
play as the first. Intelligent Strings: 1 and 11 to 16 read by themselves, 2 bowed, 3 staccato, 4 spiccato, 5 pizzicato,
6 tremolo, 7 marcato, 8 harmonics, 9 snap pizzicato, 10 col legno. So the parts beside the first are 11, 12, 13, 14:
parts of their own that every one of these sounds reads as it reads the first.
Colours for singers are words: 1 to 8 a verse (8 closes it: Amen in most), 13 to 16 the vowels Ah, Eh, Oh, Oo; in the
sounds that are about vowels 1 to 5 are Ah, Eh, Ee, Oh, Oo.

Loudness is what the reader of the notes goes by: .78 is a plain key. The bar and the phrase give it a shape: the first
beat weighs a little more, a phrase of four bars grows to a place past its middle, a line is louder where it is higher.
"""
import math
import re

TPB, BAR = 12, 48
ROOT = {"c": 48, "c#": 49, "d": 50, "eb": 51, "e": 40, "f": 41, "f#": 42, "g": 43, "ab": 44, "a": 45, "bb": 46, "b": 47}     # bowRootNote
PCS = {"c": 0, "d": 2, "e": 4, "f": 5, "g": 7, "a": 9, "b": 11}
LEADS, DOUBLED = 32, 64
TOKEN = re.compile(r"^(\[[^\]]+\]|[a-gr][#b]?-?\d?)/(\d*\.?\d+)([~.><']*)(?::(\d+))?([~.><']*)$")


def midi(name):
    m = re.match(r"^([a-g])([#b]?)(\d)$", name)
    if not m:
        raise ValueError(f"no such note: {name}")
    return PCS[m[1]] + {"#": 1, "b": -1, "": 0}[m[2]] + 12 * (int(m[3]) + 1)


def part(text, colour=1, loud=.78, leads=False, octaves=False, sung=False, arc=.05, times=1):
    """[(tick, length, note, loudness 0..1, colour byte)] and how many ticks the part goes on."""
    notes, at = [], 0
    for _ in range(times):
        now = colour
        for tok in re.findall(r"\[[^\]]+\]\S*|\S+", text.replace("|", " | ")):
            if tok == "|":
                if at % BAR:
                    raise ValueError(f"a bar line at beat {at / TPB} of {text[:60]}")
                continue
            m = TOKEN.match(tok)
            if not m:
                raise ValueError(f"cannot read {tok}")
            what, beats, how, col, more = m.groups()
            how += more
            ticks = round(float(beats) * TPB)
            if abs(ticks - float(beats) * TPB) > .05 * TPB:
                raise ValueError(f"{tok} is not on the grid")
            now = int(col) if col else now
            if what[0] != "r":
                length = (ticks + 1 if "~" in how else max(2, min(5, ticks // 2)) if "." in how else ticks if sung else
                          ticks - 1 if ticks >= 3 else ticks)
                if "'" in how:
                    length = max(2, ticks - 3)
                vel = loud + (.12 if ">" in how else 0) - (.12 if "<" in how else 0)
                vel += .03 if at % BAR == 0 else 0 if at % TPB == 0 else -.02
                for name in what.strip("[]").split():
                    notes.append([at, length, midi(name), vel, now])
            at += ticks
    middle = sum(n[2] for n in notes) / len(notes)
    flag = (LEADS if leads else 0) | (DOUBLED if octaves else 0)
    out = []
    for t, length, note, vel, now in notes:
        x = (t % (4 * BAR)) / (4 * BAR)
        shape = math.sin(.5 * math.pi * x / .62) if x < .62 else math.cos(.5 * math.pi * (x - .62) / .38)
        vel += arc * (shape - .5) + .04 * max(-1, min(1, (note - middle) / 12))
        out.append((t, length, note, max(.15, min(1, vel)), now | flag))
    return out, at


def lead(text, colour=1, loud=.8, **kw):
    return part(text, colour, loud, leads=True, **kw)


def sing(text, colour=1, loud=.76, **kw):
    return part(text, colour, loud, sung=True, **kw)


def choir(text, loud=.76):
    """Everybody sings the same words together: "beats@word soprano alto tenor bass; ...", - for who is silent."""
    voices, at = [[], [], [], []], 0
    for item in text.replace("\n", " ").split(";"):
        words = [w for w in item.split() if w != "|"]
        if not words:
            continue
        beats, word = words[0].split("@")
        for v in range(4):
            voices[v].append(f"{words[1 + v] if words[1 + v] != '-' else 'r'}/{beats}:{word}")      # (a ' after the word is a breath, as in a part)
        at += float(beats)
    if at % 4:
        raise ValueError(f"{at} beats: {text[:60]}")
    rows = []
    for v in range(4):
        if any(t[0] != "r" for t in voices[v]):
            rows.append(part(" ".join(voices[v]), 1, loud + (.03 if v == 0 else -.03 if v in (1, 2) else 0), leads=v == 0, sung=True))
    return rows


PHRASES = []
# (as they stand in BowshotsLibrary.h)
MOVES = ["Nothing", "Cutoff", "Resonance", "Pan", "Volume", "Bow pressure", "Bow position", "Vowel morph", "Granular mix", "Ensemble mix", "Brightness", "Pressure"]
SHAPES = ["Rise", "Fall", "Swell", "Wave", "Step", "Random"]
TIMES = ["Each note", "1 beat", "1 bar", "2 bars", "4 bars", "Whole phrase"]


def phrase(name, genre, mood, role, sound, bpm, key, scale, chords, *parts, swing=0, auto=()):
    """auto: what the phrase moves besides its notes, up to four of (target, shape, time, amount -1..1) in the words of MOVES, SHAPES
    and TIMES. Only where a phrase asks for it: most sounds play best as they are.
    sound: the preset it is made for; bpm: the tempo it is tried at (both for the presets and the tests)."""
    rows = []
    for p in parts:
        rows += p if isinstance(p, list) else [p]
    ends = {end for _, end in rows}
    bars = max(ends) // BAR
    if any(bars * BAR % e for e in ends) or max(ends) % BAR:
        raise ValueError(f"{name}: parts of {sorted(e / BAR for e in ends)} bars")
    notes = []
    for some, end in rows:                            # (a part that is shorter than the phrase goes round again)
        for k in range(bars * BAR // end):
            notes += [(t + k * end, min(length, bars * BAR - t - k * end), n, v, c) for t, length, n, v, c in some]
    PHRASES.append(dict(name=name, genre=genre, mood=mood, role=role, sound=sound, bpm=bpm, scale=scale, bars=bars, swing=swing, auto=list(auto),
                        chords=chords, notes=sorted((t, l, n - ROOT[key], round(127 * v), c) for t, l, n, v, c in notes)))


def players(name, genre, mood, *rest, **kw):
    phrase(name, genre, mood, "Players", *rest, **kw)


def singers(name, genre, mood, *rest, **kw):
    phrase(name, genre, mood, "Singers", *rest, **kw)


# ==============================================================================================
# Intelligent Strings: a whole arrangement, every stroke in its colour
# ==============================================================================================
IS = "Intelligent Strings"

players("First Rehearsal", "Cinematic", "Beautiful", IS, 100, "a", "minor", "i VI III VII i VI VII i",
    lead("a4/1.5~ b4/.5~ c5/1~ e5/1 | d5/1.5~ c5/.5~ a4/2 | g4/1.5~ a4/.5~ c5/1~ e5/1 | d5/3~ b4/1' |"
         "c5/1.5~ d5/.5~ e5/1~ a5/1 | g5/1.5~ f5/.5~ e5/1~ c5/1 | d5/1~ e5/1~ d5/1~ b4/1 | a4/4'"),
    part("a2/1 [c4 e4]/1< e3/1 [c4 e4]/1< | f2/1 [a3 c4]/1< c3/1 [a3 c4]/1< | c3/1 [g3 e4]/1< g3/1 [g3 e4]/1< | g2/1 [b3 d4]/1< d3/1 [b3 d4]/1< |"
         "a2/1 [c4 e4]/1< e3/1 [c4 e4]/1< | f2/1 [a3 c4]/1< c3/1 [a3 c4]/1< | g2/1 [b3 d4]/1< d3/1 [b3 d4]/1< | a2/1 e3/1 a3/1 r/1", 5, .72),
    part("r/16 | e4/4~ | f4/2~ e4/2~ | d4/4~ | c4/4'", 12, .6))

players("Chase in Color", "Cinematic", "Dark", IS, 126, "a", "minor", "i i VI VI iv iv V V",
    part("a2/.5> a2/.5 c3/.5 a2/.5 e3/.5> a2/.5 c3/.5 a2/.5 | a2/.5> a2/.5 c3/.5 a2/.5 e3/.5> a2/.5 c3/.5 e3/.5 |"
         "f2/.5> f2/.5 a2/.5 f2/.5 c3/.5> f2/.5 a2/.5 f2/.5 | f2/.5> f2/.5 a2/.5 f2/.5 c3/.5> f2/.5 a2/.5 c3/.5 |"
         "d3/.5> d3/.5 f3/.5 d3/.5 a3/.5> d3/.5 f3/.5 d3/.5 | d3/.5> d3/.5 f3/.5 d3/.5 a3/.5> d3/.5 f3/.5 a3/.5 |"
         "e3/.5> e3/.5 g#3/.5 e3/.5 b3/.5> e3/.5 g#3/.5 e3/.5 | e3/.5> e3/.5 g#3/.5 b3/.5 e4/.5> b3/.5 g#3/.5 e3/.5", 4, .74),
    lead("r/8 | a4/3 c5/1 | a4/4' | d5/3 f5/1 | e5/2 d5/2' | e5/4~ | g#5/4'", 2, .82, octaves=True),
    part("[a3 e4 a4]/1.5 [a3 e4 a4]/2.5 | r/4 | [a3 c4 f4]/1.5 [a3 c4 f4]/2.5 | r/4 | [a3 d4 f4]/1.5 [a3 d4 f4]/2.5 | r/4 | r/8", 7, .84),
    part("r/24 | [e4 g#4 b4]/8", 6, .66))

players("Pluck and Answer", "Classical", "Groovy", IS, 112, "c", "major", "I vi ii V I vi ii-V I",
    lead("e5/.5. g5/.5. e5/.5. c5/.5. e5/1. r/1 | c5/.5. e5/.5. c5/.5. a4/.5. c5/1. r/1 | d5/.5. f5/.5. d5/.5. a4/.5. d5/1. r/1 | b4/.5. d5/.5. g5/.5. f5/.5. d5/1. r/1 |"
         "e5/.5. g5/.5. c6/.5. g5/.5. e5/1. r/1 | c5/.5. e5/.5. a5/.5. e5/.5. c5/1. r/1 | d5/.5. f5/.5. a5/.5. f5/.5. b4/.5. d5/.5. g5/.5. f5/.5. | e5/1. g4/1. c5/1. r/1", 5, .76),
    part("r/3 g5/.25:4 a5/.25 g5/.5. | r/3 e5/.25 f5/.25 e5/.5. | r/3 f5/.25 g5/.25 f5/.5. | r/3 g5/.25 a5/.25 b5/.5. |"
         "r/3 g5/.25 a5/.25 g5/.5. | r/3 e5/.25 f5/.25 e5/.5. | r/8", 4, .66),
    part("c3/1. e3/1. g3/1. e3/1. | a2/1. c3/1. e3/1. c3/1. | d3/1. f3/1. a3/1. f3/1. | g2/1. b2/1. d3/1. f3/1. |"
         "c3/1. e3/1. g3/1. e3/1. | a2/1. c3/1. e3/1. c3/1. | d3/1. f3/1. g2/1. b2/1. | c3/1. g2/1. c3/1. r/1", 5, .74))

players("Slow Morning", "Ambient", "Transcendent", IS, 66, "c", "major", "I iii IV I vi IV V I",
    lead("g4/4~ | b4/2~ g4/2~ | a4/3~ c5/1~ | g4/4' | e5/3~ d5/1~ | c5/4~ | d5/2~ b4/2~ | c5/4'", 1, .62),
    part("e4/4~ | e4/4~ | f4/4~ | e4/4' | c4/4~ | a4/4~ | g4/4~ | g4/4'", 11, .52),
    part("c4/4~ | b3/4~ | c4/4~ | c4/4' | a3/4~ | f4/4~ | f4/2~ d4/2~ | e4/4'", 12, .5),
    part("c3/4~ | e3/4~ | f3/4~ | c3/4' | a2/4~ | f2/4~ | g2/4~ | c3/4'", 13, .56),
    part("r/12 | r/2 g6/2 | r/12 | r/1 e6/1 g6/2", 8, .5))

players("Four at a Table", "Classical", "Beautiful", IS, 108, "g", "major", "I V I V I IV V I",
    lead("d5/1 b4/.5~ d5/.5 g5/1 d5/1 | c5/.5~ b4/.5 a4/1. a4/1. r/1 | b4/1 g4/.5~ b4/.5 d5/1 b4/1 | a4/.5~ g4/.5 f#4/1. d4/1. r/1 |"
         "d5/1 b4/.5~ d5/.5 g5/1 d5/1 | e5/.5~ d5/.5 c5/1 e5/1 g5/1 | f#5/.5~ e5/.5 d5/.5~ c5/.5 b4/1 a4/1 | g4/2 r/2"),
    part("r/.5 [b3 g4]/.5.< [b3 g4]/.5.< [b3 g4]/.5.< r/.5 [b3 g4]/.5.< [b3 g4]/.5.< [b3 g4]/.5.< | r/.5 [c4 f#4]/.5.< [c4 f#4]/.5.< [c4 f#4]/.5.< d4/.5~ e4/.5~ f#4/1' |"
         "r/.5 [b3 g4]/.5.< [b3 g4]/.5.< [b3 g4]/.5.< r/.5 [b3 g4]/.5.< [b3 g4]/.5.< [b3 g4]/.5.< | r/.5 [a3 d4]/.5.< [a3 d4]/.5.< [a3 d4]/.5.< a3/.5~ b3/.5~ c4/1' |"
         "r/.5 [b3 g4]/.5.< [b3 g4]/.5.< [b3 g4]/.5.< r/.5 [b3 g4]/.5.< [b3 g4]/.5.< [b3 g4]/.5.< | r/.5 [c4 g4]/.5.< [c4 g4]/.5.< [c4 g4]/.5.< r/.5 [c4 g4]/.5.< [c4 g4]/.5.< [c4 g4]/.5.< |"
         "[a3 d4]/2 [d4 g4]/1 [c4 f#4]/1 | [b3 d4]/2 r/2", 11, .68),
    part("g2/1. r/1 b2/1. r/1 | d3/1. r/1 d3/1. r/1 | g2/1. r/1 g3/1. r/1 | d3/1. r/1 d3/1. r/1 | g2/1. r/1 b2/1. r/1 | c3/1. r/1 e3/1. r/1 | d3/2 d3/2 | g2/2 r/2", 5, .72))

players("Trailer Door", "Cinematic", "Dark", IS, 96, "d", "minor", "i i VI VI iv iv V V",
    part(" | ".join(f"{k}/.5> {k}/.5< {k}/.25< {k}/.25< {k}/.5< {k}/.5> {k}/.5< {k}/.25< {k}/.25< {k}/.5<" for k in "d3 d3 bb2 bb2 g3 g3 a3 a3".split()), 10, .72),
    part("[d2 d3]/1> r/2.5 [d2 d3]/.5 | [d2 d3]/1> r/3 | [bb1 bb2]/1> r/2.5 [bb1 bb2]/.5 | [bb1 bb2]/1> r/3 | [g2 g3]/1> r/2.5 [g2 g3]/.5 | [g2 g3]/1> r/3 |"
         "[a1 a2]/1> r/1 [a1 a2]/1> r/1 | [a1 a2]/1> [a1 a2]/1> [a1 a2]/1> r/1", 9, .84),
    lead("a4/3 bb4/1 | a4/4 | d5/3 c5/1 | bb4/4 | bb4/3 d5/1 | g5/4 | e5/4 | a5/2. r/2", 7, .84, octaves=True),
    part("r/16 | [d4 g4 bb4]/8 | [c#4 e4 a4]/6 r/2", 6, .7))

players("Verse and Chorus", "Pop", "Beautiful", IS, 104, "a", "minor", "i VI III VII x2",
    part("[c4 e4 a4]/.5> [c4 e4 a4]/.5< [c4 e4 a4]/.5 [c4 e4 a4]/.5< [c4 e4 a4]/.5 [c4 e4 a4]/.5< [c4 e4 a4]/.5 [c4 e4 a4]/.5< |"
         "[c4 f4 a4]/.5> [c4 f4 a4]/.5< [c4 f4 a4]/.5 [c4 f4 a4]/.5< [c4 f4 a4]/.5 [c4 f4 a4]/.5< [c4 f4 a4]/.5 [c4 f4 a4]/.5< |"
         "[c4 e4 g4]/.5> [c4 e4 g4]/.5< [c4 e4 g4]/.5 [c4 e4 g4]/.5< [c4 e4 g4]/.5 [c4 e4 g4]/.5< [c4 e4 g4]/.5 [c4 e4 g4]/.5< |"
         "[b3 d4 g4]/.5> [b3 d4 g4]/.5< [b3 d4 g4]/.5 [b3 d4 g4]/.5< [b3 d4 g4]/.5 [b3 d4 g4]/.5< [b3 d4 g4]/.5> [b3 d4 g4]/.5> |", 3, .68),
    part("a2/4 | f2/4 | c3/4 | g2/4 | a2/4 | f2/4 | c3/4 | g2/4", 2, .72),
    lead("r/14 e5/1~ d5/1~ | e5/3~ c5/1 | a5/3~ g5/1~ | g5/2~ e5/2~ | d5/4'", 1, .8, octaves=True))

players("Long Goodbye", "Classical", "Melancholic", IS, 72, "a", "minor", "i VII VI V i iv V i",
    lead("e5/3~ c5/1 | d5/2~ b4/2 | c5/1.5~ b4/.5~ a4/2 | g#4/3~ b4/1' | c5/1~ e5/1~ a5/2~ | f5/1.5~ e5/.5~ d5/2 | c5/1~ d5/.5~ c5/.5~ b4/1~ g#4/1 | a4/4'", 1, .72),
    part("a3/1 [c4 e4]/1< [c4 e4]/2< | g3/1 [b3 d4]/1< [b3 d4]/2< | f3/1 [a3 c4]/1< [a3 c4]/2< | e3/1 [g#3 b3]/1< [g#3 b3]/2< |"
         "a2/1 [c4 e4]/1< [c4 e4]/2< | d3/1 [a3 d4]/1< [a3 d4]/2< | e3/1 [g#3 d4]/1< [g#3 d4]/2< | a2/1 e3/1 a3/2", 5, .66),
    part("r/16 | e4/4~ | f4/4~ | e4/4~ | e4/4'", 11, .54))

players("Tremolo Sunrise", "Cinematic", "Transcendent", IS, 88, "d", "major", "I V/3 vi IV I V/3 IV I",
    part("[a4 d5]/4 | [a4 c#5]/4 | [f#4 b4]/4 | [g4 b4]/4 | [a4 d5]/4 | [a4 e5]/4 | [b4 d5]/4 | [a4 d5]/4", 6, .56),
    part("d3/4~ | c#3/4~ | b2/4~ | g2/4' | d3/4~ | c#3/4~ | g2/4~ | d3/4'", 13, .7),
    lead("f#4/2~ a4/2~ | e4/3~ f#4/1~ | d4/2~ f#4/2~ | b4/3~ a4/1' | f#4/1~ a4/1~ d5/2~ | c#5/2~ a4/2~ | b4/1.5~ a4/.5~ g4/1~ e4/1~ | f#4/4'", 2, .78),
    part("r/28 | r/1 f#6/1 a6/2", 8, .52))

# ==============================================================================================
# Performance Strings: one for each, in the order of the bank's groups
# ==============================================================================================
# ---- Pop and ballad
players("Under the Vocal", "Pop", "Beautiful", "Pop Vocal Pad Strings", 96, "a", "minor", "i VI III VII x2",
    lead("e4/4~ | f4/4~ | e4/4~ | d4/4~ | a4/4~ | a4/4~ | g4/4~ | g4/2~ d4/2~", 1, .7),
    part("c4/4~ | c4/4~ | c4/4~ | b3/4~ | e4/4~ | f4/4~ | e4/4~ | d4/2~ b3/2~", 11, .62),
    part("a3/4~ | a3/4~ | g3/4~ | g3/4~ | c4/4~ | c4/4~ | c4/4~ | b3/2~ g3/2~", 12, .6),
    part("a2/4~ | f2/4~ | c3/4~ | g2/4~ | a2/4~ | f2/4~ | c3/4~ | g2/4~", 13, .68))

players("Chorus Opens", "Pop", "Transcendent", "Pop Chorus Lift", 110, "a", "minor", "i VI III VII",
    part("[a3 c4 e4]/3' [a3 c4 e4]/.5.> [a3 c4 e4]/.5.> | [f3 a3 c4]/3' [f3 a3 c4]/.5.> [f3 a3 c4]/.5.> | [g3 c4 e4]/3' [g3 c4 e4]/.5.> [g3 c4 e4]/.5.> | r/4", 11, .76),
    lead("c5/2~ e5/2~ | f5/2~ a5/2~ | g5/2~ c6/2~ | b5/4'", 1, .8),
    part("a2/4 | f2/4 | c3/4 | g2/4", 12, .74),
    part("r/12 | [g3 b3 d4 g4]/4", 2, .74))

players("Four Chairs", "Pop", "Beautiful", "Pop Verse Quartet", 84, "c", "major", "I V/3 vi IV I V/3 IV V",
    lead("e5/1.5~ d5/.5~ c5/1~ g4/1 | b4/1.5~ c5/.5~ d5/2 | c5/1.5~ b4/.5~ a4/1~ e4/1 | f4/1~ a4/1~ g4/2' |"
         "e5/1.5~ d5/.5~ c5/1~ g4/1 | b4/1.5~ c5/.5~ d5/1~ g5/1 | f5/1.5~ e5/.5~ c5/1~ a4/1 | b4/1~ d5/1~ g4/2'"),
    part("g4/1 g4/1 e4/1 e4/1 | g4/1 g4/1 g4/1 g4/1 | e4/1 e4/1 c4/1 c4/1 | c4/1 f4/1 f4/1 e4/1 | g4/1 g4/1 e4/1 e4/1 | g4/1 g4/1 g4/1 b4/1 | a4/1 a4/1 f4/1 f4/1 | g4/2 f4/2'", 11, .62),
    part("c4/2 c4/2 | d4/2 d4/2 | a3/2 a3/2 | a3/2 c4/2 | c4/2 c4/2 | d4/2 d4/2 | c4/2 c4/2 | d4/2 b3/2", 12, .6),
    part("c3/4~ | b2/4~ | a2/4~ | f2/2~ c3/2' | c3/4~ | b2/4~ | f2/4~ | g2/4'", 13, .7))

players("Octaves Up Front", "Pop", "Groovy", "Pop Octave Hook", 118, "a", "minor", "i III VI VII",
    lead("a4/.5 c5/.5 e5/1.5~> d5/.5 c5/.5~ d5/.5 | c5/.5 a4/.5 g4/2 r/.5 g4/.5 | c5/.5 e5/.5 g5/1.5~> f5/.5 e5/.5~ f5/.5 | e5/.5 c5/.5 d5/3'", 1, .8, octaves=True))

players("Slow Dance", "Pop", "Melancholic", "Ballad Swell Strings", 68, "c", "major", "I V/3 vi IV I/5 V I I",
    lead("g4/4~ | g4/2~ d5/2~ | c5/3~ e5/1~ | a4/4' | g4/2~ e5/2~ | d5/3~ b4/1~ | c5/4~ | c5/4'", 1, .72),
    part("e4/4~ | d4/4~ | e4/4~ | f4/4' | e4/4~ | f4/4~ | f4/2~ e4/2~ | e4/4'", 11, .6),
    part("c4/4~ | b3/4~ | c4/4~ | c4/4' | c4/4~ | b3/4~ | g3/4~ | g3/4'", 12, .58),
    part("c3/4~ | b2/4~ | a2/4~ | f2/4' | g2/4~ | g2/4~ | c3/4~ | c3/4'", 13, .66))

players("Skip Along", "Pop", "Groovy", "Pop Pizzicato Bounce", 108, "a", "minor", "i VI III VII x2",
    part("a3/.5> c4/.5 e4/.5 c4/.5 a4/.5> e4/.5 c4/.5 e4/.5 | f3/.5> a3/.5 c4/.5 a3/.5 f4/.5> c4/.5 a3/.5 c4/.5 |"
         "g3/.5> c4/.5 e4/.5 c4/.5 g4/.5> e4/.5 c4/.5 e4/.5 | g3/.5> b3/.5 d4/.5 b3/.5 g4/.5> d4/.5 b3/.5 d4/.5", 1, .7),
    part("a2/1 r/1 e3/1 r/1 | f2/1 r/1 c3/1 r/1 | c3/1 r/1 g2/1 r/1 | g2/1 r/1 d3/1 r/1", 11, .74),
    lead("r/8 | e5/3~ g5/1~ | d5/4' | c5/2~ e5/2~ | a5/3~ g5/1 | e5/2~ d5/1~ c5/1~ | d5/4'", 2, .68))

# ---- Hip-hop, trap and R&B
players("Low Lights", "Hip-hop", "Dark", "Trap Dark Staccato", 140, "a", "minor", "i i VI V",
    lead("a3/.75.> a3/.75. c4/.5. a3/.75.> e4/.75. c4/.5. | a3/.75.> a3/.75. c4/.5. b3/.75.> g3/.75. b3/.5. |"
         "a3/.75.> f3/.75. a3/.5. c4/.75.> a3/.75. f3/.5. | g#3/.75.> g#3/.75. b3/.5. e4/1.> r/1", 1, .78),
    part("a2/.75.> r/2.25 a2/1. | a2/.75.> r/2.25 g2/1. | f2/.75.> r/2.25 f2/1. | e2/.75.> r/2.25 e2/1.", 11, .82),
    part("r/8 | [c4 f4]/4 | [b3 e4]/2 r/2", 2, .62),
    part("r/14 [g#3 b3]/2", 3, .7))

players("Window Seat", "Hip-hop", "Melancholic", "Trap Pizzicato Melody", 140, "a", "harmonic", "i i V V",
    lead("a4/.75> c5/.75 e5/.5 c5/.75 a4/.75 c5/.5 | g#4/.75> b4/.75 e5/.5 b4/.5 g#4/.5 b4/.5 e4/.5 |"
         "a4/.75> c5/.75 e5/.5 c5/.75 a4/.75 c5/.5 | b4/.75> d5/.75 e5/.5 d5/.5 b4/.5 g#4/.5 e4/.5", 1, .76),
    part("a3/2 e3/2 | e3/2 b3/2 | a3/2 e3/2 | e3/2 g#3/1 b3/1", 11, .66))

players("Elastic", "Hip-hop", "Groovy", "R&B Spiccato Riff", 94, "a", "dorian", "i7 IV7",
    lead("a4/.5> a4/.25 c5/.25 r/.25 d5/.25 e5/.5> r/.5 g5/.25 e5/.25 d5/.25 c5/.25 a4/.5 | r/4 | a4/.5> a4/.25 c5/.25 r/.25 d5/.25 e5/.5> r/.5 a5/.25 g5/.25 e5/.25 d5/.25 c5/.5 | r/4", 1, .78),
    part("[c4 e4 g4]/.5> r/1 [c4 e4 g4]/.5 r/2 | [c4 d4 f#4]/.5> r/1 [c4 d4 f#4]/.5 r/2", 11, .7),
    part("a3/1 r/.5 a3/.5 r/1 g3/.5 a3/.5 | d3/1 r/.5 d3/.5 r/1 a3/.5 d3/.5", 12, .74),
    part("r/4 | r/.5 f#5/1.5~ e5/1~ d5/1' | r/4 | r/.5 a5/1.5~ f#5/1~ e5/1'", 2, .7))

players("Velvet Room", "Soul", "Melancholic", "Soul Section Slides", 70, "c", "minor", "i VI i VI iv VII i VI",
    lead("r/2 g4/1~ c5/1~ | c5/2' eb5/1 d5/1 | c5/2.5 r/.5 g4/1~ | eb5/3 r/1 | f5/1.5 d5/1.5 bb4/1 | bb4/2' g4/1 bb4/1 | c5/2 eb5/1~ g5/1~ | g5/1 eb5/3'", 1, .74, octaves=True),
    part("eb4/4 | c4/4 | eb4/4 | c4/4 | c4/4 | d4/4 | eb4/4 | c4/4", 11, .5),
    part("g3/4 | ab3/4 | g3/4 | eb3/4 | f3/4 | bb3/4 | g3/4 | ab3/4", 12, .5))

players("Locked Door", "Hip-hop", "Dark", "Trap Tremolo Tension", 130, "a", "harmonic", "i VI V V",
    part("[a3 c4 e4]/4 | [a3 c4 f4]/4 | [g#3 b3 e4]/4 | [g#3 b3 e4]/2 r/2", 1, .56),
    lead("a4/4 | a4/4 | g#4/4 | b4/2 r/2", 11, .62),
    part("a2/8 | e2/4 | e2/2 r/2", 2, .74),
    part("r/14 [e3 g#3 e4]/.5.> r/.5 [e3 g#3 e4]/.5.> r/.5", 3, .86))

players("Dusty Sleeve", "Hip-hop", "Groovy", "Boom Bap Chamber Stabs", 90, "a", "minor", "i9 VImaj7 iv7 V7",
    part("[c4 g4]/.5> r/1 [c4 g4]/.5 r/.5 [c4 g4]/.5 r/.5 [c4 g4]/.5 | [a3 e4]/.5> r/1 [a3 e4]/2.5' | [c4 f4]/.5> r/1 [c4 f4]/.5 r/.5 [c4 f4]/.5 r/.5 [c4 f4]/.5 | [g#3 d4]/.5> r/1 [g#3 d4]/2.5'", 1, .7),
    lead("b4/.5> r/1 b4/.5 r/.5 a4/.5 r/.5 g4/.5 | a4/.5> r/1 c5/2.5' | a4/.5> r/1 a4/.5 r/.5 g4/.5 r/.5 f4/.5 | e4/.5> r/1 b4/2.5'", 1, .78),
    part("a2/.5> r/1 a2/.5 r/.5 a2/.5 r/.5 a2/.5 | f2/.5> r/1 f2/2.5' | d3/.5> r/1 d3/.5 r/.5 d3/.5 r/.5 d3/.5 | e2/.5> r/1 e2/2.5'", 11, .76))

# ---- House, disco and trance
players("Mirrorball Steps", "House", "Groovy", "Disco Stabs", 122, "a", "minor", "i7 IV7 i7 IV7 VI VII i i",
    part("r/.5 [g4 c5 e5]/.5. r/1 r/.5 [g4 c5 e5]/.5. r/1 | r/.5 [f#4 c5 d5]/.5. r/1 r/.5 [f#4 c5 d5]/.5. [f#4 c5 d5]/.5. r/.5 |"
         "r/.5 [g4 c5 e5]/.5. r/1 r/.5 [g4 c5 e5]/.5. r/1 | r/.5 [f#4 c5 d5]/.5. r/1 r/.5 [f#4 c5 d5]/.5. [f#4 c5 d5]/.5. r/.5 |"
         "r/.5 [a4 c5 f5]/.5. r/1 r/.5 [a4 c5 f5]/.5. r/1 | r/.5 [b4 d5 g5]/.5. r/1 r/.5 [b4 d5 g5]/.5. [b4 d5 g5]/.5. r/.5 |"
         "r/.5 [g4 c5 e5]/.5. r/1 r/.5 [g4 c5 e5]/.5. r/1 | [g4 c5 e5]/.5.> r/1 [g4 c5 e5]/.5. r/.5 [g4 c5 e5]/.5. [g4 c5 e5]/.5.> r/.5", 1, .72),
    part("a3/.5.> a3/.5. a4/.5. a3/.5. a3/.5. a4/.5. g3/.5. g4/.5. | d3/.5.> d3/.5. d4/.5. d3/.5. d3/.5. d4/.5. e3/.5. g3/.5. |"
         "a3/.5.> a3/.5. a4/.5. a3/.5. a3/.5. a4/.5. g3/.5. g4/.5. | d3/.5.> d3/.5. d4/.5. d3/.5. d3/.5. d4/.5. e3/.5. g3/.5. |"
         "f3/.5.> f3/.5. f4/.5. f3/.5. f3/.5. f4/.5. f3/.5. f4/.5. | g3/.5.> g3/.5. g4/.5. g3/.5. g3/.5. g4/.5. g3/.5. g4/.5. |"
         "a3/.5.> a3/.5. a4/.5. a3/.5. a3/.5. a4/.5. g3/.5. g4/.5. | a3/.5.> r/1 a3/.5. r/.5 a3/.5. a3/.5.> r/.5", 11, .7),
    lead("r/16 | a5/4 | b5/4 | c6/4 | r/4", 2, .72))

players("After Midnight Chords", "House", "Groovy", "House Off-Beat Staccato", 124, "a", "minor", "VI VII i v",
    part("r/.5 [f3 a3 c4]/.5. r/.5 [f3 a3 c4]/.5. r/.5 [f3 a3 c4]/.5. r/.5 [f3 a3 c4]/.5.> | r/.5 [g3 b3 d4]/.5. r/.5 [g3 b3 d4]/.5. r/.5 [g3 b3 d4]/.5. r/.5 [g3 b3 d4]/.5.> |"
         "r/.5 [a3 c4 e4]/.5. r/.5 [a3 c4 e4]/.5. r/.5 [a3 c4 e4]/.5. r/.5 [a3 c4 e4]/.5.> | r/.5 [e3 g3 b3]/.5. r/.5 [e3 g3 b3]/.5. r/.5 [e3 g3 b3]/.5. r/.5 [e3 g3 b3]/.5.>", 1, .74),
    lead("r/.5 c5/.5. r/.5 c5/.5. r/.5 f5/.5. r/.5 e5/.5.> | r/.5 d5/.5. r/.5 d5/.5. r/.5 g5/.5. r/.5 f5/.5.> | r/.5 e5/.5. r/.5 e5/.5. r/.5 a5/.5. r/.5 g5/.5.> | r/.5 e5/.5. r/.5 d5/.5. r/.5 b4/.5. r/.5 e5/.5.>", 1, .8),
    part("r/14 e4/.25 g4/.25 a4/.25 b4/.25 d5/.25 e5/.25 g5/.25 b5/.25", 2, .66))

players("Lights Down", "Trance", "Transcendent", "Breakdown Pad Strings", 128, "a", "minor", "VI VII i III VI VII i i",
    lead("a4/4~ | b4/4~ | c5/4~ | g4/4~ | a4/2~ c5/2~ | b4/2~ d5/2~ | e5/4~ | c5/4'", 1, .72),
    part("f4/4~ | g4/4~ | e4/4~ | e4/4~ | f4/4~ | g4/4~ | a4/4~ | a4/4'", 11, .62),
    part("c4/4~ | d4/4~ | c4/4~ | c4/4~ | c4/4~ | d4/4~ | c4/4~ | e4/4'", 12, .6),
    part("f2/4~ | g2/4~ | a2/4~ | c3/4~ | f2/4~ | g2/4~ | a2/4~ | a2/4'", 13, .7),
        auto=[("Cutoff", "Fall", "Whole phrase", -.8)])

players("Into the Drop", "Trance", "Dark", "Trance Run and Tremolo", 138, "a", "harmonic", "i VI iv V",
    lead("a4/.25> b4/.25 c5/.25 d5/.25 e5/.25> d5/.25 c5/.25 b4/.25 a4/.25> b4/.25 c5/.25 d5/.25 e5/.5. a5/.5. |"
         "a4/.25> c5/.25 f5/.25 c5/.25 a4/.25> c5/.25 f5/.25 c5/.25 a4/.25> c5/.25 f5/.25 g5/.25 a5/.5. f5/.5. |"
         "d5/.25> e5/.25 f5/.25 g5/.25 a5/.25> g5/.25 f5/.25 e5/.25 d5/.25> e5/.25 f5/.25 g5/.25 a5/.5. d5/.5. |"
         "e4/.25 g#4/.25 b4/.25 d5/.25 e5/.25 g#5/.25 b5/.25 d6/.25 e6/2.", 1, .76),
    part("[a3 e4]/4 | [a3 c4]/4 | [a3 d4]/4 | [g#3 b3 e4]/4", 2, .62),
    part("a3/.5.> r/3.5 | f3/.5.> r/3.5 | d3/.5.> r/3.5 | e3/.5.> r/3.5", 11, .82),
        auto=[("Cutoff", "Fall", "Whole phrase", -1)])

players("Glass Staircase", "Trance", "Transcendent", "Trance Pluck Arp", 138, "a", "minor", "i VI III VII",
    lead("a5/.75> e5/.75 c5/.5 a5/.75> e5/.75 c5/.5 | a5/.75> f5/.75 c5/.5 a5/.75> f5/.75 c5/.5 | g5/.75> e5/.75 c5/.5 g5/.75> e5/.75 c5/.5 | g5/.75> d5/.75 b4/.5 b5/.75> g5/.75 d5/.5", 1, .8),
    part("a3/.25 r/.25 e4/.25 a4/.25 c4/.25 r/.25 e4/.25 a4/.25 a3/.25 r/.25 e4/.25 a4/.25 c4/.25 r/.25 e4/.25 a4/.25 |"
         "f3/.25 r/.25 c4/.25 f4/.25 a3/.25 r/.25 c4/.25 f4/.25 f3/.25 r/.25 c4/.25 f4/.25 a3/.25 r/.25 c4/.25 f4/.25 |"
         "c4/.25 r/.25 e4/.25 g4/.25 g3/.25 r/.25 e4/.25 g4/.25 c4/.25 r/.25 e4/.25 g4/.25 g3/.25 r/.25 e4/.25 g4/.25 |"
         "g3/.25 r/.25 d4/.25 g4/.25 b3/.25 r/.25 d4/.25 g4/.25 g3/.25 r/.25 d4/.25 g4/.25 b3/.25 r/.25 d4/.25 g4/.25", 11, .6),
    part("r/14 g4/.25 a4/.25 b4/.25 d5/.25 e5/.25 g5/.25 a5/.25 b5/.25", 2, .64),
        auto=[("Pan", "Wave", "2 bars", .45)])

players("Satin Ceiling", "House", "Beautiful", "Disco Lush Section", 122, "a", "minor", "i i iv7 VII III VI iv7 V7",
    lead("a5/1.5~ g5/.5~ e5/1 d5/.5~ e5/.5~ | e5/1 r/1 a4/.25 c5/.25 d5/.25 e5/.25 g5/.5 e5/.5 | f5/1.5~ e5/.5~ d5/1 c5/.5~ d5/.5~ | d5/1 r/.5 b4/.5. d5/.5. b4/.5. c5/.25 d5/.25 e5/.25 g5/.25> |"
         "c6/4~ | c6/2' a5/.5~ g5/.5~ f5/.5~ e5/.5 | f5/1.5~ e5/.5~ d5/1.5~ c5/.5 | b4/1~ d5/.5~ e5/.5~ g#5/1~ b5/1'", 1, .8, octaves=True))

# ---- Film, game and trailer
players("Engine Below", "Cinematic", "Dark", "Film Ostinato Low", 120, "a", "minor", "i i VI V",
    lead("a2/.25> a2/.25< a2/.25< c3/.25> a2/.25< a2/.25< e3/.25> a2/.25< a2/.25< c3/.25> a2/.25< a2/.25< e3/.25> a2/.25< c3/.25> a2/.25< |"
         "a2/.25> a2/.25< a2/.25< c3/.25> a2/.25< a2/.25< e3/.25> a2/.25< a2/.25< c3/.25> a2/.25< a2/.25< g3/.25> a2/.25< e3/.25> c3/.25< |"
         "f2/.25> f2/.25< f2/.25< a2/.25> f2/.25< f2/.25< c3/.25> f2/.25< f2/.25< a2/.25> f2/.25< f2/.25< c3/.25> f2/.25< a2/.25> f2/.25< |"
         "e2/.25> e2/.25< e2/.25< g#2/.25> e2/.25< e2/.25< b2/.25> e2/.25< e2/.25< g#2/.25> e2/.25< e2/.25< b2/.25> e2/.25< d3/.25> b2/.25<", 1, .8),
    part("[a2 e3]/.5. r/3.5 | r/4 | [f2 c3]/.5. r/3.5 | r/3 [e2 b2]/.5. [e2 b2]/.5.", 2, .82),
    part("r/12 | [e3 b3]/1> [e3 b3]/1 [e3 b3]/1 r/1", 3, .84))

players("Engine Above", "Cinematic", "Dark", "Film Ostinato High", 126, "a", "minor", "i i VI VII",
    lead("a4/.25> e4/.25< a4/.25< c5/.25> a4/.25< e4/.25< a4/.25> c5/.25< e5/.25> c5/.25< a4/.25< c5/.25> a4/.25< e4/.25< a4/.25> c5/.25< |"
         "a4/.25> e4/.25< a4/.25< c5/.25> a4/.25< e4/.25< a4/.25> c5/.25< e5/.25> c5/.25< a4/.25< c5/.25> d5/.25< e5/.25< d5/.25> c5/.25< |"
         "a4/.25> f4/.25< a4/.25< c5/.25> a4/.25< f4/.25< a4/.25> c5/.25< f5/.25> c5/.25< a4/.25< c5/.25> a4/.25< f4/.25< a4/.25> c5/.25< |"
         "b4/.25> g4/.25< b4/.25< d5/.25> b4/.25< g4/.25< b4/.25> d5/.25< g5/.25> d5/.25< b4/.25< d5/.25> b4/.25< d5/.25< g5/.25> b5/.25>", 1, .78),
    part("[a3 e4]/.5. r/3.5 | r/4 | [f3 c4]/.5. r/3.5 | [g3 d4]/.5. r/1.5 [g3 d4]/.5. r/1.5", 2, .8),
    part("r/8 | [f4 a4]/4 | [g4 b4]/4", 3, .6))

players("Letter Home", "Cinematic", "Beautiful", "Film Legato Violins", 72, "d", "major", "I V/3 vi IV I V IV-V I",
    lead("f#5/3~ e5/1~ | d5/1~ c#5/1~ a4/2 | b4/2~ d5/1~ f#5/1~ | e5/3~ d5/1' | f#5/2~ a5/2~ | g5/1~ f#5/1~ e5/2~ | d5/1~ b4/1~ c#5/1~ e5/1~ | d5/4'", 1, .74),
    part("a4/4~ | a4/2~ e4/2 | f#4/4~ | g4/4' | a4/4~ | b4/2~ a4/2~ | g4/2~ a4/2~ | a4/4'", 11, .56))

players("River Road", "Cinematic", "Melancholic", "Film Legato Cellos", 66, "a", "minor", "i VI iv V i VI iv-V i",
    lead("a3/3~ b3/1~ | c4/2~ a3/2 | d4/2~ c4/1~ a3/1~ | b3/3~ g#3/1' | a3/1~ c4/1~ e4/2~ | f4/1.5~ e4/.5~ c4/2 | d4/1~ f4/1~ e4/1~ b3/1~ | c4/1~ b3/1~ a3/2'", 1, .74),
    part("a2/4~ | f2/4 | d3/4~ | e3/4' | a2/4~ | f2/4 | d3/2~ e3/2~ | a2/4'", 11, .6))

players("Barely There", "Cinematic", "Melancholic", "Film Sul Tasto Bed", 60, "a", "minor", "i VI",
    lead("c5/6~ b4/2~ | a4/6~ g4/2'", 1, .66),
    part("e4/8~ | f4/6~ e4/2'", 11, .58), part("a3/8~ | c4/8'", 12, .56), part("a2/8~ | f2/8'", 13, .62))

players("Someone Upstairs", "Cinematic", "Dark", "Film Suspense Tremolo", 80, "a", "minor", "i (cluster)",
    part("[a3 bb3 e4]/8 | [g#3 b3 f4]/8", 1, .56),
    part("a2/8 | g#2/8", 3, .7),
    lead("r/4 | e6/4~ | r/4 | f6/4'", 2, .52))

players("Five Doors", "Cinematic", "Dark", "Trailer Marcato Hits", 100, "a", "minor", "i i VI V",
    part("[a2 e3 a3 c4]/1> r/.5 [a2 e3 a3 c4]/1> r/1.5 | [a2 e3 a3 c4]/1> r/3 | [f2 c3 a3 c4]/1> r/.5 [f2 c3 a3 c4]/1> r/1.5 | r/4", 1, .86),
    lead("e4/1> r/.5 e4/1> r/.5 g4/1> | a4/1> r/3 | f4/1> r/.5 f4/1> r/.5 a4/1> | r/4", 1, .88),
    part("r/4 | r/2 [a2 e3]/.5. [a2 e3]/.5. [a2 e3]/.5. [a2 e3]/.5. | r/8", 2, .74),
    part("r/12 | [e3 b3 e4 g#4]/4", 3, .8))

players("Splinters", "Cinematic", "Dark", "Action Col Legno", 132, "d", "minor", "i i VI V",
    part("[d3 a3]/.25> [d3 a3]/.25< [d3 a3]/.25 [d3 a3]/.25< [d3 a3]/.25> [d3 a3]/.25< [d3 a3]/.25 r/.25 [d3 a3]/.25> [d3 a3]/.25< [d3 a3]/.25 [d3 a3]/.25< [d3 a3]/.25> [d3 a3]/.25< [d3 a3]/.25 r/.25 |"
         "[d3 a3]/.25> [d3 a3]/.25< [d3 a3]/.25 [d3 a3]/.25< [d3 a3]/.25> [d3 a3]/.25< [d3 a3]/.25 r/.25 [d3 a3]/.25> [d3 a3]/.25< [d3 a3]/.25 [d3 a3]/.25< [d3 a3]/.25> [d3 a3]/.25< [d3 a3]/.25 r/.25 |"
         "[bb2 f3]/.25> [bb2 f3]/.25< [bb2 f3]/.25 [bb2 f3]/.25< [bb2 f3]/.25> [bb2 f3]/.25< [bb2 f3]/.25 r/.25 [bb2 f3]/.25> [bb2 f3]/.25< [bb2 f3]/.25 [bb2 f3]/.25< [bb2 f3]/.25> [bb2 f3]/.25< [bb2 f3]/.25 r/.25 | r/4", 1, .78),
    part("r/3.75 d3/.25> | r/3.75 d3/.25> | r/3.75 bb2/.25> | r/3.5 a2/.5>", 2, .88),
    lead("r/12 | a3/.25 a3/.25 c#4/.25 c#4/.25 e4/.25 e4/.25 a4/.25 a4/.25 c#5/.25 c#5/.25 e5/.25 e5/.25 a5/.5.> r/.5", 3, .74))

# ---- Indie, folk and singer-songwriter
players("Kitchen Window", "Folk", "Melancholic", "Indie Close Violin", 84, "a", "dorian", "i VII i IV i VII IV i",
    lead("a4/1~ c5/.5~ d5/.5 e5/2 | d5/1~ b4/.5~ g4/.5 b4/2 | c5/1~ b4/.5~ a4/.5 e4/1~ a4/1~ | f#4/3 e4/.5~ g4/.5~ |"
         "a4/1~ c5/.5~ d5/.5 e5/1.5~ g5/.5~ | d5/1~ b4/.5~ g4/.5 b4/1~ d5/1 | c5/1~ a4/.5~ f#4/.5~ g4/1~ e4/1 | a4/3 r/1", 1, .76))

players("Low Lamp", "Folk", "Melancholic", "Indie Solo Cello", 66, "c", "major", "I vi IV V I vi ii-V I",
    lead("e3/1.5~ f3/.5~ g3/2 | a3/1.5~ g3/.5~ e3/2 | f3/1~ a3/1~ c4/2~ | b3/2~ g3/2' | c4/1.5~ b3/.5~ g3/2 | a3/1~ g3/.5~ e3/.5~ c3/2 | d3/1~ f3/1~ e3/1~ d3/1~ | c3/4'", 1, .74))

players("Barn at Dusk", "Folk", "Groovy", "Folk Uneven Quartet", 92, "d", "dorian", "i VII i IV i VII IV i",
    lead("d5/1~ e5/.5~ f5/.5 a5/1 f5/1 | e5/1~ d5/.5~ c5/.5 g4/2 | a4/.5~ c5/.5 d5/1 f5/1 d5/1 | b4/1.5~ c5/.5~ d5/2 |"
         "d5/1~ e5/.5~ f5/.5 a5/1 f5/1 | e5/1~ d5/.5~ c5/.5 g4/1 c5/1 | b4/.5~ d5/.5 g5/1~ e5/1 c5/1 | d5/3 r/1", 1, .76),
    part("r/1 [f4 a4]/1.< r/1 [f4 a4]/1.< | r/1 [e4 g4]/1.< r/1 [e4 g4]/1.< | r/1 [f4 a4]/1.< r/1 [f4 a4]/1.< | r/1 [d4 g4]/1.< r/1 [d4 g4]/1.< |"
         "r/1 [f4 a4]/1.< r/1 [f4 a4]/1.< | r/1 [e4 g4]/1.< r/1 [e4 g4]/1.< | r/1 [d4 g4]/1.< r/1 [e4 g4]/1.< | [f4 a4]/3 r/1", 11, .64),
    part("d3/2 a3/2 | c3/2 g3/2 | d3/2 a3/2 | g2/2 d3/2 | d3/2 a3/2 | c3/2 g3/2 | g2/2 c3/2 | d3/3 r/1", 12, .7))

players("Soldier's Joy", "Folk", "Groovy", "Folk Fiddle Slides", 96, "d", "major", "I I I V I I I-V I",       # (traditional)
    lead("a4/.5~ f#4/.5 d4/.5> f#4/.5< a4/.5~ f#4/.5 d4/.5> f#4/.5< | a4/1 d5/1 d5/1 c#5/.5 b4/.5< | a4/.5~ f#4/.5 d4/.5> f#4/.5< a4/.5~ f#4/.5 d4/.5> f#4/.5< | g4/1 e4/1 e4/1 f#4/.5 g4/.5< |"
         "a4/.5~ f#4/.5 d4/.5> f#4/.5< a4/.5~ f#4/.5 d4/.5> f#4/.5< | a4/1 d5/1 d5/1 d5/.5 e5/.5< | f#5/.5~ a5/.5 f#5/.5> d5/.5< e5/.5~ g5/.5 e5/.5> c#5/.5< | d5/1 d5/1 d5/1 r/1", 1, .78))

players("Garden Gate", "Folk", "Beautiful", "Indie Warm Pizzicato", 88, "c", "major", "I V/3 vi iii IV I IV V",
    part("c3/1 g3/.5 e4/.5 c4/1 g3/1 | b2/1 g3/.5 d4/.5 b3/1 g3/1 | a2/1 e3/.5 c4/.5 a3/1 e3/1 | e3/1 g3/.5 e4/.5 b3/1 g3/1 |"
         "f3/1 a3/.5 f4/.5 c4/1 a3/1 | c3/1 g3/.5 e4/.5 c4/1 g3/1 | f3/1 a3/.5 f4/.5 c4/1 a3/1 | g3/1 b3/.5 f4/.5 d4/1 b3/1", 1, .74),
    lead("r/16 | a4/2~ c5/2~ | g4/3~ e4/1~ | f4/1~ a4/1~ c5/1~ a4/1~ | g4/4'", 2, .62))

# ---- Ambient and modern classical
players("Frost on Glass", "Ambient", "Transcendent", "Ambient Harmonics", 60, "a", "minor", "i (open fifth)",
    lead("a5/2.5 c6/2.5 e6/3 | d6/2.5 g6/2.5 e6/3", 1, .6),
    part("[a2 e3]/8~ | [g2 d3]/8'", 2, .54))

players("Wait for It", "Ambient", "Transcendent", "Ambient Slow Swell", 60, "a", "minor", "VI i III VII",
    lead("c5/8 | c5/8 | b4/8 | d5/8", 1, .66), part("a4/8 | g4/8 | g4/8 | b4/8", 11, .6), part("c4/8 | e4/8 | e4/8 | g4/8", 12, .58), part("f2/8 | a2/8 | c3/8 | g2/8", 13, .66))

players("Felt and Wood", "Ambient", "Melancholic", "Felt Quiet Quartet", 60, "a", "minor", "i v VI III iv i V i",
    lead("c5/3~ b4/1~ | b4/2~ g4/2~ | a4/3~ g4/1~ | g4/4' | f4/2~ a4/2~ | e4/3~ a4/1~ | g#4/4~ | a4/4'", 1, .62),
    part("e4/4~ | e4/4~ | f4/4~ | e4/4' | d4/4~ | c4/4~ | b3/2~ d4/2~ | c4/4'", 11, .54),
    part("a3/4~ | b3/4~ | c4/4~ | c4/4' | a3/4~ | a3/4~ | e3/2~ b3/2~ | a3/4'", 12, .52),
    part("a2/4~ | e3/4~ | f2/4~ | c3/4' | d3/4~ | a2/4~ | e2/4~ | a2/4'", 13, .58))

players("Northern Lights", "Ambient", "Transcendent", "Ambient Tremolo Shimmer", 60, "a", "minor", "i III VI i",
    part("[a4 e5]/8 | [g4 e5]/8 | [a4 f5]/8 | [a4 e5]/8", 1, .52),
    lead("c5/8 | c5/4 b4/4 | c5/8 | b4/4 c5/4", 11, .56),
    part("r/8 | r/4 g6/4 | r/8 | r/4 e6/4", 2, .5),
        auto=[("Pan", "Wave", "4 bars", .5)])

players("Still Water", "Ambient", "Beautiful", "Modern Classical Sul Tasto", 66, "d", "major", "I IV vi V I IV ii I",
    lead("f#4/2~ e4/2~ | d4/4~ | f#4/2~ a4/2~ | e4/4' | f#4/2~ e4/2~ | d4/2~ b4/2~ | a4/2~ g4/2~ | f#4/4'", 1, .62),
    part("d4/4~ | b3/4~ | d4/4~ | c#4/4' | d4/4~ | g4/4~ | e4/4~ | d4/4'", 11, .54),
    part("a3/4~ | g3/4~ | b3/4~ | a3/4' | a3/4~ | b3/4~ | b3/4~ | a3/4'", 12, .52),
    part("d3/4~ | g2/4~ | b2/4~ | a2/4' | d3/4~ | g2/4~ | e3/4~ | d3/4'", 13, .58))

# ---- Ensembles by size
players("Studio Minuet", "Classical", "Beautiful", "All-Round Solo Violin", 116, "g", "major", "I I IV I ii V V I",
    lead("d5/1 g4/.5~ a4/.5 b4/.5~ c5/.5 d5/1 | g4/1. g4/1. b4/.5~ a4/.5 g4/1. | e5/1 c5/.5~ d5/.5 e5/.5~ f#5/.5 g5/1 | d5/1. d5/1. b4/1~ g4/1 |"
         "c5/1 d5/.5~ c5/.5 b4/.5~ a4/.5 c5/1 | b4/1 c5/.5~ b4/.5 a4/.5~ g4/.5 b4/1 | a4/.5~ b4/.5 c5/.5~ b4/.5 a4/1. f#4/1. | g4/3 r/1", 1, .78))

players("Canon in Turn", "Classical", "Beautiful", "All-Round Quartet", 60, "d", "major", "I V vi iii IV I IV V",       # (Pachelbel, about 1680)
    part("d3/1 a2/1 b2/1 f#2/1 | g2/1 d2/1 g2/1 a2/1 |", 13, .7),
    lead("f#5/1 e5/1 d5/1 c#5/1 | b4/1 a4/1 b4/1 c#5/1 | d5/1 c#5/1 b4/1 a4/1 | g4/1 f#4/1 g4/1 e4/1 |"
         "d4/.5~ f#4/.5 a4/.5~ g4/.5 f#4/.5~ d4/.5 f#4/.5~ e4/.5 | d4/.5~ b3/.5 d4/.5~ a4/.5 g4/.5~ b4/.5 a4/.5~ g4/.5 | f#4/.5~ d4/.5 e4/.5~ c#5/.5 d5/.5~ f#5/.5 a5/.5~ a4/.5 | b4/.5~ g4/.5 a4/.5~ f#4/.5 d4/.5~ d5/.5 c#5/1", 1, .76),
    part("r/8 | d4/1 a4/1 f#4/1 f#4/1 | d4/1 d4/1 d4/1 e4/1 | f#4/1 e4/1 d5/1 c#5/1 | b4/1 a4/1 b4/1 c#5/1 | a4/1 a4/1 f#4/1 c#5/1 | d5/1 d5/1 b4/1 a4/1", 11, .66))

players("Evening Hymn", "Classical", "Beautiful", "All-Round Chamber Strings", 72, "f", "major", "I V/3 vi I/5 IV I/3 ii-V I",
    lead("a4/1.5~ bb4/.5~ c5/2~ | g4/1.5~ a4/.5~ c5/1~ bb4/1 | a4/1~ d5/1~ c5/1~ a4/1~ | c5/3~ a4/1' | d5/1.5~ c5/.5~ bb4/1~ d5/1~ | c5/1.5~ bb4/.5~ a4/1~ f4/1 | g4/1~ bb4/1~ a4/1~ g4/1~ | f4/4'", 1, .74),
    part("f4/2~ f4/2 | e4/2~ g4/2~ | f4/4~ | f4/4' | f4/4~ | f4/4~ | d4/2~ e4/2~ | c4/4'", 11, .6),
    part("c4/4~ | c4/4 | d4/4~ | c4/4' | bb3/4~ | c4/4~ | bb3/2~ c4/2~ | a3/4'", 12, .58),
    part("f3/4 | e3/4~ | d3/4~ | c3/4' | bb2/4~ | a2/4~ | g2/2~ c3/2~ | f2/4'", 13, .66))

players("Section Warm-Up", "Classical", "Groovy", "All-Round Full Section", 104, "a", "minor", "i VI III VII i VI VII i",
    part("[a3 c4 e4]/.5.> [a3 c4 e4]/.5. [a3 c4 e4]/.5. [a3 c4 e4]/.5. [a3 c4 e4]/.5.> [a3 c4 e4]/.5. [a3 c4 e4]/.5. [a3 c4 e4]/.5. | [a3 c4 f4]/4' |"
         "[g3 c4 e4]/.5.> [g3 c4 e4]/.5. [g3 c4 e4]/.5. [g3 c4 e4]/.5. [g3 c4 e4]/.5.> [g3 c4 e4]/.5. [g3 c4 e4]/.5. [g3 c4 e4]/.5. | [g3 b3 d4]/4' |"
         "[a3 c4 e4]/4 | [a3 c4 f4]/4 | [g3 b3 d4]/.5. [g3 b3 d4]/.5. [g3 b3 d4]/.5. [g3 b3 d4]/.5. [g3 b3 d4]/2 | [a3 c4 e4]/3 r/1", 11, .7),
    part("a2/4 | f2/4 | c3/4 | g2/4 | a2/4 | f2/4 | g2/4 | a2/3 r/1", 12, .74),
    lead("r/4 | r/2 c5/1~ d5/1~ | e5/4' | r/2 d5/1~ e5/1~ | c5/1~ d5/1~ e5/1.5~ g5/.5~ | f5/1~ e5/1~ c5/2~ | d5/2~ b4/2~ | a4/3 r/1", 1, .8))

# ==============================================================================================
# The choirs whose words go by note colour: one for each
# ==============================================================================================
# The first note of a word carries the consonants and the note sings all of it, so a word has a beat or more. Everybody
# sings together where the words matter; where one part has the words, the others hold a vowel under it.

# ---- Trance
singers("Procession of Lights", "Trance", "Transcendent", "Feast in Colour", 132, "a", "minor", "i VI III VII i VI VII i",
    choir("4@1 c5 a4 e4 a2; 4@2 c5 a4 f4 f2; 4@3 g4 e4 c4 c3; 4@4' b4 g4 d4 g2; 2@1 c5 a4 e4 a2; 2@2 e5 a4 e4 a2; 4@6 f5 a4 c4 f2; 2@3 d5 b4 g4 g2; 2@5 b4 g4 d4 g2; 4@8' c5 a4 e4 a2", .8))
singers("Horns in the Valley", "Trance", "Dark", "Hunt in Colour", 136, "a", "minor", "i i VII VII VI VI V V",
    lead("a4/1:1 r/1 a4/2:2 | c5/3:3 r/1 | b4/1:1 r/1 b4/2:2 | d5/3:4 r/1 | c5/1:1 r/1 c5/2:2 | f5/3:3 r/1 | e5/2:5 e5/2:6 | e5/4:8'", 1, .82, sung=True),
    sing("a3/1:1 r/1 a3/2:2 | a3/3:3 r/1 | g3/1:1 r/1 g3/2:2 | g3/3:4 r/1 | f3/1:1 r/1 f3/2:2 | f3/3:3 r/1 | e3/2:5 e3/2:6 | e3/4:8'", 1, .8),
    sing("e4/8:15 | d4/8 | c4/8 | b3/4 g#4/4'", 15, .6))
singers("Five Open Doors", "Trance", "Transcendent", "Vowels in Colour", 130, "a", "minor", "VI VII i III VI VII i i",
    choir("4@5 a4 f4 c4 f2; 4@4 b4 g4 d4 g2; 4@1 c5 a4 e4 a2; 4@2 g4 e4 c4 c3; 4@4 a4 f4 c4 f2; 4@1 b4 g4 d4 g2; 4@1 e5 c5 e4 a2; 4@5' c5 a4 e4 a2", .74))
singers("Assembly Line", "Trance", "Groovy", "Machine in Colour", 128, "a", "minor", "i i VI VII",
    lead("a4/1:1 r/.5 a4/.5:2 c5/1:3 r/1 | a4/1:1 r/.5 a4/.5:2 e5/1:3 r/1 | a4/1:1 r/.5 a4/.5:2 c5/1:3 r/1 | b4/1:4 d5/1:5 b4/1:6 r/1", 1, .8, sung=True),
    sing("a3/1:1 r/.5 a3/.5:2 a3/1:3 r/1 | a3/1:1 r/.5 a3/.5:2 a3/1:3 r/1 | f3/1:1 r/.5 f3/.5:2 f3/1:3 r/1 | g3/1:4 g3/1:5 g3/1:6 r/1", 1, .78))

# ---- House
singers("Doorman's Call", "House", "Groovy", "Club in Colour", 124, "a", "minor", "i7 i7 iv7 v7",
    choir("1@1' g4 e4 c4 a2; 1@1 - - - -; 1@2' g4 e4 c4 a2; 1@3' a4 e4 c4 a2; 1@1' g4 e4 c4 a2; 1@1 - - - -; 2@5' e4 c4 g3 a2;"
          "1@1' a4 f4 c4 d3; 1@1 - - - -; 1@2' a4 f4 c4 d3; 1@3' c5 f4 c4 d3; 2@4' b4 g4 d4 e3; 2@6' g4 e4 b3 e3", .8))
singers("One Microphone", "House", "Beautiful", "Sisters in Colour", 120, "a", "minor", "VI VII i i",
    lead("c5/2:1 a4/2:2 | b4/2:3 d5/2:4 | e5/3:5' c5/1:14 | a4/4:8'", 1, .78, sung=True),
    sing("a4/2:1 f4/2:2 | g4/2:3 b4/2:4 | c5/3:5' a4/1:14 | e4/4:8'", 1, .7),
    sing("f4/2:1 c4/2:2 | d4/2:3 g4/2:4 | a4/3:5' e4/1:14 | c4/4:8'", 1, .7))
singers("Second Row Shouts", "Gospel", "Groovy", "Soul in Colour", 112, "c", "major", "I IV I V I IV V I",
    lead("r/4 | c5/2:15 a4/2:15' | r/4 | d5/2:15 b4/2:15' | r/4 | f5/2:13 c5/2:13' | r/4 | e5/4:8'", 15, .8, sung=True),
    sing("[g3 c4 e4]/2:1 [g3 c4 e4]/2:2' | [a3 c4 f4]/4:13' | [g3 c4 e4]/2:3 [g3 c4 e4]/2:4' | [g3 b3 d4]/4:13' | [g3 c4 e4]/2:5 [g3 c4 e4]/2:6' | [a3 c4 f4]/4:13' | [g3 b3 f4]/2:7 [g3 b3 f4]/2:7' | [g3 c4 e4]/4:8'", 1, .74),
    sing("c3/2:1 c3/2:2' | f3/4:13' | c3/2:3 c3/2:4' | g3/4:13' | c3/2:5 c3/2:6' | f3/4:13' | g3/2:7 g3/2:7' | c3/4:8'", 1, .76))
singers("Hammer and Spark", "House", "Dark", "Forge in Colour", 122, "a", "minor", "i i bII i",
    sing("a3/1:1' r/1 a3/1:2' r/1 | a3/1:1' r/1 a3/2:3' | bb3/1:1' r/1 bb3/1:2' r/1 | a3/1:4' a3/1:4' a3/2:7'", 1, .8),
    lead("e4/1:1' r/1 e4/1:2' r/1 | e4/1:1' r/1 g4/2:3' | f4/1:1' r/1 f4/1:2' r/1 | e4/1:4' g4/1:4' a4/2:7'", 1, .8, sung=True),
    sing("r/2 e5/2:16' | r/2 e5/2:16' | r/2 f5/2:16' | r/2 e5/2:16'", 16, .6))
singers("Copper Tongue", "House", "Groovy", "Elven Machine in Colour", 124, "a", "dorian", "i IV",
    lead("a4/1:1 a4/.5:8 r/.5 c5/1:2 r/1 | b4/1:3 a4/.5:8 r/.5 f#4/1:4 r/1 | a4/1:1 a4/.5:8 r/.5 c5/1:2 r/1 | d5/1:5 c5/1:6 a4/1:12 r/1", 1, .8, sung=True),
    sing("[c4 e4]/4:15' | [c4 f#4]/4:13' | [c4 e4]/4:15' | [c4 f#4]/4:13'", 15, .62),
    sing("a3/4:15' | d3/4:13' | a3/4:15' | d3/4:13'", 15, .68))

# ---- Ambient
singers("Candles Out", "Ambient", "Melancholic", "Requiem in Colour", 66, "a", "minor", "i iv V i VI iv V i",
    choir("4@1 e4 c4 a3 a2; 4@2 f4 d4 a3 d3; 4@3 e4 d4 b3 e3; 4@4' e4 c4 a3 a2; 4@5 a4 c4 a3 f2; 4@6 f4 d4 a3 d3; 4@7 g#4 e4 b3 e3; 4@8' a4 e4 c4 a2", .62))
singers("Star of the Morning", "Ambient", "Transcendent", "Convent in Colour", 63, "d", "dorian", "i (one line, then two)",
    lead("d5/2:1 f5/2:2 | e5/1:14 d5/1:14 c5/2:3' | d5/2:4 a4/2:5 | b4/4:6' | d5/2:1 f5/2:2 | g5/1:14 f5/1:14 e5/2:3' | f5/2:7 e5/2:7 | d5/4:8'", 1, .66, sung=True),
    sing("r/16 | d4/4:16 | c4/4 | d4/2 c4/2 | d4/4:8'", 16, .56))
singers("Mist Lifting", "Ambient", "Beautiful", "Dawn in Colour", 60, "c", "major", "I iii IV I ii IV V I",
    choir("4@1 g4 e4 c4 c3; 4@2 b4 g4 e4 e3; 4@3 c5 a4 f4 f3; 4@4' g4 e4 c4 c3; 4@5 a4 f4 d4 d3; 4@6 c5 a4 f4 f3; 4@7 d5 b4 g4 g3; 4@8' c5 g4 e4 c3", .62))
singers("First Snow", "Ambient", "Melancholic", "Snow in Colour", 60, "a", "minor", "i VII VI VII",
    lead("a4/3:1 c5/1:14 | b4/4:2' | a4/3:3 e4/1:14 | g4/4:4'", 1, .62, sung=True),
    sing("e4/8:16 | c4/4 d4/4'", 16, .5), sing("c4/4:16 | b3/4 | a3/4 | b3/4'", 16, .5))
singers("High Windows", "Ambient", "Transcendent", "High Vowels in Colour", 60, "d", "major", "I vi IV V",
    lead("a4/4:5 | b4/4:4 | d5/4:1 | c#5/4:2'", 5, .62, sung=True), sing("f#4/4:5 | f#4/4:4 | g4/4:1 | e4/4:2'", 5, .56), sing("d4/4:5 | d4/4:4 | b3/4:1 | a3/4:2'", 5, .56))

# ---- Cinematic
singers("Sanctus at the Gate", "Cinematic", "Transcendent", "Mass in Colour", 76, "d", "minor", "i VI III VII iv i V I",
    choir("4@1 d5 a4 f4 d3; 4@2 d5 bb4 f4 bb2; 4@3 c5 a4 f4 f3; 4@4' c5 g4 e4 c3; 4@5 bb4 g4 d4 g2; 4@6 a4 f4 d4 d3; 4@7 a4 e4 c#4 a2; 4@8' a4 f#4 d4 d3", .8))
singers("Four Soloists", "Cinematic", "Beautiful", "Quartet in Colour", 72, "g", "major", "I IV I V vi IV V I",
    choir("2@1 b4 g4 d4 g2; 2@1' d5 g4 d4 b2; 4@2' e5 g4 c4 c3; 2@3 d5 g4 b3 g2; 2@4 b4 g4 d4 g2; 4@6' a4 f#4 d4 d3; 4@5 g4 e4 b3 e3; 4@6' g4 e4 c4 c3; 4@7 a4 f#4 c4 d3; 4@8' g4 d4 b3 g2", .7))
singers("Compline", "Cinematic", "Melancholic", "Monks in Colour", 66, "d", "dorian", "(one line in octaves)",
    lead("d4/2:1 f4/2:2 | e4/1:14 d4/1:14 c4/2:3' | d4/2:4 a3/2:5 | c4/2:6 d4/2:6' | f4/2:1 g4/2:2 | a4/2:7 g4/2:7' | f4/2:4 e4/2:5 | d4/4:8'", 1, .7, sung=True),
    sing("d3/2:1 f3/2:2 | e3/1:14 d3/1:14 c3/2:3' | d3/2:4 a2/2:5 | c3/2:6 d3/2:6' | d3/2:1 d3/2:2 | d3/2:7 d3/2:7' | d3/2:4 a2/2:5 | d3/4:8'", 1, .7))
singers("Black Sails", "Cinematic", "Dark", "Storm in Colour", 104, "a", "minor", "i i VI VI iv iv V V",
    choir("1.5@1' e5 c5 a4 a2; 1.5@2' e5 c5 a4 a2; 1@3' e5 c5 a4 a2; 4@4' e5 c5 a4 a2; 1.5@1' f5 c5 a4 f2; 1.5@2' f5 c5 a4 f2; 1@3' f5 c5 a4 f2; 4@4' f5 c5 a4 f2;"
          "1.5@5' f5 d5 a4 d3; 1.5@6' f5 d5 a4 d3; 1@7' f5 d5 a4 d3; 4@4' f5 d5 a4 d3; 2@1 e5 b4 g#4 e3; 2@5 e5 b4 g#4 e3; 4@8' e5 b4 g#4 e3", .84))
singers("Under the Mountain", "Cinematic", "Dark", "Deep Vowels in Colour", 70, "a", "minor", "i VI iv V",
    lead("a3/4:5 | c4/4:4 | a3/4:1 | b3/4:4'", 5, .7, sung=True), sing("e3/4:5 | a3/4:4 | f3/4:1 | g#3/4:4'", 5, .66), sing("a2/4:5 | f2/4:4 | d3/4:1 | e2/4:4'", 5, .72))

# ---- Pop
singers("Behind the Singer", "Pop", "Beautiful", "Backing in Colour", 100, "c", "major", "I V vi IV x2",
    lead("e4/4:16 | d4/4 | c4/4 | c4/4' | r/2 g4/2:1 | r/2 g4/2:2 | r/2 a4/2:3 | a4/2:5 g4/2:8'", 16, .68, sung=True),
    sing("c4/4:16 | b3/4 | a3/4 | a3/4' | c4/4 | b3/4 | c4/4 | c4/2:5 c4/2:8'", 16, .6),
    sing("g3/4:16 | g3/4 | e3/4 | f3/4' | g3/4 | g3/4 | e3/4 | f3/2:5 e3/2:8'", 16, .6))
singers("Ninety Thousand", "Pop", "Transcendent", "Stadium in Colour", 128, "c", "major", "vi IV I V",
    choir("1@1' e5 c5 a4 a2; 1@1 - - - -; 2@2' e5 c5 a4 a2; 4@15' c5 a4 f4 f2; 1@3' e5 c5 g4 c3; 1@1 - - - -; 2@4' g5 e5 g4 c3; 4@13' d5 b4 g4 g2", .84))
singers("Travelers' Round", "Folk", "Beautiful", "Elven Quartet in Colour", 84, "d", "dorian", "i VII i IV i VII IV i",
    choir("1@1 d5 a4 f4 d3; 1@1 f5 a4 f4 d3; 1@2 e5 a4 f4 d3; 1@2' d5 a4 f4 d3; 2@3 c5 g4 e4 c3; 2@3' e5 g4 e4 c3; 1@4 f5 a4 d4 d3; 1@4 e5 a4 d4 d3; 1@5 d5 a4 d4 d3; 1@5' a4 f4 d4 d3; 2@6 b4 g4 d4 g2; 2@6' b4 g4 d4 g2;"
          "1@1 d5 a4 f4 d3; 1@1 f5 a4 f4 d3; 1@2 g5 a4 f4 d3; 1@2' f5 a4 f4 d3; 2@3 e5 g4 e4 c3; 2@3' c5 g4 e4 c3; 2@7 b4 g4 d4 g2; 2@7' c5 g4 e4 g2; 2@8 d5 a4 f4 d3; 2@8' d5 a4 f4 d3", .7))
singers("Skipping Stones", "Folk", "Groovy", "Elven Children in Colour", 108, "g", "major", "I IV I V I IV V I",
    lead("d5/1:1 b4/1:2 g4/1:3 b4/1:4 | c5/2:5 e5/2:5' | d5/1:1 b4/1:2 g4/1:3 b4/1:4 | a4/4:6' | d5/1:1 b4/1:2 d5/1:3 g5/1:4 | e5/2:7 c5/2:7' | b4/1:1 d5/1:2 a4/2:9 | g4/4:8'", 1, .74, sung=True),
    sing("r/4 | g4/4:13' | r/4 | f#4/4:13' | r/4 | g4/4:13' | r/2 f#4/2:9 | d4/4:8'", 13, .62))
singers("Room of One", "Pop", "Melancholic", "Solo Vowels in Colour", 76, "a", "minor", "i VI III VII x2",
    lead("a4/2:1 c5/2:1 | a4/4:4' | g4/2:2 e4/2:2 | g4/4:5' | c5/2:1 e5/2:1 | c5/3:4 a4/1:4' | g4/2:2 c5/2:2 | b4/4:5'", 1, .72, sung=True),
    sing("e4/4:5 | c4/4 | c4/4 | d4/4' | e4/4 | f4/4 | e4/4 | d4/4'", 5, .54), sing("a3/4:5 | f3/4 | c3/4 | g3/4' | a3/4 | f3/4 | c3/4 | g3/4'", 5, .58))
