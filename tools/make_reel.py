#!/usr/bin/env python3
"""The demo reel: 37 factory presets, eight seconds each, one at a time while its knobs move
(filter, XY pad, vowels, the Strings panel, envelopes, effects, per-note slides and pressure),
each ringing out under the next. Every sound is Jousimies itself; nothing is added but level.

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

MELODY = [(69, 1.5), (72, .5), (76, 1.5), (74, .5), (72, 1), (71, 1), (69, 2), (67, 1.5), (69, .5), (72, 1.5), (76, .5), (79, 2), (76, 2)]   # A minor, 16 beats
def melody(g, octave=0, vel=.82, slides=True, vibrato=True):
    """One line with scoops into the notes, slides between some of them and pressure on the long ones."""
    t = 0.0
    for i, (key, beats) in enumerate(MELODY):
        length = beats * BEAT
        n = g.note(t, length - .03, key + octave, vel)
        if slides and i % 3 == 0: g.bend(n, t, t + .09, -2.0, 0.0)                      # a scoop up into the note
        if slides and i + 1 < len(MELODY) and beats >= 1.5:                              # the end of a long note slides to the next
            g.bend(n, t + length - .16, t + length - .03, 0.0, MELODY[i + 1][0] - key)
        if vibrato and beats >= 1.5: g.press(n, t + length * .35, t + length * .8, 0.0, .85)
        t += length

# ---- Moves: what the knobs do while it plays ------------------------------------------------
def open_filter(g, lo=.45, hi=2.4, t0=0, t1=SEG * .85):
    c = g.val("cutoff"); g.ramp("cutoff", t0, t1, c * lo, c * hi); g.say("the filter opens")
def close_open(g):
    c = g.val("cutoff"); g.ramp("cutoff", 0, SEG * .45, c * 1.6, c * .4); g.ramp("cutoff", SEG * .45, SEG * .9, c * .4, c * 2.2); g.say("the filter closes and opens again")
def ensemble_in(g):
    g.ramp("ensMix", 0, SEG * .5, 0.0, g.val("ensMix")); g.say("the triple ensemble comes in")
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
def swell_up(g):
    g.ramp("bowSwell", 0, SEG * .8, .1, .95); g.say("Swell rises")

# ---- The reel ------------------------------------------------------------------------------
PLAN = [   # recipe, genre, character, playing, moves
    ("str_machine", "Pop", "Classic", lambda g, p: chords(g, p), [ensemble_in, open_filter], "Solina Strings 77"),
    ("str_section", "Cinematic", "Classic", lambda g, p: chords(g, p), [bow_up, vibrato_in]),
    ("str_chamber", "Pop", "Classic", lambda g, p: chords(g, p, octave=12), [section_grows, brighter]),
    ("str_low", "Cinematic", "Classic", lambda g, p: chords(g, p, octave=0, wide=False), [open_filter, drive_up]),
    ("str_high", "Ambient", "Classic", lambda g, p: chords(g, p, octave=24, wide=False), [grains_in, reverb_grows]),
    ("str_staccato", "House", "Classic", lambda g, p: stabs(g, p), [deeper_envelope, echo_throw]),
    ("str_tremolo", "Cinematic", "Classic", lambda g, p: chords(g, p), [open_filter, reverb_grows]),
    ("str_swell", "Ambient", "Morphing", lambda g, p: hold(g, p), [size_shift]),
    ("choir_aah", "Cinematic", "Classic", lambda g, p: chords(g, p), [vowel_walk, effort_up]),
    ("choir_ooh", "Pop", "Classic", lambda g, p: chords(g, p), [mouth_opens, reverb_grows]),
    ("choir_boys", "Ambient", "Classic", lambda g, p: chords(g, p, octave=24, wide=False), [human_up, reverb_grows]),
    ("choir_monks", "Cinematic", "Classic", lambda g, p: hold(g, p, octave=0), [vowel_walk, effort_up]),
    ("choir_envelope", "Pop", "Classic", lambda g, p: chords(g, p, length=BAR / 2), [effort_up]),
    ("choir_stab", "House", "Classic", lambda g, p: stabs(g, p, hits=(0, 1.5, 2.25, 3), length=.3), [echo_throw]),
    ("choir_talk", "Trance", "Classic", lambda g, p: chords(g, p), [mouth_opens, echo_throw]),
    ("choir_ensemble", "Cinematic", "Classic", lambda g, p: chords(g, p), [to_voices, reverb_grows]),
    ("pad_warm", "Pop", "Classic", lambda g, p: chords(g, p), [close_open, detune_spreads]),
    ("pad_sweep", "Trance", "Unique", lambda g, p: chords(g, p), [resonance_up, deeper_envelope]),
    ("pad_glass", "Ambient", "Classic", lambda g, p: hold(g, p, octave=12), [to_grains], "Glass Pad"),
    ("pad_dark", "Cinematic", "Morphing", lambda g, p: hold(g, p, octave=0), [open_filter]),
    ("pad_tape", "Ambient", "Classic", lambda g, p: chords(g, p), [drive_up, close_open]),
    ("pad_vox", "Ambient", "Classic", lambda g, p: chords(g, p), [to_choir, vowel_walk]),
    ("pad_pump", "House", "Classic", lambda g, p: chords(g, p), [pump_in, open_filter]),
    ("brass_swell", "Cinematic", "Classic", lambda g, p: chords(g, p, octave=12), [deeper_envelope, drive_up]),
    ("brass_stab", "House", "Classic", lambda g, p: stabs(g, p, hits=(0, 1.5, 2.25, 3)), [open_filter, echo_throw]),
    ("lead_sing", "Trance", "Classic", lambda g, p: melody(g), [open_filter, echo_throw]),
    ("lead_bowed", "Cinematic", "Classic", lambda g, p: melody(g, octave=-12), [bow_up, reverb_grows]),
    ("lead_vox", "Pop", "Classic", lambda g, p: melody(g, slides=False), [reverb_grows]),
    ("pluck_synth", "Trance", "Classic", lambda g, p: arp(g, p), [longer, open_filter]),
    ("pluck_bell", "Ambient", "Classic", lambda g, p: arp(g, p, step=.5), [grains_in, reverb_grows]),
    ("pluck_pizz", "Cinematic", "Classic", lambda g, p: arp(g, p, octave=12, step=.5), [size_shift, longer]),
    ("keys_organ", "House", "Classic", lambda g, p: stabs(g, p, hits=(0, .5, 1.5, 2, 3), length=.3), [open_filter, drive_up]),
    ("bass_growl", "Trance", "Classic", lambda g, p: bassline(g, p), [open_filter, resonance_up]),
    ("bass_pluck", "House", "Classic", lambda g, p: bassline(g, p), [deeper_envelope, longer]),
    ("tex_cloud", "Ambient", "Experimental", lambda g, p: hold(g, p), [to_grains, reverb_grows]),
    ("rhy_gate", "Trance", "Classic", lambda g, p: chords(g, p), [gate_opens, open_filter]),
    ("rhy_bowshots", "Cinematic", "Classic", lambda g, p: g.note(0, SEG - .3, 57, .8), [swell_up, reverb_grows]),
]

def clock(t): return f"{int(t // 60)}:{int(t % 60):02d}"

script, timings = [], []
for i, row in enumerate(PLAN):
    recipe, genre, character, play, moves = row[:5]
    sound = find(recipe, genre, character, row[5] if len(row) > 5 else None)
    g = Seg(sound, i * SEG)
    play(g, PROGS[i % len(PROGS)])
    for move in moves: move(g)
    if sound.recipe == "rhy_bowshots": g.says.insert(0, "one held key, Bowshots plays the phrase")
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
