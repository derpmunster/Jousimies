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

How a phrase is played (`played`): what is written here is a page, and struck exactly so it is a file read out. So every note
gets a loudness from the phrase, the bar and its neighbors, a start a few milliseconds off the grid, and if it is held, an arm:
it begins under its level, rises and gives way again. phrase() takes what a phrase wants of its own:
  struck   the colors that are plucked or struck: no arm, and a groove over the eighths instead (groove=)
  soft     by how many dB a held note begins under itself, and ends (a pair, or one for every color)
  build    how much louder the end is than the beginning (1 = from nothing to everything)
  breath   how many beats the end of every four bars takes its time   apart   how far the parts are off each other, in seconds
  plucks   the colors that are plucked: they never get so loud that the string snaps, unless it is written
  level    louder or softer throughout (a number, or one for every color)   lengths   how much shorter a free note may be, 0..1
  ramps    runs that grow or fade: (color, from beat, to beat, loudness there, loudness here)
  slides   False: a fiddle that ornaments by itself does not slide into these notes or fall off them
  double   the same music, heard as it was, on a grid of twice the tempo with every note twice as long
  seats    where each part sits, -100..100, in the order they are written (only where the sound does not seat them itself)

Loudness is what the reader of the notes goes by: .78 is a plain key. The bar and the phrase give it a shape: the first
beat weighs a little more, a phrase of four bars grows to a place past its middle, a line is louder where it is higher.
"""
import math
import random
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
                    notes.append([at, length, midi(name), vel, now, how])
            at += ticks
    middle = sum(n[2] for n in notes) / len(notes)
    flag = (LEADS if leads else 0) | (DOUBLED if octaves else 0)
    out = []
    for t, length, note, vel, now, how in notes:
        x = (t % (4 * BAR)) / (4 * BAR)
        shape = math.sin(.5 * math.pi * x / .62) if x < .62 else math.cos(.5 * math.pi * (x - .62) / .38)
        vel += arc * (shape - .5) + .04 * max(-1, min(1, (note - middle) / 12))
        out.append((t, length, note, max(.15, min(1, vel)), now | flag, how))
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


def twice(rows):
    """The same music with every note twice as long, for a tempo twice as fast: easier to edit, and more to sit in."""
    if isinstance(rows, list):
        return [twice(r) for r in rows]
    notes, end = rows
    return [(2 * t, 2 * length - 1 if "~" in how else 2 * length, n, v, c, how) for t, length, n, v, c, how in notes], 2 * end


GROOVE = (.05, -.07, .0, -.09, .03, -.07, .01, -.05)


def played(name, role, bpm, bars, rows, struck=(), groove=GROOVE, soft=None, build=0, breath=None, apart=None, seats=(), life=1.0, plucks=(), level=0, lengths=0, ramps=(), slides=True, as_written=False):
    """[(tick, length, note, loudness, color, (late, tail, arm, pan))] of all parts (see the top)."""
    if as_written:                                      # (a phrase that was approved before there was any of this)
        return [(t, length, note, vel, color, (0, 0, 0, 0)) for some in rows for t, length, note, vel, color, _ in some]
    rng, beat = random.Random(name), 60 / bpm
    more = random.Random(name + " lengths")
    sung, end = role == "Singers", bars * BAR
    breath = breath if breath is not None else 0 if struck or bpm > 100 else .1
    apart = apart if apart is not None else .006 if struck else .013
    out = []
    # (all breathe together; every part wanders slowly about a place of its own)
    together = [rng.uniform(-1, 1) for _ in range(bars + 2)]

    def slows(t):
        x = t % (4 * BAR) / (4 * BAR)
        return breath * (max(0, x - .8) / .2) ** 2

    for number, some in enumerate(rows):
        if not some:
            continue
        leads = bool(some[0][4] & LEADS)
        nature = 0 if leads or sung else rng.uniform(-1, 1) * apart
        wander = [rng.uniform(-1, 1) * apart * (.5 if leads else .8) for _ in range(bars * 2 + 2)]
        middle = sum(n[2] for n in some) / len(some)
        starts = sorted({n[0] for n in some})
        moods = {t: rng.uniform(-1, 1) for t in starts}
        late, loud, arms = {}, {}, {}
        for i, t in enumerate(starts):
            here = [n for n in some if n[0] == t]
            how, color, long = here[0][5], here[0][4] & 31, max(n[1] for n in here) / TPB * beat
            off = nature + wander[t // (BAR // 2)] + moods[t] * (.003 if color in struck else .005 if leads else .004)
            if sung:
                off = together[t // BAR] * .008
            late[t] = off / beat + slows(t)
            # loudness: the way of the phrase, of the bar, and no two alike
            x = t / end
            v = build * (x ** 1.3 - .5) + rng.uniform(-1, 1) * (.035 if long > .4 else .05) * life
            four = (t % (4 * BAR)) / (4 * BAR)
            v += (.1 if leads else .06) * life * ((math.sin(.5 * math.pi * four / .62) if four < .62 else math.cos(.5 * math.pi * (four - .62) / .38)) - .6)
            if color in struck or long < .4:
                v += groove[(t // 6) % len(groove)] * life if ">" not in how else 0
                if t % 6:                                       # (the sixteenth between is the way there)
                    v -= .05 * life
            loud[t] = v
        before = None
        for i, t in enumerate(starts):
            here = [n for n in some if n[0] == t]
            how, color, long = here[0][5], here[0][4] & 31, max(n[1] for n in here) / TPB * beat
            slurred = "~" in how
            if long < .32 or "." in how or color in struck:
                arm = (0, 0)
            else:
                a, b = soft.get(color, soft.get(0, (6, 4))) if isinstance(soft, dict) else soft or ((2, 4) if sung else (6, 4) if leads else (5, 3))
                share = min(1, (long - .2) / .7)
                a, b = a * share * (1 + .2 * moods[t]), b * share * (1 - .2 * moods[t])
                if ">" in how:
                    a = min(a, 1)
                if slurred:
                    b = min(b, 2.4)
                if before is not None:                          # (on the same bow: it goes on from where the last note was)
                    a = before
                arm = (max(0, min(15, round(a))), max(0, min(15, round(b))))
            before = arm[1] if slurred else None
            arms[t] = arm
        for t, length, note, vel, color, how in some:
            at, i = late[t], starts.index(t)
            following = late[starts[i + 1]] if i + 1 < len(starts) else 0
            tail = following if "~" in how else min(at, following)
            if t == 0:
                at = max(0, at)
            v = vel + loud[t] + .05 * max(-1, min(1, (note - middle) / 12)) * life
            # (a chord is not struck by one hand)
            v += rng.uniform(-.02, .02)
            if color in plucks and v > .7:                      # (a pluck at .83 snaps on the fingerboard: never by chance)
                v = min(.82, .7 + .45 * (v - .7))
            v += level.get(color & 31, 0) if isinstance(level, dict) else level
            for c, since, until, low, high in ramps:
                if c == color & 31 and since * TPB - .5 <= t < until * TPB - .5:
                    v = low + (high - low) * (t / TPB - since) / max(.25, until - since - .25) + .3 * loud[t]
            if lengths and "~" not in how and length > 3:
                tail -= lengths * more.random() * length / TPB
            step = lambda q: max(-127, min(127, round(200 * q)))
            out.append((t, length, note, max(.2, min(1, v)), color, (step(at), step(tail), arms[t][0] << 4 | arms[t][1], 127 if not slides else seats[number] if number < len(seats) else 0)))
    return out


PHRASES = []
# (as they stand in BowshotsLibrary.h)
MOVES = ["Nothing", "Cutoff", "Resonance", "Pan", "Volume", "Bow pressure", "Bow position", "Vowel morph", "Granular mix", "Ensemble mix", "Brightness", "Pressure"]
SHAPES = ["Rise", "Fall", "Swell", "Wave", "Step", "Random"]
TIMES = ["Each note", "1 beat", "1 bar", "2 bars", "4 bars", "Whole phrase"]


def phrase(name, genre, mood, role, sound, bpm, key, scale, chords, *parts, swing=0, auto=(), double=False, **how):
    """auto: what the phrase moves besides its notes, up to four of (target, shape, time, amount -1..1) in the words of MOVES, SHAPES
    and TIMES. Only where a phrase asks for it: most sounds play best as they are.
    how: how it is played (see `played`). sound: the preset it is made for; bpm: the tempo it is tried at (both for the presets and the tests)."""
    rows = []
    for p in parts:
        rows += p if isinstance(p, list) else [p]
    ends = {end for _, end in rows}
    bars = max(ends) // BAR
    if any(bars * BAR % e for e in ends) or max(ends) % BAR:
        raise ValueError(f"{name}: parts of {sorted(e / BAR for e in ends)} bars")
    # (a part that is shorter than the phrase goes round again)
    whole = [[(t + k * end, min(length, bars * BAR - t - k * end), n, v, c, h) for k in range(bars * BAR // end) for t, length, n, v, c, h in some] for some, end in rows]
    notes = played(name, role, bpm, bars, whole, **how)
    if double:
        # (seconds stay what they were, so a beat's part of them is twice as much)
        far = lambda q: max(-127, min(127, 2 * q))
        slurred = {(t, n, c) for some in whole for t, _, n, _, c, h in some if "~" in h}
        notes = [(2 * t, 2 * l - (1 if (t, n, c) in slurred else 0), n, v, c, (far(late), far(tail), arm, pan)) for t, l, n, v, c, (late, tail, arm, pan) in notes]
        bpm, bars = 2 * bpm, 2 * bars
    PHRASES.append(dict(name=name, genre=genre, mood=mood, role=role, sound=sound, bpm=bpm, scale=scale, bars=bars, swing=swing, auto=list(auto),
                        chords=chords, notes=sorted((t, l, n - ROOT[key], round(127 * v), c, touch) for t, l, n, v, c, touch in notes)))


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
    part("r/16 | e4/4~ | f4/2~ e4/2~ | d4/4~ | c4/4'", 12, .6),
        struck=(5,), plucks=(5,), apart=.02, breath=.12, lengths=.12, life=1.25, build=.08, soft={1: (7, 5), 12: (9, 4)})


players("Chase in Color", "Cinematic", "Dark", IS, 126, "a", "minor", "i i VI VI iv iv V V",
    part("a2/.5> a2/.5< a2/.5< e3/.5> a2/.5< a2/.5< e3/.5> a2/.5< | a2/.5> a2/.5< a2/.5< c3/.5> a2/.5< a2/.5< c3/.5> a2/.5< |"
         "f2/.5> f2/.5< f2/.5< c3/.5> f2/.5< f2/.5< c3/.5> f2/.5< | f2/.5> f2/.5< f2/.5< a2/.5> f2/.5< f2/.5< a2/.5> f2/.5< |"
         "d3/.5> d3/.5< d3/.5< a3/.5> d3/.5< d3/.5< a3/.5> d3/.5< | d3/.5> d3/.5< d3/.5< f3/.5> d3/.5< d3/.5< f3/.5> d3/.5< |"
         "e3/.5> e3/.5< e3/.5< b3/.5> e3/.5< e3/.5< b3/.5> e3/.5< | e3/.5> e3/.5< g#3/.5< b3/.5> g#3/.5 b3/.5 e4/.5> b3/.5", 4, .86),
    part("r/16 | a3/.5< d4/.5< f4/.5 d4/.5< a3/.5< d4/.5< f4/.5 d4/.5< | a3/.5< d4/.5< f4/.5 d4/.5< a3/.5< d4/.5< f4/.5 d4/.5< |"
         "b3/.5< e4/.5< g#4/.5 e4/.5< b3/.5< e4/.5< g#4/.5 e4/.5< | b3/.5< e4/.5< g#4/.5 e4/.5< b3/.5 e4/.5 g#4/.5> b4/.5", 4, .76),
    lead("r/8 | a4/3~ c5/1~ | a4/4' | d5/3~ f5/1~ | e5/2~ d5/2' | e5/4~ | g#5/4'", 2, .74),
    part("r/16 | d4/3~ f4/1~ | e4/2~ d4/2' | e4/4~ | e4/4'", 12, .62),
    part("[a2 e3]/1.5 r/2.5 | r/4 | [f2 c3]/1.5 r/2.5 | r/4 | [d3 a3]/1.5 r/2.5 | r/4 | [e2 b2]/1.5 r/2.5 | r/4", 7, .8),
    part("r/24 | [g#3 b3 e4]/8", 6, .6),
        struck=(4,), apart=.016, lengths=.12, life=1.3, build=.16, soft={2: (8, 4), 12: (9, 4), 7: (0, 5), 6: (13, 0)}, seats=(35, 10, -35, -20, 45, 0),
        groove=(.02, -.05, -.02, -.04, .02, -.05, .0, -.03), ramps=((4, 30, 32, .66, .94),))

players("Pluck and Answer", "Classical", "Groovy", IS, 112, "c", "major", "I vi ii V I vi ii-V I",
    lead("e5/.5. g5/.5. e5/.5. c5/.5. e5/1. r/1 | c5/.5. e5/.5. c5/.5. a4/.5. c5/1. r/1 | d5/.5. f5/.5. d5/.5. a4/.5. d5/1. r/1 | b4/.5. d5/.5. g5/.5. f5/.5. d5/1. r/1 |"
         "e5/.5. g5/.5. c6/.5. g5/.5. e5/1. r/1 | c5/.5. e5/.5. a5/.5. e5/.5. c5/1. r/1 | d5/.5. f5/.5. a5/.5. f5/.5. b4/.5. d5/.5. g5/.5. f5/.5. | e5/1. g4/1. c5/1. r/1", 5, .76),
    part("r/3 g5/.25:4 a5/.25 g5/.5. | r/3 e5/.25 f5/.25 e5/.5. | r/3 f5/.25 g5/.25 f5/.5. | r/2 g4/.25< a4/.25< b4/.25 c5/.25 d5/.25 f5/.25> a5/.25> b5/.25> |"
         "r/3 g5/.25 a5/.25 g5/.5. | r/3 e5/.25 f5/.25 e5/.5. | r/2 g4/.25< a4/.25< b4/.25 c5/.25 d5/.25 e5/.25 f5/.25> b5/.25> | r/1 [e5 c6]/.25> r/.25 r/2.5", 4, .66),
    part("c3/1. e3/1. g3/1. e3/1. | a2/1. c3/1. e3/1. c3/1. | d3/1. f3/1. a3/1. f3/1. | g2/1. b2/1. d3/1. f3/1. |"
         "c3/1. e3/1. g3/1. e3/1. | a2/1. c3/1. e3/1. c3/1. | d3/1. f3/1. g2/1. b2/1. | c3/1. g2/1. c3/1. r/1", 5, .74),
        plucks=(5,), struck=(5, 4), lengths=.08, build=.14, groove=(.07, -.06, .02, -.1, .05, -.08, .02, .0), ramps=((4, 14, 16, .4, .86), (4, 26, 28, .34, .93)))

players("Slow Morning", "Ambient", "Transcendent", IS, 66, "c", "major", "I iii IV I vi IV V I",
    lead("g4/4~ | b4/2~ g4/2~ | a4/3~ c5/1~ | g4/4' | e5/3~ d5/1~ | c5/4~ | d5/2~ b4/2~ | c5/4'", 1, .62),
    part("e4/4~ | e4/4~ | f4/4~ | e4/4' | c4/4~ | a4/4~ | g4/4~ | g4/4'", 11, .52),
    part("c4/4~ | b3/4~ | c4/4~ | c4/4' | a3/4~ | f4/4~ | f4/2~ d4/2~ | e4/4'", 12, .5),
    part("c3/4~ | e3/4~ | f3/4~ | c3/4' | a2/4~ | f2/4~ | g2/4~ | c3/4'", 13, .56),
    part("r/12 | r/2 g6/2 | r/12 | r/2 e6/2", 8, .5),
        apart=.028, breath=.18, soft={0: (7, 4), 8: (12, 8)}, level={8: -.1}, double=True)

players("Four at a Table", "Classical", "Beautiful", IS, 108, "g", "major", "I V I V I IV V I",
    lead("d5/1 b4/.5~ d5/.5 g5/1 d5/1 | c5/.5~ b4/.5 a4/.25~ b4/.25~ c5/.25~ d5/.25 e5/.25~ f#5/.25~ g5/.25~ e5/.25 f#5/1. | b4/1 g4/.5~ b4/.5 d5/1 b4/1 | a4/.5~ g4/.5 f#4/.5. d4/.5. d5/.25~ c5/.25~ b4/.25~ a4/.25 g4/.25~ f#4/.25~ e4/.25~ d4/.25 |"
         "d5/1 b4/.5~ d5/.5 g5/1 d5/1 | e5/.25~ f#5/.25~ g5/.25~ f#5/.25 e5/.25~ d5/.25~ c5/.25~ b4/.25 c5/.5. e5/.5. g5/1 | f#5/.25~ g5/.25~ a5/.25~ g5/.25 f#5/.25~ e5/.25~ d5/.25~ c5/.25 b4/.25~ a4/.25~ b4/.25~ a4/.25~ b4/.25~ a4/.25~ g4/.25~ a4/.25 | g4/.5. d5/.5. g5/1.> r/2"),
    part("r/.5 [b3 g4]/.5.< [b3 g4]/.5.< [b3 g4]/.5.< r/.5 [b3 g4]/.5.< [b3 g4]/.5.< [b3 g4]/.5.< | r/.5 [c4 f#4]/.5.< [c4 f#4]/.5.< [c4 f#4]/.5.< d4/.5~ e4/.5~ f#4/1' |"
         "r/.5 [b3 g4]/.5.< [b3 g4]/.5.< [b3 g4]/.5.< r/.5 [b3 g4]/.5.< [b3 g4]/.5.< [b3 g4]/.5.< | r/.5 [a3 d4]/.5.< [a3 d4]/.5.< [a3 d4]/.5.< a3/.5~ b3/.5~ c4/1' |"
         "r/.5 [b3 g4]/.5.< [b3 g4]/.5.< [b3 g4]/.5.< r/.5 [b3 g4]/.5.< [b3 g4]/.5.< [b3 g4]/.5.< | r/.5 [c4 g4]/.5.< [c4 g4]/.5.< [c4 g4]/.5.< r/.5 [c4 g4]/.5.< [c4 g4]/.5.< [c4 g4]/.5.< |"
         "[a3 d4]/2 [d4 g4]/1 [c4 f#4]/1 | [b3 d4]/2 r/2", 11, .68),
    part("g2/1. r/1 b2/1. r/1 | d3/1. r/1 d3/1. r/1 | g2/1. r/1 g3/1. r/1 | d3/1. r/1 d3/1. r/1 | g2/1. r/1 b2/1. r/1 | c3/1. r/1 e3/1. r/1 | d3/2 d3/2 | g2/2 r/2", 5, .72),
        plucks=(5,), build=.08, soft=(4, 3), ramps=((1, 5, 7, .8, .95), (1, 14, 16, .92, .8), (1, 20, 22, .84, .92), (1, 24, 26, .86, .95)))

players("Trailer Door", "Cinematic", "Dark", IS, 96, "d", "minor", "i i VI VI iv iv V V",
    part(" | ".join(f"{k}/.5> {k}/.5< {k}/.25< {k}/.25< {k}/.5< {k}/.5> {k}/.5< {k}/.25< {k}/.25< {k}/.5<" for k in "d3 d3 bb2 bb2 g3 g3 a3 a3".split()), 10, .72),
    part("[d2 d3]/1> r/2.5 [d2 d3]/.5 | [d2 d3]/1> r/3 | [bb1 bb2]/1> r/2.5 [bb1 bb2]/.5 | [bb1 bb2]/1> r/3 | [g2 g3]/1> r/2.5 [g2 g3]/.5 | [g2 g3]/1> r/3 |"
         "[a1 a2]/1> r/1 [a1 a2]/1> r/1 | [a1 a2]/1> [a1 a2]/1> [a1 a2]/1> r/1", 9, .84),
    lead("a4/3 bb4/1 | a4/4 | d5/3 c5/1 | bb4/4 | bb4/3 d5/1 | g5/4 | e5/4 | a5/2. r/2", 7, .84, octaves=True),
    part("r/16 | [d4 g4 bb4]/8 | [c#4 e4 a4]/6 r/2", 6, .7),
        struck=(10, 9), level={10: .12, 9: .06, 7: .08, 6: .1}, build=.18, soft={7: (3, 5), 6: (11, 0)}, seats=(-45, 0, 25, 45), groove=(.04, -.08, -.02, -.1, .02, -.08, -.02, -.02))

players("Verse and Chorus", "Pop", "Beautiful", IS, 104, "a", "minor", "i VI III VII x2",
    part("[c4 e4 a4]/.5> [c4 e4 a4]/.5< [c4 e4 a4]/.5 [c4 e4 a4]/.5< [c4 e4 a4]/.5 [c4 e4 a4]/.5< [c4 e4 a4]/.5 [c4 e4 a4]/.5< |"
         "[c4 f4 a4]/.5> [c4 f4 a4]/.5< [c4 f4 a4]/.5 [c4 f4 a4]/.5< [c4 f4 a4]/.5 [c4 f4 a4]/.5< [c4 f4 a4]/.5 [c4 f4 a4]/.5< |"
         "[c4 e4 g4]/.5> [c4 e4 g4]/.5< [c4 e4 g4]/.5 [c4 e4 g4]/.5< [c4 e4 g4]/.5 [c4 e4 g4]/.5< [c4 e4 g4]/.5 [c4 e4 g4]/.5< |"
         "[b3 d4 g4]/.5> [b3 d4 g4]/.5< [b3 d4 g4]/.5 [b3 d4 g4]/.5< [b3 d4 g4]/.5 [b3 d4 g4]/.5< [b3 d4 g4]/.5> [b3 d4 g4]/.5> |", 3, .68),
    part("a2/4 | f2/4 | c3/4 | g2/4 | a2/4 | f2/4 | c3/4 | g2/4", 2, .72),
    lead("r/14 e5/1~ d5/1~ | e5/3~ c5/1 | a5/3~ g5/1~ | g5/2~ e5/2~ | d5/4'", 1, .8, octaves=True),
        struck=(3,), build=.06, level={3: .14, 2: -.14, 1: -.14}, soft={2: (9, 3), 1: (12, 4)}, seats=(-45, 20, 25), groove=(.02, -.1, .04, -.12, .0, -.09, .05, -.06))

players("Long Goodbye", "Classical", "Melancholic", IS, 85, "a", "minor", "i VII VI V i iv V i",
    lead("e5/3~ c5/1 | d5/2~ b4/2 | c5/1.5~ b4/.5~ a4/2 | g#4/3~ b4/1' | c5/1~ e5/1~ a5/2~ | f5/1.5~ e5/.5~ d5/2 | c5/1~ d5/.5~ c5/.5~ b4/1~ g#4/1 | a4/4'", 1, .72),
    part("a3/1 [c4 e4]/1< [c4 e4]/2< | g3/1 [b3 d4]/1< [b3 d4]/2< | f3/1 [a3 c4]/1< [a3 c4]/2< | e3/1 [g#3 b3]/1< [g#3 b3]/2< |"
         "a2/1 [c4 e4]/1< [c4 e4]/2< | d3/1 [a3 d4]/1< [a3 d4]/2< | e3/1 [g#3 d4]/1< [g#3 d4]/2< | a2/1 e3/1 a3/2", 5, .66),
    part("r/16 | e4/4~ | f4/4~ | e4/4~ | e4/4'", 11, .54),
        plucks=(5,), struck=(5,), breath=.2, apart=.02, build=.14, life=1.4, lengths=.08, soft={5: (0, 0), 1: (8, 6), 11: (9, 5)})

players("Tremolo Sunrise", "Cinematic", "Transcendent", IS, 88, "d", "major", "I V/3 vi IV I V/3 IV I",
    part("[a4 d5]/4 | [a4 c#5]/4 | [f#4 b4]/4 | [g4 b4]/4 | [a4 d5]/4 | [a4 e5]/4 | [b4 d5]/4 | [a4 d5]/4", 6, .56),
    part("d3/4~ | c#3/4~ | b2/4~ | g2/4' | d3/4~ | c#3/4~ | g2/4~ | d3/4'", 13, .7),
    lead("f#4/2~ a4/2~ | e4/3~ f#4/1~ | d4/2~ f#4/2~ | b4/3~ a4/1' | f#4/1~ a4/1~ d5/2~ | c#5/2~ a4/2~ | b4/1.5~ a4/.5~ g4/1~ e4/1~ | f#4/4'", 2, .78),
    part("r/28 | r/1 f#6/1 a6/2", 8, .52),
        build=.2, apart=.02, life=1.3, soft={6: (13, 9), 13: (9, 6), 2: (9, 7), 8: (8, 6)}, auto=[("Cutoff", "Swell", "1 bar", .4), ("Bow pressure", "Swell", "1 bar", .5), ("Cutoff", "Fall", "Whole phrase", -.35)])

# ==============================================================================================
# Performance Strings: one for each, in the order of the bank's groups
# ==============================================================================================
# ---- Pop and ballad
players("Under the Vocal", "Pop", "Beautiful", "Pop Vocal Pad Strings", 96, "a", "minor", "i VI III VII x2",
    lead("e4/4~ | f4/4~ | e4/4~ | d4/4~ | a4/4~ | a4/4~ | g4/4~ | g4/2~ d4/2~", 1, .7),
    part("c4/4~ | c4/4~ | c4/4~ | b3/4~ | e4/4~ | f4/4~ | e4/4~ | d4/2~ b3/2~", 11, .62),
    part("a3/4~ | a3/4~ | g3/4~ | g3/4~ | c4/4~ | c4/4~ | c4/4~ | b3/2~ g3/2~", 12, .6),
    part("a2/4~ | f2/4~ | c3/4~ | g2/4~ | a2/4~ | f2/4~ | c3/4~ | g2/4~", 13, .68),
        apart=.026, breath=.1, soft=(7, 4))

players("Chorus Opens", "Pop", "Transcendent", "Pop Chorus Lift", 110, "a", "minor", "i VI III VII",
    part("[a3 c4 e4]/3' [a3 c4 e4]/.5.> [a3 c4 e4]/.5.> | [f3 a3 c4]/3' [f3 a3 c4]/.5.> [f3 a3 c4]/.5.> | [g3 c4 e4]/3' [g3 c4 e4]/.5.> [g3 c4 e4]/.5.> | r/4", 11, .76),
    lead("c5/2~ e5/2~ | f5/2~ a5/2~ | g5/2~ c6/2~ | b5/4'", 1, .8),
    part("a2/4 | f2/4 | c3/4 | g2/4", 12, .74),
    part("r/12 | [g3 b3 d4 g4]/4", 2, .74),
        build=.16, soft={0: (6, 3), 2: (10, 0)})

players("Four Chairs", "Pop", "Beautiful", "Pop Verse Quartet", 84, "c", "major", "I V/3 vi IV I V/3 IV V",
    lead("e5/1.5~ d5/.5~ c5/1~ g4/1 | b4/1.5~ c5/.5~ d5/2 | c5/1.5~ b4/.5~ a4/1~ e4/1 | f4/1~ a4/1~ g4/2' |"
         "e5/1.5~ d5/.5~ c5/1~ g4/1 | b4/1.5~ c5/.5~ d5/1~ g5/1 | f5/1.5~ e5/.5~ c5/1~ a4/1 | b4/1~ d5/1~ c5/.5~ b4/.5 g4/1'"),
    part("g4/1 g4/1 e4/1 e4/1 | g4/1 g4/1 g4/1 g4/1 | e4/1 e4/1 c4/1 c4/1 | c4/1 f4/1 f4/1 e4/1 | g4/1 g4/1 e4/1 e4/1 | g4/1 g4/1 g4/1 b4/1 | a4/1 a4/1 f4/1 f4/1 | g4/2 f4/2'", 11, .62),
    part("c4/2 c4/2 | d4/2 d4/2 | a3/2 a3/2 | a3/2 c4/2 | c4/2 c4/2 | d4/2 d4/2 | c4/2 c4/2 | d4/2 b3/2", 12, .6),
    part("c3/4~ | b2/4~ | a2/4~ | f2/2~ c3/2' | c3/4~ | b2/4~ | f2/4~ | g2/4'", 13, .7),
        apart=.018, breath=.14, soft={1: (6, 4), 11: (4, 4), 12: (4, 3), 13: (5, 3)}, seats=(-55, -20, 25, 55), life=1.2)

players("Octaves Up Front", "Pop", "Groovy", "Pop Octave Hook", 118, "a", "minor", "i III VI VII",
    lead("a4/.5 c5/.5 e5/1.5~> d5/.5 c5/.5~ d5/.5 | c5/.5 a4/.5 g4/2 r/.5 g4/.5 | c5/.5 e5/.5 g5/1.5~> f5/.5 e5/.5~ f5/.5 | e5/.5 c5/.5 d5/3'", 1, .8, octaves=True),
        build=.1, soft=(4, 4), groove=(.04, -.08, .02, -.04, .0, -.08, .03, .02))

players("Slow Dance", "Pop", "Melancholic", "Ballad Swell Strings", 68, "c", "major", "I V/3 vi IV I/5 V I I",
    lead("g4/4~ | g4/2~ d5/2~ | c5/3~ e5/1~ | a4/4' | g4/2~ e5/2~ | d5/3~ b4/1~ | c5/4~ | c5/4'", 1, .72),
    part("e4/4~ | d4/4~ | e4/4~ | f4/4' | e4/4~ | f4/4~ | f4/2~ e4/2~ | e4/4'", 11, .6),
    part("c4/4~ | b3/4~ | c4/4~ | c4/4' | c4/4~ | b3/4~ | g3/4~ | g3/4'", 12, .58),
    part("c3/4~ | b2/4~ | a2/4~ | f2/4' | g2/4~ | g2/4~ | c3/4~ | c3/4'", 13, .66),
        apart=.022, breath=.18, soft=(7, 4), double=True)

players("Skip Along", "Pop", "Groovy", "Pop Pizzicato Bounce", 108, "a", "minor", "i VI III VII x2",
    part("a3/.5> c4/.5 e4/.5 c4/.5 a4/.5> e4/.5 c4/.5 e4/.5 | f3/.5> a3/.5 c4/.5 a3/.5 f4/.5> c4/.5 a3/.5 c4/.5 |"
         "g3/.5> c4/.5 e4/.5 c4/.5 g4/.5> e4/.5 c4/.5 e4/.5 | g3/.5> b3/.5 d4/.5 b3/.5 g4/.5> d4/.5 b3/.5 d4/.5", 1, .7),
    part("a2/1 r/1 e3/1 r/1 | f2/1 r/1 c3/1 r/1 | c3/1 r/1 g2/1 r/1 | g2/1 r/1 d3/1 r/1", 11, .74),
    lead("r/8 | e5/3~ g5/1~ | d5/4' | c5/2~ e5/2~ | a5/3~ g5/1 | e5/2~ d5/1~ c5/1~ | d5/4'", 2, .68),
        plucks=(1, 11), struck=(1, 11), level={2: -.2}, soft=(14, 5), build=.1, groove=(.1, -.14, .02, -.16, .06, -.1, -.02, -.12))

# ---- Hip-hop, trap and R&B
players("Low Lights", "Hip-hop", "Dark", "Trap Dark Staccato", 140, "a", "minor", "i i VI V",
    lead("a3/.75.> a3/.75. c4/.5. a3/.75.> e4/.75. c4/.5. | a3/.75.> a3/.75. c4/.5. b3/.75.> g3/.75. b3/.5. |"
         "a3/.75.> f3/.75. a3/.5. c4/.75.> a3/.75. f3/.5. | g#3/.75.> g#3/.75. b3/.5. e4/1.> r/1", 1, .78),
    part("a2/.75.> r/2.25 a2/1. | a2/.75.> r/2.25 g2/1. | f2/.75.> r/2.25 f2/1. | e2/.75.> r/2.25 e2/1.", 11, .82),
    part("r/8 | [c4 f4]/4 | [b3 e4]/2 r/2", 2, .62),
    part("r/14 [g#3 b3]/2", 3, .7),
        struck=(1, 11, 3), soft=(9, 2), build=.1, groove=(.05, -.1, .0, -.06, .03, -.12, .0, -.05))

players("Window Seat", "Hip-hop", "Melancholic", "Trap Pizzicato Melody", 140, "a", "harmonic", "i i V V",
    lead("a4/.75> c5/.75 e5/.5 c5/.75 a4/.75 c5/.5 | g#4/.75> b4/.75 e5/.5 b4/.5 g#4/.5 b4/.5 e4/.5 |"
         "a4/.75> c5/.75 e5/.5 c5/.75 a4/.75 c5/.5 | b4/.75> d5/.75 e5/.5 d5/.5 b4/.5 g#4/.5 e4/.5", 1, .76),
    part("a3/2 e3/2 | e3/2 b3/2 | a3/2 e3/2 | e3/2 g#3/1 b3/1", 11, .66),
        plucks=(1, 11), struck=(1, 11), swing=22, apart=.012, life=1.4, groove=(.08, -.1, .0, -.12, .04, -.06, .02, -.1))

players("Elastic", "Hip-hop", "Groovy", "R&B Spiccato Riff", 94, "a", "dorian", "i7 IV7",
    lead("a4/.5> a4/.25 c5/.25 r/.25 d5/.25 e5/.5> r/.5 g5/.25 e5/.25 d5/.25 c5/.25 a4/.5 | r/4 | a4/.5> a4/.25 c5/.25 r/.25 d5/.25 e5/.5> r/.5 a5/.25 g5/.25 e5/.25 d5/.25 c5/.5 | r/4", 1, .78),
    part("[c4 e4 g4]/.5> r/1 [c4 e4 g4]/.5 r/2 | [c4 d4 f#4]/.5> r/1 [c4 d4 f#4]/.5 r/2", 11, .7),
    part("a3/1 r/.5 a3/.5 r/1 g3/.5 a3/.5 | d3/1 r/.5 d3/.5 r/1 a3/.5 d3/.5", 12, .74),
    part("r/4 | r/.5 f#5/1.5~ e5/1~ d5/1' | r/4 | r/.5 a5/1.5~ f#5/1~ e5/1'", 2, .7),
        struck=(1, 11, 12), soft=(14, 4), groove=(.07, -.12, .02, -.06, .04, -.1, .0, .02))

players("Velvet Room", "Soul", "Melancholic", "Soul Section Slides", 70, "c", "minor", "i VI i VI iv VII i VI",
    lead("r/2 g4/1~ c5/1~ | c5/2' eb5/1 d5/1 | c5/2.5 r/.5 g4/1~ | eb5/3 r/1 | f5/1.5 d5/1.5 bb4/1 | bb4/2' g4/1 bb4/1 | c5/2 eb5/1~ g5/1~ | g5/1 eb5/3'", 1, .74, octaves=True),
    part("eb4/4 | c4/4 | eb4/4 | c4/4 | c4/4 | d4/4 | eb4/4 | c4/4", 11, .5),
    part("g3/4 | ab3/4 | g3/4 | eb3/4 | f3/4 | bb3/4 | g3/4 | ab3/4", 12, .5),
        apart=.02, breath=.14, soft={1: (9, 11), 11: (8, 9), 12: (8, 9)}, double=True)

players("Locked Door", "Hip-hop", "Dark", "Trap Tremolo Tension", 130, "a", "harmonic", "i VI V V",
    part("[a3 c4 e4]/4 | [a3 c4 f4]/4 | [g#3 b3 e4]/4 | [g#3 b3 e4]/2 r/2", 1, .56),
    lead("a4/4 | a4/4 | g#4/4 | b4/2 r/2", 11, .62),
    part("a2/8 | e2/4 | e2/2 r/2", 2, .74),
    part("r/14 [e3 g#3 e4]/.5.> r/.5 [e3 g#3 e4]/.5.> r/.5", 3, .86),
        struck=(3,), build=.2, soft={1: (9, 2), 11: (9, 2), 2: (6, 3)})

players("Dusty Sleeve", "Hip-hop", "Groovy", "Boom Bap Chamber Stabs", 90, "a", "minor", "i9 VImaj7 iv7 V7",
    part("[c4 g4]/.5> r/1 [c4 g4]/.5 r/.5 [c4 g4]/.5 r/.5 [c4 g4]/.5 | [a3 e4]/.5> r/1 [a3 e4]/2.5' | [c4 f4]/.5> r/1 [c4 f4]/.5 r/.5 [c4 f4]/.5 r/.5 [c4 f4]/.5 | [g#3 d4]/.5> r/1 [g#3 d4]/2.5'", 1, .7),
    lead("b4/.5> r/1 b4/.5 r/.5 a4/.5 r/.5 g4/.5 | a4/.5> r/1 c5/2.5' | a4/.5> r/1 a4/.5 r/.5 g4/.5 r/.5 f4/.5 | e4/.5> r/1 b4/2.5'", 1, .78),
    part("a2/.5> r/1 a2/.5 r/.5 a2/.5 r/.5 a2/.5 | f2/.5> r/1 f2/2.5' | d3/.5> r/1 d3/.5 r/.5 d3/.5 r/.5 d3/.5 | e2/.5> r/1 e2/2.5'", 11, .76),
        apart=.012, soft=(1, 7), groove=(.05, -.08, .0, -.12, .02, -.06, .03, -.1))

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
    lead("r/16 | a5/4 | b5/4 | c6/4 | r/4", 2, .72),
        struck=(1, 11), soft=(9, 2), build=.08, groove=(.06, -.02, -.02, -.1, .02, .02, -.04, -.08))

players("After Midnight Chords", "House", "Groovy", "House Off-Beat Staccato", 124, "a", "minor", "VI VII i v",
    part("r/.5 [f3 a3 c4]/.5. r/.5 [f3 a3 c4]/.5. r/.5 [f3 a3 c4]/.5. r/.5 [f3 a3 c4]/.5.> | r/.5 [g3 b3 d4]/.5. r/.5 [g3 b3 d4]/.5. r/.5 [g3 b3 d4]/.5. r/.5 [g3 b3 d4]/.5.> |"
         "r/.5 [a3 c4 e4]/.5. r/.5 [a3 c4 e4]/.5. r/.5 [a3 c4 e4]/.5. r/.5 [a3 c4 e4]/.5.> | r/.5 [e3 g3 b3]/.5. r/.5 [e3 g3 b3]/.5. r/.5 [e3 g3 b3]/.5. r/.5 [e3 g3 b3]/.5.>", 1, .74),
    lead("r/.5 c5/.5. r/.5 c5/.5. r/.5 f5/.5. r/.5 e5/.5.> | r/.5 d5/.5. r/.5 d5/.5. r/.5 g5/.5. r/.5 f5/.5.> | r/.5 e5/.5. r/.5 e5/.5. r/.5 a5/.5. r/.5 g5/.5.> | r/.5 e5/.5. r/.5 d5/.5. r/.5 b4/.5. r/.5 e5/.5.>", 1, .8),
    part("r/14 e4/.25 g4/.25 a4/.25 b4/.25 d5/.25 e5/.25 g5/.25 b5/.25", 2, .66),
        struck=(1, 2), build=.1, groove=(.0, -.08, .0, .02, .0, -.1, .0, .05))

players("Lights Down", "Trance", "Transcendent", "Breakdown Pad Strings", 128, "a", "minor", "VI VII i III VI VII i i",
    lead("a4/4~ | b4/4~ | c5/4~ | g4/4~ | a4/2~ c5/2~ | b4/2~ d5/2~ | e5/4~ | c5/4'", 1, .72),
    part("f4/4~ | g4/4~ | e4/4~ | e4/4~ | f4/4~ | g4/4~ | a4/4~ | a4/4'", 11, .62),
    part("c4/4~ | d4/4~ | c4/4~ | c4/4~ | c4/4~ | d4/4~ | c4/4~ | e4/4'", 12, .6),
    part("f2/4~ | g2/4~ | a2/4~ | c3/4~ | f2/4~ | g2/4~ | a2/4~ | a2/4'", 13, .7),
        build=.14, apart=.026, breath=0, soft=(6, 3), auto=[("Cutoff", "Fall", "Whole phrase", -.8)])

players("Into the Drop", "Trance", "Dark", "Trance Run and Tremolo", 138, "a", "harmonic", "i VI iv V",
    lead("a4/.25> b4/.25 c5/.25 d5/.25 e5/.25> d5/.25 c5/.25 b4/.25 a4/.25> b4/.25 c5/.25 d5/.25 e5/.5. a5/.5. |"
         "a4/.25> c5/.25 f5/.25 c5/.25 a4/.25> c5/.25 f5/.25 c5/.25 a4/.25> c5/.25 f5/.25 g5/.25 a5/.5. f5/.5. |"
         "d5/.25> e5/.25 f5/.25 g5/.25 a5/.25> g5/.25 f5/.25 e5/.25 d5/.25> e5/.25 f5/.25 g5/.25 a5/.5. d5/.5. |"
         "e4/.25 g#4/.25 b4/.25 d5/.25 e5/.25 g#5/.25 b5/.25 d6/.25 e6/2.", 1, .76),
    part("[a3 e4]/4 | [a3 c4]/4 | [a3 d4]/4 | [g#3 b3 e4]/4", 2, .62),
    part("a3/.5.> r/3.5 | f3/.5.> r/3.5 | d3/.5.> r/3.5 | e3/.5.> r/3.5", 11, .82),
        struck=(1, 11), build=.26, soft=(9, 1), auto=[("Cutoff", "Fall", "Whole phrase", -1)])

players("Glass Staircase", "Trance", "Transcendent", "Trance Pluck Arp", 138, "a", "minor", "i VI III VII",
    lead("a5/.75> e5/.75 c5/.5 a5/.75> e5/.75 c5/.5 | a5/.75> f5/.75 c5/.5 a5/.75> f5/.75 c5/.5 | g5/.75> e5/.75 c5/.5 g5/.75> e5/.75 c5/.5 | g5/.75> d5/.75 b4/.5 b5/.75> g5/.75 d5/.5", 1, .8),
    part("a3/.25 r/.25 e4/.25 a4/.25 c4/.25 r/.25 e4/.25 a4/.25 a3/.25 r/.25 e4/.25 a4/.25 c4/.25 r/.25 e4/.25 a4/.25 |"
         "f3/.25 r/.25 c4/.25 f4/.25 a3/.25 r/.25 c4/.25 f4/.25 f3/.25 r/.25 c4/.25 f4/.25 a3/.25 r/.25 c4/.25 f4/.25 |"
         "c4/.25 r/.25 e4/.25 g4/.25 g3/.25 r/.25 e4/.25 g4/.25 c4/.25 r/.25 e4/.25 g4/.25 g3/.25 r/.25 e4/.25 g4/.25 |"
         "g3/.25 r/.25 d4/.25 g4/.25 b3/.25 r/.25 d4/.25 g4/.25 g3/.25 r/.25 d4/.25 g4/.25 b3/.25 r/.25 d4/.25 g4/.25", 11, .6),
    part("r/14 g4/.25 a4/.25 b4/.25 d5/.25 e5/.25 g5/.25 a5/.25 b5/.25", 2, .64),
        struck=(1, 11, 2), life=1.7, build=.08, groove=(.08, -.12, -.02, -.1, .05, -.08, .02, -.13), auto=[("Pan", "Wave", "2 bars", .45)])

players("Satin Ceiling", "House", "Beautiful", "Disco Lush Section", 122, "a", "minor", "i i iv7 VII III VI iv7 V7",
    lead("a5/1.5~ g5/.5~ e5/1 d5/.5~ e5/.5~ | e5/1 r/1 a4/.25 c5/.25 d5/.25 e5/.25 g5/.5 e5/.5 | f5/1.5~ e5/.5~ d5/1 c5/.5~ d5/.5~ | d5/1 r/.5 b4/.5. d5/.5. b4/.5. c5/.25 d5/.25 e5/.25 g5/.25> |"
         "c6/4~ | c6/2' a5/.5~ g5/.5~ f5/.5~ e5/.5 | f5/1.5~ e5/.5~ d5/1.5~ c5/.5 | b4/1~ d5/.5~ e5/.5~ g#5/1~ b5/1'", 1, .8, octaves=True),
        soft=(5, 4), build=.1, groove=(.05, -.06, .0, -.04, .02, -.05, .02, .0))

# ---- Film, game and trailer
players("Engine Below", "Cinematic", "Dark", "Film Ostinato Low", 120, "a", "minor", "i i VI V",
    lead("a2/.25> a2/.25< a2/.25< c3/.25> a2/.25< a2/.25< e3/.25> a2/.25< a2/.25< c3/.25> a2/.25< a2/.25< e3/.25> a2/.25< c3/.25> a2/.25< |"
         "a2/.25> a2/.25< a2/.25< c3/.25> a2/.25< a2/.25< e3/.25> a2/.25< a2/.25< c3/.25> a2/.25< a2/.25< g3/.25> a2/.25< e3/.25> c3/.25< |"
         "f2/.25> f2/.25< f2/.25< a2/.25> f2/.25< f2/.25< c3/.25> f2/.25< f2/.25< a2/.25> f2/.25< f2/.25< c3/.25> f2/.25< a2/.25> f2/.25< |"
         "e2/.25> e2/.25< e2/.25< g#2/.25> e2/.25< e2/.25< b2/.25> e2/.25< e2/.25< g#2/.25> e2/.25< e2/.25< b2/.25> e2/.25< d3/.25> b2/.25<", 1, .8),
    part("[a2 e3]/.5. r/3.5 | r/4 | [f2 c3]/.5. r/3.5 | r/3 [e2 b2]/.5. [e2 b2]/.5.", 2, .82),
    part("r/12 | [e3 b3]/1> [e3 b3]/1 [e3 b3]/1 r/1", 3, .84),
        struck=(1, 2, 3), build=.42, groove=(.05, -.05, .0, -.07, .03, -.04, .01, -.03))

players("Engine Above", "Cinematic", "Dark", "Film Ostinato High", 126, "a", "minor", "i i VI VII",
    lead("a4/.25> e4/.25< a4/.25< c5/.25> a4/.25< e4/.25< a4/.25> c5/.25< e5/.25> c5/.25< a4/.25< c5/.25> a4/.25< e4/.25< a4/.25> c5/.25< |"
         "a4/.25> e4/.25< a4/.25< c5/.25> a4/.25< e4/.25< a4/.25> c5/.25< e5/.25> c5/.25< a4/.25< c5/.25> d5/.25< e5/.25< d5/.25> c5/.25< |"
         "a4/.25> f4/.25< a4/.25< c5/.25> a4/.25< f4/.25< a4/.25> c5/.25< f5/.25> c5/.25< a4/.25< c5/.25> a4/.25< f4/.25< a4/.25> c5/.25< |"
         "b4/.25> g4/.25< b4/.25< d5/.25> b4/.25< g4/.25< b4/.25> d5/.25< g5/.25> d5/.25< b4/.25< d5/.25> b4/.25< d5/.25< g5/.25> b5/.25>", 1, .78),
    part("[a3 e4]/.5. r/3.5 | r/4 | [f3 c4]/.5. r/3.5 | [g3 d4]/.5. r/1.5 [g3 d4]/.5. r/1.5", 2, .8),
    part("r/8 | [f4 a4]/4 | [g4 b4]/4", 3, .6),
        struck=(1, 2), build=.42, soft=(11, 0), groove=(.05, -.05, .0, -.07, .03, -.04, .01, -.03))

players("Letter Home", "Cinematic", "Beautiful", "Film Legato Violins", 72, "d", "major", "I V/3 vi IV I V IV-V I",
    lead("f#5/3~ e5/1~ | d5/1~ c#5/1~ a4/2 | b4/2~ d5/1~ f#5/1~ | e5/3~ d5/1' | f#5/2~ a5/2~ | g5/1~ f#5/1~ e5/2~ | d5/1~ b4/1~ c#5/1~ e5/1~ | d5/4'", 1, .74),
    part("a4/4~ | a4/2~ e4/2 | f#4/4~ | g4/4' | a4/4~ | b4/2~ a4/2~ | g4/2~ a4/2~ | a4/4'", 11, .56),
        apart=.02, breath=.18, soft=(8, 4))

players("River Road", "Cinematic", "Melancholic", "Film Legato Cellos", 66, "a", "minor", "i VI III VII i VI iv V",
    lead("e3/4~ | f3/4 | g3/4~ | d3/4' | a3/4~ | c4/4 | d4/4~ | b3/4'", 1, .72),
    part("a2/4 | f2/4 | c3/4 | g2/4 | a2/4 | f2/4 | d2/4 | e2/4", 11, .7),
        apart=.022, breath=.16, build=.3, soft={1: (9, 5), 11: (8, 5)}, double=True)

players("Barely There", "Cinematic", "Melancholic", "Film Sul Tasto Bed", 60, "a", "minor", "i VI",
    lead("c5/6~ b4/2~ | a4/6~ g4/2'", 1, .66),
    part("e4/8~ | f4/6~ e4/2'", 11, .58), part("a3/8~ | c4/8'", 12, .56), part("a2/8~ | f2/8'", 13, .62),
        apart=.035, breath=.2, soft=(9, 5))

players("Someone Upstairs", "Cinematic", "Dark", "Film Suspense Tremolo", 80, "a", "minor", "i (cluster)",
    part("[a3 bb3 e4]/8 | [g#3 b3 f4]/8", 1, .56),
    part("a2/8 | g#2/8", 3, .7),
    lead("r/4 | e6/4~ | r/4 | f6/4'", 2, .52),
        apart=.02, soft=(13, 0), build=.12)

players("Five Doors", "Cinematic", "Dark", "Trailer Marcato Hits", 100, "a", "minor", "i i VI V",
    part("[a2 e3 a3 c4]/1> r/.5 [a2 e3 a3 c4]/1> r/1.5 | [a2 e3 a3 c4]/1> r/3 | [f2 c3 a3 c4]/1> r/.5 [f2 c3 a3 c4]/1> r/1.5 | r/4", 1, .86),
    lead("e4/1> r/.5 e4/1> r/.5 g4/1> | a4/1> r/3 | f4/1> r/.5 f4/1> r/.5 a4/1> | r/4", 1, .88),
    part("r/4 | r/2 [a2 e3]/.5. [a2 e3]/.5. [a2 e3]/.5. [a2 e3]/.5. | r/8", 2, .74),
    part("r/12 | [e3 b3 e4 g#4]/1.5 [e3 b3 e4 g#4]/2.5", 3, .8),
        struck=(1, 2), soft=(3, 9), build=.1)

players("Splinters", "Cinematic", "Dark", "Action Col Legno", 132, "d", "minor", "i i VI V",
    part("[d3 a3]/.25> [d3 a3]/.25< [d3 a3]/.25 [d3 a3]/.25< [d3 a3]/.25> [d3 a3]/.25< [d3 a3]/.25 r/.25 [d3 a3]/.25> [d3 a3]/.25< [d3 a3]/.25 [d3 a3]/.25< [d3 a3]/.25> [d3 a3]/.25< [d3 a3]/.25 r/.25 |"
         "[d3 a3]/.25> [d3 a3]/.25< [d3 a3]/.25 [d3 a3]/.25< [d3 a3]/.25> [d3 a3]/.25< [d3 a3]/.25 r/.25 [d3 a3]/.25> [d3 a3]/.25< [d3 a3]/.25 [d3 a3]/.25< [d3 a3]/.25> [d3 a3]/.25< [d3 a3]/.25 r/.25 |"
         "[bb2 f3]/.25> [bb2 f3]/.25< [bb2 f3]/.25 [bb2 f3]/.25< [bb2 f3]/.25> [bb2 f3]/.25< [bb2 f3]/.25 r/.25 [bb2 f3]/.25> [bb2 f3]/.25< [bb2 f3]/.25 [bb2 f3]/.25< [bb2 f3]/.25> [bb2 f3]/.25< [bb2 f3]/.25 r/.25 | r/4", 1, .78),
    part("r/3.75 d3/.25> | r/3.75 d3/.25> | r/3.75 bb2/.25> | r/3.5 a2/.5>", 2, .88),
    lead("r/12 | a3/.25 a3/.25 c#4/.25 c#4/.25 e4/.25 e4/.25 a4/.25 a4/.25 c#5/.25 c#5/.25 e5/.25 e5/.25 a5/.5.> r/.5", 3, .74),
        struck=(1, 2, 3), life=1.5, build=.1, groove=(.05, -.08, .02, -.1, .03, -.1, .0, -.04))

# ---- Indie, folk and singer-songwriter
players("Kitchen Window", "Folk", "Melancholic", "Indie Close Violin", 76, "a", "minor", "i VI iv V i iv V i",
    lead("e5/2~ d5/.5~ c5/.5~ b4/1 | c5/3~ a4/1' | f5/1.5~ e5/.5~ d5/2 | e5/1~ d5/1~ b4/2' |"
         "a4/1~ c5/1~ e5/2 | f5/2~ d5/1~ a4/1 | b4/1.5~ c5/.5~ b4/1~ g#4/1 | a4/3 r/1", 1, .74),
        breath=.2, soft=(8, 6), life=1.5, lengths=.06)


players("Low Lamp", "Folk", "Melancholic", "Indie Solo Cello", 66, "c", "major", "I vi IV V I vi ii-V I",
    lead("e3/1.5~ f3/.5~ g3/2 | a3/1.5~ g3/.5~ e3/2 | f3/1~ a3/1~ c4/2~ | b3/2~ g3/2' | c4/1.5~ b3/.5~ g3/2 | a3/1~ g3/.5~ e3/.5~ c3/2 | d3/1~ f3/1~ e3/1~ d3/1~ | c3/4'", 1, .74),
        breath=.2, soft=(6, 5), life=1.3, double=True)

players("Barn at Dusk", "Folk", "Groovy", "Folk Uneven Quartet", 92, "d", "dorian", "i VII i IV i VII IV i",
    lead("d5/1~ e5/.5~ f5/.5 a5/1 f5/1 | e5/1~ d5/.5~ c5/.5 g4/2 | a4/.5~ c5/.5 d5/1 f5/1 d5/1 | b4/1.5~ c5/.5~ d5/2 |"
         "d5/1~ e5/.5~ f5/.5 a5/1 f5/1 | e5/1~ d5/.5~ c5/.5 g4/1 c5/1 | b4/.5~ d5/.5 g5/1~ e5/1 c5/1 | d5/3 r/1", 1, .76),
    part("r/1 [f4 a4]/1.< r/1 [f4 a4]/1.< | r/1 [e4 g4]/1.< r/1 [e4 g4]/1.< | r/1 [f4 a4]/1.< r/1 [f4 a4]/1.< | r/1 [d4 g4]/1.< r/1 [d4 g4]/1.< |"
         "r/1 [f4 a4]/1.< r/1 [f4 a4]/1.< | r/1 [e4 g4]/1.< r/1 [e4 g4]/1.< | r/1 [d4 g4]/1.< r/1 [e4 g4]/1.< | [f4 a4]/3 r/1", 11, .64),
    part("d3/2 a3/2 | c3/2 g3/2 | d3/2 a3/2 | g2/2 d3/2 | d3/2 a3/2 | c3/2 g3/2 | g2/2 c3/2 | d3/3 r/1", 12, .7),
        apart=.018, breath=.08, soft={1: (4, 4), 11: (0, 0), 12: (3, 5)}, life=1.3)

players("Soldier's Joy", "Folk", "Groovy", "Folk Fiddle Slides", 96, "d", "major", "I I I V I I I-V I",       # (traditional)
    lead("a4/.5> f#4/.5< d4/.5 f#4/.5< a4/.5> f#4/.5< d4/.5 f#4/.5< | a4/1> d5/1 d5/1 c#5/.5 b4/.5< | a4/.5> f#4/.5< d4/.5 f#4/.5< a4/.5> f#4/.5< d4/.5 f#4/.5< | g4/1 e4/1< e4/1 f#4/.5 g4/.5< |"
         "a4/.5> f#4/.5< d4/.5 f#4/.5< a4/.5> f#4/.5< d4/.5 f#4/.5< | a4/1> d5/1 d5/1 d5/.5 e5/.5< | f#5/.5> a5/.5< f#5/.5 d5/.5< e5/.5> g5/.5< e5/.5 c#5/.5< | d5/1> d5/1 d5/1 r/1", 1, .78),
        soft=(1, 5), life=1.4, slides=False, groove=(.05, -.08, .03, -.03, .04, -.09, .02, .01))

players("Garden Gate", "Folk", "Beautiful", "Indie Warm Pizzicato", 88, "c", "major", "I V/3 vi iii IV I IV V",
    part("c3/1 g3/.5 e4/.5 c4/1 g3/1 | b2/1 g3/.5 d4/.5 b3/1 g3/1 | a2/1 e3/.5 c4/.5 a3/1 e3/1 | e3/1 g3/.5 e4/.5 b3/1 g3/1 |"
         "f3/1 a3/.5 f4/.5 c4/1 a3/1 | c3/1 g3/.5 e4/.5 c4/1 g3/1 | f3/1 a3/.5 f4/.5 c4/1 a3/1 | g3/1 b3/.5 f4/.5 d4/1 b3/1", 1, .74),
    lead("r/16 | a4/4~ | g4/4' | c5/4~< | b4/4'", 2, .3),
        plucks=(1,), struck=(1,), breath=.06, soft=(15, 10), life=1.3, groove=(.09, -.1, .0, -.06, .04, -.12, -.03, -.08))

# ---- Ambient and modern classical
players("Frost on Glass", "Ambient", "Transcendent", "Ambient Harmonics", 60, "a", "minor", "i (open fifth)",
    lead("a5/2.5 c6/2.5 e6/3 | d6/2.5 g6/2.5 e6/3", 1, .6),
    part("[a2 e3]/8~ | [g2 d3]/8'", 2, .54), as_written=True)

players("Wait for It", "Ambient", "Transcendent", "Ambient Slow Swell", 60, "a", "minor", "VI i III VII",
    lead("c5/8 | c5/8 | b4/8 | d5/8", 1, .66), part("a4/8 | g4/8 | g4/8 | b4/8", 11, .6), part("c4/8 | e4/8 | e4/8 | g4/8", 12, .58), part("f2/8 | a2/8 | c3/8 | g2/8", 13, .66), as_written=True)

players("Felt and Wood", "Ambient", "Melancholic", "Felt Quiet Quartet", 60, "a", "minor", "i v VI III iv i V i",
    lead("c5/3~ b4/1~ | b4/2~ g4/2~ | a4/3~ g4/1~ | g4/4' | f4/2~ a4/2~ | e4/3~ a4/1~ | g#4/4~ | a4/4'", 1, .62),
    part("e4/4~ | e4/4~ | f4/4~ | e4/4' | d4/4~ | c4/4~ | b3/2~ d4/2~ | c4/4'", 11, .54),
    part("a3/4~ | b3/4~ | c4/4~ | c4/4' | a3/4~ | a3/4~ | e3/2~ b3/2~ | a3/4'", 12, .52),
    part("a2/4~ | e3/4~ | f2/4~ | c3/4' | d3/4~ | a2/4~ | e2/4~ | a2/4'", 13, .58),
        apart=.028, breath=.18, soft=(7, 5))

players("Northern Lights", "Ambient", "Transcendent", "Ambient Tremolo Shimmer", 120, "a", "minor", "i III VI i",
    twice(part("[a4 e5]/8 | [g4 e5]/8 | [a4 f5]/8 | [a4 e5]/8", 1, .52)),
    twice(lead("c5/8 | c5/4 b4/4 | c5/8 | b4/4 c5/4", 11, .56)),
    twice(part("r/8 | r/4 g6/4 | r/8 | r/4 e6/4", 2, .5)),
        apart=.03, soft=(8, 5), auto=[("Pan", "Wave", "Whole phrase", .5)])

players("Still Water", "Ambient", "Beautiful", "Modern Classical Sul Tasto", 66, "d", "major", "I IV vi V I IV ii I",
    lead("f#4/2~ e4/2~ | d4/4~ | f#4/2~ a4/2~ | e4/4' | f#4/2~ e4/2~ | d4/2~ b4/2~ | a4/2~ g4/2~ | f#4/4'", 1, .62),
    part("d4/4~ | b3/4~ | d4/4~ | c#4/4' | d4/4~ | g4/4~ | e4/4~ | d4/4'", 11, .54),
    part("a3/4~ | g3/4~ | b3/4~ | a3/4' | a3/4~ | b3/4~ | b3/4~ | a3/4'", 12, .52),
    part("d3/4~ | g2/4~ | b2/4~ | a2/4' | d3/4~ | g2/4~ | e3/4~ | d3/4'", 13, .58),
        apart=.032, breath=.22, soft=(8, 5), life=1.4, double=True)

# ---- Ensembles by size
players("Studio Gavotte", "Classical", "Beautiful", "All-Round Solo Violin", 116, "g", "major", "I IV V I IV-I ii-I V I",
    lead("g4/.5. b4/.5. d5/1~ g5/1 f#5/.5~ e5/.5 | e5/.25~ f#5/.25 e5/.25 d5/.25 c5/1. c5/1~ a4/1 | f#4/.5. a4/.5. c5/1~ e5/1 d5/.5~ c5/.5 | c5/.25~ d5/.25 c5/.25 a4/.25 b4/1. d5/1' r/1 |"
         "e5/.5. g5/.5. e5/.5~ c5/.5 d5/.5. g5/.5. d5/.5~ b4/.5 | c5/.25~ d5/.25 e5/.25 c5/.25 a4/1 b4/.25~ c5/.25 d5/.25 b4/.25 g4/1 | a4/.5~ b4/.5 c5/.5~ e5/.5 d5/.25~ e5/.25~ d5/.25~ c5/.25 a4/.5~ f#4/.5 | g4/3 r/1", 1, .78),
        breath=.06, soft=(3, 5), life=1.6, lengths=.1, groove=(.08, -.14, .0, -.12, .05, -.12, .02, -.04), ramps=((1, 4, 5, .56, .8), (1, 12, 13, .54, .76), (1, 20, 21, .6, .86), (1, 22, 23, .82, .56)))

players("Canon in Turn", "Classical", "Beautiful", "All-Round Quartet", 120, "d", "major", "I V vi iii IV I IV V",       # (Pachelbel, about 1680)
    twice(part("d3/1 a2/1 b2/1 f#2/1 | g2/1 d2/1 g2/1 a2/1 |", 13, .7)),
    twice(lead("f#5/1 e5/1 d5/1 c#5/1 | b4/1 a4/1 b4/1 c#5/1 | d5/1 c#5/1 b4/1 a4/1 | g4/1 f#4/1 g4/1 e4/1 |"
         "d4/.5~ f#4/.5 a4/.5~ g4/.5 f#4/.5~ d4/.5 f#4/.5~ e4/.5 | d4/.5~ b3/.5 d4/.5~ a4/.5 g4/.5~ b4/.5 a4/.5~ g4/.5 | f#4/.5~ d4/.5 e4/.5~ c#5/.5 d5/.5~ f#5/.5 a5/.5~ a4/.5 | b4/.5~ g4/.5 a4/.5~ f#4/.5 d4/.5~ d5/.5 c#5/1", 1, .76)),
    twice(part("r/8 | d4/1 a4/1 f#4/1 f#4/1 | d4/1 d4/1 d4/1 e4/1 | f#4/1 e4/1 d5/1 c#5/1 | b4/1 a4/1 b4/1 c#5/1 | a4/1 a4/1 f#4/1 c#5/1 | d5/1 d5/1 b4/1 a4/1", 11, .66)),
        apart=.02, breath=.16, soft={0: (5, 3), 13: (4, 5)})

players("Evening Hymn", "Classical", "Beautiful", "All-Round Chamber Strings", 72, "f", "major", "I V/3 vi I/5 IV I/3 ii-V I",
    lead("a4/1.5~ bb4/.5~ c5/2~ | g4/1.5~ a4/.5~ c5/1~ bb4/1 | a4/1~ d5/1~ c5/1~ a4/1~ | c5/3~ a4/1' | d5/1.5~ c5/.5~ bb4/1~ d5/1~ | c5/1.5~ bb4/.5~ a4/1~ f4/1 | g4/1~ bb4/1~ a4/1~ g4/1~ | f4/4'", 1, .74),
    part("f4/2~ f4/2 | e4/2~ g4/2~ | f4/4~ | f4/4' | f4/4~ | f4/4~ | d4/2~ e4/2~ | c4/4'", 11, .6),
    part("c4/4~ | c4/4 | d4/4~ | c4/4' | bb3/4~ | c4/4~ | bb3/2~ c4/2~ | a3/4'", 12, .58),
    part("f3/4 | e3/4~ | d3/4~ | c3/4' | bb2/4~ | a2/4~ | g2/2~ c3/2~ | f2/4'", 13, .66),
        apart=.024, breath=.2, soft=(6, 4))

players("Section Warm-Up", "Classical", "Groovy", "All-Round Full Section", 104, "a", "minor", "i VI III VII i VI VII i",
    part("[a3 c4 e4]/.5.> [a3 c4 e4]/.5. [a3 c4 e4]/.5. [a3 c4 e4]/.5. [a3 c4 e4]/.5.> [a3 c4 e4]/.5. [a3 c4 e4]/.5. [a3 c4 e4]/.5. | [a3 c4 f4]/4' |"
         "[g3 c4 e4]/.5.> [g3 c4 e4]/.5. [g3 c4 e4]/.5. [g3 c4 e4]/.5. [g3 c4 e4]/.5.> [g3 c4 e4]/.5. [g3 c4 e4]/.5. [g3 c4 e4]/.5. | [g3 b3 d4]/4' |"
         "[a3 c4 e4]/4 | [a3 c4 f4]/4 | [g3 b3 d4]/.5. [g3 b3 d4]/.5. [g3 b3 d4]/.5. [g3 b3 d4]/.5. [g3 b3 d4]/2 | [a3 c4 e4]/3 r/1", 11, .7),
    part("a2/4 | f2/4 | c3/4 | g2/4 | a2/4 | f2/4 | g2/4 | a2/3 r/1", 12, .74),
    lead("r/4 | r/2 c5/1~ d5/1~ | e5/4' | r/2 d5/1~ e5/1~ | c5/1~ d5/1~ e5/1.5~ g5/.5~ | f5/1~ e5/1~ c5/2~ | d5/2~ b4/2~ | a4/3 r/1", 1, .8),
        build=.12, soft=(5, 4), breath=.06, groove=(.04, -.07, .02, -.09, .03, -.06, .02, .04))

# ==============================================================================================
# The choirs whose words go by note colour: one for each
# ==============================================================================================
# The first note of a word carries the consonants and the note sings all of it, so a word has a beat or more. Everybody
# sings together where the words matter; where one part has the words, the others hold a vowel under it.

# ---- Trance
singers("Procession of Lights", "Trance", "Transcendent", "Feast in Colour", 132, "a", "minor", "i VI III VII i VI VII i",
    choir("4@1 c5 a4 e4 a2; 4@2 c5 a4 f4 f2; 4@3 g4 e4 c4 c3; 4@4' b4 g4 d4 g2; 4@5 e5 a4 e4 a2; 4@6 f5 a4 c4 f2; 4@7 d5 b4 g4 g2; 4@8' c5 a4 e4 a2", .8),
        build=.12, soft=(3, 4), auto=[("Cutoff", "Fall", "Whole phrase", -.7)])
singers("Horns in the Valley", "Trance", "Dark", "Hunt in Colour", 136, "a", "minor", "i i VII VII VI VI V V",
    lead("a3/1:1 r/1 a3/2:2 | c4/3:3 r/1 | b3/1:1 r/1 b3/2:2 | d4/3:4 r/1 | c4/1:1 r/1 c4/2:2 | f4/3:3 r/1 | e4/2:5 e4/2:6 | e4/4:8'", 1, .84, sung=True),
    sing("a2/1:1 r/1 a2/2:2 | a2/3:3 r/1 | g2/1:1 r/1 g2/2:2 | g2/3:4 r/1 | f2/1:1 r/1 f2/2:2 | f2/3:3 r/1 | e2/2:5 e2/2:6 | e2/4:8'", 1, .84),
    sing("e4/8:13 | d4/8 | c4/8 | b3/4 g#3/4'", 13, .58),
    sing("a4/8:16 | b4/8 | a4/8 | g#4/4 b4/4'", 16, .54),
        build=.18, soft={0: (1, 5), 13: (9, 4), 16: (9, 4)}, auto=[("Cutoff", "Fall", "Whole phrase", -.8)])

singers("Five Open Doors", "Trance", "Transcendent", "Vowels in Colour", 130, "a", "minor", "VI VII i III VI VII i i",
    choir("4@5 a4 f4 c4 f2; 4@4 b4 g4 d4 g2; 4@1 c5 a4 e4 a2; 4@2 g4 e4 c4 c3; 4@4 a4 f4 c4 f2; 4@1 b4 g4 d4 g2; 4@1 e5 c5 e4 a2; 4@5' c5 a4 e4 a2", .74),
        build=.1, soft=(4, 4))
singers("Assembly Line", "Trance", "Groovy", "Machine in Colour", 128, "a", "minor", "i i VI VII",
    lead("a4/1:1 r/.5 a4/.5:2 c5/1:3 r/1 | a4/1:1 r/.5 a4/.5:2 e5/1:3 r/1 | a4/1:1 r/.5 a4/.5:2 c5/1:3 r/1 | b4/1:4 d5/1:5 b4/1:6 r/1", 1, .8, sung=True),
    sing("a3/1:1 r/.5 a3/.5:2 a3/1:3 r/1 | a3/1:1 r/.5 a3/.5:2 a3/1:3 r/1 | f3/1:1 r/.5 f3/.5:2 f3/1:3 r/1 | g3/1:4 g3/1:5 g3/1:6 r/1", 1, .78),
    sing("a2/1:1 a2/.5:2 a2/.5:2 a2/1:3 r/.5 a2/.5:2 | a2/1:1 a2/.5:2 a2/.5:2 a2/1:3 r/.5 g2/.5:2 | f2/1:1 f2/.5:2 f2/.5:2 f2/1:3 r/.5 f2/.5:2 | g2/1:4 g2/1:5 g2/1:6 r/1", 1, .84),
        apart=0, life=.4, soft=(0, 0))

# ---- House
singers("Doorman's Call", "House", "Groovy", "Club in Colour", 124, "a", "minor", "i7 i7 iv7 v7",
    choir("1@1' g4 e4 c4 a2; 1@1 - - - -; 1@2' g4 e4 c4 a2; 1@3' a4 e4 c4 a2; 1@1' g4 e4 c4 a2; 1@1 - - - -; 2@5' e4 c4 g3 a2;"
          "1@1' a4 f4 c4 d3; 1@1 - - - -; 1@2' a4 f4 c4 d3; 1@3' c5 f4 c4 d3; 2@4' b4 g4 d4 e3; 2@6' g4 e4 b3 e3", .8),
        soft=(1, 4), life=1.3, groove=(.05, .0, .0, .0, .02, .0, .04, .0))
singers("One Microphone", "House", "Beautiful", "Sisters in Colour", 120, "a", "minor", "VI VII i i",
    lead("c5/2:1 a4/2:10 | b4/2:3 d5/2:4 | e5/3:5' c5/1:14 | a4/4:8'", 1, .86, sung=True),
    sing("a4/2:1 f4/2:10 | g4/2:3 b4/2:4 | c5/3:5' a4/1:14 | e4/4:8'", 1, .8),
    sing("f4/2:1 c4/2:10 | d4/2:3 g4/2:4 | a4/3:5' e4/1:14 | c4/4:8'", 1, .8),
        soft=(3, 4))
singers("Second Row Shouts", "Gospel", "Groovy", "Soul in Colour", 112, "c", "major", "I IV I V I IV V I",
    lead("r/4 | c5/2:15 a4/2:15' | r/4 | d5/2:15 b4/2:15' | r/4 | f5/2:13 c5/2:13' | r/4 | e5/4:8'", 15, .8, sung=True),
    sing("[g3 c4 e4]/2:1 [g3 c4 e4]/2:2' | [a3 c4 f4]/4:13' | [g3 c4 e4]/2:3 [g3 c4 e4]/2:4' | [g3 b3 d4]/4:13' | [g3 c4 e4]/2:5 [g3 c4 e4]/2:6' | [a3 c4 f4]/4:13' | [g3 b3 f4]/4:7' | [g3 c4 e4]/4:8'", 1, .74),
    sing("c3/2:1 c3/2:2' | f3/4:13' | c3/2:3 c3/2:4' | g3/4:13' | c3/2:5 c3/2:6' | f3/4:13' | g3/4:7' | c3/4:8'", 1, .76),
        build=.1, soft=(2, 4), life=1.2)
singers("Hammer and Spark", "House", "Dark", "Forge in Colour", 114, "a", "minor", "i i bII i",
    sing("a2/1:1' r/1 a2/1:2' r/1 | a2/1:1' r/1 a2/2:3' | bb2/1:1' r/1 bb2/1:2' r/1 | a2/1:4' a2/1:4' a2/2:7'", 1, .8),
    lead("e3/1:1' r/1 e3/1:2' r/1 | e3/1:1' r/1 g3/2:3' | f3/1:1' r/1 f3/1:2' r/1 | e3/1:4' g3/1:4' a3/2:7'", 1, .8, sung=True),
    sing("r/2 e4/2:16' | r/2 e4/2:16' | r/2 f4/2:16' | r/2 e4/2:16'", 16, .6),
        soft=(0, 4), life=1.2)
singers("Copper Tongue", "House", "Groovy", "Elven Machine in Colour", 124, "a", "dorian", "i IV",
    lead("a4/1:1 a4/.5:8 r/.5 c5/1:2 r/1 | b4/1:3 a4/.5:8 r/.5 f#4/1:4 r/1 | a4/1:1 a4/.5:8 r/.5 c5/1:2 r/1 | d5/1:5 c5/1:6 a4/1:12 r/1", 1, .8, sung=True),
    sing("[c4 e4]/4:15' | [c4 f#4]/4:13' | [c4 e4]/4:15' | [c4 f#4]/4:13'", 15, .62),
    sing("a3/4:15' | d3/4:13' | a3/4:15' | d3/4:13'", 15, .68), as_written=True)

# ---- Ambient
singers("Candles Out", "Ambient", "Melancholic", "Requiem in Colour", 132, "a", "minor", "i iv V i VI iv V i",
    twice(choir("4@1 e4 c4 a3 a2; 4@2 f4 d4 a3 d3; 4@3 e4 d4 b3 e3; 4@4' e4 c4 a3 a2; 4@5 a4 c4 a3 f2; 4@6 f4 d4 a3 d3; 4@7 g#4 e4 b3 e3; 4@8' a4 e4 c4 a2", .62)),
        breath=.2, soft=(4, 4))
singers("Star of the Morning", "Ambient", "Transcendent", "Convent in Colour", 63, "d", "dorian", "i (one line, then two)",
    lead("d5/2:1 f5/2:2 | e5/1:14 d5/1:14 c5/2:3' | d5/2:4 a4/2:5 | b4/4:6' | d5/2:1 f5/2:2 | g5/1:14 f5/1:14 e5/2:3' | f5/2:7 e5/2:7 | d5/4:8'", 1, .66, sung=True),
    sing("r/16 | d4/4:16 | c4/4 | d4/2 c4/2 | d4/4:8'", 16, .56), as_written=True)
singers("Mist Lifting", "Ambient", "Beautiful", "Dawn in Colour", 60, "c", "major", "I vi IV I IV I V I",
    choir("4@1 g4 e4 c4 c3; 4@2 a4 e4 c4 a2; 4@3 a4 f4 c4 f2; 4@4' g4 e4 c4 c3; 4@5 a4 f4 c4 f3; 4@6 c5 g4 e4 c3; 4@7 b4 g4 d4 g2; 4@8' c5 g4 e4 c3", .62),
        breath=.16, build=.12, soft=(5, 5), life=1.3, double=True)

singers("First Snow", "Ambient", "Melancholic", "Snow in Colour", 60, "a", "minor", "i VII VI VII",
    lead("a4/3:1 c5/1:14 | b4/4:2' | a4/3:3 e4/1:14 | g4/4:4'", 1, .62, sung=True),
    sing("e4/8:16 | c4/4 d4/4'", 16, .5), sing("c4/4:16 | b3/4 | a3/4 | b3/4'", 16, .5),
        breath=.16, build=.1, soft={0: (4, 6), 16: (7, 4)}, life=1.3, double=True)
singers("High Windows", "Ambient", "Transcendent", "High Vowels in Colour", 60, "d", "major", "I vi IV V",
    lead("a4/4:5 | b4/4:4 | d5/4:1 | c#5/4:2'", 5, .62, sung=True), sing("f#4/4:5 | f#4/4:4 | g4/4:1 | e4/4:2'", 5, .56), sing("d4/4:5 | d4/4:4 | b3/4:1 | a3/4:2'", 5, .56),
        breath=.14, build=.2, soft=(8, 6), life=1.8, double=True)

# ---- Cinematic
singers("Sanctus at the Gate", "Cinematic", "Transcendent", "Mass in Colour", 76, "d", "minor", "i VI III VII iv i V I",
    choir("4@1 d5 a4 f4 d3; 4@2 d5 bb4 f4 bb2; 4@12 c5 a4 f4 f3; 4@7' c5 g4 e4 c3; 4@13 bb4 g4 d4 g2; 4@6 a4 f4 d4 d3; 4@12 a4 e4 c#4 a2; 4@8' a4 f#4 d4 d3", .8),
        breath=.12, build=.2, soft=(3, 6), life=1.8)
singers("Four Soloists", "Cinematic", "Beautiful", "Quartet in Colour", 72, "g", "major", "I IV I V vi IV V I",
    choir("2@1 b4 g4 d4 g2; 2@1' d5 g4 d4 b2; 4@2' e5 g4 c4 c3; 2@3 d5 g4 b3 g2; 2@4 b4 g4 d4 g2; 4@6' a4 f#4 d4 d3; 4@5 g4 e4 b3 e3; 4@6' g4 e4 c4 c3; 4@7 a4 f#4 c4 d3; 4@8' g4 d4 b3 g2", .7),
        breath=.12, build=.14, soft=(3, 6), life=1.7, seats=(-60, -20, 25, 60))
singers("Compline", "Cinematic", "Melancholic", "Monks in Colour", 66, "d", "dorian", "(one line in octaves)",
    lead("d4/2:1 f4/2:2 | e4/1:14 d4/1:14 c4/2:3' | d4/2:4 a3/2:5 | c4/2:6 d4/2:6' | f4/2:1 g4/2:2 | a4/2:7 g4/2:7' | f4/2:4 e4/2:5 | d4/4:8'", 1, .7, sung=True),
    sing("d3/2:1 f3/2:2 | e3/1:14 d3/1:14 c3/2:3' | d3/2:4 a2/2:5 | c3/2:6 d3/2:6' | d3/2:1 d3/2:2 | d3/2:7 d3/2:7' | d3/2:4 a2/2:5 | d3/4:8'", 1, .7),
    sing("d2/8:16 | d2/4 | c2/2 d2/2' | d2/8 | a2/4 | d2/4'", 16, .62),
        breath=.18, build=.14, soft={0: (3, 6), 16: (8, 5)}, life=1.8, double=True)
singers("Black Sails", "Cinematic", "Dark", "Storm in Colour", 104, "a", "minor", "i i VI VI iv iv V i",
    sing("a2/1.5:1' a2/1.5:2' a2/1:3' | a2/4:4' | f2/1.5:1' f2/1.5:2' f2/1:3' | f2/4:4' | d3/1.5:5' d3/1.5:6' d3/1:7' | d3/4:4' | e2/2:1 e2/2:5 | a2/4:8'", 1, .86),
    sing("e3/1.5:1' e3/1.5:2' e3/1:3' | e3/4:4' | a3/1.5:1' a3/1.5:2' a3/1:3' | a3/4:4' | a3/1.5:5' a3/1.5:6' a3/1:7' | a3/4:4' | g#3/2:1 g#3/2:5 | a3/4:8'", 1, .84),
    sing("e4/8:13 | f4/8:16 | f4/8:13 | e4/4:16 e4/4:16'", 13, .6),
    lead("c5/8:16 | c5/8:13 | d5/8:16 | b4/4:13 a4/4:13'", 16, .58, sung=True),
        build=.2, soft={0: (1, 6), 13: (9, 4), 16: (9, 4)}, life=1.8, groove=(.06, -.04, .02, -.06, .04, -.04, .02, -.02))

singers("Under the Mountain", "Cinematic", "Dark", "Deep Vowels in Colour", 70, "a", "minor", "i VI iv V",
    lead("a3/4:5 | c4/4:4 | a3/4:1 | b3/4:4'", 5, .7, sung=True), sing("e3/4:5 | a3/4:4 | f3/4:1 | g#3/4:4'", 5, .66), sing("a2/4:5 | f2/4:4 | d3/4:1 | e2/4:4'", 5, .72))

# ---- Pop
singers("Behind the Singer", "Pop", "Beautiful", "Backing in Colour", 100, "c", "major", "I V vi IV x2",
    lead("e4/4:16 | d4/4 | c4/4 | c4/4' | r/2 g4/2:1 | r/2 g4/2:2 | r/2 a4/2:3 | a4/2:5 g4/2:8'", 16, .68, sung=True),
    sing("c4/4:16 | b3/4 | a3/4 | a3/4' | c4/4 | b3/4 | c4/4 | c4/2:5 c4/2:8'", 16, .6),
    sing("g3/4:16 | g3/4 | e3/4 | f3/4' | g3/4 | g3/4 | e3/4 | f3/2:5 e3/2:8'", 16, .6),
        breath=.06, build=.16, soft={0: (5, 6), 16: (8, 5)}, life=1.6)
singers("Ninety Thousand", "Pop", "Transcendent", "Stadium in Colour", 128, "c", "major", "vi IV I V",
    choir("1@1' e5 c5 a4 a2; 1@1 - - - -; 2@2' e5 c5 a4 a2; 4@15' c5 a4 f4 f2; 1@3' e5 c5 g4 c3; 1@1 - - - -; 2@4' g5 e5 g4 c3; 4@13' d5 b4 g4 g2", .84))
singers("Travelers' Round", "Folk", "Beautiful", "Elven Quartet in Colour", 84, "d", "dorian", "i VII i IV i VII IV i",
    choir("1@1 d5 a4 f4 d3; 1@1 f5 a4 f4 d3; 1@2 e5 a4 f4 d3; 1@2' d5 a4 f4 d3; 2@3 c5 g4 e4 c3; 2@3' e5 g4 e4 c3; 1@4 f5 a4 d4 d3; 1@4 e5 a4 d4 d3; 1@5 d5 a4 d4 d3; 1@5' a4 f4 d4 d3; 2@6 b4 g4 d4 g2; 2@6' b4 g4 d4 g2;"
          "1@1 d5 a4 f4 d3; 1@1 f5 a4 f4 d3; 1@2 g5 a4 f4 d3; 1@2' f5 a4 f4 d3; 2@3 e5 g4 e4 c3; 2@3' c5 g4 e4 c3; 2@7 b4 g4 d4 g2; 2@7' c5 g4 e4 g2; 2@8 d5 a4 f4 d3; 2@8' d5 a4 f4 d3", .7),
        breath=.08, build=.08, soft=(2, 5), life=1.4, seats=(-60, -20, 25, 60))
singers("Skipping Stones", "Folk", "Groovy", "Elven Children in Colour", 108, "g", "major", "I IV I V I IV V I",
    lead("d5/1:1 b4/1:2 g4/1:3 b4/1:4 | c5/2:5 e5/2:5' | d5/1:1 b4/1:2 g4/1:3 b4/1:4 | a4/4:6' | d5/1:1 b4/1:2 d5/1:3 g5/1:4 | e5/2:7 c5/2:7' | b4/1:1 d5/1:2 a4/2:9 | g4/4:8'", 1, .74, sung=True),
    sing("r/4 | g4/4:13' | r/4 | f#4/4:13' | r/4 | g4/4:13' | r/2 f#4/2:9 | d4/4:8'", 13, .62))
singers("Room of One", "Pop", "Melancholic", "Solo Vowels in Colour", 76, "a", "minor", "i VI III VII x2",
    lead("a4/2:1 c5/2:1 | a4/4:4' | g4/2:2 e4/2:2 | g4/4:5' | c5/2:1 e5/2:1 | c5/3:4 a4/1:4' | g4/2:2 c5/2:2 | b4/4:5'", 1, .72, sung=True),
    sing("e4/4:5 | c4/4 | c4/4 | d4/4' | e4/4 | f4/4 | e4/4 | d4/4'", 5, .54), sing("a3/4:5 | f3/4 | c3/4 | g3/4' | a3/4 | f3/4 | c3/4 | g3/4'", 5, .58),
        breath=.12, build=.16, soft={1: (7, 8), 2: (6, 7), 4: (8, 8), 5: (9, 6)}, life=2.0, auto=[("Cutoff", "Swell", "4 bars", .4), ("Cutoff", "Fall", "Whole phrase", -.5)])
