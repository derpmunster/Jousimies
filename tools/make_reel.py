#!/usr/bin/env python3
"""The demo reel: what Jousimies does and others do not, in under three minutes and as one piece of music (A minor, 120 BPM).
The choir that chants comes first, then the players with bows, then the string machine and its grains, and at the end several
of them at once. Every sound is Jousimies itself; nothing is added but level.

    g++ -std=c++20 -O2 tools/render_reel.cpp -o /tmp/render_reel -lpthread
    python3 tools/make_reel.py /tmp/render_reel OUTFOLDER [FROM TO]

FROM and TO, counted from 0, make only those parts, to try something out.
Writes OUTFOLDER/Jousimies-demo-reel.wav, .mp3 (needs ffmpeg) and -timings.txt (what plays when).
"""
import math, os, re, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_presets as mp

ROOT = mp.ROOT
TOOL, OUT = sys.argv[1], sys.argv[2]
os.makedirs(OUT, exist_ok=True)
BPM, BEAT, BAR = 120, 0.5, 2.0
RING, LAST_RING = 4.5, 7.0
RATIO = {"cutoff", "choirTone"}                                     # (a knob in Hz moves evenly in ratio)
FXDEF = {m.group(1): float(m.group(2)) for m in re.finditer(r'\{ "(fx\w+)",[^}]*?FxKind::\w+,\s*[-\d.]+f?,\s*[-\d.]+f?,\s*([-\d.]+)f?,', open(os.path.join(ROOT, "Source/DSP/FxParams.h")).read())}

SOUNDS = mp.build()
for more in (mp.build_acoustic, mp.build_choirs, mp.build_chants): SOUNDS += more({s.name for s in SOUNDS})
NAMED = {s.name: s for s in SOUNDS}

class Seg:
    """One preset, for as long as it plays (seconds), and what its keys and knobs do."""
    def __init__(self, sound, length): self.s, self.len, self.lines, self.n = sound, length, [], 0
    def val(self, id): return float(self.s.p.get(id, FXDEF.get(id, 0.0)))
    def set(self, id, v): self.lines.append(f"set {id} {v:g}"); self.s.p[id] = v
    def level(self, dB): self.lines.append(f"level {dB:g}")
    def note(self, t, length, key, vel=.75, colour=None):
        self.lines.append(f"note {t:.4f} {length:.4f} {key} {vel:g}" + ("" if colour is None else f" {colour}")); self.n += 1; return self.n - 1
    def ramp(self, id, t0, t1, v0, v1):
        lo, hi = mp.RANGES[id]
        v0, v1 = mp.clamp(v0, lo, hi), mp.clamp(v1, lo, hi)
        self.lines.append(f"ramp {id} {t0:.3f} {t1:.3f} {v0:g} {v1:g} {1 if id in RATIO else 0}")
    def steps(self, id, values):
        """Another value for every bar, there just before the bar begins."""
        for bar, v in enumerate(values): self.ramp(id, max(0, bar * BAR - .03), max(0, bar * BAR - .03), v, v)
    def bend(self, note, t0, t1, a, b): self.lines.append(f"bend {note} {t0:.4f} {t1:.4f} {a:g} {b:g}")

# ---- Music ------------------------------------------------------------------------------------
def key(name): return 12 * (int(name[-1]) + 1) + {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}[name[0]] + name.count("#")
def line(text): return [(key(n), float(b)) for n, b in (x.split(":") for x in text.split())]       # "C4:2": a middle C, two beats long
AM_F_C_G = [("A2", "m"), ("F2", "M"), ("C3", "M"), ("G2", "M")]
AM_EM_F_G = [("A2", "m"), ("E3", "m"), ("F2", "M"), ("G2", "M")]
C_G_AM_F = [("C3", "M"), ("G2", "M"), ("A2", "m"), ("F2", "M")]
F_G_AM_EM = [("F2", "M"), ("G2", "M"), ("A2", "m"), ("E3", "m")]
def tones(root, kind): r = key(root); return [r, r + (3 if kind == "m" else 4), r + 7]

def chords(g, prog, length=BAR, vel=.72, start=0):
    for i, chord in enumerate(prog):
        t = tones(*chord)
        for k, note in enumerate((t[0] + 12, t[2] + 12, t[1] + 24, t[0] + 24)): g.note(start + i * length + .004 * k, length - .04, note, vel + .04 * k)

def arp(g, prog, octave=12, step=.25, vel=.8, start=0):
    for bar, chord in enumerate(prog):
        t = tones(*chord)
        ladder = [t[0], t[1], t[2], t[0] + 12, t[1] + 12, t[2] + 12, t[0] + 24, t[2] + 12, t[1] + 12, t[0] + 12, t[2], t[1]]
        for i in range(int(4 / step)):
            g.note(start + bar * BAR + i * step * BEAT, step * BEAT * .9, ladder[i % len(ladder)] + octave, vel - (.15 if i % 2 else 0) + (.1 if i % 4 == 0 else 0))

def ways(g, prog):
    """A figure in eighths over a low root for three bars, then a held chord."""
    for bar, chord in enumerate(prog):
        t = tones(*chord)
        if bar == 3:
            for note in (t[0] + 12, t[2] + 12, t[0] + 24, t[1] + 24): g.note(bar * BAR, BAR - .1, note, .34)
            break
        harder = .14 if bar == 2 else 0.0                                                       # (the wood of the bow is the softest of them)
        for i, note in enumerate((t[0], t[2], t[0] + 12, t[1] + 12, t[2] + 12, t[1] + 12, t[0] + 12, t[2])): g.note(bar * BAR + i * .5 * BEAT, .2, note + 12, (.86 if i % 4 == 0 else .7) + harder)
        for beat in (0, 2): g.note(bar * BAR + beat * BEAT, .4, t[0], .8 + harder)

def bassline(g, prog, start=0, vel=.85):
    for bar, chord in enumerate(prog):
        for beat, up in ((0, 0), (.75, 0), (1.5, 12), (2, 0), (2.75, 0), (3.5, 7)): g.note(start + bar * BAR + beat * BEAT, .32, tones(*chord)[0] - 12 + up, vel if beat == 0 else vel - .1)

def parts(g, voices, vel=.7, top=.1, over=.05, start=0):
    """Every voice a line of its own, from the lowest to the highest. top: how much stronger the highest is. The whole swells to its middle and comes back."""
    whole = sum(b for _, b in voices[0]) * BEAT
    for k, notes in enumerate(voices):
        t = .004 * k
        for i, (note, beats) in enumerate(notes):
            length = beats * BEAT
            g.note(start + t, length + (over if i + 1 < len(notes) else -.05), note, vel - .04 + .08 * math.sin(math.pi * t / whole) + (top if k + 1 == len(voices) else 0))
            t += length

def words(g, text, beats=2, vel=.78, grow=0.0):
    """A chord for every word, held until the next one comes. grow: how much harder the last is struck than the first."""
    rows = text.split(" / ")
    for i, chord in enumerate(rows):
        for name in chord.split(): g.note(i * beats * BEAT, beats * BEAT - (.3 if i + 1 == len(rows) else .004), key(name), min(1, vel + grow * i / max(1, len(rows) - 1) + (.05 if i % 4 == 0 else 0)))

ORCHESTRA = [line("A1:4 F1:4 C2:4 G1:4"), line("A2:4 F2:4 C3:4 G2:4"), line("E3:4 F3:4 G3:4 D3:4"), line("A3:4 C4:8 B3:4"), line("E4:4 A4:4 G4:8"),
             line("C5:3 D5:1 A5:2 G5:1 F5:1 E5:3 D5:.5 C5:.5 D5:4")]                             # Am, F, C, G, the tune on top
ORCHESTRA.append([(note + 12, beats) for note, beats in ORCHESTRA[-1]])                          # (and in octaves)
FIVE_VOICES = [(45, 41, 48, 43), (52, 53, 55, 55), (60, 60, 64, 62), (69, 65, 67, 71), (76, 81, 79, 74)]

class Score:
    """Four voices whose words go by note colour. sing("SA", 0, 4, "C5 E4", "Domi"): sopranos and altos, at beat 0, four beats long."""
    def __init__(self, g, start=0):
        self.g, self.start = g, start
        names = {number: name for name, number in mp.CHANT_NUMBERS.items()}
        self.colours = {names[int(g.val("voiceChant" + (str(i + 1) if i else "")))]: i for i in reversed(range(16))}
    def sing(self, at, beats, notes, word, vel=.8):
        for name in notes.split(): self.g.note(self.start + at * BEAT, beats * BEAT, key(name), vel, self.colours[word])

# ---- The parts of the reel ---------------------------------------------------------------------
def day_of_wrath(g):
    """The plainchant of the Requiem (13th century), a syllable a key: the men alone, then the whole choir."""
    g.set("voiceChantKeys", 1)
    for i, word in enumerate("Dies Irae Dies Irae Dies Irae Lacri Morti".split()): g.set("voiceChant" + (str(i + 1) if i else ""), mp.CHANT_NUMBERS[word])
    for i, name in enumerate("C4 B3 C4 A3 B3 G3 A3 A3".split()):
        for low in (0, 12): g.note(i * BEAT, BEAT - .004, key(name) - low, .74 + (.06 if i % 4 == 0 else 0))
    g.steps("voiceGender", (mp.MALE, mp.MALE, g.val("voiceGender")))
    whole = "A2 E3 A3 E4 C5 / G2 D3 B3 D4 B4 / A2 E3 A3 E4 C5 / F2 C3 A3 C4 A4 / G2 D3 G3 D4 B4 / E2 B2 G3 E4 G4 / F2 C3 A3 C4 A4 / E2 B2 G#3 E4 B4"
    for i, chord in enumerate(whole.split(" / ")):
        for name in chord.split(): g.note(4 + i * BEAT, BEAT - (.004 if i < 7 else .05), key(name), .9 + (.05 if i % 4 == 0 else 0))

def mass(g):
    p = Score(g)
    p.sing(0, 4, "A2 A3", "Oh", .7);  p.sing(0, 3.75, "E4 C5", "Sanctu", .82)                    # the women over the men
    p.sing(4, 4, "D3 A3", "Oh", .7);  p.sing(4, 3.75, "F4 D5", "Domi", .82)
    p.sing(8, 4, "C3 G3", "Glori", .92);  p.sing(8, 4, "G4 E5", "Ah", .66)                       # the men under the women
    p.sing(12, 4, "F2 C4", "Dona", .9);   p.sing(12, 4, "A4 F5", "Ah", .68)
    for at, notes, sung in ((16, "G2 B3 G4 D5", "Glori Alle Bene Hosa"), (20, "A2 C4 A4 E5", "Pace Caeli Lumi Kyri")):      # four words at once
        for name, word, vel in zip(notes.split(), sung.split(), (.92, .86, .92, .86)): p.sing(at, 4, name, word, vel)
    p.sing(24, 2, "F2 A3 F4 D5", "Lumi", .82);  p.sing(26, 2, "E2 G#3 E4 B4", "Lumi", .82)
    p.sing(28, 3.7, "A2 A3 E4 C#5", "Amen", .88)

def storm(g):
    p = Score(g)
    for at, notes, word in ((0, "A2 E3", "Torrak"), (2, "A2 E3", "Hurrok"), (4, "F2 C3", "Torrak"), (6, "G2 D3", "Korr")): p.sing(at, 1.75, notes, word, .92)
    p.sing(4, 2, "A4 C5", "Ah", .76);  p.sing(6, 2, "B4 D5", "Ah", .8)
    for at, notes, sung in ((8, "A2 A3 C5 E5", "Rekkor Murrok Tahkur Vihkar"), (10, "F2 A3 C5 F5", "Rekkor Skarro Vihkar Tahkur"), (12, "G2 B3 D5 G5", "Raskor Murrok Tahkur Vihkar")):
        for name, word in zip(notes.split(), sung.split()): p.sing(at, 1.75, name, word, .9)
    for at in (14, 15): p.sing(at, .8, "E2 B3 G#4 E5", "Rökk", .95)

def machine_storm(g):
    g.set("voiceSection", 12)
    words(g, "A1 A2 E3 A3 C4 / F1 C3 F3 A3 C4 / G1 D3 G3 B3 D4 / A1 E3 A3 C4 E4 / D2 D3 A3 D4 F4 / F1 C3 A3 C4 F4 / E2 E3 B3 E4 G#4 / A1 E3 A3 C4 A4", vel=.84)
    g.steps("voiceChantPace", (1, 3, 4, 6))

def sanctus(g):
    words(g, "A2 E3 C4 A4 / F2 C3 C4 A4 / C3 G3 C4 G4 / G2 D3 B3 G4 / A2 E3 A3 E4 C5 / F2 F3 C4 F4 A4 / G2 G3 D4 G4 B4 / C3 G3 C4 G4 C5")
    g.steps("voiceSingers", (2, 4, 4, 4));  g.steps("voiceSection", (0, 2, 8, 16))

def voice_types(g):
    words(g, "G2 C3 / F2 C3 / G3 D4 / A3 C4 / F4 A4 / E4 G4 / B4 D5 / C5 E5")
    g.steps("voiceType", (mp.BASS_VOICE, mp.TENOR, mp.CONTRALTO, mp.SOPRANO))

def club(g):
    p = Score(g)
    rows = (("A2 E3 C4 B4", ((0, 1.25, "Rex"), (1.5, .75, "Lux"), (3, .75, "Vox"))), ("F2 F3 C4 A4", ((0, 1.25, "Cor"), (1.5, .75, "Sol"), (2.5, 1.25, "Pax"))),
            ("C3 E3 C4 G4", ((0, 1.25, "Rex"), (1.5, .75, "Lux"), (3, .75, "Crux"))), ("G2 D3 B3 G4", ((0, .75, "Vox"), (1, .75, "Lux"), (2, 1.75, "Pax"))))
    for bar, (chord, hits) in enumerate(rows):
        for at, beats, word in hits: p.sing(4 * bar + at, beats, chord, word, .86 if at == 0 else .78)
    p.sing(8, 4, "E5", "Ah", .72);  p.sing(12, 3.75, "D5", "Ah", .72)

def whistle(g):
    t = 0
    for note, beats in line("A5:3 B5:1 C6:3 B5:1 G5:2 A5:2 E5:4"): g.note(t, beats * BEAT, note, .72); t += beats * BEAT

def murmur_to_full(g): parts(g, [line(n + ":16") for n in "A1 A2 E3 A3 C4 E4 A4".split()], top=0)

def orchestra(g):
    parts(g, ORCHESTRA);  g.ramp("acBow", 0, g.len * .85, .5, .78)

def pizzicato(g):
    arp(g, C_G_AM_F, step=.5);  g.ramp("acPosition", 0, g.len * .85, .1, .8)

def ways_of_playing(g):
    ways(g, AM_EM_F_G);  g.steps("acArticulation", (mp.STACCATO, mp.PIZZICATO, mp.COL_LEGNO, mp.TREMOLO))

def five_slides(g):
    """Five notes held for all four bars: every one slides to its place in the next chord by itself, the highest first."""
    for k, notes in enumerate(FIVE_VOICES):
        n = g.note(.004 * k, g.len - .1, notes[0], .76)
        for bar in range(1, 4):
            t = bar * BAR - .3 + .05 * (len(FIVE_VOICES) - 1 - k);  g.bend(n, t, t + .32, notes[bar - 1] - notes[0], notes[bar] - notes[0])

def players_and_machine(g):
    chords(g, C_G_AM_F);  g.ramp("acMachine", g.len * .1, g.len * .8, 0, 1)

def solina(g):
    chords(g, AM_F_C_G);  c = g.val("cutoff");  g.ramp("cutoff", 0, g.len * .85, c * .45, c * 2.4)

def into_grains(g):
    chords(g, F_G_AM_EM[:2], length=2 * BAR)
    if g.val("granMix") < .3: g.set("granMix", .4)
    g.ramp("xyX", g.len * .1, g.len * .8, .1, 1)

def one_key(g):
    g.note(0, g.len - .3, key("A3"), .8);  g.ramp("bowSwell", 0, g.len * .8, .1, .95)

# The end: eight bars and a last chord, five of them at once. The machine and the spiccato begin, orchestra and bass join after two bars, the choir after four.
FINALE = AM_F_C_G + [("A2", "m"), ("F2", "M"), ("D3", "m"), ("E3", "M")]
A_MAJOR, END = ("A2", "M"), 8 * BAR
def end_machine(g):
    chords(g, FINALE);  chords(g, [A_MAJOR], length=2 * BAR, start=END);  c = g.val("cutoff");  g.ramp("cutoff", 0, END, c * .5, c * 2.2);  g.level(-7)
def end_spiccato(g): arp(g, FINALE);  g.level(-7)
def end_bass(g): bassline(g, FINALE[2:], start=2 * BAR);  g.note(END, 1.6, key("A1"), .85);  g.level(-9)
def end_orchestra(g):
    parts(g, [line(v) for v in ("C2:4 G1:4 A1:4 F1:4 D2:4 E2:4 A1:7.8", "C3:4 G2:4 A2:4 F2:4 D3:4 E3:4 A2:7.8", "G3:4 D3:4 E3:4 F3:4 F3:4 G#3:4 E3:7.8", "E4:4 D4:4 C4:8 D4:4 B3:4 C#4:7.8",
                                "G5:3 E5:1 D5:4 E5:3 G5:1 A5:4 F5:2 A5:2 G#5:2 B5:2 A5:7.8", "G4:3 E4:1 D4:4 E4:3 G4:1 A4:4 F4:2 A4:2 G#4:2 B4:2 A4:7.8")], start=2 * BAR);  g.level(-5)
def end_choir(g):
    p = Score(g, start=4 * BAR)
    for at, notes, sung in ((0, "A2 A3 E4 C5", "Glori Glori Glori Glori"), (4, "F2 A3 F4 C5", "Magni Victo Lauda Regna"), (8, "D3 A3 F4 D5", "Regna Lauda Victo Magni"), (12, "E2 B3 E4 G#4", "Alle Alle Alle Alle")):
        for name, word in zip(notes.split(), sung.split()): p.sing(at, 3.9, name, word, .92)
    p.sing(16, 7.6, "A2 E3 A3 E4 C#5", "Amen", .95)

REEL = [   # bars, what the line says, then a preset and its music (more than one: they sound together)
    (4, "One syllable for every key: the old Dies irae, the men alone and then the whole choir", ("Day of Wrath", day_of_wrath)),
    (8, "The color of a note chooses its word, so four voices sing four different words at once, in one pattern", ("Mass in Colour", mass)),
    (4, "Elvish, a language made for Jousimies, with rolled R and hard K: men and women against each other", ("Storm in Colour", storm)),
    (4, "A robot says the same storm words; Pace puts their second syllable on ever longer steps of the song", ("Machine Storm", machine_storm)),
    (4, "A word with every chord; Singers and Section turn two voices into a whole choir", ("Basilica Sanctus", sanctus)),
    (4, "Voice type goes from basses to tenors, contraltos and sopranos", ("Sunday Gloria", voice_types)),
    (4, "Short Latin words as a groove, and one voice that holds an Ah over them", ("Club in Colour", club)),
    (4, "A soprano in whistle register", ("Whistle Voice", whistle)),
    (4, "One chord, held: from a murmur to the top of their voices", ("Before the Storm", murmur_to_full)),
    (4, "Players with bows, on a stage; Bow goes from light to hard", ("Full String Orchestra", orchestra)),
    (4, "The finger moves from the fingerboard to the bridge", ("Orchestral Pizzicato", pizzicato)),
    (4, "Every bar is played another way: staccato, pizzicato, col legno, tremolo", ("Pop Staccato", ways_of_playing)),
    (4, "Five held notes slide to every next chord, each by itself", ("Orchestra Pad", five_slides)),
    (4, "Machine brings the string machine in under the players", ("Violins over Machine", players_and_machine)),
    (4, "The string machine alone; the filter opens", ("Solina Strings 77", solina)),
    (4, "The XY pad goes from the ensemble to the grains", ("Glass Pad", into_grains)),
    (4, "One held key, Bowshots plays the phrase; Swell rises", ("Ruin Progression", one_key)),
    (10, "All together: five of them at once, and the choir has the last word", ("Feast in Colour", end_choir), ("Full String Orchestra", end_orchestra),
        ("Spiccato Arp Strings", end_spiccato), ("Solina Strings 77", end_machine), ("Classic Dirty Bass", end_bass)),
]

def clock(t): return f"{int(t // 60)}:{int(t % 60):02d}"
def fresh(name):
    """The preset as it is in the bank, whatever another part has done to it."""
    import copy; return copy.deepcopy(NAMED[name])

if len(sys.argv) > 4: REEL = REEL[int(sys.argv[3]):int(sys.argv[4]) + 1]
script, timings, at = [], [], 0.0
for i, (bars, says, *layers) in enumerate(REEL):
    ring, sounds = RING if i + 1 < len(REEL) else LAST_RING, []
    for name, play in layers:
        g = Seg(fresh(name), bars * BAR);  play(g);  sounds.append(g.s)
        script += [f"seg {at:g} {g.len:g} {ring:g} {BPM} |{name}"] + g.lines
    kind = "({0.category}, {0.genre}, {0.character})".format(sounds[0]) if len(sounds) == 1 else ""
    timings.append(f"{clock(at)}  {', '.join(s.name for s in sounds)}{'  ' + kind if kind else ''}: {says}.")
    at += bars * BAR
total, used = at + LAST_RING, len({name for _, _, *layers in REEL for name, _ in layers})

base = os.path.join(OUT, "Jousimies-demo-reel")
open(base + ".txt", "w").write("\n".join(script) + "\n")
subprocess.run([TOOL, os.path.join(ROOT, "Presets/Factory.jbank"), base + ".txt", base + "-raw.wav"], check=True)

# Loudness: one gain for the whole reel to -15 LUFS, a limiter for the few peaks above the ceiling.
probe = subprocess.run(["ffmpeg", "-hide_banner", "-i", base + "-raw.wav", "-af", "ebur128", "-f", "null", "-"], capture_output=True, text=True).stderr
loud = float(re.findall(r"I:\s+(-?[\d.]+) LUFS", probe)[-1])
gain = -15.0 - loud
chain = f"volume={gain:.2f}dB,alimiter=limit=0.89:attack=5:release=80:level=false"
subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i", base + "-raw.wav", "-af", chain, "-c:a", "pcm_s24le", base + ".wav"], check=True)
subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i", base + ".wav", "-c:a", "libmp3lame", "-b:a", "256k", base + ".mp3"], check=True)
os.remove(base + "-raw.wav")
head = [f"Jousimies demo reel: {used} factory presets, {clock(total)}", "Every sound is the synth itself. The knobs named below move while it plays.", ""]
open(base + "-timings.txt", "w").write("\n".join(head + timings) + "\n")
print(f"{used} sounds, {clock(total)}, {loud:.1f} LUFS before, gain {gain:+.1f} dB")
