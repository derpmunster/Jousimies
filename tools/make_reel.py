#!/usr/bin/env python3
"""The demo reel: one piece of music in E minor, 108 BPM, for one cello at first and for everybody at the end. Every sound is Jousimies
itself, and only presets that the owner has approved are in it; nothing is added but level. The parts are written and played as
the phrases of tools/bowshots_parts.py are, whose header explains the notation.

    g++ -std=c++20 -O2 tools/render_reel.cpp -o /tmp/render_reel -lpthread
    python3 tools/make_reel.py /tmp/render_reel OUTFOLDER [FROM TO]

FROM and TO, counted from 0, make only those parts, to try something out.
Writes OUTFOLDER/Jousimies-demo-reel.wav, .mp3 (needs ffmpeg), -timings.txt (what plays when) and .txt (the script, which
tools/make_reel_video.py films).
"""
import os, re, subprocess, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from bowshots_parts import part, lead, sing, played

ROOT, TOOL, OUT = HERE.parent, sys.argv[1], Path(sys.argv[2])
OUT.mkdir(parents=True, exist_ok=True)
BPM, TICKS = 108, 12
BEAT, BAR = 60 / BPM, 240 / BPM
RING, LAST_RING = 4.5, 7.0

class Layer:
    """One preset and what it plays. level: dB beside the others. moves: a knob or the wheel (id, from bar, to bar, value there, value here).
    held: keys that are simply held (key, beats). role: Players or Singers. how: see `played`."""
    def __init__(self, name, *rows, level=0, moves=(), sets=(), held=(), role="Players", **how): self.name, self.rows, self.level, self.moves, self.sets, self.held, self.role, self.how = name, rows, level, moves, sets, held, role, how
    def lines(self, bars):
        out = [f"level {self.level:g}"] + [f"set {k} {v:g}" for k, v in self.sets]
        out += [f"{'wheel' if k == 'wheel' else 'ramp ' + k} {a * BAR:g} {b * BAR:g} {v:g} {w:g}" + ("" if k == "wheel" else " 0") for k, a, b, v, w in self.moves]
        out += [f"note 0 {beats * BEAT:.4f} {key} .8" for key, beats in self.held]
        for t, length, key, v, colour, (at, tail, arm, pan) in sorted(played("reel " + self.name, self.role, BPM, bars, [rows for rows, _ in self.rows], **self.how)) if self.rows else ():
            a, b = max(0, t / TICKS + at / 200), (t + length) / TICKS + tail / 200
            out.append(f"note {a * BEAT:.4f} {max(.05, b - a) * BEAT:.4f} {key} {v:.3f} {(colour & 31) - 1} {arm} {0 if pan == 127 else pan}")
        return out

# ---- The parts of the reel ---------------------------------------------------------------------------------------------------
def bars(*some): return " | ".join(some)
def drive(low, fifth, high): return f"{low}/.5> {low}/.25< {low}/.25< {high}/.5 {low}/.5< {fifth}/.5> {low}/.5< {high}/.5 {fifth}/.5"                 # a bar of the ostinato
def pluck(a, b, c, d): return " ".join(f"{k}/.25" + (">" if i % 4 == 0 else "") for i, k in enumerate((a, b, c, d, b, c, d, c, a, b, c, d, c, d, c, b)))
def octaves(low, high): return " ".join(f"{low}/.5 {high}/.5" for _ in range(4))
def stabs(chord): return f"r/.5 [{chord}]/.5> r/1 [{chord}]/.5 r/.5 [{chord}]/.5> r/.5"

cello = Layer("Indie Solo Cello", lead("e3/1.5~ f#3/.5~ g3/1~ b3/1 | a3/2~ g3/.5~ f#3/.5~ e3/1' | c4/1.5~ b3/.5~ a3/1~ g3/1 | f#3/3~ b2/1'", 1, .72), level=-1, build=.1, soft=(8, 6), life=1.3)
quartet = Layer("Felt Quiet Quartet", lead("e4/1.5~ f#4/.5~ g4/1~ b4/1 | a4/2~ g4/.5~ f#4/.5~ e4/1' | c5/1.5~ b4/.5~ a4/1~ g4/1 | f#4/3~ a4/1'", 1, .72), part("b3/4~ | c4/4' | e4/4~ | d#4/4'", 11, .6),
    part("g3/4~ | a3/4' | g3/4~ | a3/4'", 12, .58), part("e2/4~ | a2/4' | c3/4~ | b2/4'", 13, .64), level=-1, apart=.02, soft=(7, 5), build=.12)
dona = (Layer("Dona Solo", lead("b4/2 d5/2 | e5/3~ d5/1' | c5/2 a4/2 | b4/4'", 1, .74, sung=True), role="Singers", soft=(3, 6), life=1.4),
    Layer("Film Sul Tasto Bed", part("[b3 d4 g4]/4~ | [c4 e4 g4]/4~ | [c4 d4 f#4]/4~ | [b3 d4 g4]/4'", 1, .6), part("g2/4~ | c3/4~ | d3/4~ | g2/4'", 13, .62), level=-7, apart=.02, soft=(5, 4)))
words = Layer("Quartet in Colour", lead("b4/2:1 d5/2:2' | e5/4:3' | d5/2:4 c5/2:6 | b4/4:8'", 1, .78, sung=True), sing("g4/2:1 g4/2:2' | g4/4:3' | f#4/2:5 f#4/2:7 | g4/4:8'", 1, .72),
    sing("d4/2:1 d4/2:2' | c4/4:3' | a3/2:6 d4/2:4 | d4/4:8'", 1, .72), sing("g2/2:1 b2/2:2' | c3/4:3' | d3/2:7 d2/2:5 | g2/4:8'", 1, .76), role="Singers", soft=(3, 6), life=1.6, seats=(-60, -20, 25, 60))
WAY = (("e2", "b2", "e3"), ("c2", "g2", "c3"), ("g2", "d3", "g3"), ("d2", "a2", "d3"))
film = (Layer("Film Legato Violins", lead("b4/1.5~ e5/.5~ g5/2~ | e5/3~ d5/1' | b4/1.5~ d5/.5~ g5/2~ | f#5/2~ a5/2'", 1, .76), build=.14, soft=(7, 4)),
    Layer("Film Ostinato Low", part(bars(*(drive(*w) for w in WAY)), 1, .82), level=-3, struck=(1,), build=.12))
chase = Layer("Intelligent Strings", sets=[("bowOn", 1), ("bowPhrase", 1201)], held=[(40, 15.8)])
fiddle = (Layer("Folk Fiddle Slides", lead("d5/.5 g5/.5~ b5/.5~ a5/.5 g5/.5 e5/.5 d5/1 | e5/.5 g5/.5~ a5/.5~ g5/.5 e5/.5 d5/.5 c5/1 | b4/.5 e5/.5~ g5/.5~ e5/.5 f#5/.5 g5/.5 e5/1 | d5/.5 f#5/.5 a5/.5~ g5/.5 f#5/.5 e5/.5 d5/1'", 1, .78), soft=(3, 3), life=1.4),
    Layer("Indie Warm Pizzicato", part(bars("g2/1 [b3 d4]/1< d3/1 [b3 d4]/1<", "c3/1 [e3 g3 c4]/1< g2/1 [e3 g3 c4]/1<", "e2/1 [g3 b3 e4]/1< b2/1 [g3 b3 e4]/1<", "d3/1 [f#3 a3 d4]/1< a2/1 d3/1<"), 1, .74), level=0, struck=(1,), plucks=(1,)))
disco = (Layer("Disco Stabs", part(bars(stabs("e4 g4 b4 d5"), stabs("e4 g4 a4 c#5"), stabs("e4 g4 b4 c5"), "r/.5 [d#4 a4 b4]/.5> r/1 [d#4 f#4 a4 b4]/1.75:2 r/.25"), 1, .84), level=-1, struck=(1,), soft={2: (3, 0)}),
    Layer("Disco Lush Section", lead("b5/3~ a5/1~ | c#6/2~ b5/1~ a5/1 | g5/1~ b5/1~ e6/2~ | d#6/3' r/1", 1, .76), level=-3, soft=(6, 4)),
    Layer("Classic Dirty Bass", part(bars(octaves("e1", "e2"), octaves("a1", "a2"), octaves("c2", "c3"), octaves("b1", "b2")), 1, .8), level=-4, struck=(1,)))
sparks = Layer("Glass Pad", part("[c3 g3 e4 g4 b4]/8 | [d3 a3 d4 f#4 a4]/8'", 1, .72), moves=[("xyX", .3, 3.2, .1, 1)])
trance = (Layer("Trance Pluck Arp", part(bars(*(pluck(*c.split()) for c in ("e4 g4 b4 e5", "e4 g4 c5 e5", "d4 g4 b4 d5", "d4 f#4 a4 d5"))), 1, .74), struck=(1,), plucks=(1,), build=.1),
    Layer("Breakdown Pad Strings", part("[g3 b3 e4]/4~ | [g3 c4 e4]/4~ | [g3 b3 d4]/4~ | [f#3 a3 d4]/4'", 1, .7), part("e2/4~ | c3/4~ | g2/4~ | d3/4'", 13, .7), level=-2, moves=[("wheel", 0, 3.6, 0, 1)], soft=(3, 3)))
hits = Layer("Trailer Marcato Hits", part("[e2 b2 e3 g3 b3 e4]/3.75> r/.25 | [c2 g2 c3 e3 g3 c4]/2> [b1 b2 d#3 f#3 b3 d#4]/1.75> r/.25", 1, .9), level=1, soft=(0, 3))

# The end: eight bars and a last chord. The cello has the theme again over the plucks and the ostinato, then the whole section takes it, with the choir.
THEME = "e5/1.5~ f#5/.5~ g5/1~ b5/1 | a5/2~ g5/.5~ f#5/.5~ e5/1' | c6/1.5~ b5/.5~ a5/1~ g5/1 | f#5/2~ b5/2'"
ENDS = (("e2", "b2", "e3"), ("a2", "e3", "a3"), ("c2", "g2", "c3"), ("b2", "f#3", "b3"))
finale = (
    Layer("Indie Solo Cello", lead("e3/1.5~ f#3/.5~ g3/1~ b3/1 | a3/2~ g3/.5~ f#3/.5~ e3/1' | c4/1.5~ b3/.5~ a3/1~ g3/1 | f#3/3~ b2/1' | b3/3~ g3/1 | c4/2~ a3/2' | e4/3~ c4/1 | d#4/2~ f#4/2 | e4/4~ | e4/4'", 1, .8), level=-3, soft=(6, 5)),
    Layer("All-Round Full Section", lead("r/16 | " + THEME + " | g#5/4~ | g#5/4'", 1, .86), part("r/16 | " + THEME.replace("5/", "4/").replace("c6/", "c5/") + " | b4/4~ | b4/4'", 11, .78),
        part("r/16 | [g3 b3]/4 | [a3 c4]/4 | [g3 c4]/4 | [f#3 d#4]/4 | [b3 e4]/4~ | [b3 e4]/4'", 12, .72), part("r/16 | e2/4 | a2/4 | c3/4 | b2/4 | e2/4~ | e2/4'", 13, .8), level=1, build=.12, soft=(5, 3)),
    Layer("Cathedral of Voices", *(sing("r/16 | " + v, 1, .8) for v in ("g4/4 | a4/4 | g4/4 | f#4/4 | g#4/4~ | g#4/4'", "e4/4 | e4/4 | e4/4 | d#4/4 | e4/4~ | e4/4'", "b3/4 | c4/4 | c4/4 | b3/4 | b3/4~ | b3/4'", "e3/4 | a2/4 | c3/4 | b2/4 | e2/4~ | e2/4'")), role="Singers", level=-3, soft=(4, 5)),
    Layer("Trance Pluck Arp", part(bars(*(pluck(*c.split()) for c in ("e4 g4 b4 e5", "e4 a4 c5 e5", "e4 g4 c5 e5", "d#4 f#4 b4 d#5") * 2)) + " | e5/1> r/3 | r/4", 1, .74), level=-6, struck=(1,), plucks=(1,), build=.1),
    Layer("Film Ostinato Low", part(bars(*(drive(*w) for w in ENDS * 2)) + " | e2/1> r/3 | r/4", 1, .82), level=-4, struck=(1,), build=.14))

REEL = [   # bars, what the line says, and who plays
    (4, "One cello, alone, with the theme", cello),
    (4, "A muted quartet: every bow and every string is worked out, nothing is recorded", quartet),
    (4, "A voice that is alive: no two notes are sung alike", *dona),
    (4, "The color of a note chooses its word, so four soloists sing four words at once", words),
    (4, "Violins that slur, over bows that bounce", *film),
    (4, "One held key, and Bowshots plays a whole arrangement in parts", chase),
    (4, "A fiddle that reads its notes: every stroke and every slide is its own choice", *fiddle),
    (4, "Short bows, a high line that glides, and a synth bass under them", *disco),
    (4, "The pad goes from the ensemble to the grains, and the northern lights break into sparks", sparks),
    (4, "Plucks with an echo in time; the mod wheel opens the strings behind them", *trance),
    (2, "Every bow at once", hits),
    (10, "All together: five of them at once, from the lone cello's theme to a last chord in major", *finale),
]

def clock(t): return f"{int(t // 60)}:{int(t % 60):02d}"
if len(sys.argv) > 4: REEL = REEL[int(sys.argv[3]):int(sys.argv[4]) + 1]
script, timings, at = [], [], 0.0
for i, (many, says, *layers) in enumerate(REEL):
    for layer in layers: script += [f"seg {at:g} {many * BAR:g} {RING if i + 1 < len(REEL) else LAST_RING:g} {BPM} |{layer.name}"] + layer.lines(many)
    timings.append(f"{clock(at)}  {', '.join(l.name for l in layers)}: {says}.")
    at += many * BAR
total, used = at + LAST_RING, len({l.name for _, _, *layers in REEL for l in layers})
base = str(OUT / "Jousimies-demo-reel")
Path(base + ".txt").write_text("\n".join(script) + "\n")
subprocess.run([TOOL, str(ROOT / "Presets/Factory.jbank"), base + ".txt", base + "-raw.wav"], check=True)

# Loudness: one gain for the whole reel to -15 LUFS, a limiter for the few peaks above the ceiling.
probe = subprocess.run(["ffmpeg", "-hide_banner", "-i", base + "-raw.wav", "-af", "ebur128", "-f", "null", "-"], capture_output=True, text=True).stderr
loud = float(re.findall(r"I:\s+(-?[\d.]+) LUFS", probe)[-1]); gain = -15.0 - loud
quiet = ["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i"]
subprocess.run(quiet + [base + "-raw.wav", "-af", f"volume={gain:.2f}dB,alimiter=limit=0.89:attack=5:release=80:level=false", "-c:a", "pcm_s24le", base + ".wav"], check=True)
subprocess.run(quiet + [base + ".wav", "-c:a", "libmp3lame", "-b:a", "256k", base + ".mp3"], check=True)
os.remove(base + "-raw.wav")
Path(base + "-timings.txt").write_text("\n".join([f"Jousimies demo reel: {used} factory presets, {clock(total)}", "Every sound is the synth itself, with no samples.", ""] + timings) + "\n")
print(f"{used} sounds, {clock(total)}, {loud:.1f} LUFS before, gain {gain:+.1f} dB")
