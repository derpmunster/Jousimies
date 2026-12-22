#!/usr/bin/env python3
"""The demo reel: 38 factory presets, eight seconds each, one at a time while its knobs move
(filter, XY pad, vowels, the bows and hands of Acoustic, envelopes, effects, per-note slides and
pressure), each ringing out under the next. Every sound is Jousimies itself; nothing is added but level.

    g++ -std=c++20 -O2 tools/render_reel.cpp -o /tmp/render_reel -lpthread
    python3 tools/make_reel.py /tmp/render_reel OUTFOLDER

Writes OUTFOLDER/Jousimies-demo-reel.wav, .mp3 (needs ffmpeg) and -timings.txt (what plays when).
"""
import math, os, re, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_presets as mp

ROOT = mp.ROOT
TOOL, OUT = sys.argv[1], sys.argv[2]
os.makedirs(OUT, exist_ok=True)
BPM, BEAT, BAR = 120, 0.5, 2.0
SEG, RING = 8.0, 4.5
RATIO = {"cutoff", "fDecay", "ampDecay", "ampRelease", "ampAttack", "fAttack", "fxDlCut", "choirTone", "lfo1Rate", "lfo2Rate", "ensRate", "fxELoCut", "fxEHiCut"}
FXDEF = {m.group(1): float(m.group(2)) for m in re.finditer(r'\{ "(fx\w+)",[^}]*?FxKind::\w+,\s*[-\d.]+f?,\s*[-\d.]+f?,\s*([-\d.]+)f?,', open(os.path.join(ROOT, "Source/DSP/FxParams.h")).read())}

SOUNDS = mp.build()
SOUNDS += mp.build_acoustic({s.name for s in SOUNDS})

def find(recipe, genre, character="Classic", name=None):
    if name: return next(s for s in SOUNDS if s.name == name)
    for want in ((genre, character), (None, character), (genre, None), (None, None)):
        for s in SOUNDS:
            if s.recipe == recipe and (want[0] is None or s.genre == want[0]) and (want[1] is None or s.character == want[1]) and s.name not in USED:
                return s
    raise SystemExit("no preset for " + recipe)

USED = set()

class Seg:
    def __init__(self, sound, start):
        self.s, self.start, self.lines, self.n, self.says = sound, start, [], 0, []
        USED.add(sound.name)
    def val(self, id): return float(self.s.p.get(id, FXDEF.get(id, 0.0)))
    def set(self, id, v): self.lines.append(f"set {id} {v:g}"); self.s.p[id] = v
    def note(self, t, length, key, vel=.75):
        self.lines.append(f"note {t:.4f} {length:.4f} {key} {vel:g}"); self.n += 1; return self.n - 1
    def ramp(self, id, t0, t1, v0, v1):
        lo, hi = mp.RANGES[id]
        v0, v1 = mp.clamp(v0, lo, hi), mp.clamp(v1, lo, hi)
        self.lines.append(f"ramp {id} {t0:.3f} {t1:.3f} {v0:g} {v1:g} {1 if id in RATIO else 0}")
    def wheel(self, t0, t1, v0, v1): self.lines.append(f"wheel {t0:.3f} {t1:.3f} {v0:g} {v1:g}")
    def bend(self, note, t0, t1, a, b): self.lines.append(f"bend {note} {t0:.4f} {t1:.4f} {a:g} {b:g}")
    def press(self, note, t0, t1, a, b): self.lines.append(f"press {note} {t0:.4f} {t1:.4f} {a:g} {b:g}")
    def say(self, text): self.says.append(text)

# ---- Music: everything in A minor / C major, a bar a chord ---------------------------------
A, Bb, C, D, E, F, G = 45, 46, 48, 50, 52, 41, 43
PROGS = [[(A, "m"), (F, "M"), (C, "M"), (G, "M")], [(F, "M"), (G, "M"), (A, "m"), (E, "m")], [(A, "m"), (E, "m"), (F, "M"), (G, "M")],
         [(D, "m"), (A, "m"), (F, "M"), (G, "M")], [(C, "M"), (G, "M"), (A, "m"), (F, "M")], [(A, "m"), (C, "M"), (D, "m"), (E, "m")]]
def tones(root, kind): return [root, root + (3 if kind == "m" else 4), root + 7]

def chords(g, prog, octave=12, vel=.72, length=BAR, bars=4, wide=True):
    for i in range(int(bars * BAR / length)):
        root, kind = prog[i % len(prog)]
        t = tones(root, kind)
        keys = [t[0] + octave, t[2] + octave, t[1] + octave + 12] + ([t[0] + octave + 12] if wide else [])
        for k, key in enumerate(keys): g.note(i * length + .004 * k, length - .04, key, vel + .04 * k)

def hold(g, prog, octave=12, vel=.7): chords(g, prog[:2], octave, vel, length=2 * BAR)

def tutti(g, prog, vel=.78, length=BAR):
    """The whole orchestra: a chord a bar with its root in the basses."""
    for i, (root, kind) in enumerate(prog):
        t = tones(root, kind)
        for k, key in enumerate((t[0], t[0] + 12, t[2] + 12, t[0] + 24, t[1] + 24)): g.note(i * BAR + .004 * k, length - .04, key, vel + .03 * k)

def drive(g, prog, length=.2):
    """Short chords that push forward, over the root in the basses."""
    for bar, (root, kind) in enumerate(prog):
        t = tones(root, kind)
        for beat, vel in ((0, .9), (1, .65), (1.5, .72), (2, .85), (3, .65), (3.5, .78)):
            for key in (t[0], t[0] + 12, t[2] + 12, t[0] + 24, t[1] + 24): g.note(bar * BAR + beat * BEAT, length, key, vel)

def ways(g, prog):
    """A figure in eighths over a low root for three bars, then a held chord."""
    for bar, (root, kind) in enumerate(prog):
        t = tones(root, kind)
        if bar == 3:
            for key in (t[0] + 12, t[2] + 12, t[0] + 24, t[1] + 24): g.note(bar * BAR, BAR - .1, key, .34)
            break
        harder = .14 if bar == 2 else 0.0                                                # (the wood of the bow is the softest of them)
        for i, key in enumerate((t[0], t[2], t[0] + 12, t[1] + 12, t[2] + 12, t[1] + 12, t[0] + 12, t[2])): g.note(bar * BAR + i * .5 * BEAT, .2, key + 12, (.86 if i % 4 == 0 else .7) + harder)
        for beat in (0, 2): g.note(bar * BAR + beat * BEAT, .4, root, .8 + harder)

def falls(g, prog, octave=24):
    """Chords that are let go early, so that what happens after the key is heard."""
    for bar, (root, kind) in enumerate(prog):
        t = tones(root, kind)
        for beat, length in ((0, .32), (1.5, .32), (2.5, .5)):
            for key in (t[0] + octave, t[1] + octave, t[2] + octave): g.note(bar * BAR + beat * BEAT, length, key, .85 if beat == 0 else .75)

VOICES = [(45, 41, 48, 43), (52, 53, 55, 55), (60, 60, 64, 62), (69, 65, 67, 71), (76, 81, 79, 74)]        # Am, F, C, G
def one_bow(g, prog, vel=.76):
    """Five notes held for all four bars: every one slides to its place in the next chord by itself, the highest first."""
    for k, line in enumerate(VOICES):
        n = g.note(.004 * k, SEG - .1, line[0], vel)
        for bar in range(1, 4):
            t = bar * BAR - .3 + .05 * (len(VOICES) - 1 - k); g.bend(n, t, t + .32, line[bar - 1] - line[0], line[bar] - line[0])
    g.say("five held notes slide to every next chord, each by itself")

def one_key(key): return lambda g, p: g.note(0, SEG - .3, key, .8)

def stabs(g, prog, octave=12, vel=.85, hits=(0, .75, 1.5, 2.5, 3.25), length=.2):
    for bar, (root, kind) in enumerate(prog):
        t = tones(root, kind)
        for h in hits:
            for key in (t[0] + octave, t[1] + octave, t[2] + octave, t[0] + octave + 12):
                g.note(bar * BAR + h * BEAT, length, key, vel if h == 0 else vel - .12)

def arp(g, prog, octave=24, step=.25, vel=.8, length=.9):
    for bar, (root, kind) in enumerate(prog):
        t = tones(root, kind)
        ladder = [t[0], t[1], t[2], t[0] + 12, t[1] + 12, t[2] + 12, t[0] + 24, t[2] + 12, t[1] + 12, t[0] + 12, t[2], t[1]]
        for i in range(int(4 / step)):
            g.note(bar * BAR + i * step * BEAT, step * BEAT * length, ladder[i % len(ladder)] + octave - 12, vel - (.15 if i % 2 else 0) + (.1 if i % 4 == 0 else 0))

def bassline(g, prog, octave=-12, vel=.85):
    pattern = [(0, 0), (.75, 0), (1.5, 12), (2, 0), (2.75, 0), (3.5, 7)]
    for bar, (root, kind) in enumerate(prog):
        for beat, up in pattern:
            g.note(bar * BAR + beat * BEAT, .32, root + octave + up, vel if beat == 0 else vel - .1)

# Tunes are plain ones, in whole and half steps, and nothing in them is bent: (key, beats), sixteen beats each.
VIOLIN  = [(76, 3), (74, 1), (72, 2), (79, 2), (81, 2), (79, 1), (77, 1), (76, 1.5), (74, .5), (72, 2)]
CELLO   = [(52, 2), (55, 1), (60, 1), (59, 3), (57, 1), (55, 2), (53, 1), (50, 1), (52, 1.5), (50, .5), (48, 2)]
RIFF    = [(69, .5), (71, .5), (72, .5), (76, .5), (74, 1), (72, .5), (71, .5), (72, 1.5), (74, .5), (76, 2), (77, .5), (76, .5), (74, .5), (72, .5), (71, 1), (67, 1), (69, 4)]
LEAD    = [(76, 1.5), (77, .5), (79, 2), (77, 1), (76, 1), (74, 2), (72, 1.5), (74, .5), (76, 1), (71, 1), (72, 4)]
def melody(g, tune, octave=0, vel=.74):
    """One line, each note to the start of the next, a little stronger the higher it goes and on the long notes."""
    t, middle = 0.0, sum(k * b for k, b in tune) / sum(b for _, b in tune)
    for key, beats in tune:
        g.note(t, beats * BEAT, key + octave, max(.5, min(.95, vel + .012 * (key - middle) + (.03 if beats >= 2 else 0))))
        t += beats * BEAT

# Part writing: every voice a line of its own, tied over where the next chord has the same note, a little over each other.
ORCHESTRA = [[(33, 4), (29, 4), (36, 4), (31, 4)], [(45, 4), (41, 4), (48, 4), (43, 4)], [(52, 4), (53, 4), (55, 4), (50, 4)], [(57, 4), (60, 8), (59, 4)], [(64, 4), (69, 4), (67, 8)],
             [(72, 3), (74, 1), (81, 2), (79, 1), (77, 1), (76, 3), (74, .5), (72, .5), (74, 4)]]                                              # Am, F, C, G, the tune on top
ORCHESTRA.append([(key + 12, beats) for key, beats in ORCHESTRA[-1]])                                                                          # (and in octaves)
VIOLINS   = [[(64, 3), (65, 1), (69, 2), (67, 1), (65, 1), (64, 1.5), (65, .5), (67, 1), (64, 1), (62, 4)], [(72, 12), (71, 4)],
             [(76, 3), (77, 1), (81, 2), (79, 1), (77, 1), (76, 1.5), (77, .5), (79, 1), (76, 1), (74, 4)]]                                     # a tune in octaves about a held note
QUARTET   = [[(48, 2), (47, 2), (45, 2), (43, 2), (41, 2), (50, 2), (43, 2), (48, 2)], [(67, 4), (64, 4), (65, 2), (62, 2), (64, 1), (65, 1), (64, 2)],
             [(72, 2), (74, 2), (72, 6), (69, 2), (72, 1), (71, 1), (67, 2)], [(76, 2), (79, 1), (77, 1), (76, 3), (74, 1), (81, 2), (79, 1), (77, 1), (76, 1), (74, 1), (72, 2)]]
FIFTHS    = [[(48, 2), (41, 2), (47, 2), (40, 2), (45, 2), (38, 2), (43, 2), (48, 2)], [(60, 4), (59, 4), (57, 4), (55, 4)],
             [(67, 2), (69, 4), (67, 4), (65, 4), (64, 2)], [(76, 4), (74, 4), (72, 4), (71, 2), (72, 2)]]                                       # round the circle of fifths, the two upper voices in turns
def parts(g, voices, vel=.7, top=.1, over=.05):
    """top: how much stronger the highest voice is. The whole swells to its middle and comes back."""
    whole = sum(b for _, b in voices[0]) * BEAT
    for k, line in enumerate(voices):
        t = .004 * k
        for i, (key, beats) in enumerate(line):
            length = beats * BEAT
            g.note(t, length + (over if i + 1 < len(line) else -.05), key, vel - .04 + .08 * math.sin(math.pi * t / whole) + (top if k + 1 == len(voices) else 0))
            t += length

# ---- Moves: what the knobs do while it plays ------------------------------------------------
def open_filter(g, lo=.45, hi=2.4, t0=0, t1=SEG * .85):
    c = g.val("cutoff"); g.ramp("cutoff", t0, t1, c * lo, c * hi); g.say("the filter opens")
def close_open(g):
    c = g.val("cutoff"); g.ramp("cutoff", 0, SEG * .45, c * 1.6, c * .4); g.ramp("cutoff", SEG * .45, SEG * .9, c * .4, c * 2.2); g.say("the filter closes and opens again")
def to_choir(g, a=.05, b=.95):
    if g.val("choirOn") < .5: g.set("choirOn", 1)
    g.ramp("xyY", SEG * .1, SEG * .8, a, b); g.say("the XY pad goes from strings to choir")
def to_grains(g, a=.1, b=1.0):
    if g.val("granMix") < .3: g.set("granMix", .4)
    g.ramp("xyX", SEG * .1, SEG * .8, a, b); g.say("the XY pad goes from the ensemble to the grains")
def vowel_walk(g):
    g.set("vowelLfoDepth", 0); g.ramp("vowelMorph", 0, SEG * .45, 0, 1); g.ramp("vowelMorph", SEG * .45, SEG * .9, 1, 0); g.say("Vowel Morph walks to the second vowel and back")
def bow_up(g):
    g.ramp("strBow", 0, SEG * .8, 0.0, .95); g.say("Bow goes from off to hard")
def brighter(g, a=.15, b=.95):
    g.ramp("strBright", 0, SEG * .85, a, b); g.say("Brightness moves from the fingerboard to the bridge")
def vibrato_in(g):
    g.ramp("strVibrato", SEG * .25, SEG * .8, 0.0, .85); g.say("Vibrato comes in")
def section_grows(g):
    g.ramp("strSection", 0, SEG * .8, 0.0, 1.0); g.say("Section grows from one player to the full section")
def size_shift(g, a=.15, b=1.0):
    g.ramp("strSize", 0, SEG * .85, a, b); g.say("Size turns violins into cellos")
def grains_in(g):
    g.set("xyX", max(.7, g.val("xyX"))); g.ramp("granMix", SEG * .15, SEG * .8, 0.0, .4); g.say("the grains come in")
def reverb_grows(g):
    m = g.val("fxRvMix"); g.set("fxRvOn", 1); g.ramp("fxRvMix", SEG * .4, SEG * .95, m, min(.6, max(m * 2.4, .35))); g.say("the reverb opens up")
def echo_throw(g):
    g.set("fxDlOn", 1); g.ramp("fxDlMix", SEG * .7, SEG * .98, g.val("fxDlMix") * .3, .4); g.ramp("fxDlFeed", SEG * .7, SEG * .98, .3, .65); g.say("the last notes are thrown into the echo")
def resonance_up(g):
    g.ramp("resonance", 0, SEG * .8, g.val("resonance") * .5, .2); g.say("Resonance rises")
def longer(g):
    d, f = g.val("ampDecay"), g.val("fDecay")
    g.ramp("ampDecay", 0, SEG * .85, d * .45, d * 3.2); g.ramp("fDecay", 0, SEG * .85, f * .45, f * 3.2); g.say("a tight pluck grows long")
def deeper_envelope(g):
    a = g.val("filterEnvAmt"); g.ramp("filterEnvAmt", 0, SEG * .85, max(.2, a - 1.2), a + 1.2); g.say("the filter envelope digs deeper")
def drive_up(g):
    g.ramp("saturation", SEG * .2, SEG * .9, g.val("saturation") * .5, 11.5); g.say("Saturation climbs")
def wheel_up(g):
    g.wheel(SEG * .4, SEG * .9, 0, 1); g.say("the mod wheel comes up")
def gate_opens(g):
    g.ramp("gateLength", 0, SEG * .85, .2, .95); g.say("the gate's steps grow longer")
def pump_in(g):
    g.ramp("gateDepth", 0, SEG * .5, 0.0, g.val("gateDepth")); g.say("the pumping fades in")
def air_up(g):
    g.ramp("choirAir", 0, SEG * .85, .05, 1.0); g.say("Air goes from none to all breath")
def detune_spreads(g):
    g.ramp("detune", 0, SEG * .8, 1.0, 12.0); g.ramp("spread", 0, SEG * .8, .1, 1.0); g.say("Detune and Spread widen")
def effort_up(g):
    g.ramp("voiceEffort", 0, SEG * .85, .12, .92); g.say("Effort goes from a hum to full voice")
def mouth_opens(g):
    g.ramp("voiceMouth", 0, SEG * .85, .08, .95); g.say("Mouth opens from closed to wide")
def human_up(g):
    g.ramp("voiceHuman", 0, SEG * .8, 0.0, .8); g.say("Human turns one voice into a section of singers")
def to_voices(g, a=.08, b=.95):
    g.ramp("xyY", SEG * .1, SEG * .8, a, b); g.say("the XY pad goes from the strings to the singers")
def bows_press(g, a=.2, b=.88):
    g.ramp("acBow", 0, SEG * .85, a, b); g.say("Bow goes from light to hard")
def bows_travel(g, a=.15, b=.75):
    g.ramp("acPosition", 0, SEG * .85, a, b); g.say("Position moves from the fingerboard to the bridge")
def finger_travels(g, a=.1, b=.8):
    g.ramp("acPosition", 0, SEG * .85, a, b); g.say("the finger moves from the fingerboard to the bridge")
def section_joins(g):
    for bar, players in enumerate((0, 4, 10, 16)): g.ramp("acSection", bar * BAR, bar * BAR, players, players)
    g.say("Section goes from none to sixteen, and a quartet becomes a string orchestra")
def to_the_stage(g, a=.2, b=.8):
    g.ramp("acStage", SEG * .1, SEG * .85, a, b); g.say("Stage takes the player from close by into the hall")
def rings_longer(g, a=.15, b=.95):
    g.ramp("acLength", 0, SEG * .85, a, b); g.say("Length goes from clipped to ringing")
def another_way_each_bar(g):
    for bar, how in enumerate((mp.STACCATO, mp.PIZZICATO, mp.COL_LEGNO, mp.TREMOLO)): g.ramp("acArticulation", bar * BAR, bar * BAR, how, how)
    g.say("every bar is played another way: staccato, pizzicato, col legno, tremolo")
def falls_deeper(g):
    g.ramp("acFrillAmount", 0, SEG * .85, 0.0, 1.0); g.say("the violins fall further off every chord")
def machine_in(g):
    g.ramp("acMachine", SEG * .1, SEG * .8, 0.0, 1.0); g.say("Machine brings the string machine in under the players")
def another_word_each_bar(g):
    words = ("Doh", "Hey", "Bah", "Wow")
    for bar, word in enumerate(words):
        _, consonant, vowel, to, far, _, effort = next(w for w in mp.STABS if w[0] == word)
        for id, v in (("voiceConsonant", consonant), ("vowelA", vowel), ("vowelB", to), ("vowelEnvAmt", far), ("voiceEffort", effort)): g.ramp(id, bar * BAR, bar * BAR, v, v)
    g.say("another word in every bar: " + ", ".join(words))
def swell_up(g):
    g.ramp("bowSwell", 0, SEG * .8, .1, .95); g.say("Swell rises")

# ---- The reel ------------------------------------------------------------------------------
PLAN = [   # recipe (or None for a preset by name), genre, character, playing, moves, name
    ("str_machine", "Pop", "Classic", lambda g, p: chords(g, p), [open_filter], "Solina Strings 77"),
    (None, "", "", lambda g, p: parts(g, ORCHESTRA), [lambda g: bows_press(g, .5, .78)], "Full String Orchestra"),
    (None, "", "", lambda g, p: parts(g, VIOLINS), [lambda g: bows_travel(g, .3, .55)], "Violin Section"),
    (None, "", "", lambda g, p: melody(g, VIOLIN), [to_the_stage], "Solo Violin"),
    (None, "", "", lambda g, p: melody(g, CELLO), [lambda g: bows_press(g, .38, .75)], "Solo Cello"),
    (None, "", "", lambda g, p: parts(g, QUARTET), [section_joins], "Loft Quartet"),
    (None, "", "", one_bow, [reverb_grows], "Orchestra Pad"),
    (None, "", "", drive, [rings_longer], "Orchestral Staccato"),
    (None, "", "", ways, [another_way_each_bar], "Pop Staccato"),
    (None, "", "", lambda g, p: arp(g, p), [bows_travel, echo_throw], "Spiccato Arp Strings"),
    (None, "", "", lambda g, p: arp(g, p, step=.5), [finger_travels], "Orchestral Pizzicato"),
    (None, "", "", one_key(57), [rings_longer], "Wood-Block Strings"),
    (None, "", "", tutti, [open_filter, bows_travel], "Orchestral Tremolo"),
    (None, "", "", falls, [falls_deeper], "Disco Falls"),
    (None, "", "", lambda g, p: hold(g, p, octave=24), [grains_in, reverb_grows], "Airy Harmonics"),
    (None, "", "", lambda g, p: melody(g, RIFF), [drive_up, echo_throw], "Electric Violin"),
    (None, "", "", lambda g, p: chords(g, p), [machine_in, open_filter], "Violins over Machine"),
    ("choir_aah", "Cinematic", "Classic", lambda g, p: chords(g, p), [vowel_walk, effort_up]),
    ("choir_ooh", "Pop", "Classic", lambda g, p: chords(g, p), [mouth_opens, reverb_grows]),
    ("choir_boys", "Ambient", "Classic", lambda g, p: chords(g, p, octave=24, wide=False), [human_up, reverb_grows]),
    ("choir_monks", "Cinematic", "Classic", lambda g, p: hold(g, p, octave=0), [vowel_walk, effort_up]),
    ("choir_stab", "House", "Classic", lambda g, p: stabs(g, p, hits=(0, 1.5, 2.25, 3), length=.3), [another_word_each_bar, echo_throw]),
    ("choir_talk", "Trance", "Classic", lambda g, p: chords(g, p), [mouth_opens, echo_throw]),
    ("pad_warm", "Pop", "Classic", lambda g, p: chords(g, p), [close_open, detune_spreads]),
    ("pad_sweep", "Trance", "Unique", lambda g, p: chords(g, p), [resonance_up, deeper_envelope]),
    ("pad_glass", "Ambient", "Classic", lambda g, p: hold(g, p, octave=12), [to_grains], "Glass Pad"),
    ("pad_vox", "Ambient", "Classic", lambda g, p: chords(g, p), [to_choir, vowel_walk]),
    ("pad_pump", "House", "Classic", lambda g, p: chords(g, p), [pump_in, open_filter]),
    ("brass_swell", "Cinematic", "Classic", lambda g, p: chords(g, p, octave=12), [deeper_envelope, drive_up]),
    ("brass_stab", "House", "Classic", lambda g, p: stabs(g, p, hits=(0, 1.5, 2.25, 3)), [open_filter, echo_throw]),
    ("lead_sing", "Trance", "Classic", lambda g, p: melody(g, LEAD), [open_filter, echo_throw]),
    ("pluck_synth", "Trance", "Classic", lambda g, p: arp(g, p), [longer, open_filter]),
    ("pluck_bell", "Ambient", "Classic", lambda g, p: arp(g, p, step=.5), [grains_in, reverb_grows]),
    ("bass_growl", "Trance", "Classic", lambda g, p: bassline(g, p), [open_filter, resonance_up]),
    ("tex_cloud", "Ambient", "Experimental", lambda g, p: hold(g, p), [to_grains, reverb_grows]),
    ("rhy_gate", "Trance", "Classic", lambda g, p: chords(g, p), [gate_opens, open_filter]),
    ("rhy_bowshots", "Cinematic", "Classic", one_key(57), [swell_up, reverb_grows]),
    (None, "", "", tutti, [effort_up, reverb_grows], "Strings and Full Choir"),
]

def clock(t): return f"{int(t // 60)}:{int(t % 60):02d}"

script, timings = [], []
for i, row in enumerate(PLAN):
    recipe, genre, character, play, moves = row[:5]
    sound = find(recipe, genre, character, row[5] if len(row) > 5 else None)
    g = Seg(sound, i * SEG)
    play(g, PROGS[i % len(PROGS)])
    for move in moves: move(g)
    if g.val("bowOn") > .5: g.says.insert(0, "one held key, Bowshots plays the phrase")
    ring = RING if i + 1 < len(PLAN) else 7.0
    script.append(f"seg {g.start:g} {SEG:g} {ring:g} {BPM} |{sound.name}")
    script += g.lines
    says = "; ".join(g.says)
    timings.append(f"{clock(g.start)}  {sound.name}  ({sound.category}, {sound.genre}, {sound.character}): {says[0].upper() + says[1:]}.")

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
total = len(PLAN) * SEG + 7.0
head = [f"Jousimies demo reel: {len(PLAN)} factory presets, {clock(total)}", "Every sound is the synth itself, one preset at a time, with the knobs named below moving while it plays.", ""]
open(base + "-timings.txt", "w").write("\n".join(head + timings) + "\n")
print(f"{len(PLAN)} sounds, {clock(total)}, {loud:.1f} LUFS before, gain {gain:+.1f} dB")
