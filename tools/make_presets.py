#!/usr/bin/env python3
"""Writes the factory presets: Presets/Factory.jbank, the bank compiled into the plug-in.

    python3 tools/make_presets.py Presets                 # write the bank
    python3 tools/make_presets.py Presets --level TOOL    # ... and level it: TOOL is the built
                                                          # tools/preset_stats.cpp (see its header);
                                                          # --only "Acoustic Strings" levels one category,
                                                          # --last 30 only the last thirty of the bank,
                                                          # --alive only the choirs and chants that bring_alive changes
    python3 tools/make_presets.py Presets --list FILE     # ... and list the Acoustic Strings: where each
                                                          # one starts and what was moved from there

1,275 presets. The first 900 are 180 for each genre (Trance, House, Ambient, Cinematic, Pop), the
same instrument categories in every genre, and in every genre a third Classic, a third Morphing (a
classic sound that moves by itself), a sixth Unique and a sixth Experimental. The 180 of Acoustic
Strings follow them, spread the same way, then forty choirs, eight for each genre, the 84 of the
category Chants: sixty, twelve for each, and 24 whose words go by the colour of a note, and thirty
choirs that hold a vowel with the voices of the chants, six for each. Then "Intelligent Strings",
whose players read the notes, and the forty Performance Strings, each made for one job (PERFORMANCE).

One of the 900 is made by a recipe (a kind of sound: a string machine, a bowed section, a monk
choir ...) from a seed that depends only on its place, so the same presets come out every time. The
genre bends the recipe (brightness, speed, space), the character adds what its name says. All of
them but the choirs must stay value for value what they are (render test 25). Forty were made anew
for 0.8.0 (ANEW), with the owner's yes, and stay what they are since. The Acoustic Strings,
the forty choirs, the chants and the held choirs are rows of code, one for each preset, further down. Levels come from
tools/preset_trims.json, which --level rewrites from measurements. Edit recipes and rows here,
never the bank.
"""
import sys, os, re, json, random, hashlib, shutil, subprocess, tempfile
from xml.sax.saxutils import escape
import bowshots_parts

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
TRIMS = os.path.join(HERE, "preset_trims.json")
TARGET_DB = -20.0          # the loudest 0.2 s of a held C minor chord
CLOSE_DB = 0.3             # near enough to leave alone

GENRES = ["Trance", "House", "Ambient", "Cinematic", "Pop"]
CATEGORIES = [("Strings", 40), ("Pads", 36), ("Choirs", 28), ("Brass", 12), ("Leads", 14),
              ("Keys & Plucks", 18), ("Basses", 10), ("Textures", 12), ("Rhythmic", 10)]   # 180 per genre
CHARACTERS = ["Classic", "Morphing", "Classic", "Morphing", "Unique", "Experimental"]     # 2 : 2 : 1 : 1

# ---- What the plug-in knows ------------------------------------------------------------------
LFO1, LFO2, MODENV, VEL, PRESSURE, SLIDE, WHEEL, KEYTRACK, RANDOM, FILTENV, AMPENV = range(1, 12)
CUTOFF, RESO, PITCH, PAN, VOLUME, DRIFT, VOWEL, GRANPOS, GRANMIX, ENSMIX, XYX, XYY = range(1, 13)
SINE, TRI, SAWUP, SAWDOWN, SQUARE, SANDH, SMOOTH = range(7)
A_, E_, I_, O_, U_, AE_, OE_, Y_, ER_, MM_ = range(10)
VOWEL_NAMES = ["A", "E", "I", "O", "U", "AE", "OE", "Y", "ER", "MM"]
BARS8, BARS4, BARS2, BAR1, D2, D4, D8, D16 = range(8)          # LFO sync divisions
DIST = ["Warm", "Hard", "Fold", "Tube", "Tape", "Diode", "Overdrive", "Fuzz", "Octave", "Zigzag",
        "Bitcrush", "Lo-fi", "Console", "Transformer", "Exciter", "Rectify", "Bias", "Squash"]
CHORUS = ["Wide", "June I", "June II", "June I+II", "Jove 4", "Solana", "Polyhex", "C-sharp 80", "Space D"]
GATE_PATTERNS = {
    "Classic 16ths": [1,0,1,0, 1,0,1,0, 1,0,1,0, 1,0,1,0],
    "Trance Drive":  [1,0,1,1, 0,1,0,1, 1,0,1,1, 0,1,1,0],
    "Offbeat":       [0,0,1,0, 0,0,1,0, 0,0,1,0, 0,0,1,0],
    "Pump":          [.1,.45,.8,1, .1,.45,.8,1, .1,.45,.8,1, .1,.45,.8,1],
    "Gallop":        [1,0,1,1, 1,0,1,1, 1,0,1,1, 1,0,1,1],
    "Dotted 3-3-2":  [1,0,0,1, 0,0,1,0, 1,0,0,1, 0,0,1,0],
    "Broken Beat":   [1,0,0,1, 0,1,0,0, 1,0,1,0, 0,1,0,1],
    "Stutter":       [1,1,1,1, 0,0,0,0, 1,0,1,0, 1,1,0,0],
    "Half Time":     [1,1,1,0, 0,0,0,0, 1,1,1,0, 0,0,0,0],
    "Accents":       [1,.3,.6,.3, 1,.3,.6,.3, 1,.3,.6,.3, 1,.3,.6,.3],
    "Build Up":      [.1,0,.2,0, .3,0,.4,.2, .5,.3,.6,.4, .8,.6,.9,1],
    "Morse":         [1,0,1,1, 1,0,1,0, 0,1,1,1, 0,1,0,0],
    "Swell Pulse":   [.2,.4,.6,.8, 1,.8,.6,.4, .2,.4,.6,.8, 1,.8,.6,.4],
    "Ghost Notes":   [1,.25,.25,1, .25,.25,1,.25, 1,.25,.25,1, .25,1,.25,.25],
}

# Ranges of the synth's own parameters (the effects' come from FxParams.h), to catch a slip here.
RANGES = dict(sawLevel=(0, 1), subLevel=(0, 1), detune=(0, 12), drift=(0, 1), cutoff=(40, 18000), resonance=(0, .2), keyTrack=(0, 1),
    filterEnvAmt=(0, 5), fAttack=(.005, 5), fDecay=(.01, 5), fSustain=(0, 1), fRelease=(.05, 8),
    ampAttack=(.005, 5), ampDecay=(.01, 5), ampSustain=(0, 1), ampRelease=(.05, 8), velSens=(0, 1),
    ensMix=(0, 1), ensRate=(.05, 1.2), ensDepth=(1, 4), mpeEnabled=(0, 1), bendRange=(1, 96), masterBend=(0, 24),
    atCutoff=(0, 4), atVibrato=(0, 50), timbreCutoff=(0, 3), vibratoRate=(3, 8),
    granMix=(0, .4), grainSize=(.2, .5), granPitch=(-24, 12), granDensity=(2, 8), granSpread=(.1, 1.5),
    choirOn=(0, 1), vowelA=(0, 9), vowelB=(0, 9), vowelMorph=(0, 1), vowelLfoRate=(.05, .2), vowelLfoDepth=(0, 1),
    choirAir=(0, 1), choirTone=(1000, 12000), choirVibrato=(0, 20), xyX=(0, 1), xyY=(0, 1),
    modEnvA=(.001, 8), modEnvD=(.01, 8), modEnvS=(0, 1), modEnvR=(.01, 8),
    gateOn=(0, 1), gateDiv=(0, 7), gateSteps=(1, 16), gateDepth=(0, 1), gateLength=(.05, 1), gateSwing=(0, .5),
    gateAttack=(.5, 100), gateRelease=(1, 500),
    bowOn=(0, 1), bowPhrase=(0, 4095), bowRate=(0, 2), bowSwell=(0, 1), bowLegato=(.25, 1.25), bowOctave=(-2, 2), bowLatch=(0, 1),
    bowFlair=(0, 1), bowSeed=(1, 999),
    spread=(0, 1), saturation=(0, 12), outputGain=(-24, 6), vowelEnvSrc=(0, 3), vowelEnvAmt=(-1, 1),
    strSection=(0, 1), strBow=(0, 1), strBody=(0, 1), strBright=(0, 1), strSize=(0, 1), strVibrato=(0, 1),
    choirEngine=(0, 1), voiceSingers=(1, 6), voiceEffort=(0, 1), voiceBreath=(0, 1), voiceHuman=(0, 1), voiceSize=(-1, 1),
    voiceConsonant=(0, 14), voiceConStrength=(0, 1), voiceGender=(0, 3), voiceMouth=(0, 1), voiceVibVar=(0, 1), voiceQuality=(0, 2),
    voiceSection=(0, 16), voiceStage=(0, 1), voiceNose=(0, 1), voiceModel=(0, 1),
    voiceChant=(1, 101), voiceChantPace=(0, 6), voiceChantLength=(0, 1), voiceChantKeys=(0, 1), voiceRobot=(0, 1), voiceType=(0, 7), voiceRegister=(0, 6),
    voiceWordsBy=(0, 2),
    stringEngine=(0, 1), acPlayers=(1, 6), acBow=(0, 1), acPosition=(0, 1), acVibrato=(0, 1), acHuman=(0, 1), acSize=(-1, 1), acMute=(0, 1),
    acRosin=(0, 1), acMachine=(0, 1), acArticulation=(0, 8), acFrill=(0, 9), acFrillAmount=(0, 1), acInstrument=(0, 4), acQuality=(0, 2),
    acMovement=(0, 1), acTexture=(0, 1), acStrings=(0, 3), acViolin=(0, 2), acSolo=(0, 1),
    acLength=(0, 1), acKnock=(0, 1), acSection=(0, 16), acStage=(0, 1),
    acLowStrings=(0, 1), acLegato=(0, 1), acSoftStarts=(0, 1),
    acIntelligent=(0, 1), acStrokeSense=(0, 1), acGlide=(0, 1), acVibratoDelay=(.15, .6), acIntonation=(0, 1),
    acAutoShort=(0, 15), acAutoLengths=(0, 1), acAutoTremolo=(0, 1), acPlainAt=(.2, .95),
    acBody=(0, 1), acTremoloDepth=(0, 1), acAlive=(0, 1), acFallAfter=(0, .8), acFrillSpeed=(0, 1),
    voiceAlive=(0, 1), voiceVibSpeed=(.5, 2), voiceVibBuild=(0, 2), voiceDetail=(0, 1), bowAuto=(0, 2),
    voiceCry=(0, 5), voiceCrySays=(0, 11), voiceCryPeople=(1, 24), voiceCrySinger=(1, 64), voiceCryWomen=(0, 1), voiceCryGrit=(0, 1), voiceCryScoop=(0, 1), voiceCryFall=(0, 1), voiceCryFierce=(0, 1), voiceCrySteady=(0, 1), voiceCryDiction=(0, 1),
    hitChord=(0, 5), hitOneShot=(0, 1), hitTail=(0, 1),
    **{f"bowL{n}{k}": r for n in range(1, 5) for k, r in dict(To=(0, 11), Shape=(0, 5), Over=(0, 5), Amt=(-1, 1)).items()})
for _i in range(1, 17): RANGES[f"acLane{_i}"] = (0, 31)
for _e in ("amp", "f", "mod"):
    for _s in "ADR": RANGES[f"{_e}Curve{_s}"] = (-1, 1)
for _i in (1, 2):
    RANGES.update({f"lfo{_i}Shape": (0, 6), f"lfo{_i}Rate": (.01, 20), f"lfo{_i}Sync": (0, 1), f"lfo{_i}Div": (0, 13)})
for _i in range(1, 9):
    RANGES.update({f"mod{_i}Src": (0, 11), f"mod{_i}Dst": (0, 14), f"mod{_i}Amt": (-1, 1)})
for _i in range(1, 17): RANGES[f"gateStep{_i}"] = (0, 1)
for _i in range(2, 17): RANGES[f"voiceChant{_i}"] = (1, 101)
for _m in re.finditer(r'\{ "(fx\w+)",[^}]*?FxKind::\w+,\s*([-\d.]+)f?,\s*([-\d.]+)f?,', open(os.path.join(ROOT, "Source/DSP/FxParams.h")).read()):
    RANGES[_m.group(1)] = (float(_m.group(2)), float(_m.group(3)))
for _id in ("fxDistOn", "fxPhOn", "fxChOn", "fxDlOn", "fxRvOn", "fxCompOn"): RANGES[_id] = (0, 1)

BASE = dict(sawLevel=1.0, subLevel=0.15, detune=6.0, drift=0.5, cutoff=3500, resonance=0.08, keyTrack=0.4, filterEnvAmt=0.8,
    fAttack=0.3, fDecay=0.8, fSustain=0.5, fRelease=1.2, ampAttack=0.25, ampDecay=0.3, ampSustain=0.8, ampRelease=1.0,
    velSens=0.4, ensMix=0.5, ensRate=0.2, ensDepth=2.5, mpeEnabled=1, bendRange=48, masterBend=2, atCutoff=1.5,
    atVibrato=15, timbreCutoff=1.0, vibratoRate=5.0, spread=0.3, saturation=2.5, outputGain=0.0,
    granMix=0.0, grainSize=0.35, granPitch=-12, granDensity=6, granSpread=0.6,
    choirOn=0, vowelA=0, vowelB=3, vowelMorph=0.5, vowelLfoRate=0.1, vowelLfoDepth=0.3, choirAir=0.35, choirTone=6000, choirVibrato=8,
    xyX=0.5, xyY=0.5, gateOn=0, bowOn=0, strSection=0.5, strBow=0.0, strBody=0.0, strBright=0.5, strSize=0.5, strVibrato=0.0,
    # the Voices engine (0.5.0): off, and at its defaults, unless a recipe turns it on
    choirEngine=0, voiceSingers=4, voiceEffort=0.5, voiceBreath=0.3, voiceHuman=0.5, voiceSize=0.0, voiceConsonant=0,
    voiceConStrength=0.7, voiceGender=0, voiceMouth=0.5, voiceVibVar=0.5, voiceQuality=1)

GLUE = dict(zip(["fxCPush", "fxCMix", "fxCLow", "fxCHigh", "fxCKnee", "fxCOut",
                 "fxC1Thr", "fxC1Ratio", "fxC1Att", "fxC1Rel", "fxC1Up", "fxC1Gain",
                 "fxC2Thr", "fxC2Ratio", "fxC2Att", "fxC2Rel", "fxC2Up", "fxC2Gain",
                 "fxC3Thr", "fxC3Ratio", "fxC3Att", "fxC3Rel", "fxC3Up", "fxC3Gain"],
                [0, 1, 120, 2500, 12, 3.5, -15, 2, 30, 200, 0, 0, -16, 2, 30, 180, 0, 0, -20, 2, 15, 120, 0, 0]))

# What a genre does to any recipe: how bright, how slow, how much space, how long the reverb.
GENRE = {
    "Trance":    dict(bright=+0.45, slow=0.9,  wet=1.05, decay=(3.0, 6.0),  delay=0.6,  times=[3, 3, 2, 5],  lfo=[BARS4, BARS4, BARS2]),
    "House":     dict(bright=+0.25, slow=0.6,  wet=0.6,  decay=(1.4, 2.8),  delay=0.35, times=[2, 5, 3],     lfo=[BARS4, BARS2, BAR1]),
    "Ambient":   dict(bright=-0.15, slow=1.9,  wet=1.6,  decay=(6.0, 15.0), delay=0.5,  times=[6, 7, 5],     lfo=None),
    "Cinematic": dict(bright=-0.35, slow=1.35, wet=1.25, decay=(3.5, 8.0),  delay=0.15, times=[5, 7],        lfo=None),
    "Pop":       dict(bright=+0.10, slow=0.85, wet=0.75, decay=(1.8, 3.5),  delay=0.3,  times=[2, 5, 3],     lfo=None),
}

# ---- Words for names -------------------------------------------------------------------------
GENRE_WORDS = {
    "Trance": "Uplift Sunrise Anthem Euphoria Horizon Aurora Zenith Voyager Nebula Afterglow Laser Stratos Dawn Altitude Velocity "
              "Supernova Daybreak Lightyear Prism Summit Arena Stardust Radiant Orbit Skyward Elysium Solstice Mirage Nova Pulsar "
              "Ascend Beacon Quasar Halcyon Infinity Mainstage Skydive Solar Cosmic Vortex Tidal Liftoff Epic Neon Polaris".split(),
    "House":  "Disco Velvet Rooftop Deep Loft Garage Sunset Poolside Boogie Filter Soulful Midnight Warehouse Groove Balearic "
              "Mirrorball Uptown Basement Jackin Paradise Vinyl Afterhours Lounge Terrace Shuffle Swing Cocktail Downtown Funky "
              "Marble Daylight Weekend Tropic Studio Parquet Dusty Smoky Sunday Backroom Gold Satin Cabana Classic Dub Night".split(),
    "Ambient": "Drift Mist Glacier Dusk Cloud Stillness Lumen Halo Moss Aether Floating Hush Fog Tundra Lagoon Sleep Weightless "
               "Polar Solace Meadow Distant Ocean Ember Twilight Snowfall Breath Haze Lichen Tideline Slow Quiet Pale Hollow Soft "
               "Faraway Nimbus Dew Frost Willow Lantern Harbour Aurora Inland Overcast Petal".split(),
    "Cinematic": "Noir Empire Frontier Requiem Tension Trailer Heroic Shadow Odyssey Fallen Kingdom Overture Suspense Storm Titan "
                 "Legend Elegy Citadel Exodus Vista Battle Wasteland Prophecy Monolith Vigil Saga Ashes Cathedral Eclipse Dread "
                 "Valor Abyss Solemn Ruin Oracle Tempest Verdict Outpost Lament Crown Iron Obsidian Winter Exile Dynasty".split(),
    "Pop":    "Radio Bright Sweet Summer Candy Hook Chart Polaroid Heartbeat Daydream Bubble Smooth Ballad Chorus Indie Retro "
              "Pastel Starlet Glow Postcard Silk Cherry Moonlight Sugar Sparkle Crush Honey Prom Rollerskate Cassette Lipstick "
              "Popcorn Sunny Dreamy Lovers Teenage Glitter Mixtape Holiday Friday Diary Arcade Blush Pocket Stereo".split(),
}
CHAR_WORDS = {
    "Classic":  "Classic Vintage Warm Pure Golden Analog Mellow Open Clear Honest Simple True Plain Faithful Grand Silver Old-School Noble".split(),
    "Morphing": "Shifting Evolving Unfolding Blooming Turning Wandering Breathing Drifting Morphing Waking Rising Flowing Changing "
                "Moving Rolling Swaying Restless Tidal".split(),
    "Unique":   "Curious Odd Rare Bespoke Signature Peculiar Secret Hidden Strange Hybrid Crossed Twin Painted Carved Woven Uncommon".split(),
    "Experimental": "Broken Mutant Alien Glitch Warped Fractured Feral Lab Anomaly Static Haunted Melted Scrambled Unstable Bent "
                    "Rogue Radioactive Twisted".split(),
}

def clamp(v, lo, hi): return max(lo, min(hi, v))

class Rng(random.Random):
    def u(self, lo, hi): return lo + (hi - lo) * self.random()
    def lg(self, lo, hi): return lo * (hi / lo) ** self.random()
    def pick(self, seq): return seq[int(self.random() * len(seq)) % len(seq)]
    def chance(self, p): return self.random() < p

def rng_for(*key):
    return Rng(int(hashlib.sha1("|".join(map(str, key)).encode()).hexdigest()[:12], 16))

class Sound:
    """One preset in the making."""
    def __init__(self, r, genre, category, t):
        self.r, self.genre, self.category, self.t = r, genre, category, t
        self.g = GENRE[genre]
        self.p = dict(BASE)
        self.what = ""            # the first sentence of the description
        self.notes = []           # more sentences
        self.tips = []            # how to play it
        self.nouns = ["Sound"]
        self.mods = 0
        self.lfos = 0
        self.full = False         # True: keep its bass (basses, a few big pads)
        self.fx_order = None

    def set(self, **kw): self.p.update(kw)

    def cut(self, lo, hi):
        """A cutoff between lo and hi by this preset's place among its kind, bent by the genre."""
        return clamp(lo * (hi / lo) ** self.t * 2 ** (self.g["bright"] * 0.6), 60, 16000)

    def slow(self, seconds): return seconds * self.g["slow"]

    def mod(self, src, dst, amt):
        if self.mods >= 8: return False
        self.mods += 1
        self.p.update({f"mod{self.mods}Src": src, f"mod{self.mods}Dst": dst, f"mod{self.mods}Amt": amt})
        return True

    def lfo(self, shape, rate=None, div=None):
        """Takes the next free LFO. Returns its source number, or None when both are taken."""
        if self.lfos >= 2: return None
        self.lfos += 1
        i = self.lfos
        self.p[f"lfo{i}Shape"] = shape
        if div is not None: self.p.update({f"lfo{i}Sync": 1, f"lfo{i}Div": div})
        else:               self.p.update({f"lfo{i}Sync": 0, f"lfo{i}Rate": rate})
        return i

    def slow_lfo(self, shape=None):
        """A slow LFO: in time with the song in dance genres, free elsewhere."""
        r = self.r
        shape = shape if shape is not None else r.pick([SINE, TRI, SMOOTH])
        if self.g["lfo"] and r.chance(0.6): return self.lfo(shape, div=r.pick(self.g["lfo"]))
        return self.lfo(shape, rate=r.lg(0.06, 0.25))

    def lowcut(self, hz, shelf=0.0):
        """Room for the bass and the kick: a low cut, and a shelf down in the low mids if asked."""
        self.set(fxEOn=1, fxELoCut=hz)
        if shelf: self.set(fxELoF=self.r.u(180, 260), fxELoG=-shelf)

    def space(self, amount=1.0, delay=1.0):
        r, g = self.r, self.g
        big = self.genre in ("Ambient", "Cinematic")
        self.set(fxRvOn=1, fxRvMix=clamp(r.u(.14, .24) * g["wet"] * amount, 0.03, 0.55),
                 fxRvSize=r.u(.7, 1.0) if big else r.u(.5, .8), fxRvDecay=r.lg(*g["decay"]),
                 fxRvDamp=r.u(.35, .65), fxRvAir=r.u(0, .4))
        if delay > 0 and r.chance(g["delay"] * delay):
            self.set(fxDlOn=1, fxDlTime=r.pick(g["times"]), fxDlFeed=r.u(.25, .5), fxDlMix=clamp(r.u(.1, .2) * amount, 0, .3),
                     fxDlRoute=r.pick([0, 0, 1]), fxDlFilter=r.pick([0, 3, 1]), fxDlCut=r.lg(400, 900), fxDlTone=r.u(.4, .7))
            if self.p["fxDlFilter"] == 1: self.p["fxDlCut"] = r.lg(2000, 5000)

    def chorus(self, kind, mix=None):
        r = self.r
        self.set(fxChOn=1, fxChType=CHORUS.index(kind), fxChRate=r.lg(.25, .9), fxChDepth=r.u(.35, .65), fxChMix=mix or r.u(.3, .5))

    def phaser(self, depth=None, mix=None):
        r = self.r
        self.set(fxPhOn=1, fxPhRate=r.lg(.05, .3), fxPhDepth=depth or r.u(.6, .9), fxPhFeed=r.u(.3, .65), fxPhPan=0.0, fxPhMix=mix or r.u(.35, .55))

    def dist(self, kind, drive, mix, tone=None):
        self.set(fxDistOn=1, fxDistType=DIST.index(kind), fxDistDrive=drive, fxDistTone=tone or self.r.u(.5, .8), fxDistMix=mix, fxDistGain=-2.0)

    def glue(self, out=None):
        self.set(fxCompOn=1, **GLUE)
        if out is not None: self.p["fxCOut"] = out      # short sounds need the make-up gain

    def gate(self, pattern, div=2, depth=1.0, length=0.6, swing=0.0, attack=3.0, release=40.0, steps=16):
        self.set(gateOn=1, gateDiv=div, gateSteps=steps, gateDepth=depth, gateLength=length, gateSwing=swing, gateAttack=attack, gateRelease=release,
                 **{f"gateStep{i + 1}": v for i, v in enumerate(GATE_PATTERNS[pattern])})

    def choir(self, a, b, y, morph=0.5):
        self.set(choirOn=1, vowelA=a, vowelB=b, xyY=y, vowelMorph=morph)

    def wheel_opens(self, amount=None):
        if self.mod(WHEEL, CUTOFF, amount or self.r.u(.15, .3)): self.tips.append("The mod wheel opens the filter")

# ==============================================================================================
# Recipes. Each fills a Sound: its parameters, what it is, and nouns for its name.
# ==============================================================================================
def env(s, attack, release, sustain=None, decay=None):
    r = s.r
    s.set(ampAttack=attack, ampRelease=release, ampSustain=sustain if sustain is not None else r.u(.82, .95),
          ampDecay=decay if decay is not None else r.u(.3, .6))

def fenv(s, amount, attack, decay, sustain, release=None):
    s.set(filterEnvAmt=amount, fAttack=attack, fDecay=decay, fSustain=sustain, fRelease=release if release is not None else s.p["ampRelease"])

# ---- Strings ---------------------------------------------------------------------------------
def str_machine(s):
    r = s.r
    s.set(strSection=r.u(.5, .9), strBody=r.u(0, .2), strBright=r.u(.45, .7), strSize=r.u(.35, .6), subLevel=r.u(.04, .16),
          detune=r.u(5, 8), drift=r.u(.35, .6), cutoff=s.cut(2600, 8500), resonance=r.u(.03, .09), keyTrack=r.u(.4, .6),
          velSens=r.u(.2, .4), ensMix=r.u(.65, .95), ensRate=r.u(.14, .34), ensDepth=r.u(2.6, 3.6), spread=r.u(.3, .6), saturation=r.u(1.5, 3.5))
    env(s, s.slow(r.u(.06, .28)), s.slow(r.u(.7, 1.6)))
    fenv(s, r.u(.5, 1.3), r.u(.08, .4), r.u(.6, 1.6), r.u(.5, .8))
    s.lowcut(r.u(95, 140), shelf=r.u(1.5, 3.5)); s.space(.9); s.wheel_opens()
    s.what = "A string machine through the triple ensemble"
    s.nouns = ["String Machine", "Ensemble Strings", "Poly Strings", "String Ensemble", "Stringer", "Solina", "Machine Strings", "Omni Strings"]

def str_section(s):
    r = s.r
    s.set(strSection=r.u(.72, 1), strBow=r.u(.3, .7), strBody=r.u(.4, .8), strBright=r.u(.4, .7), strSize=r.u(.35, .7), strVibrato=r.u(.2, .6),
          subLevel=r.u(0, .1), detune=r.u(5, 9), drift=r.u(.5, .8), cutoff=s.cut(1900, 5200), resonance=r.u(.03, .08), keyTrack=r.u(.5, .7),
          velSens=r.u(.4, .65), ensMix=r.u(.22, .5), ensRate=r.u(.1, .22), ensDepth=r.u(2, 3), spread=r.u(.5, .85), saturation=r.u(1, 3),
          atVibrato=r.u(15, 30), vibratoRate=r.u(4.8, 5.8))
    env(s, s.slow(r.u(.14, .45)), s.slow(r.u(.8, 1.8)))
    fenv(s, r.u(.9, 1.8), s.slow(r.u(.25, .7)), r.u(1.0, 2.2), r.u(.45, .7))
    s.lowcut(r.u(85, 130), shelf=r.u(2, 4)); s.space(1.0, delay=.4)
    s.mod(VEL, CUTOFF, r.u(.1, .2)); s.tips.append("Play harder for a brighter bow; pressure adds vibrato")
    s.what = "A bowed string section with a wooden body"
    s.nouns = ["String Section", "Orchestra Strings", "Bowed Section", "Violins", "Section", "Concert Strings", "Strings", "Arco Strings"]

def str_chamber(s):
    r = s.r
    s.set(strSection=r.u(.05, .4), strBow=r.u(.5, .9), strBody=r.u(.6, 1), strBright=r.u(.35, .7), strSize=r.u(.3, .75), strVibrato=r.u(.45, .9),
          subLevel=0, detune=r.u(2, 5), drift=r.u(.5, .8), cutoff=s.cut(2000, 5500), resonance=r.u(.04, .1), keyTrack=r.u(.55, .8),
          velSens=r.u(.5, .75), ensMix=r.u(0, .22), spread=r.u(.15, .4), saturation=r.u(1, 2.5), atVibrato=r.u(20, 35), vibratoRate=r.u(5, 6))
    env(s, r.u(.07, .22), r.u(.5, 1.1))
    fenv(s, r.u(1, 2), r.u(.1, .35), r.u(.8, 1.6), r.u(.5, .7))
    s.lowcut(r.u(80, 120), shelf=r.u(1, 3)); s.space(.9, delay=.3)
    s.mod(VEL, CUTOFF, r.u(.12, .22)); s.tips.append("A few players, close up: velocity is the bow, pressure the vibrato")
    s.what = "A small group of bowed strings, almost dry"
    s.nouns = ["Chamber Strings", "Quartet", "Solo Strings", "Trio", "Chamber", "Duo Strings", "Desk Strings", "Small Section"]

def str_low(s):
    r = s.r
    s.set(strSection=r.u(.6, 1), strBow=r.u(.4, .8), strBody=r.u(.5, .9), strBright=r.u(.3, .55), strSize=r.u(.82, 1), strVibrato=r.u(.15, .5),
          subLevel=r.u(.15, .4), detune=r.u(4, 7), drift=r.u(.4, .7), cutoff=s.cut(800, 2400), resonance=r.u(.05, .1), keyTrack=r.u(.6, .8),
          velSens=r.u(.5, .7), ensMix=r.u(.3, .6), ensRate=r.u(.1, .2), ensDepth=r.u(2, 2.8), spread=r.u(.3, .6), saturation=r.u(2.5, 5), atVibrato=r.u(15, 25))
    env(s, s.slow(r.u(.15, .4)), s.slow(r.u(.9, 1.6)))
    fenv(s, r.u(.9, 1.6), r.u(.2, .5), r.u(.9, 1.6), r.u(.5, .7))
    s.lowcut(r.u(40, 60)); s.full = True; s.space(.9, delay=.2); s.wheel_opens()
    s.what = "Low strings, cellos and basses, with weight"
    s.nouns = ["Cellos", "Low Strings", "Celli", "Basses", "Cello Section", "Contrabass", "Deep Strings", "Low Section"]

def str_high(s):
    r = s.r
    s.set(strSection=r.u(.6, 1), strBow=r.u(.15, .5), strBody=r.u(.2, .5), strBright=r.u(.7, 1), strSize=r.u(.15, .4), strVibrato=r.u(.2, .5),
          subLevel=0, detune=r.u(6, 10), drift=r.u(.4, .7), cutoff=s.cut(5200, 12000), resonance=r.u(.02, .07), keyTrack=r.u(.5, .7),
          ensMix=r.u(.5, .8), ensRate=r.u(.14, .28), ensDepth=r.u(2.6, 3.4), spread=r.u(.5, .9), saturation=r.u(1, 2.5),
          granMix=r.u(.08, .2), granPitch=12, grainSize=r.u(.35, .5), xyX=r.u(.45, .6))
    env(s, s.slow(r.u(.2, .6)), s.slow(r.u(1.2, 2.4)))
    fenv(s, r.u(.4, .9), r.u(.3, .8), 1.2, r.u(.6, .85))
    s.lowcut(r.u(140, 220), shelf=r.u(2, 4)); s.space(1.15); s.wheel_opens()
    s.what = "High, airy violins with a shimmer an octave above"
    s.nouns = ["High Strings", "Violins", "Air Strings", "Silver Strings", "Harmonics", "Sky Strings", "Shimmer Strings", "Top Line"]

def str_staccato(s):
    r = s.r
    s.set(strSection=r.u(.6, 1), strBow=r.u(.7, 1), strBody=r.u(.4, .8), strBright=r.u(.5, .8), strSize=r.u(.35, .7),
          subLevel=r.u(0, .15), detune=r.u(4, 7), drift=r.u(.3, .5), cutoff=s.cut(1100, 3000), resonance=r.u(.05, .12), keyTrack=r.u(.6, .8),
          velSens=r.u(.45, .65), ensMix=r.u(.3, .6), spread=r.u(.4, .7), saturation=r.u(2, 4.5))
    env(s, .005, r.u(.18, .4), sustain=r.u(.1, .4), decay=r.u(.3, .6))
    s.glue(out=r.u(6, 8))
    fenv(s, r.u(2, 3.4), .005, r.u(.15, .4), r.u(0, .25), r.u(.2, .4))
    s.set(ampCurveD=r.u(-.5, .1))
    s.lowcut(r.u(70, 120), shelf=r.u(1, 3)); s.space(.8, delay=.6)
    s.what = "Short, bitten string notes for stabs and ostinatos"
    s.tips.append("Velocity is how hard the bow bites")
    s.nouns = ["Staccato", "Spiccato", "String Stabs", "Marcato", "Short Strings", "Ostinato Strings", "Stab Section", "Disco Stabs"]

def str_tremolo(s):
    r = s.r
    str_section(s)
    src = s.lfo(r.pick([TRI, SINE, SMOOTH]), rate=r.u(7, 12))
    if src: s.mod(src, VOLUME, -r.u(.25, .5))
    s.set(strBow=r.u(.6, .95), drift=r.u(.7, 1))
    s.what = "Tremolo strings: the bows shiver on every note"
    s.nouns = ["Tremolo Strings", "Tremolando", "Shiver Strings", "Tremolo Section", "Nervous Strings", "Flutter Strings"]

def str_swell(s):
    r = s.r
    s.set(strSection=r.u(.7, 1), strBow=r.u(.1, .4), strBody=r.u(.3, .7), strBright=r.u(.4, .65), strSize=r.u(.4, .75), strVibrato=r.u(.2, .5),
          subLevel=r.u(.05, .2), detune=r.u(6, 10), drift=r.u(.5, .8), cutoff=s.cut(700, 2600), resonance=r.u(.04, .1), keyTrack=.5,
          ensMix=r.u(.5, .8), ensRate=r.u(.1, .2), ensDepth=r.u(2.6, 3.4), spread=r.u(.5, .9), saturation=r.u(1.5, 3))
    a = s.slow(r.u(.8, 2.2))
    env(s, a, s.slow(r.u(1.6, 3.2)), sustain=1.0)
    fenv(s, r.u(1.6, 3), a * r.u(1.1, 1.8), 2.0, r.u(.8, 1))
    s.set(ampCurveA=r.u(-.6, .2), fCurveA=r.u(-.5, .3))
    s.lowcut(r.u(80, 120), shelf=r.u(1, 3)); s.space(1.2)
    s.what = "Strings that swell in slowly: the filter opens behind the bow"
    s.nouns = ["Swell Strings", "Crescendo", "Rising Strings", "Slow Strings", "Bloom Strings", "Long Bows", "Adagio", "Legato Strings"]

# ---- Pads ------------------------------------------------------------------------------------
def pad_base(s):
    r = s.r
    s.set(strSection=r.u(.4, .8), subLevel=r.u(.1, .3), detune=r.u(6, 11), drift=r.u(.45, .8), resonance=r.u(.04, .11), keyTrack=r.u(.3, .5),
          velSens=r.u(.15, .35), ensMix=r.u(.5, .85), ensRate=r.u(.1, .26), ensDepth=r.u(2.6, 3.8), spread=r.u(.5, .9), saturation=r.u(2, 4))
    env(s, s.slow(r.u(.35, .9)), s.slow(r.u(1.6, 3.2)))

def pad_warm(s):
    r = s.r; pad_base(s)
    s.set(cutoff=s.cut(650, 2400))
    fenv(s, r.u(.4, 1.2), s.slow(r.u(.5, 1.4)), 2.0, r.u(.6, .9))
    s.lowcut(r.u(55, 95), shelf=r.u(0, 2.5)); s.space(1.0); s.wheel_opens()
    s.what = "An analog pad for chords"
    s.nouns = ["Warm Pad", "Analog Pad", "Pad", "Soft Pad", "Blanket", "Wool Pad", "Mellow Pad", "Poly Pad"]

def pad_sweep(s):
    r = s.r; pad_base(s)
    s.set(cutoff=s.cut(350, 1100), resonance=r.u(.1, .18))
    fenv(s, r.u(2.4, 4), s.slow(r.u(1.2, 3)), s.slow(r.u(2, 4)), r.u(.3, .7))
    s.set(fCurveA=r.u(-.4, .4))
    s.lowcut(r.u(60, 100)); s.space(1.0); s.wheel_opens(.2)
    s.what = "A pad whose filter sweeps open on every chord, with a little resonance"
    s.nouns = ["Sweep Pad", "Opening Pad", "Filter Pad", "Sweeper", "Resonant Pad", "Sunrise Pad", "Unfold Pad"]

def pad_glass(s):
    r = s.r; pad_base(s)
    s.set(subLevel=r.u(0, .1), cutoff=s.cut(4200, 9000), granMix=r.u(.28, .4), granPitch=12, grainSize=r.u(.38, .5), granDensity=r.u(6, 8),
          granSpread=r.u(.8, 1.4), xyX=r.u(.7, .95))
    fenv(s, r.u(.4, .9), .5, 1.5, .8)
    src = s.lfo(SMOOTH, rate=r.lg(.05, .12))
    if src: s.mod(src, GRANPOS, r.u(.4, .7))
    s.lowcut(r.u(110, 180), shelf=r.u(1, 3)); s.space(1.3)
    s.what = "A glassy pad: grains an octave up shimmer over the chord"
    s.nouns = ["Glass Pad", "Crystal Pad", "Shimmer Pad", "Ice Pad", "Prism Pad", "Glitter Pad", "Frost Pad"]

def pad_dark(s):
    r = s.r; pad_base(s)
    s.set(subLevel=r.u(.3, .5), cutoff=s.cut(380, 1100), granMix=r.u(.2, .35), granPitch=r.pick([-12, -12, -24]), grainSize=.5, granDensity=r.u(5, 8),
          granSpread=r.u(.8, 1.4), xyX=r.u(.55, .8), saturation=r.u(3, 5.5))
    env(s, s.slow(r.u(.8, 2)), s.slow(r.u(2.5, 5)))
    fenv(s, r.u(.3, .8), 1.0, 2.0, .7)
    s.lowcut(r.u(35, 55)); s.full = True; s.space(1.2, delay=.3)
    s.what = "A dark, heavy pad with grains an octave or two below"
    s.nouns = ["Dark Pad", "Drone Pad", "Undertow", "Shadow Pad", "Deep Pad", "Night Pad", "Cellar Pad"]

def pad_tape(s):
    r = s.r; pad_base(s)
    s.set(cutoff=s.cut(1400, 3600), drift=r.u(.85, 1), saturation=r.u(7, 10), detune=r.u(9, 12))
    fenv(s, r.u(.3, .7), .5, 1.2, .7)
    a, b = s.lfo(SMOOTH, rate=r.u(.4, .8)), s.lfo(SINE, rate=r.u(5.5, 7.5))
    if a: s.mod(a, PITCH, r.u(.0015, .003))
    if b: s.mod(b, PITCH, r.u(.0003, .0007))
    s.dist(r.pick(["Tape", "Lo-fi", "Console"]), r.u(.2, .35), r.u(.25, .4), tone=.5)
    s.set(fxEHiCut=r.lg(4500, 8000)); s.lowcut(r.u(90, 130)); s.space(.8, delay=.4)
    s.what = "A pad from a worn cassette: wow, flutter and soft grit"
    s.nouns = ["Tape Pad", "Cassette Pad", "VHS Pad", "Wobble Pad", "Worn Pad", "Dusty Pad", "Faded Pad"]

def pad_phased(s):
    r = s.r; pad_base(s)
    s.set(cutoff=s.cut(1800, 5500))
    fenv(s, r.u(.4, .9), .4, 1.2, .75)
    s.phaser(); s.lowcut(r.u(80, 120), shelf=r.u(1, 3)); s.space(1.0); s.wheel_opens()
    s.what = "A pad through a slow, deep phaser"
    s.nouns = ["Phase Pad", "Phaser Pad", "Jet Pad", "Swirl Pad", "Spiral Pad", "Whirl Pad"]

def pad_vox(s):
    r = s.r; pad_base(s)
    a, b = r.pick([(A_, O_), (O_, U_), (E_, A_), (AE_, O_), (OE_, U_), (A_, MM_)])
    s.choir(a, b, r.u(.35, .6), r.u(.3, .7))
    s.set(cutoff=s.cut(1500, 4200), vowelLfoRate=r.u(.05, .12), vowelLfoDepth=r.u(.4, .9), choirAir=r.u(.25, .5), choirTone=r.lg(3500, 8000), choirVibrato=r.u(4, 10))
    fenv(s, r.u(.4, 1), s.slow(.6), 1.5, .7)
    s.lowcut(r.u(80, 120), shelf=r.u(1, 3)); s.space(1.1); s.wheel_opens()
    s.tips.append("Drag the XY pad up for more voices, down for more strings")
    s.what = f"Strings and voices in one pad ({VOWEL_NAMES[a]} to {VOWEL_NAMES[b]})"
    s.nouns = ["Vox Pad", "Voice Pad", "Human Pad", "Choral Pad", "Breath Pad", "Angel Pad", "Halo Pad"]

def pad_juno(s):
    r = s.r; pad_base(s)
    s.set(strSection=r.u(.15, .45), ensMix=r.u(0, .2), cutoff=s.cut(1200, 4200), subLevel=r.u(.2, .4), detune=r.u(3, 6))
    fenv(s, r.u(.6, 1.6), s.slow(r.u(.3, .9)), 1.4, r.u(.5, .8))
    s.chorus(r.pick(["June I", "June II", "June I+II", "Jove 4", "C-sharp 80", "Solana"]), mix=r.u(.4, .6))
    s.lowcut(r.u(60, 100), shelf=r.u(0, 2)); s.space(.9); s.wheel_opens()
    s.what = f"A simple poly-synth pad through the {CHORUS[int(s.p['fxChType'])]} chorus instead of the ensemble"
    s.nouns = ["Chorus Pad", "Poly Pad", "Synth Pad", "June Pad", "Hollow Pad", "Square Pad", "Eighties Pad"]

def pad_pump(s):
    r = s.r; pad_base(s)
    s.set(cutoff=s.cut(1600, 5000))
    env(s, r.u(.05, .2), r.u(.6, 1.2), sustain=1.0)
    fenv(s, r.u(.5, 1.1), .2, 1.0, .7)
    s.gate("Pump", div=2, depth=r.u(.7, .95), length=1.0, attack=r.u(8, 20), release=r.u(30, 60))
    s.glue(); s.lowcut(r.u(90, 130), shelf=r.u(1, 3)); s.space(.8)
    s.what = "A dance pad that ducks on every beat, as if side-chained to the kick"
    s.nouns = ["Pump Pad", "Sidechain Pad", "Ducking Pad", "Breathing Pad", "Bounce Pad", "Club Pad"]

# ---- Choirs ----------------------------------------------------------------------------------
def choir_base(s, a, b, tone, air, y=None):
    r = s.r
    # The voice leads: the XY pad sits at the choir end, the source is bright enough for the upper
    # formants (where a vowel lives), and the ensemble is held back, because its swirl is what
    # makes anything sound like a string machine.
    s.choir(a, b, y if y is not None else r.u(.95, 1), r.u(.3, .7))
    s.set(subLevel=r.u(.0, .12), detune=r.u(7, 12), drift=r.u(.6, .95), cutoff=max(1800.0, s.cut(tone * .7, tone * 1.25)), resonance=r.u(.03, .08),
          velSens=r.u(.25, .5), ensMix=r.u(.1, .28), ensRate=r.u(.1, .2), ensDepth=r.u(1.4, 2.2), spread=r.u(.5, .9), saturation=r.u(1, 2.5),
          vowelLfoRate=r.u(.05, .14), vowelLfoDepth=r.u(.3, .8), choirAir=air, choirTone=clamp(tone * 1.4 * 2 ** (s.g["bright"] * .4), 3000, 12000),
          choirVibrato=r.u(7, 13), atVibrato=r.u(10, 25))
    env(s, s.slow(r.u(.3, .9)), s.slow(r.u(1.4, 3)))
    fenv(s, r.u(.4, .9), s.slow(r.u(.3, .8)), 1.5, r.u(.7, .9))
    s.mod(WHEEL, VOWEL, r.u(.35, .6)); s.tips.append("The mod wheel moves the vowel")

def choir_aah(s):
    r = s.r; choir_base(s, A_, r.pick([O_, AE_, E_]), r.lg(4500, 8000), r.u(.25, .45))
    s.lowcut(r.u(100, 140), shelf=r.u(1, 3)); s.space(1.15)
    s.what = "A full choir on 'aah', drifting towards a second vowel"
    s.nouns = ["Choir", "Aah Choir", "Mixed Choir", "Tape Choir", "Chorale", "Voices", "Grand Choir"]

def choir_ooh(s):
    r = s.r; choir_base(s, r.pick([O_, U_]), r.pick([U_, OE_, MM_]), r.lg(1800, 3600), r.u(.15, .35))
    s.lowcut(r.u(90, 130), shelf=r.u(0, 2)); s.space(1.15)
    s.what = "A soft, dark choir on 'ooh'"
    s.nouns = ["Ooh Choir", "Soft Choir", "Velvet Choir", "Night Choir", "Hush Choir", "Low Voices", "Dark Choir"]

def choir_boys(s):
    r = s.r; choir_base(s, r.pick([E_, I_, Y_]), r.pick([A_, AE_, E_]), r.lg(6500, 10500), r.u(.4, .7))
    s.set(subLevel=0, granMix=r.u(.05, .15), granPitch=12, xyX=.5, choirVibrato=r.u(3, 7))
    s.lowcut(r.u(150, 220), shelf=r.u(1, 3)); s.space(1.3)
    s.what = "A bright, breathy treble choir with a halo an octave above"
    s.nouns = ["Boys Choir", "Angel Choir", "Treble Choir", "Bright Choir", "Soprano Choir", "Seraphim", "Halo Choir"]

def choir_monks(s):
    r = s.r; choir_base(s, U_, r.pick([O_, MM_, OE_]), r.lg(1400, 2400), r.u(.1, .25))
    s.set(subLevel=r.u(.25, .4), granMix=r.u(.1, .2), granPitch=r.pick([-12, -24]), grainSize=.5, xyX=r.u(.55, .7), choirVibrato=r.u(2, 5))
    env(s, s.slow(r.u(1, 2.2)), s.slow(r.u(2.5, 4.5)))
    s.lowcut(r.u(40, 60)); s.full = True; s.space(1.3, delay=.2)
    s.what = "A deep chant over low grains: hold a low note and let the vowels wander"
    s.nouns = ["Monks", "Chant", "Monk Choir", "Bass Choir", "Cloister", "Deep Voices", "Plainsong"]

def choir_envelope(s):
    r = s.r; a, b = r.pick([(MM_, A_), (U_, A_), (MM_, E_), (O_, AE_), (U_, I_), (MM_, O_)])
    choir_base(s, a, b, r.lg(4000, 7500), r.u(.2, .4))
    src = r.pick([1, 2])
    s.set(vowelMorph=0.0, vowelLfoDepth=0.0, vowelEnvSrc=src, vowelEnvAmt=1.0)
    env(s, r.u(.03, .15), s.slow(r.u(1, 2)))
    fenv(s, r.u(.8, 1.6), s.slow(r.u(.4, 1.2)), s.slow(r.u(1, 2.2)), r.u(.2, .5))
    s.lowcut(r.u(100, 140), shelf=r.u(1, 3)); s.space(1.1)
    s.what = f"Every note opens its mouth: from {VOWEL_NAMES[a]} to {VOWEL_NAMES[b]} with the {'filter' if src == 1 else 'volume'} envelope"
    s.nouns = ["Opening Choir", "Speaking Choir", "Mouth Choir", "Syllable Choir", "Wah Choir", "Vowel Choir"]

def choir_talk(s):
    r = s.r; a, b = r.pick([(A_, I_), (E_, O_), (I_, U_), (AE_, U_), (Y_, O_), (ER_, A_)])
    choir_base(s, a, b, r.lg(4000, 8000), r.u(.2, .4))
    s.set(vowelLfoDepth=0.0)
    src = s.lfo(r.pick([TRI, SINE, SQUARE, SAWUP]), div=r.pick([BAR1, D2, D4, D4, D8]))
    if src: s.mod(src, VOWEL, r.u(.6, 1))
    env(s, r.u(.02, .12), r.u(.5, 1.2))
    s.lowcut(r.u(100, 140), shelf=r.u(1, 3)); s.space(.9, delay=1.2)
    s.what = f"A choir that talks in time with the song: {VOWEL_NAMES[a]}-{VOWEL_NAMES[b]} on an LFO"
    s.nouns = ["Talking Choir", "Rhythm Choir", "Yoy Choir", "Chatter Choir", "Vocoder Choir", "Robot Choir"]

def choir_breath(s):
    r = s.r; choir_base(s, r.pick([A_, E_, AE_]), r.pick([O_, ER_]), r.lg(7000, 11000), r.u(.75, 1))
    s.set(cutoff=s.cut(5000, 11000), granMix=r.u(.1, .25), granPitch=r.pick([0, 12]), xyX=.55, strBow=r.u(.3, .6))
    s.lowcut(r.u(180, 260), shelf=r.u(2, 4)); s.space(1.3)
    s.what = "More breath than voice: an airy, whispering choir"
    s.nouns = ["Whisper Choir", "Breath Choir", "Air Choir", "Sigh", "Ghost Choir", "Exhale", "Mist Choir"]

def choir_stab(s):
    """A sung stab ('Doh', 'Hey' ...): the syllable itself is set in to_voices."""
    choir_envelope(s)

def choir_ensemble(s):
    """The two engines together (the owner, 2026-12-21): a string section with singers on top."""
    r = s.r; a, b = r.pick([(A_, O_), (O_, U_), (A_, AE_), (O_, A_), (U_, O_), (E_, A_)])
    choir_base(s, a, b, r.lg(3500, 7000), r.u(.15, .35), y=r.u(.45, .68))
    s.set(subLevel=r.u(.1, .25), detune=r.u(5, 9), cutoff=s.cut(1800, 5200), ensMix=r.u(.45, .75), ensRate=r.u(.15, .3), ensDepth=r.u(2, 3),
          strSection=r.u(.5, .9), strBody=r.u(.1, .4), strBright=r.u(.35, .6), strVibrato=r.u(0, .3))
    env(s, s.slow(r.u(.35, 1.0)), s.slow(r.u(1.6, 3.2)))
    s.lowcut(r.u(80, 120), shelf=r.u(0, 2)); s.space(1.2)
    s.what = "Strings and singers together: a string section with a choir on top"
    s.nouns = ["Strings & Choir", "Ensemble", "Choir Strings", "Voices & Strings", "Grand Ensemble", "String Chorale", "Symphonic Choir"]

# ---- The Voices engine (0.5.0) ---------------------------------------------------------------
# Every preset of the Choirs category is sung by the Voices engine (the owner, 2026-12-21: the
# classic string-machine choirs go). A choir recipe is made as before and then handed to the
# singers here, with a random stream of its own, so that no other preset changes by it.
C_NONE, C_D, C_B, C_G, C_T, C_K, C_P, C_H, C_S, C_SH, C_M, C_N, C_L, C_W, C_Y = range(15)
BY_KEY, MALE, FEMALE, MIXED = range(4)
STABS = [   # word, consonant, vowel A, vowel B, how far the vowel moves, pitch fall in semitones, effort
    ("Doh", C_D, O_, U_, .7, -2.5, .65), ("Dah", C_D, A_, AE_, .2, 0, .65), ("Bah", C_B, A_, O_, .2, 0, .65), ("Hey", C_H, E_, I_, .9, 0, .85),
    ("Ha", C_H, A_, AE_, .1, 0, .7), ("Yeah", C_Y, AE_, A_, .8, -1, .7), ("Hoo", C_H, U_, U_, 0, 0, .6), ("Wow", C_W, A_, U_, 1.0, 0, .65),
    ("Tah", C_T, A_, A_, 0, 0, .7), ("Nah", C_N, A_, A_, 0, 0, .6), ("Boh", C_B, O_, U_, .5, -1.5, .6), ("Gah", C_G, A_, AE_, .2, 0, .7)]
SYLLABLES = {MM_: [C_M, C_N], U_: [C_W, C_L, C_D], O_: [C_L, C_B, C_W], A_: [C_L, C_D, C_N], E_: [C_Y, C_L, C_H], I_: [C_Y, C_L]}

def to_voices(s, recipe, k):
    r = rng_for("voices", s.genre, recipe, k)
    s.r_y = s.p["xyY"]          # where the recipe put the XY pad (the ensemble recipe keeps it)
    s.set(choirEngine=1, choirOn=1, xyY=1.0, voiceQuality=1, voiceSingers=4, voiceConsonant=C_NONE, voiceSize=0.0, voiceGender=BY_KEY,
          voiceEffort=r.u(.42, .62), voiceBreath=r.u(.2, .4), voiceHuman=r.u(.4, .6), voiceMouth=r.u(.45, .62), voiceVibVar=r.u(.4, .6),
          choirAir=s.p["choirAir"] * .35, choirTone=max(s.p["choirTone"], 9000.0), granMix=min(s.p["granMix"], .12))
    if recipe == "choir_ensemble":
        s.set(xyY=s.r_y, voiceGender=r.pick([BY_KEY, MIXED, MIXED]), voiceEffort=r.u(.45, .62), voiceBreath=r.u(.15, .3))
        s.tips.append("The XY pad sets the balance: strings at the bottom, voices at the top")
    elif recipe == "choir_aah":
        s.set(voiceGender=r.pick([BY_KEY, BY_KEY, MIXED, MIXED, MALE, FEMALE]))
        s.what = "A full choir of singers on 'aah', drifting towards a second vowel"
    elif recipe == "choir_ooh":
        s.set(voiceEffort=r.u(.24, .4), voiceBreath=r.u(.3, .5), voiceMouth=r.u(.28, .45), voiceGender=r.pick([BY_KEY, BY_KEY, MIXED, FEMALE]))
        s.what = "A soft choir of singers on 'ooh'"
    elif recipe == "choir_boys":
        s.set(voiceSize=r.u(.55, .8), voiceGender=FEMALE, voiceEffort=r.u(.4, .55), voiceBreath=r.u(.3, .45), voiceHuman=r.u(.3, .45))
        s.what = "A bright treble choir, children's voices with little vibrato"
    elif recipe == "choir_monks":
        s.set(voiceSize=r.u(-.7, -.4), voiceGender=MALE, voiceEffort=r.u(.35, .5), voiceBreath=r.u(.1, .25), voiceMouth=r.u(.32, .48), voiceHuman=r.u(.5, .7))
        s.what = "Deep men's voices: hold a low note and let the vowels wander"
    elif recipe == "choir_breath":
        s.set(voiceEffort=r.u(.08, .22), voiceBreath=r.u(.8, 1), voiceMouth=r.u(.35, .5), voiceGender=r.pick([FEMALE, MIXED, BY_KEY]))
        s.what = "More breath than voice: singers at a whisper"
    elif recipe == "choir_talk":
        s.set(voiceHuman=r.u(.15, .3), voiceVibVar=r.u(.2, .4), voiceEffort=r.u(.5, .7), voiceBreath=r.u(.1, .25))
        s.what = s.what.replace("A choir that talks", "Singers who talk")
    elif recipe in ("choir_envelope", "choir_stab"):
        if recipe == "choir_stab":      # one short syllable, spoken hard; every word comes up in turn
            word, con, a, b, move, fall, effort = STABS[(k + 5 * GENRES.index(s.genre)) % len(STABS)]
            many = r.pick([1, 2, 3, 3, 4])
            s.set(vowelA=a, vowelB=b, vowelMorph=0.0, vowelLfoDepth=0.0, vowelEnvSrc=3, vowelEnvAmt=move, voiceConsonant=con, voiceConStrength=r.u(.65, .85),
                  voiceSingers=many, voiceEffort=effort + r.u(-.05, .08), voiceBreath=r.u(.1, .22), voiceHuman=r.u(.25, .5),
                  voiceGender=r.pick([MALE, MALE, BY_KEY, MIXED, FEMALE]), voiceSize=r.u(-.35, .15), choirVibrato=r.u(2, 5), choirAir=0.0,
                  ampAttack=r.u(.008, .016), ampDecay=r.u(.28, .5), ampSustain=r.u(.25, .45), ampRelease=r.u(.14, .25),
                  # (a long release on the mod envelope: pitch and vowel stay where they got to while the note dies)
                  modEnvA=r.u(.14, .24), modEnvD=.3, modEnvS=1.0, modEnvR=2.0)
            if fall: s.mod(MODENV, PITCH, fall / 24.0)
            s.what = f"A sung stab: '{word}'" + (", falling in pitch" if fall else "") + (", one voice" if many == 1 else "")
            s.nouns = [f"{word} Stab", f"{word} Voices", f"{word} Hit", f"{word} Shout", f"{word} Chop", f"{word} Stabs"]
            s.tips.append("Starts with picks the consonant, Strength how hard it is spoken")
        else:                   # a syllable on every note
            con = r.pick(SYLLABLES.get(int(s.p["vowelA"]), [C_L, C_M]))
            s.set(voiceConsonant=con, voiceConStrength=r.u(.5, .8), vowelEnvSrc=3, modEnvA=r.u(.12, .3), modEnvD=.3, modEnvS=1.0, modEnvR=2.0)
            s.what = f"Every note is a syllable: the singers open from {VOWEL_NAMES[int(s.p['vowelA'])]} to {VOWEL_NAMES[int(s.p['vowelB'])]}"

# ---- The choir on its stage (0.7.0) ----------------------------------------------------------
# Whole people beside each other (VoicesChoir.h) sing the presets that the singers above used to sing: the same
# names in the same places, and whatever stood in for a choir goes - the string machine's grains and its sub under
# the voices, the swing into the note, a vowel half way between two. These eleven are machines on purpose, and stay.
MACHINES = {"Bespoke Vocoder Choir", "Breathing Vocoder Choir", "Deep Vocoder Choir", "Honey Vocoder Choir", "Nebula Vocoder Choir",
            "Breathing Robot Choir", "Postcard Robot Choir", "Chart Talking Choir", "Drifting Talking Choir", "Moving Speaking Choir",
            "Stratos Mouth Choir"}
ROWS = {    # how many more stand behind the singers of a note, by genre (GENRES order): one of these
    "choir_aah":      [(8, 12, 12), (4, 6, 8), (8, 12, 16), (12, 16, 16), (4, 6, 8)],
    "choir_ooh":      [(8, 12), (4, 6), (6, 8, 12), (8, 12, 16), (4, 6)],
    "choir_boys":     [(8, 12), (6, 8), (8, 12), (12, 16), (6, 8)],
    "choir_monks":    [(8, 12), (6, 8), (8, 12), (8, 12, 16), (6, 8)],
    "choir_envelope": [(4, 8), (4, 6), (4, 8), (8, 12), (2, 4)],
    "choir_breath":   [(4, 8), (4, 4), (4, 8), (8, 12), (2, 4)],
    "choir_talk":     [(2, 4), (2, 4), (2, 4), (4, 6), (0, 2)],
    "choir_stab":     [(2, 4), (0, 2), (2, 4), (4, 8), (0, 2)],
    "choir_ensemble": [(8, 12), (6, 8), (8, 12), (12, 16), (6, 8)],
}
FAR_BACK = {"Trance": (.85, 1.0), "House": (.68, .85), "Ambient": (.92, 1.0), "Cinematic": (.92, 1.0), "Pop": (.7, .88)}      # Stage

def made_up(s):
    """One gentle compressor over the whole sound holds back what is hardest in it, and its Output is where the levelling
    gives a short (or whispered) sound the loudness of a long one. OUTPUT itself stays at 0 dB."""
    s.set(fxCompOn=1, **{**GLUE, "fxCLow": 20, "fxCHigh": 18000, "fxCOut": 0.0})
    s.make_up = True

def to_choir(s, recipe, k):
    """The last hand on a preset of the Choirs category: from the singers of 0.5.0 to the choir."""
    if s.name in MACHINES: return
    p, r = s.p, rng_for("choir", s.genre, recipe, k)
    alone = recipe == "choir_stab" and p["voiceSingers"] == 1
    behind = 0 if alone else r.pick(ROWS[recipe][GENRES.index(s.genre)])
    if "Grand" in s.name: behind = 16
    routed = lambda src, dst: any(p.get(f"mod{i}Src") in src and p.get(f"mod{i}Dst") == dst and p.get(f"mod{i}Amt") for i in range(1, 9))
    s.set(voiceModel=1, voiceSection=behind, voiceStage=r.u(.3, .5) if alone else r.u(*FAR_BACK[s.genre]), voiceNose=0.0,
          voiceHuman=r.u(.45, .62), choirAir=0.0, choirTone=12000.0, spread=max(p["spread"], .7))
    # No string machine under a choir, unless it is there by name. What came and went with it (or with its chorus) is now
    # how softly or loudly they sing: brightness is effort to a singer.
    if recipe == "choir_ensemble": s.set(subLevel=.4 * p["subLevel"])
    else:
        s.set(subLevel=0.0, xyY=1.0)
        for i in range(1, 9):
            if p.get(f"mod{i}Dst") in (XYY, ENSMIX) and p.get(f"mod{i}Src") in (LFO1, LFO2, MODENV):
                if routed((p[f"mod{i}Src"],), PAN) or routed((LFO1, LFO2, MODENV), CUTOFF): p[f"mod{i}Amt"] = 0.0
                else: p.update({f"mod{i}Dst": CUTOFF, f"mod{i}Amt": r.u(.12, .2)})
    # Grains (of the choir itself now) only where they are what the preset is about.
    grainy = any("grains" in n for n in s.notes) or routed((MODENV,), GRANMIX)
    halo = "Halo" in s.name
    s.set(granMix=min(p["granMix"], .3) if grainy else .1 if halo else 0.0)
    if halo and not grainy: s.set(granPitch=12, xyX=.5)
    if p["granPitch"] < 0:                                             # (and never under the voices: nothing hums below a choir)
        was, now = int(p["granPitch"]), 7 if p["granPitch"] in (-5, -19) else 12
        s.set(granPitch=now)
        s.notes = [n.replace(f"{was:+d} semitones", f"{now:+d} semitones") for n in s.notes]
    # A choir agrees on its vowel, unless something is there to move it.
    walks = routed((LFO1, LFO2), VOWEL)
    if not walks and p.get("vowelEnvSrc", 0) == 0:
        s.set(vowelMorph=r.u(.04, .18), vowelLfoDepth=r.u(.1, .3))
    if recipe not in ("choir_stab", "choir_talk"): s.set(choirVibrato=min(p["choirVibrato"], 10.0))
    # Nobody swings into a note. (A "Doh" may still fall.)
    if recipe != "choir_stab":
        for i in range(1, 9):
            if p.get(f"mod{i}Src") == MODENV and p.get(f"mod{i}Dst") == PITCH: p[f"mod{i}Amt"] = 0.0
        s.notes = [n for n in s.notes if "falls or rises into its pitch" not in n]
    # Soft and loud are two colours: from the darkest of its kind to the brightest, and by genre.
    lo, hi = dict(choir_ooh=(.2, .42), choir_boys=(.34, .56), choir_monks=(.32, .55), choir_breath=(.08, .2)).get(recipe, (.4, .68))
    if recipe != "choir_stab": s.set(voiceEffort=clamp(lo + (hi - lo) * s.t + .1 * s.g["bright"], .05, .8))
    if recipe == "choir_monks": s.set(voiceSize=r.u(-.35, -.1), voiceNose=r.u(.04, .14))       # (basses have a deep throat of their own now)
    if recipe == "choir_breath": s.set(voiceBreath=r.u(.6, .85))
    if s.name in ("Basement Sigh", "Glitch Hoo Stab", "Strange Doh Stabs"): made_up(s); s.set(outputGain=0.0)      # (too quiet otherwise)
    s.what = choir_text(s, recipe, p["voiceSingers"] + behind)

def choir_text(s, recipe, people):
    """What it is, in half a sentence."""
    who = {BY_KEY: "", MALE: " of men", FEMALE: " of women", MIXED: " of men and women"}[s.p["voiceGender"]]
    size = "small choir" if people <= 9 else "choir" if people <= 14 else "large choir"
    a = {A_: "'aah'", O_: "'oh'", U_: "'ooh'", E_: "'eh'", I_: "'ee'", AE_: "'ae'", Y_: "'ue'", OE_: "'oe'", ER_: "'er'", MM_: "'mm'"}
    vowel = a[int(s.p["vowelA"])]
    if recipe == "choir_aah":      return f"A {size}{who} on {vowel}"
    if recipe == "choir_ooh":      return f"A soft {size}{who} on {vowel}"
    if recipe == "choir_boys":     return f"A bright treble {size.split()[-1]} with little vibrato, on {vowel}"
    if recipe == "choir_monks":    return f"Deep men's voices in two rows, on {vowel}"
    if recipe == "choir_breath":   return f"A {size}{who} at a whisper"
    if recipe == "choir_envelope": return f"A {size} that opens from {vowel} to {a[int(s.p['vowelB'])]} on every note"
    if recipe == "choir_ensemble": return f"Strings, and a {size}{who} behind them"
    return s.what

# ---- Brass -----------------------------------------------------------------------------------
def brass_base(s):
    r = s.r
    s.set(strSection=r.u(.25, .6), subLevel=r.u(.1, .3), detune=r.u(5, 9), drift=r.u(.35, .6), resonance=r.u(.06, .12), keyTrack=r.u(.5, .7),
          velSens=r.u(.5, .7), ensMix=r.u(.15, .45), ensRate=r.u(.15, .3), ensDepth=r.u(1.5, 2.4), spread=r.u(.3, .6), saturation=r.u(4.5, 7.5),
          atCutoff=r.u(1.8, 2.8), atVibrato=r.u(15, 25), vibratoRate=r.u(5, 6))
    s.mod(VEL, CUTOFF, r.u(.15, .25)); s.tips.append("Harder notes are brighter; pressure opens it further")

def brass_swell(s):
    r = s.r; brass_base(s)
    s.set(cutoff=s.cut(380, 900))
    env(s, r.u(.05, .14), r.u(.4, .9), sustain=r.u(.8, .9))
    fenv(s, r.u(2.4, 3.4), s.slow(r.u(.3, .7)), r.u(.9, 1.6), r.u(.4, .6), r.u(.4, .8))
    s.glue(); s.lowcut(r.u(70, 110), shelf=r.u(1, 3)); s.space(.8, delay=.3)
    s.what = "Saw brass that swells: the filter opens behind each note"
    s.nouns = ["Brass Swell", "Swell Brass", "Horns", "Analog Brass", "Slow Brass", "Brass Section"]

def brass_stab(s):
    r = s.r; brass_base(s)
    s.set(cutoff=s.cut(500, 1200))
    env(s, .005, r.u(.15, .35), sustain=r.u(.5, .8), decay=r.u(.3, .6))
    fenv(s, r.u(2.6, 3.8), .008, r.u(.18, .4), r.u(.2, .45), .3)
    s.glue(); s.lowcut(r.u(80, 120), shelf=r.u(1, 3)); s.space(.7, delay=.8)
    s.what = "Punchy synth brass for stabs and riffs"
    s.nouns = ["Brass Stab", "Power Brass", "Stab Brass", "Punch Brass", "Jump Brass", "Riff Brass"]

def brass_soft(s):
    r = s.r; brass_base(s)
    s.set(cutoff=s.cut(420, 900), saturation=r.u(2, 4), strBody=r.u(.2, .5), strSize=r.u(.6, .9), strBright=r.u(.25, .45))
    env(s, s.slow(r.u(.08, .25)), s.slow(r.u(.5, 1.1)))
    fenv(s, r.u(1.1, 1.9), s.slow(r.u(.15, .4)), 1.2, r.u(.5, .7))
    s.lowcut(r.u(60, 90)); s.space(1.1, delay=.2)
    s.what = "Soft, round horns"
    s.nouns = ["Soft Horns", "French Horns", "Mellow Brass", "Flugel", "Round Brass", "Horn Pad"]

# ---- Leads -----------------------------------------------------------------------------------
def lead_base(s):
    r = s.r
    s.set(keyTrack=r.u(.7, .9), velSens=r.u(.4, .6), spread=r.u(.05, .25), atCutoff=r.u(1.8, 2.8), atVibrato=r.u(22, 38),
          timbreCutoff=r.u(1.5, 2.5), vibratoRate=r.u(5.2, 6.2), drift=r.u(.3, .5))
    s.tips.append("Made for slides and per-note pitch: pressure adds vibrato and brightness")

def lead_sing(s):
    r = s.r; lead_base(s)
    s.set(strSection=r.u(.3, .7), subLevel=r.u(.2, .4), detune=r.u(7, 11), cutoff=s.cut(1100, 3200), resonance=r.u(.09, .16), ensMix=r.u(.2, .45), saturation=r.u(4, 6.5))
    env(s, r.u(.01, .05), r.u(.3, .6), sustain=.95)
    fenv(s, r.u(1.2, 2.2), r.u(.03, .1), r.u(.4, .8), r.u(.45, .65), .4)
    if r.chance(.6): s.dist(r.pick(["Tube", "Warm", "Overdrive"]), r.u(.2, .4), r.u(.3, .45))
    s.lowcut(r.u(90, 130)); s.space(.8, delay=1.6)
    s.what = "A singing saw lead for single lines"
    s.nouns = ["Lead", "Saw Lead", "Singing Lead", "Solo Lead", "Anthem Lead", "Soaring Lead", "Hero Lead"]

def lead_soft(s):
    r = s.r; lead_base(s)
    s.set(strSection=r.u(0, .25), subLevel=r.u(.25, .5), detune=r.u(0, 3), cutoff=s.cut(700, 1800), resonance=r.u(.08, .14), ensMix=r.u(0, .2),
          saturation=r.u(1.5, 3), strBow=r.u(.2, .5), strBody=r.u(.2, .5))
    env(s, r.u(.04, .12), r.u(.3, .6))
    fenv(s, r.u(.8, 1.5), r.u(.06, .2), .6, .6, .4)
    s.lowcut(r.u(90, 130)); s.space(1.0, delay=1.3)
    s.what = "A soft, flute-like lead with a breath of bow noise"
    s.nouns = ["Soft Lead", "Flute Lead", "Whistle", "Pipe Lead", "Recorder", "Gentle Lead", "Ocarina"]

def lead_vox(s):
    r = s.r; lead_base(s)
    a, b = r.pick([(A_, E_), (O_, A_), (E_, I_), (AE_, A_), (U_, O_)])
    s.choir(a, b, r.u(.8, 1), .3)
    s.set(subLevel=r.u(.1, .3), detune=r.u(3, 6), cutoff=s.cut(2200, 5000), ensMix=r.u(.2, .45), choirAir=r.u(.2, .45), choirTone=r.lg(4500, 8000),
          choirVibrato=r.u(6, 12), vowelLfoDepth=0, saturation=r.u(2, 4))
    s.mod(PRESSURE, VOWEL, r.u(.5, .8)); s.mod(SLIDE, VOWEL, r.u(.4, .7))
    env(s, r.u(.03, .1), r.u(.3, .7))
    fenv(s, r.u(.6, 1.2), .1, .6, .7, .4)
    s.lowcut(r.u(110, 150)); s.space(1.0, delay=1.3)
    s.tips.append("Pressure and Mod X change the vowel")
    s.what = f"A solo voice ({VOWEL_NAMES[a]} to {VOWEL_NAMES[b]}) for melodies"
    s.nouns = ["Vox Lead", "Voice Lead", "Solo Voice", "Diva", "Soprano", "Tenor", "Aria Lead"]

def lead_bowed(s):
    r = s.r; lead_base(s)
    s.set(strSection=0.0, strBow=r.u(.6, .95), strBody=r.u(.7, 1), strBright=r.u(.4, .7), strSize=r.u(.3, .85), strVibrato=r.u(.5, .85),
          subLevel=0, detune=0, drift=r.u(.5, .8), cutoff=s.cut(1800, 4800), resonance=r.u(.05, .1), ensMix=r.u(0, .12), saturation=r.u(1.5, 3.5))
    env(s, r.u(.05, .14), r.u(.3, .6))
    fenv(s, r.u(1, 1.8), r.u(.08, .25), .8, .6, .4)
    s.mod(VEL, CUTOFF, r.u(.12, .22))
    s.lowcut(r.u(80, 130)); s.space(1.0, delay=.6)
    s.what = "One bowed string: a solo violin, viola or cello by Size, with its own vibrato"
    s.nouns = ["Solo Violin", "Solo Cello", "Fiddle", "Solo Viola", "First Chair", "Soloist", "Bowed Lead"]

# ---- Keys & plucks -----------------------------------------------------------------------------
def pluck_base(s, decay, amount):
    r = s.r
    s.set(keyTrack=r.u(.7, .9), velSens=r.u(.45, .65), drift=r.u(.25, .45), spread=r.u(.3, .6))
    env(s, .005, decay * r.u(.5, .8), sustain=0.0, decay=decay)
    s.set(ampCurveD=r.u(-.5, -.1))          # the level holds on a little before it falls
    s.glue(out=r.u(7, 9))
    fenv(s, amount, .005, decay * r.u(.35, .7), 0.0, decay * .6)
    s.tips.append("Play it hard or soft: velocity is the pluck")

def pluck_pizz(s):
    r = s.r; pluck_base(s, r.u(.45, .85), r.u(2.2, 3.2))
    s.set(strSection=r.u(.4, .9), strBody=r.u(.5, 1), strSize=r.u(.3, .8), strBright=r.u(.4, .7), subLevel=r.u(.1, .25), detune=r.u(3, 6),
          cutoff=s.cut(900, 2400), resonance=r.u(.08, .14), ensMix=r.u(.3, .6), saturation=r.u(2, 4))
    s.lowcut(r.u(70, 110)); s.space(.9, delay=1.4)
    s.what = "Plucked strings with a wooden body"
    s.nouns = ["Pizzicato", "Pizz Section", "Plucked Strings", "Pizz", "Finger Strings", "Pluck Section"]

def pluck_synth(s):
    r = s.r; pluck_base(s, r.u(.35, .7), r.u(2.4, 3.4))
    s.set(strSection=r.u(.3, .8), subLevel=r.u(.15, .35), detune=r.u(6, 11), cutoff=s.cut(700, 1900), resonance=r.u(.1, .18), ensMix=r.u(.2, .5), saturation=r.u(3, 5.5))
    s.lowcut(r.u(90, 130)); s.space(.9, delay=1.8)
    s.what = "A bright synth pluck with an echo"
    s.nouns = ["Pluck", "Synth Pluck", "Arp Pluck", "Trance Pluck", "Pluck Keys", "Sparkle Pluck", "Staccato Synth"]

def pluck_bell(s):
    r = s.r; pluck_base(s, r.u(.8, 1.8), r.u(1.6, 2.6))
    s.set(strSection=r.u(.1, .4), subLevel=0, detune=r.u(2, 5), cutoff=s.cut(1500, 4000), resonance=r.u(.1, .18), ensMix=r.u(.3, .6), saturation=r.u(1, 2.5),
          granMix=r.u(.25, .4), granPitch=12, grainSize=r.u(.3, .45), granDensity=r.u(5, 8), xyX=r.u(.6, .8), ampRelease=r.u(1.2, 2.4))
    s.lowcut(r.u(130, 190)); s.space(1.3, delay=1.2)
    s.what = "A bell-like pluck whose tail turns into shimmering grains"
    s.nouns = ["Bell Pluck", "Glass Keys", "Chime", "Music Box", "Crystal Keys", "Star Keys", "Celesta"]

def keys_organ(s):
    r = s.r
    s.set(strSection=r.u(.1, .35), subLevel=r.u(.4, .65), detune=r.u(1, 4), drift=r.u(.2, .4), cutoff=s.cut(1400, 4500), resonance=r.u(.04, .1),
          keyTrack=.6, velSens=r.u(0, .2), ensMix=r.u(0, .25), spread=r.u(.3, .6), saturation=r.u(3, 6))
    env(s, .008, r.u(.08, .2), sustain=1.0)
    fenv(s, r.u(.3, .8), .005, .3, .7, .2)
    s.chorus(r.pick(["Wide", "June I", "Space D", "Polyhex"]), mix=r.u(.3, .5))
    s.lowcut(r.u(70, 100)); s.space(.8, delay=.5); s.wheel_opens()
    s.what = "Organ-like keys: saw and sub octave, a chorus, no ensemble"
    s.nouns = ["Organ", "Synth Organ", "Combo Organ", "Reed Keys", "Chapel Keys", "Drawbar Keys"]

def keys_vox(s):
    r = s.r; pluck_base(s, r.u(.5, 1.1), r.u(1.2, 2.2))
    a, b = r.pick([(A_, O_), (E_, A_), (O_, U_), (I_, E_), (AE_, MM_)])
    s.choir(a, b, r.u(.75, 1), 0.0)
    s.set(subLevel=r.u(.05, .2), cutoff=s.cut(2200, 5200), ensMix=r.u(.4, .7), choirAir=r.u(.2, .4), choirTone=r.lg(4000, 8000), vowelLfoDepth=0,
          vowelEnvSrc=2, vowelEnvAmt=r.u(.7, 1), saturation=r.u(1.5, 3))
    s.lowcut(r.u(110, 150)); s.space(1.0, delay=1.4)
    s.what = f"A plucked voice: each note says {VOWEL_NAMES[b]}-{VOWEL_NAMES[a]} as it fades"
    s.nouns = ["Vox Pluck", "Voice Keys", "Choir Keys", "Doo Keys", "Scat Keys", "Mallet Voices"]

def keys_stab(s):
    r = s.r
    s.set(strSection=r.u(.5, .9), subLevel=r.u(.1, .3), detune=r.u(7, 11), drift=r.u(.3, .5), cutoff=s.cut(700, 2000), resonance=r.u(.08, .15),
          keyTrack=.7, velSens=r.u(.5, .7), ensMix=r.u(.4, .7), spread=r.u(.5, .8), saturation=r.u(3.5, 6))
    env(s, .005, r.u(.12, .3), sustain=r.u(.3, .6), decay=r.u(.25, .5))
    fenv(s, r.u(2, 3.2), .005, r.u(.2, .45), r.u(.15, .4), .25)
    s.glue(out=r.u(6, 8)); s.lowcut(r.u(90, 130), shelf=r.u(1, 3)); s.space(.8, delay=1.3)
    s.what = "Chord stabs: short, wide and punchy"
    s.nouns = ["Chord Stab", "Stab", "Rave Stab", "Chord Hit", "Organ Stab", "Piano Stab", "Stab Keys"]

# ---- Basses ----------------------------------------------------------------------------------
def bass_base(s):
    r = s.r
    s.set(ensMix=r.u(0, .12), spread=r.u(0, .12), keyTrack=r.u(.5, .8), velSens=r.u(.4, .6), drift=r.u(.2, .4), detune=r.u(0, 4), strSection=r.u(0, .35))
    s.full = True; s.set(fxEOn=1, fxELoCut=25)

def bass_sub(s):
    r = s.r; bass_base(s)
    s.set(sawLevel=r.u(.3, .7), subLevel=r.u(.8, 1), cutoff=s.cut(180, 500), resonance=r.u(.04, .1), saturation=r.u(3, 6))
    env(s, .008, r.u(.12, .3), sustain=1.0)
    fenv(s, r.u(.6, 1.4), .005, r.u(.2, .5), .4, .2)
    s.space(.25, delay=0)
    s.what = "A round sub bass"
    s.nouns = ["Sub Bass", "Round Bass", "Deep Bass", "Low End", "Floor Bass", "808 Sub"]

def bass_pluck(s):
    r = s.r; bass_base(s)
    s.set(subLevel=r.u(.5, .8), cutoff=s.cut(220, 600), resonance=r.u(.1, .18), saturation=r.u(4, 7))
    env(s, .005, r.u(.1, .22), sustain=r.u(0, .5), decay=r.u(.25, .5))
    fenv(s, r.u(2.4, 3.6), .005, r.u(.14, .3), r.u(.05, .25), .2)
    s.space(.3, delay=.3)
    s.what = "A plucky analog bass with a snappy filter"
    s.nouns = ["Pluck Bass", "Analog Bass", "Snap Bass", "Synth Bass", "Rubber Bass", "Funk Bass"]

def bass_bowed(s):
    r = s.r; bass_base(s)
    s.set(strSection=r.u(.2, .6), strBow=r.u(.5, .9), strBody=r.u(.6, 1), strSize=1.0, strBright=r.u(.3, .5), subLevel=r.u(.4, .7),
          cutoff=s.cut(450, 1200), saturation=r.u(3, 5.5), ensMix=r.u(.1, .3))
    env(s, s.slow(r.u(.06, .2)), r.u(.4, .9))
    fenv(s, r.u(.9, 1.6), .15, .8, .55)
    s.space(.6, delay=0)
    s.what = "Bowed double basses"
    s.nouns = ["Bowed Bass", "Double Bass", "Contrabass", "Arco Bass", "Upright Bows", "Bass Section"]

def bass_growl(s):
    r = s.r; bass_base(s)
    s.set(subLevel=r.u(.4, .7), detune=r.u(6, 11), strSection=r.u(.4, .8), cutoff=s.cut(250, 700), resonance=r.u(.12, .2), saturation=r.u(7, 11))
    env(s, .008, r.u(.15, .35), sustain=.95)
    fenv(s, r.u(1.5, 2.8), r.u(.01, .12), r.u(.3, .7), .35, .2)
    s.dist(r.pick(["Hard", "Overdrive", "Fuzz", "Diode", "Transformer"]), r.u(.3, .55), r.u(.35, .55), tone=r.u(.4, .65))
    src = s.lfo(r.pick([SINE, TRI, SAWDOWN]), div=r.pick([D4, D8, D8, D16]))
    if src: s.mod(src, CUTOFF, r.u(.1, .22))
    s.wheel_opens(.3); s.space(.25, delay=0)
    s.what = "A detuned, distorted bass whose filter moves in time with the song"
    s.nouns = ["Growl Bass", "Reese Bass", "Dirty Bass", "Wobble Bass", "Grit Bass", "Saw Bass"]

# ---- Textures --------------------------------------------------------------------------------
def tex_cloud(s):
    r = s.r
    s.set(strSection=r.u(.4, .9), subLevel=r.u(0, .2), detune=r.u(7, 12), drift=r.u(.7, 1), cutoff=s.cut(1800, 7000), ensMix=r.u(.3, .7),
          spread=r.u(.7, 1), saturation=r.u(1.5, 3.5), granMix=.4, granPitch=r.pick([12, 12, 0, -12, 7]), grainSize=r.u(.3, .5),
          granDensity=r.u(4, 8), granSpread=r.u(1, 1.5), xyX=r.u(.85, 1))
    env(s, s.slow(r.u(1, 2.5)), s.slow(r.u(3, 6)))
    fenv(s, r.u(.3, .8), 1.0, 2.0, .8)
    a = s.lfo(SMOOTH, rate=r.lg(.04, .1))
    if a: s.mod(a, GRANPOS, r.u(.6, 1))
    s.lowcut(r.u(90, 160)); s.space(1.5)
    s.what = "A cloud of grains around the chord, with the string machine far behind"
    s.nouns = ["Grain Cloud", "Cloud", "Particles", "Nebula", "Swarm", "Dust", "Granular Veil"]

def tex_drone(s):
    r = s.r
    s.set(strSection=r.u(.5, 1), subLevel=r.u(.3, .55), detune=r.u(8, 12), drift=1.0, cutoff=s.cut(350, 1300), resonance=r.u(.06, .14), ensMix=r.u(.5, .8),
          ensRate=r.u(.06, .12), spread=r.u(.6, 1), saturation=r.u(3.5, 6.5), granMix=r.u(.25, .4), granPitch=r.pick([-24, -12, -12]), grainSize=.5,
          granDensity=r.u(6, 8), granSpread=1.5, xyX=r.u(.6, .85))
    env(s, s.slow(r.u(1.5, 3)), s.slow(r.u(4, 7)), sustain=1.0)
    fenv(s, r.u(.2, .6), 2.0, 3.0, .8)
    a = s.lfo(SMOOTH, rate=r.lg(.02, .07))
    if a: s.mod(a, CUTOFF, r.u(.1, .2))
    s.lowcut(r.u(30, 45)); s.full = True; s.space(1.5, delay=.3)
    s.what = "A slow drone that never quite stands still: hold one or two low notes"
    s.nouns = ["Drone", "Undercurrent", "Bedrock", "Hum", "Abyss Drone", "Monolith", "Engine Room"]

def tex_wind(s):
    r = s.r
    s.choir(r.pick([A_, AE_, E_]), r.pick([O_, U_, ER_]), r.u(.8, 1), .5)
    s.set(sawLevel=r.u(.2, .5), subLevel=0, strBow=r.u(.7, 1), strSection=r.u(.5, 1), drift=r.u(.8, 1), cutoff=s.cut(3500, 10000), ensMix=r.u(.4, .8),
          spread=1.0, choirAir=1.0, choirTone=r.lg(5000, 11000), vowelLfoRate=r.u(.05, .12), vowelLfoDepth=1.0, granMix=r.u(.15, .35),
          granPitch=r.pick([0, 12]), xyX=r.u(.55, .8), saturation=r.u(1, 2.5))
    env(s, s.slow(r.u(.8, 2)), s.slow(r.u(2.5, 5)))
    a = s.lfo(SMOOTH, rate=r.lg(.08, .3))
    if a: s.mod(a, VOLUME, -r.u(.2, .45)); s.mod(a, PAN, r.u(.3, .6))
    s.lowcut(r.u(180, 300), shelf=r.u(2, 4)); s.space(1.4)
    s.what = "Wind and breath with a hint of pitch: rosin and air, gusting by themselves"
    s.nouns = ["Wind", "Breath", "Air", "Gusts", "Sea Breeze", "Draught", "Exhale"]

def tex_reverse(s):
    r = s.r
    s.set(strSection=r.u(.5, .9), subLevel=r.u(.05, .2), detune=r.u(6, 10), cutoff=s.cut(900, 3000), ensMix=r.u(.5, .8), spread=r.u(.6, .9), saturation=r.u(2, 4))
    a = s.slow(r.u(1.2, 2.6))
    env(s, a, r.u(.08, .25), sustain=1.0)
    fenv(s, r.u(2, 3.4), a, .5, 1.0, .2)
    s.set(ampCurveA=r.u(-1, -.6), fCurveA=r.u(-1, -.5))
    s.lowcut(r.u(80, 130)); s.space(1.1, delay=.8)
    s.what = "A sound played backwards: it creeps in, rushes up and stops when you let go"
    s.tips.append("Press the keys early: the note peaks after its attack time")
    s.nouns = ["Reverse Swell", "Backwards", "Rewind", "Inhale", "Reverse Strings", "Suck Up", "Riser"]

# ---- Rhythmic --------------------------------------------------------------------------------
def rhy_gate(s):
    r = s.r
    str_machine(s) if r.chance(.6) else pad_warm(s)
    pattern = r.pick(["Classic 16ths", "Trance Drive", "Offbeat", "Gallop", "Dotted 3-3-2", "Broken Beat", "Accents", "Ghost Notes", "Half Time"])
    env(s, .01, r.u(.3, .7), sustain=1.0)
    s.set(cutoff=s.cut(2200, 7000))
    s.gate(pattern, div=r.pick([2, 2, 2, 1, 5]), depth=r.u(.85, 1), length=r.u(.4, .7), swing=r.pick([0, 0, .1, .16]), attack=r.u(1.5, 4), release=r.u(25, 60))
    s.set(fxDlOn=1, fxDlTime=r.pick([3, 3, 2]), fxDlFeed=r.u(.3, .5), fxDlMix=r.u(.15, .25), fxDlRoute=0, fxDlFilter=3, fxDlCut=r.lg(350, 700))
    s.what = f"Held chords chopped by the trance gate ({pattern}), in time with the song"
    s.tips = ["Hold a chord and let the gate play it"]
    s.nouns = ["Gate", "Trance Gate", "Chopper", "Gated Strings", "Stutter Chords", "Rhythm Gate", "Pulse Chords"]

def rhy_lfo(s):
    r = s.r; pad_base(s)
    s.set(cutoff=s.cut(380, 1100), resonance=r.u(.1, .18))
    env(s, .02, r.u(.4, .9), sustain=1.0)
    fenv(s, r.u(.3, .8), .01, .5, .6)
    src = s.lfo(r.pick([SAWDOWN, SAWDOWN, SQUARE, TRI, SANDH]), div=r.pick([D4, D8, D8, D16, 10]))
    if src: s.mod(src, CUTOFF, r.u(.3, .5))
    b = s.lfo(r.pick([SINE, TRI]), div=r.pick([BARS2, BARS4, BARS8]))
    if b: s.mod(b, CUTOFF, r.u(.1, .2))
    s.lowcut(r.u(80, 120)); s.space(.8, delay=1.6)
    s.what = "A filter that ticks in time with the song while a slower LFO opens and closes it"
    s.tips = ["Hold a chord: the rhythm comes from the LFOs"]
    s.nouns = ["Filter Sequence", "Tick Pad", "Step Filter", "Motor Pad", "Sequenced Pad", "Clockwork", "Pulse Pad"]

# (the library's numbers for them, Source/DSP/BowshotsLibrary.h)
BOW_GENRES = ["classical", "cinematic", "jazz", "soul", "gospel", "trance", "house", "hip-hop"]
BOW_ROLES = ["swell", "progression", "sequence", "line"]

def rhy_bowshots(s, phrases):
    r = s.r
    kind = r.pick([str_section, str_machine, pad_warm, choir_aah, pluck_synth, str_staccato])
    kind(s)
    wanted = {"Trance": [5], "House": [6], "Ambient": [0, 1], "Cinematic": [1, 1, 0], "Pop": [3, 4, 7, 2]}[s.genre]
    genre = r.pick(wanted)
    short = kind in (pluck_synth, str_staccato)
    pool = [p for p in phrases if p["genre"] == genre and ((p["role"] in (2, 3)) if short else (p["role"] in (0, 1)))]
    ph = r.pick(pool)
    s.set(bowOn=1, bowPhrase=ph["index"], bowRate=1, bowSwell=r.u(.1, .3) if short else r.u(.4, .8), bowLegato=r.u(.7, .95) if short else r.u(.95, 1.1),
          bowOctave=0, bowLatch=0, bowFlair=1, bowSeed=r.randint(1, 99))
    s.what = f"Hold one key and it plays a {BOW_GENRES[ph['genre']]} {BOW_ROLES[ph['role']]}"
    s.tips = ["Hold adds Hold on the BOWSHOTS page; switch Bowshots off to play the sound yourself"]
    s.notes = []
    s.nouns = ["Phrase", "Bowshots", "Progression", "Motif", "Sequence", "Player", "Pattern"]

RECIPES = {   # (recipe, weights per genre in GENRES order)
    "Strings": [(str_machine, [5, 6, 3, 2, 8]), (str_section, [4, 3, 4, 7, 6]), (str_chamber, [1, 2, 3, 4, 4]), (str_low, [2, 1, 3, 6, 2]),
                (str_high, [5, 3, 5, 3, 3]), (str_staccato, [3, 6, 0, 4, 3]), (str_tremolo, [1, 0, 2, 4, 1]), (str_swell, [3, 1, 6, 5, 2])],
    "Pads": [(pad_warm, [3, 4, 5, 4, 6]), (pad_sweep, [5, 4, 3, 3, 3]), (pad_glass, [4, 2, 6, 3, 3]), (pad_dark, [2, 2, 5, 7, 1]),
             (pad_tape, [1, 3, 5, 2, 4]), (pad_phased, [3, 4, 3, 2, 3]), (pad_vox, [3, 2, 5, 5, 3]), (pad_juno, [3, 5, 2, 1, 6]), (pad_pump, [6, 7, 0, 0, 3])],
    "Choirs": [(choir_aah, [5, 4, 4, 5, 6]), (choir_ooh, [3, 4, 5, 4, 6]), (choir_boys, [5, 2, 5, 5, 3]), (choir_monks, [1, 1, 5, 7, 1]),
               (choir_envelope, [3, 4, 3, 3, 4]), (choir_talk, [5, 6, 1, 1, 4]), (choir_breath, [2, 2, 6, 4, 2]),
               (choir_ensemble, [4, 3, 4, 5, 4]), (choir_stab, [5, 6, 1, 2, 5])],
    "Brass": [(brass_swell, [3, 2, 3, 5, 3]), (brass_stab, [5, 6, 0, 2, 5]), (brass_soft, [1, 2, 5, 5, 3])],
    "Leads": [(lead_sing, [7, 4, 1, 2, 4]), (lead_soft, [2, 3, 5, 3, 4]), (lead_vox, [3, 3, 3, 3, 3]), (lead_bowed, [1, 1, 4, 6, 2])],
    "Keys & Plucks": [(pluck_pizz, [2, 2, 2, 5, 4]), (pluck_synth, [7, 5, 1, 1, 4]), (pluck_bell, [3, 2, 7, 4, 3]), (keys_organ, [1, 5, 2, 1, 4]),
                      (keys_vox, [2, 3, 3, 2, 3]), (keys_stab, [4, 7, 0, 1, 3])],
    "Basses": [(bass_sub, [3, 4, 3, 3, 4]), (bass_pluck, [4, 5, 1, 1, 4]), (bass_bowed, [0, 0, 3, 5, 1]), (bass_growl, [4, 3, 1, 2, 2])],
    "Textures": [(tex_cloud, [3, 2, 5, 3, 3]), (tex_drone, [1, 1, 5, 6, 1]), (tex_wind, [1, 1, 4, 4, 1]), (tex_reverse, [5, 5, 2, 4, 4])],
    "Rhythmic": [(rhy_gate, [6, 4, 1, 2, 3]), (rhy_lfo, [3, 4, 2, 2, 3]), (rhy_bowshots, [3, 3, 4, 5, 4])],
}

# ==============================================================================================
# Characters
# ==============================================================================================
def make_morphing(s):
    """A classic sound that moves by itself: something slow on the XY pad, the filter or the vowel."""
    r, done = s.r, []
    sustained = s.p["ampSustain"] > 0.5
    def xy_voices():
        src = s.slow_lfo()
        if not src: return False
        if not s.p["choirOn"]:
            a, b = r.pick([(A_, O_), (O_, U_), (E_, A_), (AE_, O_), (A_, MM_), (OE_, A_)])
            s.set(choirOn=1, vowelA=a, vowelB=b, choirAir=r.u(.2, .45), choirTone=r.lg(3500, 8000), vowelLfoDepth=r.u(.3, .7))
        if s.category == "Choirs":      # a choir stays a choir: the strings only come and go under it
            s.set(xyY=.8); s.mod(src, XYY, r.u(.15, .2))
            done.append("strings rise and fall under the voices (the XY pad)"); return True
        s.set(xyY=.5); s.mod(src, XYY, r.u(.38, .5))
        done.append("the XY pad drifts between strings and choir"); return True
    def xy_grains():
        src = s.slow_lfo()
        if not src: return False
        if s.p["granMix"] < .2: s.set(granMix=r.u(.28, .4), granPitch=r.pick([12, 12, -12, 0]), grainSize=r.u(.35, .5), granDensity=r.u(5, 8))
        s.set(xyX=.5); s.mod(src, XYX, r.u(.4, .5))
        done.append("the XY pad drifts between the ensemble and the grains"); return True
    def cutoff_lfo():
        src = s.slow_lfo()
        if not src: return False
        s.mod(src, CUTOFF, r.u(.14, .28)); done.append("a slow LFO opens and closes the filter"); return True
    def modenv_opens():
        s.set(modEnvA=r.u(2.5, 6), modEnvD=2.0, modEnvS=1.0, modEnvR=s.p["ampRelease"], modCurveA=r.u(-.3, .4))
        s.mod(MODENV, r.pick([CUTOFF, CUTOFF, GRANMIX, ENSMIX]), r.u(.2, .4))
        done.append("it keeps changing for seconds while you hold it (the mod envelope)"); return True
    def vowel_lfo():
        if not s.p["choirOn"]: return False
        src = s.slow_lfo()
        if not src: return False
        s.set(vowelLfoDepth=0.0); s.mod(src, VOWEL, r.u(.6, 1)); done.append("an LFO walks from one vowel to the other"); return True
    def pan_lfo():
        src = s.slow_lfo(SINE)
        if not src: return False
        s.mod(src, PAN, r.u(.35, .6)); s.mod(src, ENSMIX, r.u(.15, .3)); done.append("it sways from side to side"); return True
    first = [xy_voices, xy_grains] if r.chance(.5) else [xy_grains, xy_voices]
    if s.category == "Basses" or not sustained: first = [cutoff_lfo, pan_lfo]
    if r.chance(.6) or s.category in ("Pads", "Textures", "Choirs"):
        for f in first:
            if f(): break
    rest = [cutoff_lfo, modenv_opens, vowel_lfo, pan_lfo]
    r.shuffle(rest)
    for f in rest:
        if len(done) >= 2: break
        if sustained or f is not modenv_opens: f()
    if not done: modenv_opens()
    s.notes.append("It moves by itself: " + " and ".join(done[:2]))

def make_unique(s):
    r = s.r
    sustained = s.p["ampSustain"] > 0.5
    twists = []
    def hybrid():
        if s.p["choirOn"]: return False
        a, b = r.pick([(MM_, A_), (O_, AE_), (Y_, U_), (ER_, O_), (I_, MM_), (OE_, E_)])
        s.set(choirOn=1, vowelA=a, vowelB=b, xyY=r.u(.35, .55), vowelMorph=r.u(.2, .8), choirAir=r.u(.2, .5), choirTone=r.lg(3000, 8000))
        s.notes.append(f"Unusual: a choir on {VOWEL_NAMES[a]}-{VOWEL_NAMES[b]} sings inside it"); return True
    def phased():
        if s.p.get("fxPhOn"): return False
        s.phaser(depth=r.u(.8, 1), mix=r.u(.45, .6)); s.notes.append("Unusual: a deep phaser turns slowly through it"); return True
    def bent():
        s.set(ampCurveA=r.pick([-1, -.7, .7, 1]), ampCurveR=r.pick([-1, -.6, .6, 1]), fCurveA=r.pick([-1, 1]), fCurveD=r.pick([-.8, .8]))
        s.notes.append("Unusual: its envelopes are bent, so notes start and end their own way (see the envelope pictures)"); return True
    def fifths():
        s.set(granMix=r.u(.25, .4), granPitch=r.pick([7, 7, -5, 5]), grainSize=r.u(.3, .45), granDensity=r.u(5, 8), xyX=r.u(.6, .8))
        s.notes.append(f"Unusual: grains {int(s.p['granPitch']):+d} semitones from the notes follow every chord"); return True
    def ponticello():
        if s.category not in ("Strings", "Leads", "Keys & Plucks", "Basses"): return False
        if r.chance(.5):
            s.set(strBright=1.0, strBody=r.u(.7, 1), strBow=max(s.p["strBow"], r.u(.6, .9))); s.notes.append("Unusual: bowed at the bridge, thin and glassy")
        else:
            s.set(strBright=r.u(0, .15), strBody=r.u(.8, 1), strBow=max(s.p["strBow"], r.u(.3, .5))); s.notes.append("Unusual: bowed over the fingerboard, soft and flute-like")
        return True
    def other_chorus():
        if s.p.get("fxChOn"): return False
        kind = r.pick(["Polyhex", "Space D", "C-sharp 80", "Solana", "Jove 4"])
        s.chorus(kind, mix=r.u(.45, .6)); s.set(ensMix=s.p["ensMix"] * .3, fxChNoise=r.u(.1, .3))
        s.notes.append(f"Unusual: the {kind} chorus (with its hiss) does the widening, not the ensemble"); return True
    def every_note_differs():
        s.mod(RANDOM, PAN, r.u(.5, .9)); s.mod(RANDOM, CUTOFF, r.u(.1, .2)); s.mod(KEYTRACK, PAN, r.u(.3, .5))
        s.notes.append("Unusual: every note gets its own place and brightness, low notes left, high notes right"); return True
    def band_echo():
        s.set(fxDlOn=1, fxDlTime=r.pick([3, 6, 4, 1]), fxDlFeed=r.u(.5, .65), fxDlMix=r.u(.22, .32), fxDlRoute=0, fxDlFilter=5, fxDlCut=r.lg(700, 2400), fxDlRes=r.u(.3, .6))
        s.notes.append("Unusual: a thin, band-passed echo answers every note"); return True
    def pressure_voice():
        if s.p["choirOn"]: return False
        s.set(choirOn=1, vowelA=r.pick([A_, E_, O_]), vowelB=r.pick([I_, U_, AE_]), xyY=0.0, choirAir=r.u(.2, .4))
        s.mod(PRESSURE, XYY, r.u(.6, .9)); s.mod(WHEEL, XYY, r.u(.6, .9))
        s.notes.append("Unusual: pressure or the mod wheel turns it into a choir"); return True
    twists = [hybrid, phased, bent, fifths, ponticello, other_chorus, every_note_differs, band_echo, pressure_voice]
    if not sustained: twists = [bent, fifths, ponticello, other_chorus, every_note_differs, band_echo]
    r.shuffle(twists)
    for f in twists:
        if f(): break

def make_experimental(s):
    r, done = s.r, 0
    def sandh_filter():
        src = s.lfo(SANDH, div=r.pick([D16, D8, D8, 13]))
        if not src: return False
        s.set(resonance=r.u(.14, .2)); s.mod(src, CUTOFF, r.u(.2, .4)); s.notes.append("Experimental: a random filter step on every sixteenth or eighth"); return True
    def seasick():
        src = s.lfo(r.pick([SMOOTH, SANDH, SINE]), rate=r.lg(.1, 2))
        if not src: return False
        s.mod(src, PITCH, r.u(.008, .035)); s.mod(RANDOM, PITCH, r.u(.003, .012)); s.set(drift=1.0)
        s.notes.append("Experimental: the pitch will not hold still, and no two notes agree"); return True
    def low_grains():
        s.set(granMix=.4, granPitch=r.pick([-24, -24, 7, -5, -19]), grainSize=.5, granDensity=r.u(2, 3.5), granSpread=1.5, xyX=r.u(.85, 1))
        s.notes.append(f"Experimental: sparse grains {int(s.p['granPitch']):+d} semitones away take over"); return True
    def wrecked():
        kind = r.pick(["Fold", "Fuzz", "Octave", "Zigzag", "Bitcrush", "Rectify", "Bias", "Squash"])
        s.dist(kind, r.u(.35, .7), r.u(.35, .6)); s.notes.append(f"Experimental: run through the {kind} distortion"); return True
    def flutter():
        src = s.lfo(r.pick([SQUARE, TRI, SANDH]), rate=r.u(6, 16))
        if not src: return False
        dst = VOWEL if s.p["choirOn"] else r.pick([VOLUME, PAN])
        s.mod(src, dst, r.u(.5, .9) * (-1 if dst == VOLUME else 1)); s.notes.append("Experimental: a fast LFO makes it flutter"); return True
    def cavern():
        s.set(fxRvOn=1, fxRvMix=r.u(.45, .6), fxRvSize=1.0, fxRvDecay=r.u(14, 20), fxRvDamp=r.u(.2, .5), fxRvAir=r.u(.4, .8))
        s.notes.append("Experimental: it plays into a 15 to 20 second space"); return True
    def odd_gate():
        if s.p["gateOn"]: return False
        pattern = r.pick(["Morse", "Stutter", "Broken Beat", "Build Up", "Swell Pulse", "Ghost Notes"])
        s.gate(pattern, div=r.pick([2, 5, 7, 3]), depth=r.u(.7, 1), length=r.u(.3, .8), swing=r.pick([0, .2, .33]), steps=r.pick([16, 12, 7, 5, 11]))
        s.notes.append(f"Experimental: a gate of {int(s.p['gateSteps'])} steps ({pattern}) cuts it up against the bar"); return True
    def swoop():
        s.set(modEnvA=.001, modEnvD=r.u(.15, 1.5), modEnvS=0.0, modEnvR=.3)
        s.mod(MODENV, PITCH, r.pick([-1, 1]) * r.u(.04, .5)); s.notes.append("Experimental: every note falls or rises into its pitch"); return True
    moves = [sandh_filter, seasick, low_grains, wrecked, flutter, cavern, odd_gate, swoop]
    r.shuffle(moves)
    for f in moves:
        if done >= 2: break
        if f(): done += 1

# ==============================================================================================
def tone_word(s):
    if s.p.get("voiceModel") and s.p["xyY"] >= 1.0:       # (a choir has no filter: it sings softly or loudly)
        e = s.p["voiceEffort"]
        return "hushed" if e < .2 else "soft" if e < .36 else "warm" if e < .52 else "open" if e < .64 else "bright"
    c = s.p["cutoff"] * 2 ** (min(s.p["filterEnvAmt"], 3) * s.p["fSustain"] * .5)
    return "very dark" if c < 700 else "dark" if c < 1500 else "warm" if c < 3200 else "open" if c < 6500 else "bright"

def speed_word(s):
    a = s.p["ampAttack"]
    return "instant" if a < .02 else "quick" if a < .12 else "a soft start" if a < .4 else "slow" if a < 1.2 else "very slow"

def clause(text, limit=48):
    """The first clause of a sentence, for the short descriptions."""
    for stop in (": ", " (", ", ", " and ", " while ", " so "):
        first = 30 if stop == ", " else 8       # "A bright, breathy choir" keeps its adjectives
        if stop in text[first:]: text = text[:text.index(stop, first)]
    if len(text) > limit: text = text[:limit].rsplit(" ", 1)[0]
    text = text.rstrip(" ,;:.")
    while text.rsplit(" ", 1)[-1] in ("or", "and", "the", "a", "an", "of", "to", "with", "in", "on", "every", "its"):
        text = text.rsplit(" ", 1)[0].rstrip(" ,;:.")
    return text[0].upper() + text[1:]

def american(text):
    """What people read is in US spelling (the owner, 26 December). The names of the presets stay: a song and a list of favorites find them by name."""
    for a, b in (("olour", "olor"), ("towards", "toward"), ("entre of", "enter of"), ("grey", "gray"), ("eighbour", "eighbor"), ("avourite", "avorite"), ("learnt", "learned"), ("traveller", "traveler")): text = text.replace(a, b)
    return text

def describe(s):
    """One or two short phrases (the owner, 0.4.1): what it is, then what sets it apart."""
    if getattr(s, "fixed_text", None): return s.fixed_text
    what = s.what if len(s.what) <= 56 else clause(s.what, 56)
    extra = ""
    for label in ("Unusual: ", "Experimental: "):
        for n in s.notes:
            if not extra and n.startswith(label): extra = clause(n[len(label):])
    if not extra and any(n.startswith("It moves by itself") for n in s.notes): extra = f"{tone_word(s).capitalize()}, moves by itself"
    if not extra: extra = f"{tone_word(s)}, {speed_word(s)}".capitalize()
    return f"{what}. {extra}."

def read_phrases():
    text = open(os.path.join(ROOT, "Source/DSP/BowshotsLibraryData.h")).read()
    text = text[text.index("kBowPhrases[]"):]
    rows = re.findall(r'\{ "([^"]*)", "([^"]*)", (\d+), (\d+), (\d+), (\d+), (\d+), (\d+), (\d+), (\d+) \}', text)
    return [dict(index=i, name=row[0], chords=row[1], genre=int(row[2]), role=int(row[4])) for i, row in enumerate(rows)]

def give_phrases(presets):
    """The sounds that read their notes, and the choirs whose words go by note colour, each with the Bowshots phrase that
    is written for it (tools/bowshots_parts.py; the first one, where there are several). Bowshots stays off: the keys play
    the sound, and the phrase is there when it is switched on. No Swell, which would take a stroke its beginning."""
    written, numbers = {}, {p["name"]: p["index"] for p in read_phrases()}
    for p in bowshots_parts.PHRASES: written.setdefault(p["sound"], numbers[p["name"]])
    for s in presets:
        if s.name in written: s.set(bowPhrase=written.pop(s.name), bowSwell=0.0, bowLegato=1.0)
    if written: raise SystemExit(f"phrases for sounds that are not there: {', '.join(written)}")

def apportion(weights, total):
    """Shares `total` places by weight (largest remainders)."""
    whole = sum(weights)
    exact = [w * total / whole for w in weights]
    counts = [int(e) for e in exact]
    for i in sorted(range(len(weights)), key=lambda i: exact[i] - counts[i], reverse=True)[:total - sum(counts)]:
        counts[i] += 1
    return counts

def build():
    phrases = read_phrases()
    used, presets = set(), []
    for gi, genre in enumerate(GENRES):
        slot = 0
        for category, count in CATEGORIES:
            recipes = RECIPES[category]
            counts = apportion([w[gi] for _, w in recipes], count)
            for (recipe, _), n in zip(recipes, counts):
                order = list(range(n))
                rng_for("order", genre, recipe.__name__).shuffle(order)
                for k in range(n):
                    r = rng_for(genre, category, recipe.__name__, k)
                    t = (order[k] + 0.5) / n                     # spreads each kind from dark to bright
                    s = Sound(r, genre, category, t)
                    recipe(s, phrases) if recipe is rhy_bowshots else recipe(s)
                    if category == "Choirs": to_voices(s, recipe.__name__, k)
                    s.character = CHARACTERS[(slot + gi) % len(CHARACTERS)]
                    slot += 1
                    if s.character == "Classic":        pass
                    elif s.character == "Morphing":     make_morphing(s)
                    elif s.character == "Unique":       make_unique(s)
                    else:                               make_experimental(s)
                    # A name of its own
                    words = GENRE_WORDS[genre]
                    for attempt in range(400):
                        word = r.pick(CHAR_WORDS[s.character]) if r.chance(.35) else r.pick(words)
                        name = f"{word} {r.pick(s.nouns)}"
                        if name not in used and word.lower() not in name[len(word):].lower(): break
                    else:
                        raise SystemExit(f"ran out of names for {genre} {category}")
                    used.add(name)
                    s.name = name
                    s.recipe = recipe.__name__
                    if category == "Choirs": to_choir(s, recipe.__name__, k)
                    presets.append(s)
    # "Glass Pad" of 0.3 was liked as it was: it stays, value for value, in place of one of its kind.
    keep = re.search(r'<JousimiesPreset name="Glass Pad".*?</JousimiesPreset>', open(os.path.join(ROOT, "Tests/TestPresets.jbank")).read(), re.S).group(0)
    glass = next(s for s in presets if s.genre == "Ambient" and s.recipe == "pad_glass" and s.character == "Classic")
    glass.p = {k: float(v) for k, v in re.findall(r'<Param id="(\w+)" value="([^"]*)"', keep)}
    glass.name, glass.fixed_text = "Glass Pad", "Granular-heavy shimmer (+12 st grains), 4 s release. LFOs wander the grain position and the filter."
    # The sound the plug-in opens with keeps the name it had.
    first = next(s for s in presets if s.genre == "Pop" and s.recipe == "str_machine" and s.character == "Classic")
    used.discard(first.name)
    first.name = "Solina Strings 77"
    first.p["fxDlOn"] = 0
    return presets

# ==============================================================================================
# Acoustic Strings (0.6.0): bowed players on wooden instruments, the Acoustic engine
# ==============================================================================================
# A category of its own beside the 900. These presets are not drawn from seeds but written out one by
# one: each starts from one of the eight sounds that the owner heard and approved (STARTS) and moves a
# few controls away from it. The first eight are those sounds themselves, with space and level added.
# --list FILE writes down for every preset where it starts and what was moved.
ACOUSTIC_CATEGORY = "Acoustic Strings"
BOWPRESS, BOWPOS = 13, 14                                          # the engine's own places in the mod matrix
ORCHESTRA, VIOLINS, VIOLAS, CELLOS, BASSES = range(5)              # acInstrument
EVEN, GUT, SYNTHETIC, STEEL = range(4)                             # acStrings
FULL_BODY, SMOOTH_BODY, BRIGHT_BODY = range(3)                     # acViolin
SUSTAIN, STACCATO, SPICCATO, MARCATO, PIZZICATO, SNAP, TREMOLO, HARMONICS, COL_LEGNO = range(9)      # acArticulation
NO_FRILL, SCOOP, SLIDE_UP, FALL, GRACE_BELOW, GRACE_ABOVE, TRILL_HALF, TRILL_WHOLE, SWELL, FORTEPIANO = range(10)      # acFrill
DL16, DL8T, DL8, DL8D, DL4T, DL4, DL4D, DL2 = range(8)             # delay times
D2DOT = 8                                                          # an LFO of three beats

# What the eight sounds share: four players at the middle of every control, a plain envelope, the filter
# out of the way, and nothing at all behind them.
HEARD = dict(stringEngine=1, acPlayers=4, acBow=.55, acPosition=.5, acVibrato=.5, acHuman=.5, acSize=0.0, acMute=0.0, acRosin=.5,
             acMachine=0.0, acArticulation=0, acFrill=0, acFrillAmount=.5, acInstrument=ORCHESTRA, acQuality=1, acMovement=.5, acTexture=.5,
             acStrings=EVEN, acViolin=FULL_BODY, acSolo=0.0, acLength=.5, acKnock=.5, acSection=0, acStage=0.0,
             ampAttack=.15, ampDecay=.3, ampSustain=.9, ampRelease=.35, cutoff=12000, keyTrack=.3, filterEnvAmt=0.0, velSens=.4, spread=.6,
             vibratoRate=5.0, atCutoff=0.0, atVibrato=0.0, timbreCutoff=0.0, saturation=0.0, granMix=0.0, xyX=.3, xyY=0.0, fxEOn=0)
STARTS = {
    "solo violin":        ("One violin", dict(acPlayers=1)),
    "smooth solo violin": ("One violin, Smooth", dict(acPlayers=1, acViolin=SMOOTH_BODY)),
    "bright solo violin": ("One violin, Bright", dict(acPlayers=1, acViolin=BRIGHT_BODY)),
    "plain solo violin":  ("One violin, Vibrato 25 %", dict(acPlayers=1, acVibrato=.25)),
    "violins":            ("Four violins", dict()),
    "orchestra":          ("The pad of the orchestra", dict(ampAttack=.5, ampRelease=.9)),
    "cellos":             ("Cellos on a low C", dict(acInstrument=CELLOS, ampAttack=.2, ampRelease=.45)),
    "basses":             ("Basses on a low E", dict(acInstrument=BASSES, ampAttack=.2, ampRelease=.45)),
}

PHRASES = read_phrases()

# ---- What a row is put together from: each of these returns something that is done to a Sound ----
def more(**kw):
    return lambda s: s.set(**kw)

def amp(attack, release, sustain=.9, decay=.3, **kw):
    return more(ampAttack=attack, ampRelease=release, ampSustain=sustain, ampDecay=decay, **kw)

def struck(release, sustain=1.0, decay=.3, force=1.0, **kw):
    """Short bows and plucks: they start at once and have a length of their own, and velocity is the force of the
    hand. Release is how long a pluck may ring on when the key is let go; a lower sustain damps it while held."""
    def f(s):
        amp(.005, release, sustain, decay, velSens=force)(s)
        made_up(s)
        s.set(**kw)
    return f

def plays(index, name, octave=0, speed=1, length=1.0, swell=0.0, flair=1, seed=1):
    """One held key plays a Bowshots phrase (by number; the name is there to catch a slip)."""
    def f(s):
        if PHRASES[index]["name"] != name: raise SystemExit(f"phrase {index} is {PHRASES[index]['name']}, not {name}")
        s.set(bowOn=1, bowPhrase=index, bowRate=speed, bowSwell=swell, bowLegato=length, bowOctave=octave, bowLatch=0, bowFlair=flair, bowSeed=seed)
        s.phrase = name
    return f

def bow_opens(cut, octaves, attack, decay=1.0, sustain=.7, **kw):
    """The FILTER envelope on the bow: how bright the bow may get, from `cut` up by `octaves`."""
    return lambda s: s.set(cutoff=cut, filterEnvAmt=octaves, fAttack=attack, fDecay=decay, fSustain=sustain, fRelease=s.p["ampRelease"], **kw)

def hall(mix, decay, size, damp=.5, air=0.0):
    return more(fxRvOn=1, fxRvMix=mix, fxRvDecay=decay, fxRvSize=size, fxRvDamp=damp, fxRvAir=air)

def echo(time, feed, mix, cut=600, kind=3, res=.2, route=0, tone=.55):
    return more(fxDlOn=1, fxDlTime=time, fxDlFeed=feed, fxDlMix=mix, fxDlFilter=kind, fxDlCut=cut, fxDlRes=res, fxDlRoute=route, fxDlTone=tone)

def low(hz, shelf=0.0, top=None):
    """Room for the bass and the kick (a low cut, a little less at 220 Hz), and an old speaker's top if asked."""
    def f(s):
        s.set(fxEOn=1, fxELoCut=hz)
        if shelf: s.set(fxELoF=220, fxELoG=-shelf)
        if top:   s.set(fxEHiCut=top)
    return f

def mod(src, dst, amount):
    return lambda s: s.mod(src, dst, amount)

def wander(shape, hz, *targets):
    """An LFO of its own speed."""
    def f(s):
        src = s.lfo(shape, rate=hz)
        for dst, amount in targets: s.mod(src, dst, amount)
    return f

def in_time(shape, div, *targets):
    """An LFO in time with the song."""
    def f(s):
        src = s.lfo(shape, div=div)
        for dst, amount in targets: s.mod(src, dst, amount)
    return f

def late(seconds, *targets, curve=0.0):
    """The mod envelope as one long way: it gets there `seconds` after the note began, and stays."""
    def f(s):
        s.set(modEnvA=seconds, modEnvD=2.0, modEnvS=1.0, modEnvR=max(.3, s.p["ampRelease"]), modCurveA=curve)
        for dst, amount in targets: s.mod(MODENV, dst, amount)
    return f

def early(seconds, *targets):
    """The mod envelope the other way round: all of it at the start of the note, gone after `seconds`."""
    def f(s):
        s.set(modEnvA=.001, modEnvD=seconds, modEnvS=0.0, modEnvR=.3)
        for dst, amount in targets: s.mod(MODENV, dst, amount)
    return f

def grains(mix, pitch, size, density, scatter, x=1.0):
    return more(granMix=mix, granPitch=pitch, grainSize=size, granDensity=density, granSpread=scatter, xyX=x)

def chopped(pattern, div=2, depth=1.0, length=.6, swing=0.0, attack=3.0, release=40.0, steps=16):
    return lambda s: s.gate(pattern, div=div, depth=depth, length=length, swing=swing, attack=attack, release=release, steps=steps)

def phased(rate, depth, mix, feed=.5):
    return more(fxPhOn=1, fxPhRate=rate, fxPhDepth=depth, fxPhFeed=feed, fxPhPan=0.0, fxPhMix=mix)

def rough(kind, drive, mix, tone=.6, gain=-2.0):
    return more(fxDistOn=1, fxDistType=DIST.index(kind), fxDistDrive=drive, fxDistMix=mix, fxDistTone=tone, fxDistGain=gain)

def machine(**kw):
    """The string machine that plays under the players (as loud as Machine says)."""
    return more(**{**dict(sawLevel=1.0, subLevel=.1, detune=7.0, drift=.5, strSection=.7, strBody=0.0, strBow=0.0, ensMix=.7, ensRate=.16, ensDepth=3.0), **kw})

def voices(a, b, y, **kw):
    """Singers beside the players: the XY pad's height is the balance."""
    return more(**{**dict(choirEngine=1, choirOn=1, vowelA=a, vowelB=b, vowelMorph=.35, vowelLfoDepth=.25, vowelLfoRate=.08, xyY=y, voiceSingers=4, voiceEffort=.5,
                          voiceBreath=.25, voiceHuman=.5, voiceMouth=.52, voiceVibVar=.5, voiceGender=MIXED, voiceSize=0.0, voiceConsonant=C_NONE,
                          choirAir=0.0, choirTone=12000, choirVibrato=7.0, voiceModel=1, voiceSection=8, voiceStage=.9, voiceNose=0.0), **kw})

def squeezed(out=3.0):
    return lambda s: s.glue(out=out)

# ---- The presets -----------------------------------------------------------------------------
# name, genre, character, where it starts, what it says in the browser, the engine's controls that were
# moved, and then the rest of the patch. The mod wheel presses the bow unless a row gives it something else.
SECTIONS = [
    ("Violin Section", "Pop", "Classic", "violins", "A section of fourteen. Violas, cellos and basses further down.", dict(acSection=10, acStage=.8), amp(.3, .6, ampCurveA=.3, ampCurveR=-.4), hall(.32, 2.6, .8)),
    ("Low Cellos", "Cinematic", "Classic", "cellos", "Twelve cellos, made for the bottom octave.", dict(acSection=8, acStage=.75), amp(.25, .6, ampCurveA=.3, ampCurveR=-.4), hall(.28, 2.8, .85)),
    ("Deep Basses", "Cinematic", "Classic", "basses", "Eight double basses with weight.", dict(acSection=4, acStage=.7), amp(.25, .6, ampCurveA=.3, ampCurveR=-.4), hall(.17, 2.2, .7)),

    ("Uplifting Violins", "Trance", "Classic", "violins", "Sixteen violins to a note, wide and bright. For the big melody.",
     dict(acInstrument=VIOLINS, acPlayers=6, acBow=.68, acVibrato=.6, acRosin=.4, acSection=10, acStage=.7),
     amp(.09, .7), bow_opens(4200, 1.1, .25, .8, .7), hall(.27, 4.2, .85, .4), echo(DL8D, .38, .16), low(190, 2), more(spread=.9)),
    ("Anthem String Section", "Trance", "Classic", "violins", "Hard bows on steel strings, over the whole keyboard.",
     dict(acPlayers=6, acBow=.82, acMovement=.65, acHuman=.4, acStrings=STEEL, acSection=10, acStage=.65),
     amp(.03, .45, .95), bow_opens(2800, 1.7, .01, .6, .6), hall(.24, 3.2, .8), echo(DL8, .3, .12), low(120, 3), more(spread=.85, saturation=1.5)),
    ("Gated Violins", "Trance", "Classic", "bright solo violin", "Held chords chopped by the trance gate, in time with the song.",
     dict(acPlayers=4, acBow=.72, acVibrato=.35, acSection=8, acStage=.6),
     amp(.01, .3, 1.0), bow_opens(3800, 1.2, .3, .8, .8), chopped("Trance Drive", length=.55), hall(.24, 3.8, .85), echo(DL8D, .42, .2), low(200, 2), more(spread=.8)),
    ("Breakdown Strings", "Trance", "Morphing", "orchestra", "Opens for five seconds while you hold the chord.",
     dict(acVibrato=.6, acMovement=.6, acSection=8, acStage=.7),
     amp(.6, 1.6, 1.0), bow_opens(420, 3.7, 5.0, 1.0, 1.0), late(5.0, (BOWPRESS, .3)), hall(.32, 5.5, .95, .4), echo(DL8D, .4, .12), low(120, 2), more(spread=.9)),
    ("Sunrise Violas", "Trance", "Morphing", "orchestra", "The bow travels from fingerboard to bridge and back every four bars.",
     dict(acInstrument=VIOLAS, acBow=.6, acVibrato=.55, acSection=8, acStage=.7),
     amp(.28, .9), bow_opens(5200, .8, .4, 1.0, .8), in_time(TRI, BARS4, (BOWPOS, .45), (CUTOFF, .06)), hall(.28, 4.6, .9), echo(DL4, .35, .12), low(140, 1.5)),
    ("Restless Violins", "Trance", "Morphing", "bright solo violin", "Three violins that never turn their bows together.",
     dict(acInstrument=VIOLINS, acPlayers=3, acMovement=1.0, acTexture=.7, acRosin=.7, acHuman=.75, acBow=.6, acSection=0, acStage=.7),
     amp(.12, .6), wander(SMOOTH, .35, (BOWPRESS, .3)), wander(SMOOTH, .22, (PAN, .4)), hall(.24, 3.4, .8), echo(DL8D, .35, .14), low(180, 1.5), more(spread=.9)),
    ("Glass-Edge Violins", "Trance", "Unique", "bright solo violin", "Bowed right at the bridge: icy overtones, hardly a body.",
     dict(acPlayers=4, acPosition=.95, acBow=.52, acVibrato=.25, acRosin=.35, acSection=8, acStage=.6),
     amp(.2, 1.1), hall(.3, 5.0, .95, .25, .3), echo(DL8D, .5, .2, cut=2400, kind=5, res=.4), low(260, 3), more(spread=.85)),
    ("Weightless Violins", "Trance", "Experimental", "smooth solo violin", "The pitch floats, and no two notes agree.",
     dict(acPlayers=4, acInstrument=VIOLINS, acBow=.38, acPosition=.25, acMovement=.3, acVibrato=.2, acSection=8, acStage=.6),
     amp(.5, 2.0), bow_opens(2600, 1.0, 1.0, 1.5, .8), wander(SMOOTH, .18, (PITCH, .02)), mod(RANDOM, PITCH, .006), grains(.34, -12, .45, 6, 1.2, .8), hall(.36, 6.0, 1.0), low(170, 2)),

    ("Disco Violins", "House", "Classic", "violins", "Quick bows with bite, for stabs and long lines.",
     dict(acInstrument=VIOLINS, acPlayers=6, acBow=.76, acPosition=.62, acVibrato=.42, acRosin=.58, acSection=10, acStage=.6),
     amp(.015, .2, .85, .25), bow_opens(2600, 1.8, .008, .45, .5), hall(.22, 1.7, .55, .35), low(180, 2.5), more(velSens=.5, spread=.8, saturation=1.5)),
    ("Loft Quartet", "House", "Classic", "solo violin", "One player to a key: four notes make a quartet.",
     dict(acStrings=SYNTHETIC, acHuman=.55, acBow=.58, acSection=0, acStage=.8),
     amp(.09, .38, ampCurveR=-.3), bow_opens(3600, 1.0, .05, .6, .75), hall(.26, 1.6, .5), low(55, 1), more(spread=1.0, velSens=.5)),
    ("Soul Cellos", "House", "Classic", "cellos", "Warm cellos with a gentle vibrato.",
     dict(acVibrato=.55, acPosition=.4, acBow=.5, acStrings=SYNTHETIC, acSection=8, acStage=.7),
     amp(.12, .45, ampCurveA=.3, ampCurveR=-.4), bow_opens(650, 2.0, .12, .9, .6), hall(.24, 2.0, .65), low(60, 1)),
    ("Offbeat Strings", "House", "Classic", "violins", "Held chords that land on the offbeat.",
     dict(acBow=.66, acMovement=.3, acSection=8, acStage=.6),
     amp(.008, .18, 1.0), bow_opens(3400, 1.0, .01, .5, .8), chopped("Offbeat", length=.75, swing=.12), hall(.15, 1.5, .45), low(130, 2)),
    ("Filter Violins", "House", "Morphing", "violins", "Their brightness rides up and down every two bars.",
     dict(acInstrument=VIOLINS, acBow=.7, acSection=8, acStage=.6),
     amp(.02, .3, .95), bow_opens(850, .8, .01, .4, .5), in_time(TRI, BARS2, (CUTOFF, .32)), hall(.2, 1.9, .6), echo(DL8, .4, .14), low(160, 2), more(saturation=2.5)),
    ("Swaying Strings", "House", "Morphing", "orchestra", "The section leans left and right with the bar.",
     dict(acVibrato=.6, acMovement=.7, acPosition=.3, acBow=.5, acSection=8, acStage=.7),
     amp(.06, .5), bow_opens(1300, 1.3, .1, .8, .7), in_time(SINE, BAR1, (PAN, .55), (BOWPRESS, .2)), hall(.24, 2.2, .65), low(110, 1.5)),
    ("Dusty Violins", "House", "Unique", "plain solo violin", "Gut strings from a worn old record.",
     dict(acPlayers=3, acStrings=GUT, acVibrato=.45, acRosin=.75, acTexture=.75, acSection=5, acStage=.6),
     amp(.05, .3), wander(SMOOTH, .55, (PITCH, .0028)), rough("Lo-fi", .3, .35, tone=.45), hall(.1, 1.0, .35), low(220, 3, top=4800)),
    ("Rubber Bow Strings", "House", "Experimental", "violins", "The bow jumps to a new place on every eighth.",
     dict(acBow=.6, acHuman=.3, acSection=6, acStage=.5),
     amp(.01, .3, .95), bow_opens(3000, 1.0, .01, .5, .7), in_time(SANDH, D8, (BOWPOS, .5), (BOWPRESS, .2)), hall(.14, 1.2, .4), echo(DL8, .35, .16), low(140, 2)),

    ("Muted Violins", "Ambient", "Classic", "violins", "The mute on the bridge: veiled and far away.",
     dict(acInstrument=VIOLINS, acMute=.85, acBow=.42, acVibrato=.4, acRosin=.4, acSection=10, acStage=.8),
     amp(.35, 1.7), bow_opens(1700, 1.0, .9, 1.5, .8), hall(.36, 8.0, .95, .6), low(110)),
    ("Fingerboard Violins", "Ambient", "Classic", "smooth solo violin", "Light bows over the fingerboard, almost a flute.",
     dict(acPlayers=4, acPosition=.05, acBow=.36, acVibrato=.3, acRosin=.6, acSection=10, acStage=.8),
     amp(.3, 1.5), hall(.34, 7.0, .9), low(120)),
    ("Distant Orchestra", "Ambient", "Classic", "orchestra", "An orchestra at the far end of a very large hall.",
     dict(acSize=.2, acMovement=.35, acRosin=.15, acBow=.5, acSection=12, acStage=1),
     amp(.5, 2.5), bow_opens(1500, .6, 1.0, 1.5, .8), hall(.6, 9.0, 1.0, .65), low(70, 1, top=5000), more(spread=.4)),
    ("Breathing Violas", "Ambient", "Morphing", "orchestra", "Violas that swell and thin like breath.",
     dict(acInstrument=VIOLAS, acRosin=.85, acTexture=.7, acBow=.45, acMovement=.7, acSection=8, acStage=.8),
     amp(.6, 2.0), wander(SINE, .11, (BOWPRESS, .3), (VOLUME, .3)), hall(.36, 9.0, .95, .55), low(90, 1)),
    ("Slow Bow Changes", "Ambient", "Morphing", "orchestra", "One player to a note: you hear each bow turn round.",
     dict(acPlayers=1, acMovement=1.0, acHuman=.85, acTexture=.7, acVibrato=.4, acBow=.4, acPosition=.35, acRosin=.7, acSection=0, acStage=.55),
     amp(.4, 2.0), bow_opens(2600, .9, .8, 1.2, .8), wander(SMOOTH, .13, (BOWPOS, .2)), hall(.3, 6.5, .9), low(80, 1), more(spread=.9)),
    ("Whispering Cellos", "Ambient", "Unique", "cellos", "More hair than string: a low whisper with a pitch in it.",
     dict(acBow=.12, acRosin=1.0, acTexture=.85, acPosition=.3, acVibrato=.3, acSection=8, acStage=.7),
     amp(.5, 1.8), hall(.32, 7.0, .9, .4, .2), low(60), mod(FILTENV, BOWPRESS, .18), more(filterEnvAmt=.6, fAttack=1.8, fDecay=2.0, fSustain=.5)),
    ("Open-String Violas", "Ambient", "Unique", "orchestra", "Steel strings with hardly a finger on them: they ring on and on.",
     dict(acInstrument=VIOLAS, acStrings=STEEL, acVibrato=.05, acPlayers=2, acPosition=.6, acMovement=.6, acSection=4, acStage=.7),
     amp(.25, 3.2), bow_opens(3800, .8, .3, 2.0, .6), hall(.34, 10.0, 1.0, .35), low(80)),
    ("Thawing Violins", "Ambient", "Experimental", "smooth solo violin", "Sparse grains a fifth above melt out of the violins.",
     dict(acPlayers=4, acBow=.4, acVibrato=.25, acSection=8, acStage=.7),
     amp(1.0, 3.5), bow_opens(1600, 1.2, 1.5, 2.0, .7), grains(.4, 7, .5, 3, 1.5, .95), wander(SMOOTH, .08, (GRANPOS, .7)), hall(.42, 12.0, 1.0, .45), low(110)),

    ("Full String Orchestra", "Cinematic", "Classic", "orchestra", "Twenty-two players to every note, seated as on a stage.",
     dict(acPlayers=6, acBow=.7, acVibrato=.55, acHuman=.55, acSize=.15, acMovement=.6, acSection=16, acStage=.85),
     amp(.12, .9), bow_opens(1700, 2.0, .3, 1.2, .8), mod(KEYTRACK, PAN, -.8), hall(.27, 4.0, .95, .4), low(34), more(velSens=.6, spread=.9)),
    ("Grand Cellos", "Cinematic", "Classic", "cellos", "Sixteen cellos for one broad melody.",
     dict(acPlayers=6, acVibrato=.7, acSize=.15, acBow=.64, acSection=10, acStage=.75),
     amp(.12, .6), bow_opens(560, 2.6, .4, 1.4, .7), hall(.28, 3.2, .85), low(38)),
    ("Heavy Low Strings", "Cinematic", "Morphing", "basses", "Cellos and basses that dig in while you hold them.",
     dict(acInstrument=ORCHESTRA, acSize=.4, acBow=.74, acRosin=.8, acTexture=.75, acVibrato=.4, acSection=8, acStage=.65),
     amp(.12, .8), bow_opens(480, 2.4, .5, 1.5, .9), late(4.0, (BOWPRESS, .25), (BOWPOS, .35)), hall(.2, 3.4, .85), low(28), more(saturation=3.0)),
    ("Rising Violas", "Cinematic", "Morphing", "orchestra", "From the fingerboard to the bridge while the note grows.",
     dict(acInstrument=VIOLAS, acPosition=.1, acBow=.45, acSection=8, acStage=.75),
     amp(2.2, 1.2, 1.0), bow_opens(1200, 2.0, 3.0, 2.0, .9), late(3.5, (BOWPOS, .7), (BOWPRESS, .3)), hall(.28, 4.5, .9), low(80, 1)),
    ("Strained Violins", "Cinematic", "Unique", "bright solo violin", "No vibrato, close to the bridge, slightly at odds with each other.",
     dict(acPlayers=4, acPosition=.9, acBow=.85, acVibrato=0.0, acRosin=.85, acHuman=1.0, acTexture=.8, acSection=8, acStage=.6),
     amp(.1, .6), mod(RANDOM, PITCH, .004), bow_opens(3000, 1.2, .8, 1.5, .8), hall(.24, 4.0, .85, .35), low(180, 2)),
    ("Sinking Orchestra", "Cinematic", "Experimental", "orchestra", "Every held note slowly sinks by a whole tone.",
     dict(acHuman=.9, acMovement=.8, acRosin=.6, acSection=10, acStage=.8),
     amp(.4, 1.6, 1.0), late(6.0, (PITCH, -2 / 24), (BOWPRESS, .25)), bow_opens(2600, .8, .6, 1.5, .8), hall(.32, 5.5, .95, .55), low(40)),

    ("Pop String Section", "Pop", "Classic", "bright solo violin", "Tight and present, the whole keyboard in one section.",
     dict(acPlayers=4, acBow=.66, acPosition=.58, acVibrato=.5, acRosin=.35, acMovement=.4, acSection=8, acStage=.65),
     amp(.07, .36, ampCurveR=-.3), bow_opens(3200, 1.2, .02, .7, .7), hall(.26, 2.0, .65, .4), low(130, 3), more(fxE2F=3200, fxE2G=1.5, fxE2Q=.8, velSens=.5)),
    ("Small Room Strings", "Pop", "Classic", "violins", "Six players to a note on gut strings, in a small room.",
     dict(acPlayers=2, acHuman=.65, acStrings=GUT, acRosin=.7, acBow=.45, acPosition=.38, acVibrato=.3, acSection=4, acStage=.65),
     amp(.09, .32, ampCurveR=-.3), bow_opens(3400, .7, .03, .6, .7), hall(.24, 1.2, .4), low(70, 1), more(spread=.7)),
    ("Steel-String Section", "Pop", "Classic", "violins", "Firm, bright steel strings that ring on a little.",
     dict(acStrings=STEEL, acPosition=.72, acBow=.78, acVibrato=.35, acMovement=.4, acSection=8, acStage=.65),
     amp(.05, .55, ampCurveR=-.3), bow_opens(5000, .8, .01, .6, .7), hall(.25, 2.2, .7, .3), low(110, 2)),
    ("Ballad Strings", "Pop", "Morphing", "smooth solo violin", "Every long note begins veiled and leans in a little further.",
     dict(acPlayers=4, acVibrato=.65, acBow=.42, acMute=.25, acMovement=.6, acSection=10, acStage=.75),
     amp(.4, 1.1), bow_opens(850, 2.1, 1.4, 2.0, .85), late(2.8, (BOWPRESS, .38), (VOLUME, .3)), hall(.28, 3.0, .8), low(90, 2)),
    ("Wandering Bow Strings", "Pop", "Morphing", "bright solo violin", "The bow is never in the same place for long.",
     dict(acPlayers=4, acBow=.6, acSize=.35, acRosin=.65, acMovement=.8, acSection=8, acStage=.7),
     amp(.1, .5), bow_opens(4800, .7, .1, .8, .7), wander(SMOOTH, .3, (BOWPOS, .5)), wander(SMOOTH, .21, (BOWPRESS, .35)), hall(.26, 2.4, .7), low(150, 2)),
    ("Old Film Violins", "Pop", "Unique", "smooth solo violin", "Sweet violins with a wide vibrato.",
     dict(acPlayers=6, acVibrato=.8, acBow=.5, acSection=10, acStage=.6),
     amp(.14, .6), bow_opens(3200, .7, .3, 1.0, .8), hall(.25, 2.4, .7), low(170, 2, top=7500), more(vibratoRate=5.2, spread=.7)),
    ("Telephone Violins", "Pop", "Unique", "violins", "Violins through a small old speaker.",
     dict(acInstrument=VIOLINS, acPlayers=3, acBow=.7, acSection=5, acStage=.5),
     amp(.04, .25), bow_opens(2600, 1.0, .05, .6, .7), rough("Diode", .35, .45, tone=.5), hall(.1, 1.0, .3), low(520, top=3000)),
]

PADS = [
    ("Orchestra Pad", "Cinematic", "Classic", "orchestra", "The whole orchestra on slow bows, four players to a note.", {}, hall(.2, 3.2, .8)),

    ("Long Bow Pad", "Trance", "Classic", "orchestra", "Slow bows in a long hall.",
     dict(acMovement=.7, acVibrato=.4, acBow=.5),
     amp(.8, 2.4), bow_opens(1400, 1.6, 1.4, 2.0, .8), hall(.32, 5.2, .95), echo(DL8D, .4, .13), low(125, 2), more(spread=.9)),
    ("Pumping String Pad", "Trance", "Classic", "orchestra", "Ducks on every beat, as if a kick drum pushed it.",
     dict(acBow=.62, acMovement=.4),
     amp(.05, 1.2, 1.0), bow_opens(3000, .8, .1, 1.0, .8), chopped("Pump", depth=.85, length=1.0, attack=6, release=40), hall(.26, 4.0, .85), low(130, 2), more(spread=.85)),
    ("Shimmer Violin Pad", "Trance", "Morphing", "violins", "An octave of shimmer comes and goes above the violins.",
     dict(acInstrument=VIOLINS, acBow=.45, acVibrato=.35, acRosin=.3),
     amp(.7, 2.6), grains(.4, 12, .45, 7, 1.0, .28), in_time(TRI, BARS4, (XYX, .28)), hall(.34, 6.0, .95, .3, .3), low(190, 2)),
    ("Tidal String Pad", "Trance", "Morphing", "orchestra", "Bow and brightness ride one eight-bar wave.",
     dict(acVibrato=.45),
     amp(.9, 2.8), bow_opens(1300, .8, 1.0, 2.0, .8), in_time(SINE, BARS8, (CUTOFF, .24), (BOWPOS, .3)), hall(.34, 6.0, 1.0), echo(DL4, .4, .12), low(120, 2)),
    ("Jet Violin Pad", "Trance", "Unique", "violins", "Violins turning slowly through a deep phaser.",
     dict(acInstrument=VIOLINS, acVibrato=.2, acMovement=.3, acBow=.66),
     amp(.6, 2.0), more(fxPhOn=1, fxPhRate=.07, fxPhDepth=.9, fxPhFeed=.6, fxPhMix=.5), hall(.28, 4.6, .9), low(180, 2)),
    ("Eleven-Step Strings", "Trance", "Experimental", "orchestra", "An eleven-step gate that never lines up with the bar.",
     dict(acBow=.7, acMovement=.3),
     amp(.02, .8, 1.0), bow_opens(2800, 1.2, .4, 1.0, .7), chopped("Morse", depth=.95, length=.6, steps=11), hall(.3, 5.0, .9), echo(DL8D, .5, .22), low(140, 2)),

    ("Warm Viola Pad", "House", "Classic", "orchestra", "Only violas: round, woody and out of the way.",
     dict(acInstrument=VIOLAS, acPosition=.3, acBow=.46, acMute=.25, acRosin=.3),
     amp(.35, 1.2), bow_opens(620, 1.6, .5, 1.4, .7), hall(.17, 2.2, .6), low(105, 2)),
    ("Deep Cello Pad", "House", "Classic", "cellos", "Dark cello chords to put under a groove.",
     dict(acBow=.45, acVibrato=.35, acRosin=.25),
     amp(.3, 1.0), bow_opens(340, 1.7, .7, 1.6, .7), hall(.14, 2.0, .55), low(48)),
    ("Closing Door Strings", "House", "Morphing", "orchestra", "Starts bright and closes slowly, like a door.",
     dict(acMute=.2, acBow=.6),
     amp(.03, 1.0, 1.0), more(cutoff=400), early(3.5, (CUTOFF, .78), (BOWPRESS, .2)), hall(.18, 2.4, .6), low(100, 2)),
    ("One-Bar Swell Strings", "House", "Morphing", "orchestra", "One long swell of the bow in every bar.",
     dict(acMovement=.7, acBow=.5),
     amp(.05, .7, 1.0), bow_opens(1900, .9, .2, 1.0, .8), in_time(TRI, BAR1, (VOLUME, .5), (BOWPRESS, .28)), hall(.16, 2.0, .6), low(110, 2)),
    ("Tape String Pad", "House", "Unique", "orchestra", "Worn tape: wow, flutter and a soft top.",
     dict(acVibrato=.3, acRosin=.2, acHuman=.7),
     amp(.3, 1.4), wander(SMOOTH, .6, (PITCH, .0055)), wander(SINE, 6.3, (PITCH, .0009)), rough("Tape", .4, .6, tone=.45), hall(.14, 1.8, .5), low(110, 2, top=5200)),
    ("Crushed String Pad", "House", "Experimental", "orchestra", "Lightly crushed, with a random step of the filter on every eighth.",
     dict(acBow=.75, acVibrato=.3),
     amp(.15, .9), bow_opens(1500, .6, .2, .8, .7), in_time(SANDH, D8, (CUTOFF, .3)), rough("Bitcrush", .25, .4), hall(.2, 2.4, .6), echo(DL8, .4, .15), low(130, 2)),

    ("Still Violin Pad", "Ambient", "Classic", "plain solo violin", "Hardly any vibrato: the chord simply hangs in the air.",
     dict(acPlayers=4, acVibrato=.08, acMovement=.2, acHuman=.35, acBow=.42),
     amp(1.3, 4.0), hall(.42, 11.0, 1.0), low(100)),
    ("Fog of Violas", "Ambient", "Morphing", "orchestra", "Muted violas in a slow fog of low grains.",
     dict(acInstrument=VIOLAS, acMute=1.0, acBow=.35, acVibrato=.3, acRosin=.25),
     amp(1.6, 4.5), bow_opens(1100, .8, 2.0, 3.0, .8), grains(.36, -12, .5, 6, 1.2, .3), wander(SMOOTH, .07, (CUTOFF, .15), (XYX, .3)), hall(.4, 10.0, 1.0, .6), low(55)),
    ("Cloud of Bows", "Ambient", "Morphing", "orchestra", "Bows dissolve into grains and gather again.",
     dict(acPlayers=3, acMovement=.8, acHuman=.8, acTexture=.6),
     amp(1.0, 4.0), bow_opens(3200, .6, 1.5, 2.0, .8), grains(.4, 0, .3, 8, 1.5, .25), wander(SINE, .055, (XYX, .28)), wander(SMOOTH, .09, (GRANPOS, .8)), hall(.4, 9.0, 1.0, .45), low(80)),
    ("Fingerboard Haze", "Ambient", "Morphing", "orchestra", "Light, hairy bows that drift over the fingerboard.",
     dict(acPosition=.15, acBow=.25, acRosin=.75, acVibrato=.25),
     amp(1.1, 3.5), wander(SMOOTH, .1, (BOWPOS, .2), (BOWPRESS, .15)), wander(SMOOTH, .07, (PAN, .4)), hall(.4, 8.5, .95), low(85, 1)),
    ("Endless Cello Pad", "Ambient", "Unique", "cellos", "Two notes are enough: the room goes on for 18 seconds.",
     dict(acBow=.4, acVibrato=.25, acMovement=.6),
     amp(1.2, 4.0), bow_opens(900, 1.2, 2.0, 3.0, .7), hall(.58, 18.0, 1.0, .5, .2), low(45)),
    ("Quarter-Speed Strings", "Ambient", "Experimental", "orchestra", "Grains two octaves down, as if a tape ran at a quarter of its speed.",
     dict(acBow=.5, acHuman=.7, acMute=.3),
     amp(2.0, 5.0), bow_opens(1500, .8, 2.5, 3.0, .8), grains(.4, -24, .5, 3, 1.5), hall(.38, 12.0, 1.0, .6), low(32)),

    ("Low Orchestra Pad", "Cinematic", "Classic", "basses", "Cellos and basses a size larger, on slow bows.",
     dict(acInstrument=ORCHESTRA, acSize=.45, acBow=.45, acRosin=.25, acVibrato=.35),
     amp(1.0, 2.6), bow_opens(420, 1.7, 1.5, 2.0, .8), hall(.28, 6.0, .95, .65), low(28)),
    ("Looming Basses", "Cinematic", "Morphing", "basses", "Comes nearer and grows rougher while you hold it.",
     dict(acFrill=SWELL, acFrillAmount=.9, acRosin=.6, acMovement=.7, acSize=.25, acBow=.4),
     amp(.3, 2.8, 1.0), late(5.0, (BOWPRESS, .45), (BOWPOS, .25), (VOLUME, .2)), hall(.26, 6.0, .95, .6), low(26)),
    ("Widescreen Strings", "Cinematic", "Morphing", "orchestra", "A very wide swell that never quite repeats.",
     dict(acFrill=SWELL, acPlayers=6, acVibrato=.6, acHuman=.65, acBow=.62),
     amp(.15, 2.2), bow_opens(2400, .8, 1.0, 1.5, .8), wander(SMOOTH, .16, (CUTOFF, .2), (BOWPRESS, .3), (VOLUME, .3)), mod(KEYTRACK, PAN, -.4), hall(.32, 5.0, 1.0, .4), low(40), more(spread=1.0)),
    ("Cold Violin Pad", "Cinematic", "Unique", "bright solo violin", "Harmonics without vibrato: cold and perfectly still.",
     dict(acArticulation=HARMONICS, acPlayers=4, acVibrato=0.0, acPosition=.78, acHuman=.2, acStrings=STEEL, acMovement=.3),
     amp(.9, 2.4), hall(.3, 6.0, .95, .25), low(150, 2)),
    ("Reversed Strings", "Cinematic", "Experimental", "orchestra", "Creeps in, rushes up and stops dead: strings played backwards.",
     dict(acMovement=.2, acBow=.65, acVibrato=.4),
     amp(1.5, .06, 1.0, ampCurveA=-.8), bow_opens(300, 4.0, 1.5, .5, 1.0, fCurveA=-.6), hall(.2, 3.0, .8), low(60)),

    ("Soft String Pad", "Pop", "Classic", "orchestra", "Quiet bows to lay under a voice.",
     dict(acBow=.38, acVibrato=.45, acRosin=.25),
     amp(.4, 1.3), bow_opens(1300, 1.0, .8, 1.5, .8), hall(.22, 2.8, .75), low(105, 2)),
    ("Velvet Violin Pad", "Pop", "Classic", "smooth solo violin", "Half-muted violins, smooth as cloth.",
     dict(acInstrument=VIOLINS, acPlayers=4, acMute=.6, acVibrato=.7, acBow=.5, acRosin=.2),
     amp(.35, 1.4), bow_opens(2400, .7, .6, 1.2, .8), hall(.24, 2.6, .75, .55), low(180, 2)),
    ("Blooming String Pad", "Pop", "Morphing", "orchestra", "A shimmer blooms out of the chord after a few seconds.",
     dict(acVibrato=.4, acBow=.45, acMovement=.6),
     amp(.5, 2.0), bow_opens(2200, .8, .8, 1.5, .8), grains(.4, 12, .4, 6, .8, 0.0), late(3.5, (XYX, .5)), hall(.28, 3.4, .85, .35, .3), low(120, 2)),
    ("Waltz-Time Strings", "Pop", "Morphing", "orchestra", "Swells once in three beats, for waltzes and slow songs.",
     dict(acVibrato=.6, acBow=.5, acPlayers=2, acPosition=.42, acSize=-.35),
     amp(.08, .9), bow_opens(2400, .8, .3, 1.0, .8), in_time(SINE, D2DOT, (VOLUME, .48), (BOWPRESS, .3)), hall(.2, 2.4, .7), low(120, 2)),
    ("Toy Orchestra Pad", "Pop", "Unique", "orchestra", "Very small instruments: thin bodies, close and sweet.",
     dict(acSize=-1.0, acPlayers=3, acVibrato=.6, acBow=.48),
     amp(.3, 1.2), hall(.2, 1.8, .45), low(180, 2)),
    ("Seasick String Pad", "Pop", "Experimental", "bright solo violin", "The pitch rolls like a deck and the players hold on.",
     dict(acPlayers=4, acHuman=1.0, acVibrato=.8, acPosition=.7, acMovement=.8),
     amp(.4, 1.6), more(vibratoRate=3.4), bow_opens(3000, .6, .5, 1.0, .8), wander(SINE, .3, (PITCH, .022)), mod(RANDOM, PITCH, .01), wander(SMOOTH, .4, (PAN, .5)), hall(.24, 3.0, .8), low(150, 2)),
]

HYBRIDS = [
    ("Violins over Machine", "Trance", "Classic", "violins", "Four players on top of a string machine: grain and width at once.",
     dict(acMachine=.95, acBow=.62), machine(ensMix=.85, detune=8, strSection=.8, subLevel=.08, ensDepth=3.2),
     amp(.08, .8), bow_opens(3800, 1.3, .3, 1.0, .7), hall(.26, 4.2, .9), echo(DL8D, .35, .13), low(140, 2.5), more(spread=.9)),
    ("Violins and Aahs", "Trance", "Morphing", "violins", "Violins and singers trade places every four bars.",
     dict(acInstrument=VIOLINS), voices(A_, AE_, .42, voiceEffort=.58),
     amp(.25, 1.2), in_time(TRI, BARS4, (XYY, .4)), mod(WHEEL, BOWPRESS, .3), hall(.32, 5.0, .95), low(170, 2)),
    ("Supersized Strings", "Trance", "Unique", "orchestra", "Six players and a string machine detuned as far as it goes.",
     dict(acPlayers=6, acMachine=1.0, acBow=.75), machine(detune=12, ensMix=1.0, subLevel=.3, strSection=1.0, drift=.8),
     amp(.04, .7), bow_opens(2000, 1.9, .02, .9, .6), hall(.24, 3.6, .85), echo(DL8D, .3, .1), low(110, 2), more(spread=1.0)),
    ("Shattered Violins", "Trance", "Experimental", "bright solo violin", "Violins folded, broken into grains and thrown about.",
     dict(acPlayers=4, acBow=.8, acPosition=.8),
     amp(.02, .9), bow_opens(4000, .8, .01, .6, .7), grains(.4, -5, .2, 3, 1.5), in_time(SANDH, D16, (GRANPOS, 1.0), (PAN, .3)), rough("Fold", .4, .35), hall(.3, 5.0, .9), echo(DL8D, .55, .25), low(200, 2)),

    ("Machine-Room Strings", "House", "Morphing", "orchestra", "Players and string machine under one slow filter.",
     dict(acMachine=1.0, acBow=.5), machine(ensMix=.7, detune=7, strSection=.6, subLevel=.2),
     amp(.02, .35), bow_opens(1000, .8, .02, .6, .6), in_time(TRI, BARS4, (CUTOFF, .3)), hall(.14, 1.6, .45), echo(DL8, .35, .14), low(100, 2), more(saturation=3.0)),
    ("Strings and Soul Voices", "House", "Morphing", "orchestra", "Behind the section, singers open from 'ooh' to 'aah'.",
     dict(acVibrato=.6), voices(U_, A_, .3, vowelMorph=0.0, vowelLfoDepth=0.0, vowelEnvSrc=3, vowelEnvAmt=.85, voiceEffort=.6),
     amp(.05, .5), late(1.4), mod(WHEEL, XYY, .4), bow_opens(3000, .8, .1, .8, .7), hall(.16, 1.9, .5), low(100, 2)),
    ("Cellos with Sub", "House", "Unique", "cellos", "Bowed cellos with a clean sub under every note.",
     dict(acMachine=.45, acBow=.62, acRosin=.55), machine(sawLevel=0.0, subLevel=1.0, ensMix=0.0, detune=0, drift=.1),
     amp(.02, .3), bow_opens(900, 1.6, .02, .8, .6), hall(.07, 1.0, .3), low(30)),
    ("Overdriven Violins", "House", "Experimental", "bright solo violin", "Two violins and a thin machine through a hot tube amplifier.",
     dict(acPlayers=2, acBow=.8, acPosition=.65, acVibrato=.55, acMachine=.9), machine(ensMix=.3, subLevel=0.0, detune=4),
     amp(.02, .3), bow_opens(3000, 1.2, .02, .6, .7), rough("Tube", .55, .75, tone=.7), echo(DL8D, .4, .18), hall(.14, 1.8, .5), low(190, 2)),
    ("Stuttering Machine Strings", "House", "Experimental", "violins", "A twelve-step gate, and a filter that rolls dice.",
     dict(acMachine=1.0, acBow=.7), machine(detune=10),
     amp(.01, .3, 1.0), bow_opens(1300, .8, .01, .5, .6), chopped("Broken Beat", depth=.95, length=.45, swing=.2, attack=12, steps=12), in_time(SANDH, D8, (CUTOFF, .24), (BOWPOS, .4)), hall(.16, 1.6, .5), echo(DL8, .45, .2), low(120, 2)),

    ("Violas and Low Voices", "Ambient", "Classic", "orchestra", "Muted violas, and men humming underneath.",
     dict(acInstrument=VIOLAS, acMute=.4, acBow=.42), voices(MM_, U_, .38, voiceGender=MALE, voiceEffort=.32, voiceBreath=.25, voiceSize=-.2),
     amp(.9, 3.2), mod(WHEEL, XYY, .4), hall(.4, 9.0, 1.0, .55), low(60)),
    ("Bows into Machine", "Ambient", "Morphing", "orchestra", "Players and machine together. A mist of grains follows.",
     dict(acMachine=.9, acBow=.4, acVibrato=.35), machine(ensMix=.9, ensRate=.08, detune=9),
     amp(1.4, 4.5), bow_opens(1400, 1.0, 2.0, 3.0, .8), grains(.35, 12, .5, 5, 1.4, 0.0), late(6.0, (XYX, .5)), hall(.4, 10.0, 1.0), low(75)),
    ("Breath and Bow", "Ambient", "Morphing", "orchestra", "Whispered voices and light bows, one after the other.",
     dict(acInstrument=VIOLAS, acPosition=.1, acBow=.22, acRosin=.8, acTexture=.7), voices(U_, ER_, .45, voiceGender=FEMALE, voiceEffort=.15, voiceBreath=.8, voiceMouth=.42),
     amp(1.0, 3.5), wander(SINE, .09, (XYY, .32)), hall(.4, 9.0, 1.0, .4), low(110)),
    ("Sunken Machine Strings", "Ambient", "Experimental", "orchestra", "As if the orchestra lay at the bottom of a lake.",
     dict(acMachine=.45, acMute=.5, acHuman=.9), machine(drift=1.0, detune=12, ensMix=1.0, ensRate=.05, ensDepth=4.0),
     amp(1.8, 5.0), bow_opens(650, .7, 2.5, 3.0, .8), grains(.4, -24, .5, 2.5, 1.5), wander(SMOOTH, .12, (PITCH, .012)), hall(.44, 14.0, 1.0, .6), low(34)),

    ("Strings and Full Choir", "Cinematic", "Morphing", "orchestra", "The choir rises through the orchestra while you hold the chord.",
     dict(acBow=.6, acVibrato=.55), voices(A_, O_, .3, voiceSingers=6, voiceEffort=.62),
     amp(.35, 1.4, 1.0), late(3.0, (XYY, .32), (BOWPRESS, .25)), hall(.3, 4.8, .95), low(45)),
    ("Cellos and Monks", "Cinematic", "Morphing", "cellos", "Low cellos and deep men's voices in a stone church.",
     dict(acBow=.5, acVibrato=.2), voices(O_, U_, .43, voiceGender=MALE, voiceSize=-.55, voiceEffort=.42, voiceBreath=.12, voiceMouth=.4),
     amp(.7, 2.4), wander(SMOOTH, .1, (XYY, .3)), hall(.36, 7.0, 1.0), low(38)),
    ("Titan Low Strings", "Cinematic", "Unique", "basses", "Basses, a sub and the iron of a transformer: one note fills the screen.",
     dict(acInstrument=ORCHESTRA, acPlayers=6, acMachine=.6, acBow=.85, acRosin=.75, acSize=.4), machine(subLevel=.6, sawLevel=.8, detune=8, ensMix=.3),
     amp(.02, .7), bow_opens(420, 2.6, .05, 1.4, .5), rough("Transformer", .4, .4), squeezed(), hall(.18, 3.0, .8), low(28)),
    ("Rusted Strings", "Cinematic", "Experimental", "cellos", "Steel, rust and far too much rosin.",
     dict(acMachine=.8, acBow=.95, acPosition=.9, acRosin=1.0, acTexture=1.0, acStrings=STEEL, acHuman=.9), machine(ensMix=.2, detune=11, drift=1.0),
     amp(.06, 1.0), bow_opens(1800, 1.2, .5, 1.5, .8), wander(SANDH, 3.4, (BOWPRESS, .35)), rough("Rectify", .3, .3), hall(.26, 4.5, .9), low(50)),

    ("Silky Machine Strings", "Pop", "Classic", "orchestra", "Soft bows over a string machine: silk with a little hair in it.",
     dict(acMachine=.75, acBow=.36, acVibrato=.45, acPosition=.4), machine(ensMix=1.0, detune=6, subLevel=0.0, strBright=.75),
     amp(.12, .8), bow_opens(4200, .8, .3, 1.0, .75), hall(.2, 2.2, .7), low(140, 2.5)),
    ("Violins and Oohs", "Pop", "Morphing", "smooth solo violin", "Backing singers drift in and out behind the violins.",
     dict(acPlayers=4, acInstrument=VIOLINS), voices(U_, O_, .36, voiceGender=FEMALE, voiceEffort=.36, voiceBreath=.35, voiceMouth=.4),
     amp(.2, .9), wander(SINE, .13, (XYY, .3), (VOWEL, .4)), hall(.22, 2.6, .75), low(150, 2)),
    ("Sparkling Strings", "Pop", "Morphing", "violins", "Short, bright grains glitter around the section.",
     dict(acMachine=.65, acBow=.62), machine(ensMix=.8, subLevel=0.0),
     amp(.03, .6), bow_opens(3800, .8, .02, .7, .7), grains(.4, 12, .2, 8, .4, .25), in_time(TRI, BARS2, (XYX, .25), (PAN, .2)), hall(.2, 2.2, .65, .25, .4), echo(DL8D, .35, .16), low(150, 2)),
    ("Tilted Machine Strings", "Pop", "Experimental", "orchestra", "Every note tips up into its pitch.",
     dict(acMachine=.6, acSize=.6, acHuman=.9), machine(detune=12, ensMix=.2),
     amp(.02, .6), early(.35, (PITCH, -3 / 24)), bow_opens(2200, 1.0, .05, .8, .7), hall(.18, 2.0, .6), low(110, 2)),
    ("Ping-Pong Strings", "Pop", "Experimental", "violins", "Swings from speaker to speaker on the beat, with another bow on each side.",
     dict(acMachine=.85, acBow=.65), machine(ensMix=.5),
     amp(.01, .4, 1.0), bow_opens(2800, 1.0, .01, .5, .7), in_time(SINE, D4, (PAN, .9), (BOWPOS, .4)), hall(.16, 1.8, .5), echo(DL8, .3, .12), low(130, 2)),
]

SOLOS = [
    ("Solo Violin", "Cinematic", "Classic", "solo violin", "One violin, full and close. Viola, cello and bass further down.", dict(acSolo=.75, acVibrato=.32, acStage=.55), amp(.12, .4, ampCurveR=-.2), more(vibratoRate=4.7, spread=.6), hall(.28, 2.4, .7)),
    ("Smooth Solo Violin", "Ambient", "Classic", "smooth solo violin", "The calmest of the three violins, in a hall.", dict(acSolo=.75, acVibrato=.3, acStage=.6), amp(.16, .5, ampCurveR=-.2), more(vibratoRate=4.5), hall(.26, 4.2, .8)),
    ("Bright Solo Violin", "Trance", "Classic", "bright solo violin", "Less body and more edge: it cuts through a full mix.", dict(acSolo=.7, acVibrato=.33, acStage=.5), amp(.08, .35, ampCurveR=-.2), more(vibratoRate=4.8), hall(.26, 2.6, .7)),
    ("Plain Solo Violin", "Pop", "Classic", "plain solo violin", "Very little vibrato, plain as a folk tune.", dict(acSolo=.6, acVibrato=.12, acStage=.5), amp(.08, .3, ampCurveR=-.2), more(vibratoRate=4.6), hall(.23, 1.8, .55)),

    ("Trance Violin Lead", "Trance", "Morphing", "bright solo violin", "One violin over the break, with echoes in time.",
     dict(acInstrument=VIOLINS, acSolo=.7, acBow=.72, acVibrato=.38, acStage=.45),
     amp(.05, .45, .95), more(vibratoRate=4.8), bow_opens(3000, 1.6, .25, 1.0, .8), in_time(SINE, BARS2, (BOWPOS, .38)), hall(.26, 4.6, .9), echo(DL8D, .45, .24), low(200, 2)),
    ("Electric Violin", "Trance", "Unique", "bright solo violin", "A steel-strung violin through an overdriven amplifier.",
     dict(acInstrument=VIOLINS, acSolo=.6, acStrings=STEEL, acBow=.8, acPosition=.62, acRosin=.3, acVibrato=.36, acStage=.3),
     amp(.02, .25), more(vibratoRate=4.8), bow_opens(3400, 1.0, .02, .6, .7), rough("Overdrive", .45, .6, tone=.65), echo(DL8, .35, .16), hall(.16, 2.4, .6), low(220, 2)),

    ("Solo Double Bass", "House", "Classic", "basses", "One bowed bass on gut strings, close to the ear.",
     dict(acPlayers=1, acSolo=.6, acStrings=GUT, acBow=.6, acVibrato=.28, acRosin=.6, acStage=.45),
     amp(.08, .32), more(vibratoRate=4.7), bow_opens(900, 1.4, .08, .8, .7), hall(.11, 1.0, .35), low(30)),
    ("Night Cello", "House", "Morphing", "cellos", "A late cello that keeps changing colour, with a dark echo.",
     dict(acPlayers=1, acSolo=.75, acStrings=STEEL, acVibrato=.38, acBow=.5, acMute=.45, acPosition=.38, acStage=.5),
     amp(.1, .5), more(vibratoRate=4.6), bow_opens(1600, .9, .2, 1.0, .7), wander(SMOOTH, .3, (BOWPOS, .4), (BOWPRESS, .3), (CUTOFF, .16)), hall(.2, 2.2, .6), echo(DL4D, .45, .24, cut=1400, kind=1), low(60, 1)),

    ("Muted Solo Viola", "Ambient", "Classic", "solo violin", "A viola with the mute on, alone in a large dark room.",
     dict(acInstrument=VIOLAS, acMute=.8, acSolo=.75, acStrings=GUT, acBow=.45, acVibrato=.3, acStage=.6),
     amp(.2, 1.0), more(vibratoRate=4.5), bow_opens(1800, .9, .5, 1.5, .8), hall(.36, 7.5, .95, .55), low(80)),
    ("Echoing Violin", "Ambient", "Morphing", "smooth solo violin", "Plays with its own echoes while the bow wanders.",
     dict(acInstrument=VIOLINS, acSolo=1.0, acVibrato=.3, acBow=.5, acStage=.55),
     amp(.15, 1.0), more(vibratoRate=4.5), bow_opens(3000, .8, .4, 1.2, .8), wander(SINE, .12, (BOWPOS, .35)), echo(DL4D, .62, .34, cut=500), hall(.34, 8.0, 1.0), low(170, 1)),
    ("Ghost Violin", "Ambient", "Experimental", "plain solo violin", "Half a violin: breath, overtones and a long shadow.",
     dict(acInstrument=VIOLINS, acArticulation=HARMONICS, acSolo=.6, acPosition=.8, acBow=.3, acVibrato=.15, acRosin=.4, acTexture=.8, acStage=.6),
     amp(.5, 2.5), grains(.4, 12, .5, 2.5, 1.5), wander(SMOOTH, .25, (BOWPOS, .4), (BOWPRESS, .15)), hall(.5, 14.0, 1.0, .3, .4), low(240, 2)),

    ("Solo Cello", "Cinematic", "Classic", "cellos", "One cello at the front of the stage.",
     dict(acPlayers=1, acSolo=.75, acStrings=SYNTHETIC, acVibrato=.38, acBow=.58, acStage=.55),
     amp(.12, .5, ampCurveR=-.2), more(vibratoRate=4.7), bow_opens(1500, 1.3, .3, 1.2, .8), hall(.28, 2.8, .8), low(40)),
    ("Grieving Cello", "Cinematic", "Morphing", "cellos", "Every note swells and pales, with a slow, warm vibrato.",
     dict(acPlayers=1, acSolo=1.0, acVibrato=.45, acStrings=GUT, acMute=.15, acBow=.4, acStage=.55),
     amp(.18, .8), more(vibratoRate=4.4), bow_opens(700, 2.2, 1.1, 1.8, .4), mod(FILTENV, BOWPRESS, .35), late(2.6, (BOWPOS, -.3)), hall(.28, 5.0, .95), low(42)),
    ("Scraping Solo Bass", "Cinematic", "Unique", "basses", "One bass, hard at the bridge: wood, hair and threat.",
     dict(acPlayers=1, acSolo=.6, acBow=.95, acPosition=.92, acRosin=.95, acTexture=.9, acVibrato=.1, acStage=.45),
     amp(.03, .5), hall(.22, 4.0, .9, .55), low(30), more(saturation=2.0)),

    ("Fiddle", "Pop", "Unique", "bright solo violin", "Straight tone, steel strings, close up.",
     dict(acInstrument=VIOLINS, acSolo=.4, acStrings=STEEL, acVibrato=.1, acBow=.72, acPosition=.6, acRosin=.7, acMovement=.8, acStage=.4),
     amp(.02, .16), bow_opens(5000, .8, .01, .4, .7), hall(.16, 1.0, .35), low(170, 1)),
    ("Violin Duet", "Pop", "Morphing", "solo violin", "Two violins that listen to each other but do not agree.",
     dict(acInstrument=VIOLINS, acPlayers=2, acSolo=1.0, acHuman=.75, acStrings=GUT, acVibrato=.36, acBow=.48, acPosition=.4, acRosin=.6, acStage=.6),
     amp(.1, .4), more(vibratoRate=4.7), bow_opens(3000, .8, .2, 1.0, .75), wander(SMOOTH, .3, (BOWPRESS, .25), (BOWPOS, .25)), hall(.22, 1.8, .55), low(150, 1), more(spread=.9)),
]

# Short bows: each stroke has a length of its own, however long the key is held.
STROKES = [
    ("Spiccato Arp Strings", "Trance", "Classic", "violins", "Light, bouncing bows for fast arpeggios and runs.",
     dict(acArticulation=SPICCATO, acBow=.6, acPosition=.56, acRosin=.45, acLength=.42, acKnock=.45),
     struck(.3), bow_opens(3400, 1.4, .005, .1, .4), hall(.22, 3.2, .8, .4), echo(DL8D, .42, .2), low(150, 2), more(spread=.85)),
    ("Staccato Drop Strings", "Trance", "Classic", "bright solo violin", "Short, hard chords on steel strings, for the drop.",
     dict(acArticulation=STACCATO, acPlayers=6, acBow=.95, acPosition=.74, acStrings=STEEL, acHuman=.4, acRosin=.4, acLength=.45, acKnock=.75),
     struck(.35), hall(.26, 3.8, .9, .35), echo(DL8, .28, .12), low(110, 2.5), more(spread=.95, saturation=2.0, fxEHiF=2800, fxEHiG=2.5)),
    ("Skipping Bow Arp", "Trance", "Classic", "violins", "Hold one key: a skipping sixteenth pattern, bouncing bows over a string machine.",
     dict(acArticulation=SPICCATO, acPlayers=3, acBow=.72, acPosition=.45, acStrings=SYNTHETIC, acMovement=.6, acMachine=.75, acLength=.35), machine(detune=9, ensMix=.8, subLevel=.15),
     struck(.12, 0.0, .2), plays(784, "Skipping Helix", seed=4), bow_opens(1300, 2.2, .005, .16, .3), hall(.2, 3.4, .85), echo(DL8, .45, .2, cut=500), low(85, 2), more(spread=.9)),
    ("Climbing Bow Arp", "Trance", "Morphing", "bright solo violin", "Hold one key: the bow climbs to the bridge over eight bars.",
     dict(acArticulation=SPICCATO, acPlayers=4, acPosition=.5, acBow=.55, acRosin=.55, acKnock=.4),
     struck(.25), plays(832, "Lead Sequence", seed=7), more(cutoff=3000), in_time(SAWUP, BARS8, (BOWPOS, .42), (CUTOFF, .24), (BOWPRESS, .2)),
     hall(.24, 3.8, .85), echo(DL8D, .5, .22), low(100, 2), more(spread=.85)),
    ("Marcato Climb", "Trance", "Morphing", "orchestra", "Every chord lands hard, ducks, and grows for two bars.",
     dict(acArticulation=MARCATO, acBow=.62, acVibrato=.55, acMovement=.6, acStrings=STEEL, acLength=.4, acKnock=.8),
     struck(.9, .9, .5, .7), bow_opens(620, 2.2, .005, .35, .2), late(3.6, (CUTOFF, .55), (BOWPOS, .3), (VOLUME, .3)), hall(.3, 4.8, .95, .4), echo(DL8D, .38, .16), low(125, 2), more(spread=.9)),
    ("Splintered Spiccato", "Trance", "Experimental", "violins", "Every stroke breaks into splinters a fifth higher.",
     dict(acArticulation=SPICCATO, acBow=.9, acPosition=.92, acHuman=.8, acTexture=.8, acLength=.3, acKnock=.7),
     struck(.3), grains(.4, 7, .2, 4, .9), in_time(SANDH, D16, (PAN, .8), (GRANPOS, .8)), rough("Fold", .3, .3), hall(.28, 4.4, .9, .3), echo(DL16, .55, .22, cut=1500), low(190, 2.5), more(fxEHiF=3000, fxEHiG=2.0)),

    ("Disco Staccato", "House", "Classic", "violins", "Short violin stabs with bite, dry enough for a busy groove.",
     dict(acArticulation=STACCATO, acInstrument=VIOLINS, acPlayers=6, acBow=.74, acPosition=.6, acRosin=.55, acLength=.38, acKnock=.55),
     struck(.15), bow_opens(3000, 1.4, .005, .1, .4), hall(.13, 1.1, .35, .35), low(180, 2.5), more(spread=.8, saturation=1.5)),
    ("Garage String Stabs", "House", "Classic", "orchestra", "Hold one key: short chords in a garage rhythm.",
     dict(acArticulation=STACCATO, acPlayers=3, acBow=.62, acPosition=.4, acStrings=SYNTHETIC, acHuman=.6, acMachine=.6, acLength=.4, acKnock=.6), machine(ensMix=.6, detune=6, subLevel=.25),
     struck(.1, 0.0, .24), plays(969, "Swinging Garage", seed=3), bow_opens(1100, 1.9, .005, .16, .25), hall(.13, 1.3, .4), echo(DL8D, .3, .1), low(85, 2), more(saturation=2.5)),
    ("Filter Staccato", "House", "Morphing", "violins", "Your stabs open and close again over four bars.",
     dict(acArticulation=STACCATO, acBow=.7, acPosition=.5, acMovement=.6, acLength=.52, acKnock=.4),
     struck(.2), bow_opens(1150, .7, .005, .12, .4), in_time(TRI, BARS4, (CUTOFF, .4), (BOWPOS, .3)), hall(.13, 1.4, .45), echo(DL8, .42, .15), low(130, 2), more(saturation=3.5)),
    ("Side-to-Side Spiccato", "House", "Morphing", "plain solo violin", "Hold one key: sixteenths that walk across the room and along the string.",
     dict(acArticulation=SPICCATO, acPlayers=1, acBow=.7, acPosition=.6, acSize=-.45, acStrings=STEEL, acRosin=.4, acLength=.1, acKnock=.55),
     struck(.2), plays(1029, "Striding Keys", seed=2), in_time(TRI, BARS2, (PAN, .6), (BOWPOS, .38)), hall(.12, .9, .3), echo(DL8D, .3, .14, cut=500), low(95, 2), more(spread=.4)),
    ("Dusty String Stab", "House", "Unique", "orchestra", "One hard chord, as if lifted from an old disco record.",
     dict(acArticulation=MARCATO, acPlayers=6, acBow=.72, acHuman=.65, acMachine=.55, acKnock=.65), machine(detune=9, ensMix=.8, subLevel=.2),
     struck(.12, 0.0, .5), bow_opens(2200, 1.2, .005, .2, .3), wander(SMOOTH, .5, (PITCH, .003)), rough("Lo-fi", .32, .45, tone=.45), hall(.11, 1.1, .35), low(170, 2, top=5200), squeezed()),

    ("Feather Spiccato", "Ambient", "Classic", "smooth solo violin", "Feather-light strokes, each with a long tail behind it.",
     dict(acArticulation=SPICCATO, acPlayers=4, acBow=.25, acPosition=.22, acRosin=.65, acMute=.3, acLength=.65, acKnock=.25),
     struck(1.0, force=.8), hall(.46, 9.0, .95, .5), low(110)),
    ("Slow Rain of Bows", "Ambient", "Morphing", "orchestra", "Hold one key: a slow rain of light strokes, and a mist that comes and goes.",
     dict(acArticulation=SPICCATO, acPlayers=2, acMute=.35, acBow=.4, acPosition=.66, acHuman=.7, acLength=.7, acKnock=.35),
     struck(.8, force=.8), plays(322, "Lost Starfield", speed=0, octave=1, seed=5), grains(.4, 12, .45, 5, 1.3, .28), in_time(SINE, BARS4, (XYX, .28), (BOWPOS, .35)),
     hall(.4, 8.5, .95, .5), echo(DL4D, .42, .15), low(70)),
    ("Stroke and Echoes", "Ambient", "Unique", "cellos", "One short stroke, and echoes that grow darker for a long time.",
     dict(acArticulation=STACCATO, acPlayers=3, acBow=.58, acPosition=.42, acRosin=.7, acKnock=.7),
     struck(.8), echo(DL4D, .8, .46, cut=1300, kind=1, res=.35), hall(.3, 7.0, .95, .55), low(58)),

    ("Orchestral Staccato", "Cinematic", "Classic", "orchestra", "The whole orchestra in short, hard strokes.",
     dict(acArticulation=STACCATO, acPlayers=6, acBow=.88, acSize=.15, acHuman=.6, acRosin=.55, acKnock=.65),
     struck(.4), mod(KEYTRACK, PAN, -.3), hall(.24, 2.8, .9, .4), low(34), more(spread=.9)),
    ("Low Spiccato Strings", "Cinematic", "Classic", "cellos", "Cellos and basses on their toes, for a driving pattern.",
     dict(acArticulation=SPICCATO, acInstrument=ORCHESTRA, acBow=.75, acPosition=.66, acSize=.2, acRosin=.65, acLength=.28, acKnock=.75),
     struck(.35), bow_opens(1300, 1.9, .005, .12, .4), hall(.16, 2.2, .75), low(34), more(saturation=2.0)),
    ("Digging Ostinato", "Cinematic", "Morphing", "cellos", "Hold one key: a low pattern that digs in deeper for eight bars.",
     dict(acArticulation=STACCATO, acInstrument=ORCHESTRA, acBow=.58, acPosition=.45, acRosin=.7, acTexture=.7, acStrings=STEEL, acLength=.4, acKnock=.7),
     struck(.3), plays(346, "Tight Machinery", octave=-1, seed=6), more(cutoff=2600), in_time(SAWUP, BARS8, (BOWPRESS, .26), (CUTOFF, .16), (BOWPOS, .2)), rough("Overdrive", .28, .3), hall(.2, 2.8, .85), low(36), more(saturation=2.5)),
    ("Marcato Orchestra", "Cinematic", "Morphing", "orchestra", "Hits hard, backs off, then leans in until you let go.",
     dict(acArticulation=MARCATO, acPlayers=6, acBow=.74, acVibrato=.65, acSize=.2, acRosin=.6, acLength=.56, acKnock=.75),
     struck(.8, 1.0, .3, .8), late(2.4, (BOWPRESS, .24), (BOWPOS, .3)), mod(KEYTRACK, PAN, -.3), hall(.25, 3.6, .95, .4), low(34), more(spread=.9)),
    ("Needle Staccato", "Cinematic", "Unique", "bright solo violin", "Short strokes right at the bridge: thin, glassy, sharp.",
     dict(acArticulation=STACCATO, acPlayers=4, acPosition=1.0, acBow=1.0, acStrings=STEEL, acVibrato=0.0, acRosin=.8, acTexture=.8, acLength=.32, acKnock=.1),
     struck(.3), hall(.32, 5.0, .95, .2, .2), low(240, 3), more(fxEHiF=2600, fxEHiG=4.5)),
    ("Crumbling Pattern", "Cinematic", "Experimental", "basses", "Hold one key: a dark pattern that crumbles while it plays.",
     dict(acArticulation=STACCATO, acInstrument=ORCHESTRA, acBow=.9, acRosin=1.0, acTexture=1.0, acHuman=.95, acPosition=.7, acLength=.38, acKnock=.85),
     struck(.3), plays(339, "Stone Current", octave=-1, seed=9), in_time(SANDH, D8, (BOWPOS, .55), (BOWPRESS, .4)), grains(.4, -12, .22, 7, 1.0), rough("Bitcrush", .42, .4), hall(.24, 4.2, .9), low(36)),

    ("Pop Staccato", "Pop", "Classic", "bright solo violin", "Tight short strings, close up. For verses and hooks.",
     dict(acArticulation=STACCATO, acPlayers=4, acBow=.72, acPosition=.6, acRosin=.35, acHuman=.4, acLength=.36, acKnock=.5),
     struck(.18), bow_opens(3800, 1.0, .005, .12, .5), hall(.11, 1.0, .35), low(130, 2.5), more(fxE2F=2800, fxE2G=3.0, fxE2Q=.7)),
    ("Light-Footed Spiccato", "Pop", "Classic", "violins", "Hold one key: a quick figure, light on its feet.",
     dict(acArticulation=SPICCATO, acPlayers=2, acBow=.44, acPosition=.38, acStrings=GUT, acRosin=.6, acLength=.4, acKnock=.3),
     struck(.2), plays(137, "Electric Canon", seed=8), bow_opens(3200, .9, .005, .1, .5), hall(.12, .9, .3), low(90, 1.5), more(spread=.7)),
    ("Sweetening Marcato", "Pop", "Morphing", "smooth solo violin", "Lands sharp at the bridge and turns sweet as it holds.",
     dict(acArticulation=MARCATO, acPlayers=4, acPosition=.25, acBow=.55, acVibrato=.7, acLength=.42, acKnock=.55),
     struck(.6, 1.0, .3, .8), early(1.8, (BOWPOS, .7), (BOWPRESS, .2)), more(cutoff=6500), hall(.2, 2.2, .7), low(120, 2)),
    ("Strolling Staccato", "Pop", "Morphing", "violins", "Hold one key: strolls along with a swing, never bowed twice in the same place.",
     dict(acArticulation=STACCATO, acPlayers=3, acBow=.52, acPosition=.5, acSize=-.3, acMovement=.8, acLength=.54, acKnock=.45),
     struck(.2), plays(596, "Bright Riff", octave=1, seed=5), wander(SMOOTH, .45, (BOWPOS, .55), (PAN, .3)), wander(SMOOTH, .3, (BOWPRESS, .3)), hall(.13, 1.2, .4), echo(DL8D, .3, .12), low(100, 2)),
    ("Strokes over Pad", "Pop", "Morphing", "orchestra", "Short bows on top. Underneath, a soft pad opens while you hold.",
     dict(acArticulation=STACCATO, acBow=.7, acMachine=.7, acLength=.42, acKnock=.4), machine(ensMix=.95, detune=6, subLevel=0.0, strBright=.6),
     struck(1.0, .9, .4, .8, ampAttack=.3), more(cutoff=1900), grains(.3, 12, .4, 5, 1.0, 0.0), late(3.0, (CUTOFF, .26), (XYX, .5)), hall(.2, 2.4, .7), low(115, 2)),
    ("Yelping Strings", "Pop", "Experimental", "bright solo violin", "Every short note yelps up an octave before it is over.",
     dict(acArticulation=STACCATO, acPlayers=3, acBow=.95, acVibrato=0.0, acHuman=.7, acPosition=.78, acLength=.6, acKnock=.25),
     struck(.15), late(.09, (PITCH, 12 / 24), curve=-.4), more(cutoff=8000), hall(.12, 1.1, .35), echo(DL8, .35, .16), low(170, 2), more(fxEHiF=2600, fxEHiG=2.5)),
]

# Plucked strings: Position is the finger's place, Bow how hard the fingertip is, Mute damps the string.
PLUCKS = [
    ("Plucked Trance Arp", "Trance", "Classic", "violins", "Hold one key: a plucked arp that an echo in time fills in.",
     dict(acArticulation=PIZZICATO, acBow=.88, acPosition=.64, acPlayers=3, acLength=.52, acKnock=.35),
     struck(.45), plays(794, "Rolling Arp", seed=3), hall(.22, 3.6, .85, .35), echo(DL8D, .48, .3, cut=300), low(110, 2), more(spread=.9)),
    ("Opening Plucks", "Trance", "Morphing", "bright solo violin", "The finger wanders to the bridge and the plucks open up, over four bars.",
     dict(acArticulation=PIZZICATO, acPlayers=4, acPosition=.45, acBow=.5, acStrings=SYNTHETIC, acLength=.62, acKnock=.4),
     struck(.6), more(cutoff=2100), in_time(TRI, BARS4, (BOWPOS, .45), (CUTOFF, .32)), hall(.26, 4.4, .9), echo(DL8D, .52, .28, cut=350), low(130, 2), more(spread=.85, saturation=2.0)),
    ("Crystal Pizzicato", "Trance", "Unique", "bright solo violin", "Steel strings plucked at the bridge, under a shimmer an octave up.",
     dict(acArticulation=PIZZICATO, acInstrument=VIOLINS, acStrings=STEEL, acPosition=.95, acBow=.75, acRosin=.2, acLength=.78, acKnock=.15),
     struck(1.2), grains(.4, 12, .35, 7, .8), hall(.32, 5.5, .95, .2, .3), echo(DL4T, .42, .24, cut=700), low(260, 2)),
    ("Gated Cello Plucks", "Trance", "Experimental", "cellos", "Long, ringing plucks, cut into strokes by the gate.",
     dict(acArticulation=PIZZICATO, acStrings=STEEL, acBow=.85, acPosition=.7, acLength=.88, acKnock=.4),
     struck(1.5), chopped("Gallop", length=.5, attack=2, release=25), rough("Exciter", .4, .35), hall(.24, 4.0, .85), echo(DL8D, .5, .26, cut=250), low(80, 2)),

    ("Dry Pizzicato", "House", "Classic", "violins", "Quick, damped plucks that sit between the beats.",
     dict(acArticulation=PIZZICATO, acPlayers=3, acBow=.85, acMute=.4, acPosition=.55, acLength=.26, acKnock=.65),
     struck(.1, 0.0, .3), hall(.07, .6, .2), low(120, 2), more(saturation=2.0)),
    ("Plucked Double Bass", "House", "Classic", "basses", "One double bass, plucked close to the ear.",
     dict(acArticulation=PIZZICATO, acPlayers=1, acStrings=SYNTHETIC, acBow=.9, acPosition=.48, acVibrato=.2, acSolo=.4, acLength=.6, acKnock=.45),
     struck(.16, force=.7), hall(.04, .6, .2), low(28), more(saturation=2.0, fxE2F=900, fxE2G=4.0, fxE2Q=.6), squeezed()),
    ("Boundless Pizzicato Loop", "House", "Morphing", "smooth solo violin", "Hold one key: a shuffling loop whose plucks wander along the string.",
     dict(acArticulation=PIZZICATO, acPlayers=2, acBow=.5, acHuman=.7, acSize=.3, acLength=.5, acKnock=.5),
     struck(.35), plays(1018, "Boundless Shuffle", seed=4), wander(SMOOTH, .35, (BOWPOS, .6), (PAN, .35)), hall(.13, 1.4, .45), echo(DL8D, .36, .2, cut=2600, kind=1), low(75, 2)),
    ("Dusty Pizzicato", "House", "Unique", "plain solo violin", "Gut strings plucked on a worn record: soft top, a little wow.",
     dict(acArticulation=PIZZICATO, acPlayers=3, acStrings=GUT, acBow=.58, acPosition=.35, acLength=.42, acKnock=.6),
     struck(.3), wander(SMOOTH, .6, (PITCH, .0035)), rough("Lo-fi", .32, .5, tone=.42), hall(.1, 1.0, .35), low(190, 2, top=4200)),
    ("Dub Plucks", "House", "Experimental", "cellos", "Each pluck falls into an echo that chews on itself.",
     dict(acArticulation=PIZZICATO, acInstrument=ORCHESTRA, acBow=.72, acPosition=.6, acLength=.45),
     struck(.3), more(fxPhOn=1, fxPhRate=.11, fxPhDepth=.8, fxPhFeed=.7, fxPhMix=.45), echo(DL8D, .9, .6, cut=480, kind=5, res=.3, tone=.5), hall(.18, 2.8, .7), low(70, 1)),

    ("Soft Hall Pizzicato", "Ambient", "Classic", "violins", "Quiet, fleshy plucks in a very long hall.",
     dict(acArticulation=PIZZICATO, acBow=.22, acPosition=.2, acRosin=.25, acLength=.66, acKnock=.45),
     struck(1.2, force=.8), hall(.46, 9.0, .95, .55), low(80)),
    ("Ringing Cellos", "Ambient", "Classic", "cellos", "Low steel strings, plucked and left to ring.",
     dict(acArticulation=PIZZICATO, acPlayers=2, acStrings=STEEL, acBow=.5, acPosition=.32, acVibrato=.25, acLength=.9, acKnock=.3),
     struck(4.0, force=.8), hall(.28, 6.5, .9), low(42)),
    ("Plucked Raindrops", "Ambient", "Morphing", "orchestra", "Hold one key: slow drops, and a mist that gathers behind them.",
     dict(acArticulation=PIZZICATO, acPlayers=1, acBow=.4, acPosition=.6, acRosin=.3, acLength=.62, acKnock=.35),
     struck(1.5, force=.8), plays(330, "Infinite Starfield", seed=2), grains(.4, 12, .5, 6, 1.5, .25), in_time(SINE, BARS8, (XYX, .25), (BOWPOS, .35)), hall(.42, 10.0, 1.0, .4), echo(DL4D, .5, .24, cut=300), low(75), more(spread=1.0)),
    ("Frozen Pizzicato", "Ambient", "Experimental", "violins", "Every pluck is caught by a cloud of grains and held there.",
     dict(acArticulation=PIZZICATO, acPlayers=2, acBow=.6, acPosition=.7, acMute=.3, acLength=.72, acKnock=.15),
     struck(.5, force=.7), grains(.4, 0, .5, 8, 1.5), wander(SANDH, 2.6, (GRANPOS, .9)), hall(.56, 16.0, 1.0, .35, .2), low(100)),

    ("Orchestral Pizzicato", "Cinematic", "Classic", "orchestra", "The whole orchestra plucks, seated as on a stage.",
     dict(acArticulation=PIZZICATO, acPlayers=6, acBow=.58, acHuman=.6, acSize=.1, acLength=.56, acKnock=.55),
     struck(.8), mod(KEYTRACK, PAN, -.3), hall(.25, 3.0, .95, .4), low(34), more(spread=.9)),
    ("Tiptoe Pizzicato", "Cinematic", "Morphing", "cellos", "Hold one key: tiptoes in quarter notes, a little bolder with every bar.",
     dict(acArticulation=PIZZICATO, acInstrument=ORCHESTRA, acPlayers=2, acStrings=GUT, acBow=.42, acPosition=.4, acLength=.34, acKnock=.6),
     struck(.3), plays(117, "Tight Ricercar", seed=6), in_time(SAWUP, BARS8, (BOWPRESS, .32), (BOWPOS, .25)), hall(.17, 1.7, .55), low(45)),
    ("Snapped Low Strings", "Cinematic", "Unique", "basses", "Pulled so hard that the strings slap the fingerboard.",
     dict(acArticulation=SNAP, acInstrument=ORCHESTRA, acBow=.8, acSize=.35, acLength=.56, acKnock=.7),
     struck(.8), hall(.2, 3.2, .85), low(32), more(saturation=2.5)),
    ("Broken Clockwork", "Cinematic", "Experimental", "bright solo violin", "Hold one key: a clockwork whose springs have come loose.",
     dict(acArticulation=PIZZICATO, acPlayers=1, acPosition=.92, acSize=-.7, acStrings=STEEL, acBow=.8, acMute=.4, acHuman=1.0, acLength=.4, acKnock=.85),
     struck(.12), plays(366, "Quiet Prophecy", seed=11), in_time(SANDH, D8, (PITCH, .02), (PAN, .7), (BOWPOS, .3)), rough("Rectify", .25, .25), echo(DL16, .4, .16, cut=1200), hall(.2, 2.6, .7), low(110, 1)),

    ("Playful Pizzicato", "Pop", "Classic", "violins", "Bright plucks, close up, in a small room.",
     dict(acArticulation=PIZZICATO, acPlayers=2, acBow=.9, acPosition=.62, acHuman=.4, acStrings=SYNTHETIC, acLength=.54, acKnock=.45),
     struck(.35), hall(.12, .9, .3, .3), low(110, 2), more(fxE2F=2600, fxE2G=2.0, fxE2Q=.7)),
    ("Lullaby Pizzicato", "Pop", "Morphing", "smooth solo violin", "Hold one key: a lullaby that brightens and dims again.",
     dict(acArticulation=PIZZICATO, acPlayers=1, acBow=.35, acPosition=.4, acStrings=STEEL, acVibrato=.3, acLength=.8, acKnock=.2),
     struck(1.0, force=.8), plays(109, "Tender Arpeggio", seed=2), in_time(SINE, BARS4, (BOWPOS, .38), (BOWPRESS, .25)), hall(.22, 2.4, .7), echo(DL4, .3, .14, cut=300), low(85, 1.5)),
    ("Toy Pizzicato", "Pop", "Unique", "violins", "Tiny plucked instruments, somewhere near a ukulele.",
     dict(acArticulation=PIZZICATO, acPlayers=1, acSize=-1.0, acStrings=GUT, acBow=.72, acPosition=.42, acViolin=SMOOTH_BODY, acLength=.62, acKnock=.8),
     struck(.6), hall(.1, .7, .25), low(150, 1), more(spread=.5)),
    ("Pizzicato and Doos", "Pop", "Unique", "violins", "Every pluck comes with a short sung 'doo'.",
     dict(acArticulation=PIZZICATO, acBow=.55, acKnock=.35), voices(U_, O_, .5, voiceConsonant=C_D, voiceConStrength=.5, voiceGender=FEMALE, voiceEffort=.45, voiceBreath=.12, voiceMouth=.4, vowelMorph=0.0, vowelLfoDepth=0.0, choirAir=0.0),
     struck(.18, .3, .3, .7), mod(WHEEL, XYY, .4), hall(.15, 1.5, .5), low(130, 2)),
    ("Diving Pizzicato", "Pop", "Experimental", "violins", "Every pluck droops a whole step while it rings.",
     dict(acArticulation=PIZZICATO, acPlayers=2, acStrings=STEEL, acBow=.7, acPosition=.55, acHuman=.7, acLength=.8, acKnock=.3),
     struck(.7), late(.4, (PITCH, -2 / 24), curve=.3), hall(.16, 1.8, .55), echo(DL8D, .4, .24, cut=300), low(100, 1.5)),
]

# Shaking bows, trills, harmonics, the wood of the bow, and notes that slide, fall and swell.
WOOD = dict(outputGain=3.0)      # (struck strings are softer than plucked ones)
FRILLS = [
    ("Rushing Tremolo", "Trance", "Classic", "violins", "Fast, shaking bows, wide and bright, for the bars before the drop.",
     dict(acArticulation=TREMOLO, acPlayers=3, acBow=.74, acPosition=.62, acMovement=.9, acStrings=STEEL, acVibrato=.35, acKnock=.4),
     amp(.02, .5, .95), bow_opens(3800, 1.2, .05, .8, .75), hall(.24, 3.8, .85, .35), echo(DL8D, .36, .13), low(150, 2.5), more(spread=.9)),
    ("Tremolo Riser", "Trance", "Morphing", "orchestra", "A murmur that turns into a blaze over eight bars, in time with the song.",
     dict(acArticulation=TREMOLO, acPlayers=3, acMovement=1.0, acBow=.55, acPosition=.46, acRosin=.6, acKnock=.35),
     amp(.1, .9, 1.0), more(cutoff=2700), in_time(SAWUP, BARS8, (CUTOFF, .44), (BOWPOS, .46), (BOWPRESS, .32)), squeezed(), hall(.28, 4.6, .9), echo(DL8D, .4, .14), low(130, 2), more(spread=.9)),
    ("Glassy Harmonics", "Trance", "Morphing", "bright solo violin", "Hold one key: broken chords of harmonics, and a shimmer that comes and goes.",
     dict(acArticulation=HARMONICS, acPlayers=3, acBow=.66, acPosition=.6, acMovement=.3),
     amp(.01, 1.2, 1.0), plays(811, "Morning Sequence", octave=1, seed=3), grains(.4, 12, .4, 7, .9, .28), in_time(TRI, BARS4, (XYX, .28), (BOWPOS, .35)),
     hall(.3, 5.0, .95, .3, .2), echo(DL8D, .5, .26, cut=500), low(150, 2)),
    ("Siren Strings", "Trance", "Unique", "violins", "Every chord slides up a fourth into place, each player in their own time.",
     dict(acFrill=SLIDE_UP, acFrillAmount=1.0, acPlayers=6, acBow=.72, acHuman=.9, acVibrato=.3),
     amp(.02, .8), bow_opens(3200, 1.2, .3, 1.0, .8), more(fxPhOn=1, fxPhRate=.12, fxPhDepth=.7, fxPhFeed=.5, fxPhMix=.4), hall(.26, 4.2, .9), echo(DL4, .4, .16), low(150, 2), more(spread=1.0)),
    ("Trapdoor Strings", "Trance", "Experimental", "violins", "Let go, and the whole chord drops through the floor.",
     dict(acFrill=FALL, acFrillAmount=1.0, acBow=.82, acPosition=.7, acHuman=.8),
     amp(.01, .5, 1.0), bow_opens(3600, 1.0, .02, .6, .8), rough("Fold", .3, .25), hall(.28, 4.6, .9), echo(DL8D, .62, .34, cut=700, kind=5), low(140, 2), more(spread=.9)),

    ("Disco Falls", "House", "Classic", "violins", "Bright disco violins that slide off the note when you let go.",
     dict(acFrill=FALL, acFrillAmount=.45, acFallAfter=.25, acInstrument=VIOLINS, acPlayers=6, acBow=.74, acPosition=.6, acRosin=.5),
     amp(.015, .3), bow_opens(3000, 1.5, .01, .5, .6), hall(.17, 1.5, .45, .35), low(180, 2.5), more(spread=.85, velSens=.5, saturation=1.5)),
    ("Run-Up Strings", "House", "Morphing", "violins", "Slides up into every chord, and keeps opening for as long as you hold it.",
     dict(acFrill=SLIDE_UP, acFrillAmount=.35, acBow=.62, acMovement=.6),
     amp(.015, .35, .95), bow_opens(1000, .9, .02, .5, .6), late(2.4, (CUTOFF, .32), (BOWPOS, .3)), hall(.15, 1.6, .5), echo(DL8, .36, .13), low(120, 2), more(saturation=2.5)),
    ("Flicked Riff Strings", "House", "Morphing", "bright solo violin", "Hold one key: a riff whose every stroke is flicked in from the note below.",
     dict(acArticulation=STACCATO, acFrill=GRACE_BELOW, acFrillAmount=.1, acFrillSpeed=1.0, acPlayers=3, acBow=.82, acHuman=.55, acLength=.52, acKnock=.4),
     struck(.2), plays(1054, "Uptown Lead", seed=4), more(cutoff=3600), in_time(TRI, BARS2, (BOWPOS, .4), (CUTOFF, .18)), hall(.13, 1.2, .4), echo(DL8D, .34, .14), low(130, 2)),
    ("Wood-Block Strings", "House", "Unique", "orchestra", "Hold one key: the wood of the bows taps out a groove.",
     dict(acArticulation=COL_LEGNO, acPlayers=3, acBow=.8, acHuman=.35, acSize=-.2, acLength=.3, acKnock=.85),
     struck(.15, **WOOD), plays(1044, "Dancing Riff", octave=1, seed=1), hall(.12, .9, .3, .3), echo(DL8D, .38, .18, cut=500), low(90, 1.5), more(spread=.7, saturation=3.0)),
    ("Stumbling Trills", "House", "Experimental", "violins", "Trills cut up by a gate that keeps losing count.",
     dict(acFrill=TRILL_WHOLE, acFrillAmount=.9, acPlayers=3, acBow=.74, acPosition=.6),
     amp(.01, .3, 1.0), bow_opens(2600, 1.2, .01, .6, .7), chopped("Broken Beat", depth=.95, length=.55, swing=.2, attack=4, steps=13), rough("Bitcrush", .35, .3), in_time(SANDH, D8, (PAN, .5), (CUTOFF, .2)),
     hall(.15, 1.5, .5), echo(DL16, .45, .2), low(150, 2)),

    ("Airy Harmonics", "Ambient", "Classic", "violins", "Fingers that only brush the strings: high, pale flutes in a long hall.",
     dict(acArticulation=HARMONICS, acBow=.42, acRosin=.6, acMovement=.4),
     amp(.25, 2.2), hall(.4, 8.0, .95), low(110, 1)),
    ("Slow-Motion Swells", "Ambient", "Classic", "orchestra", "Every note comes out of silence and takes three seconds to arrive.",
     dict(acFrill=SWELL, acFrillAmount=1.0, acBow=.5, acMute=.2, acVibrato=.4, acRosin=.3),
     amp(.1, 2.8), bow_opens(2600, .8, 2.5, 2.0, .9), hall(.38, 8.5, .95, .55), low(80, 1)),
    ("Murmuring Violas", "Ambient", "Morphing", "orchestra", "A quiet murmur of muted, shaking bows that drifts from dark to pale.",
     dict(acArticulation=TREMOLO, acInstrument=VIOLAS, acMute=.7, acBow=.3, acPosition=.25, acMovement=.7, acKnock=.15),
     amp(.9, 3.0), more(cutoff=1700), wander(SMOOTH, .09, (BOWPOS, .35), (CUTOFF, .12)), wander(SINE, .07, (PAN, .35)), hall(.38, 8.0, .95, .5), low(85, 1)),
    ("Wind Harp", "Ambient", "Morphing", "plain solo violin", "Harmonics that come and go, as if the wind played the strings.",
     dict(acArticulation=HARMONICS, acFrill=SWELL, acFrillAmount=.7, acPlayers=2, acStrings=STEEL, acVibrato=.05, acMovement=.8, acRosin=.7),
     amp(.1, 4.5), wander(SINE, .13, (VOLUME, .3), (BOWPRESS, .3)), wander(SMOOTH, .21, (PAN, .5)), hall(.44, 12.0, 1.0, .4, .2), low(100)),
    ("Tapping in the Dark", "Ambient", "Unique", "cellos", "Wood on low strings. Each tap walks away in a long echo.",
     dict(acArticulation=COL_LEGNO, acInstrument=ORCHESTRA, acPlayers=3, acHuman=.8, acBow=.6, acSize=.3, acLength=.72, acKnock=.6),
     struck(.6, force=.8, **WOOD), echo(DL4T, .76, .4, cut=250), hall(.5, 12.0, 1.0, .5), low(45), more(saturation=2.5)),
    ("Flickering Violins", "Ambient", "Unique", "smooth solo violin", "Violins that tremble at the bridge, so softly that they only glitter.",
     dict(acArticulation=TREMOLO, acInstrument=VIOLINS, acPlayers=2, acPosition=.95, acBow=.34, acRosin=.7, acMovement=1.0, acVibrato=.15, acKnock=.1),
     amp(.5, 2.5), grains(.35, 12, .3, 6, .8), hall(.42, 10.0, 1.0, .25, .35), low(230, 3)),
    ("Frozen Trill", "Ambient", "Experimental", "violins", "A trill caught in a cloud of grains and stretched until it hangs still.",
     dict(acFrill=TRILL_WHOLE, acFrillAmount=.3, acPlayers=2, acBow=.42, acMute=.3),
     amp(.6, 3.5), grains(.4, -12, .5, 8, 1.5), wander(SMOOTH, .08, (GRANPOS, .8)), hall(.46, 14.0, 1.0, .45), low(60)),

    ("Orchestral Tremolo", "Cinematic", "Classic", "orchestra", "The whole orchestra on shaking bows: one chord is enough for tension.",
     dict(acArticulation=TREMOLO, acBow=.68, acMovement=.85, acSize=.15, acHuman=.6, acRosin=.6, acKnock=.55),
     amp(.06, .8), bow_opens(2200, 1.5, .2, 1.0, .85), mod(KEYTRACK, PAN, -.3), hall(.24, 3.4, .95, .4), low(36), more(spread=.9)),
    ("Fortepiano Orchestra", "Cinematic", "Morphing", "orchestra", "Strikes, drops to a whisper and grows back while you hold it.",
     dict(acFrill=FORTEPIANO, acFrillAmount=.9, acPlayers=6, acBow=.76, acSize=.2, acRosin=.6),
     struck(1.0, 1.0, .3, .8), late(3.0, (BOWPOS, .35), (BOWPRESS, .2)), mod(KEYTRACK, PAN, -.3), hall(.27, 4.4, .95, .4), low(34), more(spread=.9)),
    ("Creeping Tremolo", "Cinematic", "Morphing", "basses", "Low, shaking bows that creep towards the bridge: something is coming.",
     dict(acArticulation=TREMOLO, acInstrument=ORCHESTRA, acPlayers=3, acPosition=.2, acVibrato=.15, acSize=.35, acRosin=.8, acTexture=.8, acMovement=.8, acBow=.5, acKnock=.65),
     amp(.5, 1.4, 1.0), more(cutoff=1300), late(6.0, (BOWPOS, .7), (BOWPRESS, .3), (CUTOFF, .4)), hall(.24, 5.0, .95, .55), low(30)),
    ("Swarm of Violins", "Cinematic", "Experimental", "bright solo violin", "Six violins trill against each other at six speeds: an angry swarm.",
     dict(acFrill=TRILL_HALF, acFrillAmount=1.0, acInstrument=VIOLINS, acPlayers=6, acHuman=1.0, acPosition=.9, acBow=.8, acTexture=.9, acRosin=.8),
     amp(.1, .9), mod(RANDOM, PITCH, .008), wander(SMOOTH, .8, (PITCH, .012), (BOWPRESS, .3)), wander(SMOOTH, .3, (PAN, .4)), hall(.26, 4.2, .9, .35), low(200, 2.5)),

    ("Crooning Violins", "Pop", "Classic", "smooth solo violin", "Soft violins that lean into each note and open up, the way a singer does.",
     dict(acFrill=SWELL, acFrillAmount=.3, acInstrument=VIOLINS, acPlayers=3, acStrings=GUT, acPosition=.3, acBow=.46, acMute=.2, acVibrato=.45, acMovement=.6, acSection=5, acStage=.6),
     amp(.07, .5), bow_opens(1700, 1.4, .3, 1.2, .7), hall(.25, 2.2, .7), low(150, 2), more(spread=.45)),
    ("Trilling Violins", "Pop", "Morphing", "smooth solo violin", "Trills that begin veiled and brighten while you hold them.",
     dict(acFrill=TRILL_WHOLE, acPlayers=3, acPosition=.35, acBow=.5),
     amp(.06, .4), bow_opens(1500, .8, .1, .8, .8), late(2.0, (BOWPOS, .4), (CUTOFF, .35)), hall(.17, 1.7, .55), low(150, 2)),
    ("Rubber-Band Plucks", "Pop", "Experimental", "violins", "Each pluck stretches up into its note like a rubber band.",
     dict(acArticulation=PIZZICATO, acFrill=SLIDE_UP, acPlayers=1, acBow=.7, acPosition=.55, acSize=-.4, acStrings=SYNTHETIC, acLength=.82, acKnock=.35),
     struck(.6), hall(.13, 1.2, .4), echo(DL8, .4, .24, cut=300), low(95, 2), more(spread=.5)),
]

ACOUSTIC_ROWS = [("Section", SECTIONS), ("Pad", PADS), ("Hybrid", HYBRIDS), ("Solo", SOLOS), ("Short bow", STROKES), ("Pizzicato", PLUCKS), ("Frill", FRILLS)]

def build_acoustic(taken):
    """The Acoustic Strings presets. taken: the names that are already used."""
    presets = []
    for kind, rows in ACOUSTIC_ROWS:
        for name, genre, character, start, text, moved, *parts in rows:
            if name in taken: raise SystemExit(f"the name {name} is taken")
            taken.add(name)
            s = Sound(rng_for("acoustic", name), genre, ACOUSTIC_CATEGORY, .5)
            s.set(**HEARD); s.set(**STARTS[start][1])
            s.name, s.character, s.kind, s.start, s.recipe, s.fixed_text = name, character, kind, start, "acoustic_" + kind.lower(), text
            s.start_p = dict(s.p)
            if moved:            # (the heard sounds themselves answer to velocity alone, as they were heard)
                s.set(atCutoff=1.0, timbreCutoff=.5, atVibrato=10, **moved)
                if s.p["acPlayers"] > 4: s.set(acQuality=2)
            for part in parts: part(s)
            wheel = any(s.p.get(f"mod{i}Src") == WHEEL for i in range(1, 9))
            if moved and not wheel: s.mod(WHEEL, *((BOWPOS, .35) if s.p["acBow"] > .72 else (BOWPRESS, .3)))
            presets.append(s)
    return presets

# ==============================================================================================
# Forty more choirs (0.7.0), at the end of the bank: large ones, chamber choirs, humming, solo singers
# ==============================================================================================
# A row each, as above: name, genre, character, kind, what it says in the browser, what differs from SUNG, and the rest
# of the patch. The mod wheel opens the mouth unless a row gives it something else.
CHOIR = dict(choirEngine=1, choirOn=1, xyY=1.0, xyX=.3, voiceModel=1, voiceQuality=1, voiceSingers=4, voiceSection=8, voiceStage=.92, voiceNose=0.0,
             voiceEffort=.5, voiceBreath=.2, voiceHuman=.52, voiceMouth=.52, voiceVibVar=.5, voiceGender=BY_KEY, voiceSize=0.0, voiceConsonant=C_NONE, voiceConStrength=.6,
             vowelA=A_, vowelB=O_, vowelMorph=.08, vowelLfoDepth=.15, vowelLfoRate=.07, choirVibrato=8.0, choirAir=0.0, choirTone=12000, granMix=0.0,
             subLevel=0.0, spread=.8, saturation=0.0, cutoff=12000, filterEnvAmt=0.0, velSens=.45, atCutoff=1.2, atVibrato=10, timbreCutoff=1.2,
             ampAttack=.15, ampDecay=.4, ampSustain=.95, ampRelease=.8)
SMALL = dict(voiceSection=0, voiceStage=.75)
ALONE = dict(voiceSingers=1, voiceSection=0, voiceStage=.55, choirVibrato=18.0, voiceVibVar=.35, velSens=.35)
HUM   = dict(vowelA=MM_, vowelB=A_, vowelMorph=0.0, vowelLfoDepth=0.0, voiceNose=.2, voiceEffort=.42, voiceBreath=.15)

def opens(seconds, amount=1.0, curve=.2):
    """Every note starts on the first vowel and arrives at the second `seconds` later."""
    return more(vowelEnvSrc=3, vowelEnvAmt=amount, modEnvA=seconds, modEnvD=2.0, modEnvS=1.0, modEnvR=3.0, modCurveA=curve)

CHOIRS = [
    ("Anthem Choir", "Trance", "Classic", "Large", "Twenty singers a note, loud and open. Made for the big chord.",
     dict(voiceSection=16, voiceEffort=.66, voiceMouth=.6, vowelB=AE_), amp(.1, 1.2), hall(.24, 4.5, .9), echo(DL8D, .3, .1), low(120, 2)),
    ("Choir of Dawn", "Trance", "Morphing", "Large", "Women who turn from 'ooh' to 'aah' and back over four bars.",
     dict(voiceGender=FEMALE, voiceSection=12, vowelA=U_, vowelB=A_, vowelMorph=.5, vowelLfoDepth=0.0),
     amp(.3, 1.6), in_time(TRI, BARS4, (VOWEL, .5), (CUTOFF, .1)), hall(.28, 5.5, .95), echo(DL8D, .35, .12), low(160, 2)),
    ("Sunrise Chamber Choir", "Trance", "Classic", "Small", "Six singers a note, close enough to tell them apart.",
     dict(SMALL, voiceSection=2, vowelA=O_, vowelB=A_, voiceEffort=.52), amp(.2, 1.0), hall(.24, 3.8, .85), low(120, 2)),
    ("Chorale in Sixteenths", "Trance", "Unique", "Large", "A whole choir through the trance gate.",
     dict(voiceSection=12, voiceGender=MIXED, voiceEffort=.62, vowelB=E_, vowelMorph=.15),
     amp(.02, .5, 1.0), chopped("Trance Drive", depth=.92, length=.62, attack=6, release=70), hall(.26, 4.0, .9), echo(DL8D, .4, .16), low(150, 2)),
    ("Humming Horizon", "Trance", "Morphing", "Humming", "They hum. While you hold the chord their mouths open to 'aah'.",
     dict(HUM, voiceSection=8), amp(.25, 1.4), opens(5.0), mod(MODENV, CUTOFF, .16), hall(.28, 5.0, .95), echo(DL8D, .35, .12), low(110, 2)),
    ("Hum in the Break", "Trance", "Morphing", "Humming", "Women humming, nearer and further away with the bars.",
     dict(HUM, voiceGender=FEMALE, voiceSection=4), amp(.12, .9), in_time(TRI, BARS2, (VOLUME, -.22), (VOWEL, .12)), hall(.26, 4.0, .9), echo(DL8D, .4, .16), low(150, 1)),
    ("Lone Soprano", "Trance", "Classic", "Solo", "One woman, one breath: play a line and she joins the notes.",
     dict(ALONE, voiceGender=FEMALE, voiceEffort=.58, vowelB=O_, vowelMorph=.2), amp(.05, .5), hall(.26, 4.8, .95), echo(DL8D, .35, .16), low(180)),
    ("Siren Pair", "Trance", "Experimental", "Solo", "Two women far out, turning from 'ooh' to 'ee' and back with every bar.",
     dict(ALONE, voiceSingers=2, voiceGender=FEMALE, vowelA=U_, vowelB=I_, vowelMorph=.4, voiceStage=.8, choirVibrato=12.0),
     amp(.15, 1.6), in_time(SINE, BAR1, (PAN, .35), (VOWEL, .45)), hall(.34, 7.0, 1.0), echo(DL8D, .55, .25), low(200)),

    ("Gospel Choir", "House", "Classic", "Large", "Men and women at full voice, close to the microphones.",
     dict(voiceSection=12, voiceStage=.75, voiceGender=MIXED, voiceEffort=.76, voiceMouth=.62, vowelB=AE_, vowelMorph=.2, choirVibrato=10.0), amp(.03, .45), hall(.14, 1.8, .6), low(110, 2)),
    ("Church Lift", "House", "Morphing", "Large", "The choir gets louder and brighter for as long as you hold it.",
     dict(voiceSection=12, voiceStage=.8, voiceEffort=.3, vowelA=O_, vowelB=A_, vowelMorph=0.0, vowelLfoDepth=0.0), amp(.05, .6), late(3.0, (CUTOFF, .4), (VOWEL, .9), (VOLUME, .85)), hall(.18, 2.4, .7), low(110, 2)),
    ("Backing Trio", "House", "Classic", "Small", "Three women at one microphone, on 'ooh'.",
     dict(SMALL, voiceSingers=3, voiceStage=.45, voiceGender=FEMALE, vowelA=U_, vowelB=A_, vowelMorph=.05, voiceEffort=.42, voiceBreath=.28), amp(.03, .35), hall(.13, 1.6, .5), low(150, 2)),
    ("Call and Answer", "House", "Unique", "Small", "Every note says 'yeah'. High keys answer from the right.",
     dict(SMALL, voiceSection=2, voiceStage=.6, voiceGender=MIXED, vowelA=E_, vowelB=A_, vowelMorph=0.0, vowelLfoDepth=0.0, voiceConsonant=C_Y, voiceEffort=.7),
     amp(.01, .3, .7, .5), opens(.18), mod(KEYTRACK, PAN, .7), hall(.13, 1.5, .5), echo(DL8, .4, .16), low(130, 2)),
    ("Basement Hum", "House", "Morphing", "Humming", "Low men's voices, lips shut, rolling with the beat.",
     dict(HUM, voiceGender=MALE, voiceSection=4, voiceStage=.7, voiceEffort=.45), amp(.03, .4), in_time(TRI, D2, (VOLUME, -.3), (VOWEL, .1)), hall(.12, 1.5, .5), low(50)),
    ("Hum and Open", "House", "Unique", "Humming", "Lips shut on the key, open an eighth later: 'mm-aah'.",
     dict(HUM, voiceSection=6, voiceStage=.7, voiceGender=MIXED, voiceEffort=.58), amp(.01, .35), opens(.26, curve=.6), hall(.15, 1.8, .55), echo(DL8, .35, .12), low(110, 2)),
    ("Soul Soloist", "House", "Morphing", "Solo", "One singer who warms up on every long note.",
     dict(ALONE, voiceGender=BY_KEY, voiceStage=.4, voiceEffort=.45, vowelB=AE_, vowelMorph=.1, voiceBreath=.26), amp(.03, .3), late(1.6, (CUTOFF, .22), (VOWEL, .35), (VOLUME, .3)), hall(.14, 1.7, .55), echo(DL8, .3, .1), low(120, 1)),
    ("Sliced Soloist", "House", "Experimental", "Solo", "One voice cut up by a gate, with another vowel on every slice.",
     dict(ALONE, vowelA=A_, vowelB=I_, vowelMorph=.5, vowelLfoDepth=0.0, voiceEffort=.7, choirVibrato=4.0),
     amp(.005, .25, 1.0), chopped("Broken Beat", depth=1.0, length=.5, swing=.2, attack=3, release=45), in_time(SANDH, D8, (VOWEL, .9), (PAN, .4)), hall(.12, 1.4, .45), echo(DL8D, .45, .2), low(140, 1)),

    ("Far Cathedral Choir", "Ambient", "Classic", "Large", "A soft choir at the other end of a very long church.",
     dict(voiceSection=12, voiceStage=1.0, voiceEffort=.36, vowelA=O_, vowelB=A_), amp(1.0, 3.5), hall(.46, 10.0, 1.0, .55), low(90)),
    ("Tide of Voices", "Ambient", "Morphing", "Large", "The choir comes in like water and draws back again.",
     dict(voiceSection=12, voiceStage=1.0, voiceEffort=.4, vowelA=U_, vowelB=A_, vowelMorph=.4, vowelLfoDepth=0.0),
     amp(1.6, 4.5), wander(SINE, .08, (VOLUME, -.35), (CUTOFF, .16), (VOWEL, .35)), hall(.42, 11.0, 1.0, .5), low(80)),
    ("Six at Dusk", "Ambient", "Classic", "Small", "A handful of singers in an empty hall, almost to themselves.",
     dict(SMALL, voiceSection=2, voiceStage=.85, voiceEffort=.3, vowelA=O_, vowelB=U_, vowelMorph=.2, voiceBreath=.26), amp(.7, 2.8), hall(.38, 7.0, 1.0, .5), low(80)),
    ("Glass Treble", "Ambient", "Unique", "Small", "Children's register. Grains of it ring an octave above.",
     dict(SMALL, voiceSection=4, voiceStage=.95, voiceGender=FEMALE, voiceSize=.6, voiceEffort=.36, vowelA=I_, vowelB=Y_, vowelMorph=.3, choirVibrato=4.0),
     amp(1.2, 4.0), grains(.3, 12, .45, 5, 1.2, .5), hall(.44, 12.0, 1.0, .35, .5), low(200)),
    ("Village Hum", "Ambient", "Morphing", "Humming", "Many people humming at once. Now and then a mouth opens.",
     dict(HUM, voiceSection=12, voiceStage=1.0, voiceEffort=.36, vowelB=O_, vowelMorph=.12), amp(1.2, 3.8), wander(SMOOTH, .15, (VOWEL, .3)), hall(.4, 9.0, 1.0, .55), low(70)),
    ("Lullaby Hum", "Ambient", "Classic", "Humming", "Two women humming a child to sleep.",
     dict(HUM, voiceSingers=2, voiceSection=0, voiceStage=.6, voiceGender=FEMALE, voiceEffort=.28, choirVibrato=10.0), amp(.35, 1.8), hall(.3, 5.0, .9, .6), low(120)),
    ("Voice in the Fog", "Ambient", "Experimental", "Solo", "One voice. The fog around her is made of what she sang.",
     dict(ALONE, voiceGender=FEMALE, voiceEffort=.34, voiceBreath=.34, vowelA=O_, vowelB=A_, vowelMorph=.2, voiceStage=.8, choirVibrato=12.0),
     amp(.5, 3.0), grains(.36, 0, .5, 7, 1.5, .8), hall(.46, 13.0, 1.0, .5), echo(DL4D, .55, .2), low(160)),
    ("Frozen Breath", "Ambient", "Experimental", "Large", "A whispering choir, torn to grains a fifth above itself.",
     dict(voiceSection=8, voiceStage=1.0, voiceEffort=.1, voiceBreath=.7, vowelA=ER_, vowelB=U_, vowelMorph=.4), amp(1.8, 5.0), grains(.4, 7, .5, 5, 1.5, .6), wander(SMOOTH, .11, (GRANPOS, .8), (PAN, .3)), hall(.48, 14.0, 1.0, .4, .5), low(170)),

    ("Full Oratorio", "Cinematic", "Classic", "Large", "Basses, tenors, altos and sopranos, eighty strong on a chord.",
     dict(voiceSection=16, voiceStage=1.0, voiceEffort=.6, voiceMouth=.58), amp(.25, 1.8), hall(.3, 4.8, 1.0), low(45)),
    ("Before the Storm", "Cinematic", "Morphing", "Large", "Starts as a murmur and ends six seconds later at the top of their voices.",
     dict(voiceSection=16, voiceStage=1.0, voiceEffort=.2, vowelA=U_, vowelB=A_, vowelMorph=0.0, vowelLfoDepth=0.0),
     amp(6.0, 1.6, 1.0, ampCurveA=.25), late(6.0, (CUTOFF, .52), (VOWEL, 1.0), curve=.3), hall(.3, 5.0, 1.0), low(45)),
    ("Chamber Requiem", "Cinematic", "Classic", "Small", "A small choir singing low and dark, without any hurry.",
     dict(SMALL, voiceSection=4, voiceStage=.95, voiceEffort=.4, vowelA=O_, vowelB=U_, vowelMorph=.15), amp(.5, 2.2), hall(.32, 5.5, 1.0, .55), low(45)),
    ("Basso Profondo", "Cinematic", "Unique", "Small", "Four men with the deepest throats there are. Play low.",
     dict(SMALL, voiceSection=4, voiceStage=.9, voiceGender=MALE, voiceSize=-.45, voiceEffort=.58, vowelA=O_, vowelB=A_, choirVibrato=6.0), amp(.3, 1.8), squeezed(3.0), hall(.3, 5.0, 1.0, .5), low(32)),
    ("Sealed Lips", "Cinematic", "Morphing", "Humming", "Nobody opens their mouth. The hum itself grows and sinks.",
     dict(HUM, voiceSection=12, voiceStage=1.0, voiceGender=MIXED, voiceEffort=.4, voiceNose=.4), amp(.9, 2.6), wander(SINE, .13, (VOLUME, -.3), (CUTOFF, .18)), hall(.34, 6.5, 1.0, .55), low(45)),
    ("Hum to Thunder", "Cinematic", "Experimental", "Humming", "A hum that tears open into a distorted shout. The mod wheel holds it back.",
     dict(HUM, voiceSection=12, voiceStage=1.0, voiceGender=MIXED, voiceEffort=.4, voiceNose=.1), amp(.2, 1.4, 1.0), opens(3.0, curve=-.5), mod(MODENV, CUTOFF, .4), mod(MODENV, VOLUME, .9), mod(WHEEL, VOWEL, -.8), rough("Tube", .5, .5), hall(.3, 5.0, 1.0), low(45)),
    ("Tenor Alone", "Cinematic", "Morphing", "Solo", "One man on a dark stage. He leans into every long note.",
     dict(ALONE, voiceGender=MALE, voiceStage=.7, voiceEffort=.46, vowelB=O_, vowelMorph=.15), amp(.08, .8), late(2.2, (CUTOFF, .24), (VOLUME, .35)), hall(.3, 4.5, .95, .5), low(80)),
    ("Last Soprano", "Cinematic", "Experimental", "Solo", "She sings into a space of twenty seconds. Leave room.",
     dict(ALONE, voiceGender=FEMALE, voiceStage=.9, voiceEffort=.52, vowelA=A_, vowelB=U_, vowelMorph=.3, vowelLfoDepth=.3), amp(.2, 2.0), hall(.55, 19.0, 1.0, .35, .5), echo(DL4D, .5, .18), low(180)),

    ("Stadium Choir", "Pop", "Classic", "Large", "Everybody sings along: bright, wide and simple.",
     dict(voiceSection=12, voiceStage=.85, voiceGender=MIXED, voiceEffort=.68, voiceMouth=.62, vowelB=O_, vowelMorph=.15), amp(.05, .6), hall(.2, 2.6, .8), low(120, 2)),
    ("Chorus Lift", "Pop", "Morphing", "Large", "Women's voices that open up over two bars, for the last chorus.",
     dict(voiceSection=8, voiceStage=.8, voiceGender=FEMALE, voiceEffort=.45, vowelA=O_, vowelB=AE_, vowelMorph=.4, vowelLfoDepth=0.0), amp(.08, .8), in_time(TRI, BARS2, (VOWEL, .4), (CUTOFF, .12)), hall(.2, 2.6, .75), low(150, 2)),
    ("Aah Stack", "Pop", "Classic", "Small", "Four women, doubled and close: the stack behind the lead.",
     dict(SMALL, voiceSection=4, voiceStage=.6, voiceGender=FEMALE, voiceEffort=.48, voiceBreath=.3, vowelB=AE_, vowelMorph=.1), amp(.03, .45), hall(.15, 2.0, .6), low(170, 2.5)),
    ("Barbershop Four", "Pop", "Unique", "Small", "Four men who stand shoulder to shoulder and ring.",
     dict(SMALL, voiceStage=.35, voiceGender=MALE, voiceHuman=.22, voiceEffort=.62, choirVibrato=2.0, vowelA=O_, vowelB=A_, vowelMorph=.3, vowelLfoDepth=0.0, voiceNose=.12), amp(.03, .4), hall(.13, 1.8, .55), low(90, 1)),
    ("Hum Along", "Pop", "Classic", "Humming", "A few friends humming the tune. The mod wheel opens their mouths.",
     dict(HUM, voiceSection=2, voiceStage=.65, voiceGender=MIXED, voiceEffort=.45), amp(.05, .5), hall(.17, 2.2, .7), low(110, 1)),
    ("Hummed Doorbell", "Pop", "Unique", "Humming", "Short hums that nod down at the end, like 'mm-hm'.",
     dict(HUM, voiceSingers=3, voiceSection=0, voiceStage=.5, voiceGender=FEMALE, voiceConsonant=C_M, voiceEffort=.5), amp(.01, .22, .35, .45), made_up, late(.3, (PITCH, -2 / 24)), hall(.16, 1.8, .6), echo(DL8D, .35, .14), low(150, 1)),
    ("Bedroom Singer", "Pop", "Morphing", "Solo", "One soft voice right at the microphone. Louder keys, brighter vowels.",
     dict(ALONE, voiceGender=FEMALE, voiceStage=.2, voiceEffort=.34, voiceBreath=.42, vowelA=U_, vowelB=A_, vowelMorph=.35, vowelLfoDepth=.2, choirVibrato=12.0), amp(.03, .35), mod(VEL, VOWEL, .35), hall(.14, 1.8, .6), echo(DL8D, .3, .1), low(140, 1)),
    ("Tuned Duet", "Pop", "Experimental", "Solo", "Two singers without a flaw: no vibrato, no breath, no mercy.",
     dict(ALONE, voiceSingers=2, voiceGender=MIXED, voiceHuman=0.0, choirVibrato=0.0, voiceBreath=0.0, voiceEffort=.66, vowelA=AE_, vowelB=I_, vowelMorph=.5, vowelLfoDepth=0.0, voiceStage=.4),
     amp(.005, .2, 1.0), in_time(SQUARE, D8, (VOWEL, .4)), rough("Bitcrush", .18, .25), hall(.12, 1.6, .5), echo(DL8, .4, .18), low(150, 1)),
]

def build_choirs(taken):
    """The forty choirs of 0.7.0. taken: the names that are already used."""
    presets = []
    for name, genre, character, kind, text, sung, *parts in CHOIRS:
        if name in taken: raise SystemExit(f"the name {name} is taken")
        taken.add(name)
        s = Sound(rng_for("choirs", name), genre, "Choirs", .5)
        s.set(**CHOIR); s.set(**sung)
        s.name, s.character, s.kind, s.recipe, s.fixed_text, s.late = name, character, kind, "choir_" + kind.lower(), text, 1
        for part in parts: part(s)
        if not any(s.p.get(f"mod{i}Src") == WHEEL for i in range(1, 9)):
            s.mod(WHEEL, VOWEL, 1.0 if kind == "Humming" else .5)
        presets.append(s)
    return presets

# ==============================================================================================
# Sixty chants (0.8.0), at the end of the bank and in a category of their own: words in Latin, in a language
# of our own and from a machine, twelve presets for each genre
# ==============================================================================================
# A row each, as above, with the word that is sung (kChants in Source/DSP/Chants.h), or up to eight of them: a
# verse, of which every key, or chord, sings the next word. Three rules hold for all of them. A word stands alone:
# nothing says it again (no echo, no gate, no phrase), and nothing cuts it off. The voice is that of the engine, in
# a room, with next to nothing done to it afterwards: the low cut lies below the lowest note it is meant for, so that
# it keeps its ground tone. And every voice type, every register and every held vowel has presets of its own. The mod
# wheel makes everybody sing harder and brighter.
CHANT_CATEGORY = "Chants"
CHANT_NUMBERS = {name: i + 1 for i, name in enumerate(re.findall(r'\{ "(\w+)", "[\w-]+", \d, "[\w ]+" \}', open(os.path.join(ROOT, "Source/DSP/Chants.h"), encoding="utf-8").read()))}
BASS_VOICE, BARITONE, TENOR, COUNTERTENOR, CONTRALTO, MEZZO, SOPRANO = range(1, 8)                 # voiceType: who sings (0: whoever is at home on the key)
CHEST_VOICE, MIXED_VOICE, HEAD_VOICE, FALSETTO, WHISTLE_VOICE, FRY_VOICE = range(1, 7)            # voiceRegister (0: as the note asks)
CHANTED = dict(CHOIR, voiceEffort=.52, voiceBreath=.2, voiceMouth=.55, voiceSection=8, voiceStage=.8, voiceHuman=.5, choirVibrato=0.0, vowelLfoDepth=0.0, xyX=0.0, velSens=.35,
               ampAttack=.005, ampDecay=.3, ampSustain=1.0, ampRelease=.15, voiceChantPace=0, voiceChantLength=.75, voiceChantKeys=0, voiceType=0, voiceRegister=0, voiceRobot=0)
SOLOIST  = dict(voiceSingers=1, voiceSection=0, voiceStage=.3, choirVibrato=8.0)       # (8: the vibrato of the voice type as it is; 0: none)
FEW      = dict(voiceSection=0, voiceStage=.6)
CROWD    = dict(voiceSection=16, voiceStage=1.0, voiceHuman=.45)
CHILDREN = dict(voiceGender=FEMALE, voiceSize=.65, voiceSection=8, voiceHuman=.7)
MONKS    = dict(voiceType=BASS_VOICE, voiceSection=12, voiceStage=.95, voiceEffort=.54, voiceMouth=.5, voiceHuman=.38)
SPEAKS   = dict(voiceRobot=1, voiceSection=0, voiceStage=.4, voiceChantLength=.45)      # (Singers is how wide the robot is, Section a deeper voice below it)
AS_LONG_AS_THE_KEY = 1.0                                           # voiceChantLength: the last vowel stays

CHANTS = [
    # ---- Trance ----
    ("Tenor Fortu", "Trance", "Classic", "Voice type", "One tenor, bright and firm, calls 'Fortu' over the break.", "Fortu",
     dict(SOLOIST, voiceType=TENOR, voiceEffort=.56, voiceChantLength=.8), hall(.22, 3.6, .9), low(70)),
    ("Soprano Stella", "Trance", "Classic", "Voice type", "One soprano, clear as glass: 'Stella'. Hold the key, and she holds the note.", "Stella",
     dict(SOLOIST, voiceType=SOPRANO, voiceChantLength=AS_LONG_AS_THE_KEY), hall(.24, 3.4, .95, .8), low(130)),
    ("Whistle Voice", "Trance", "Experimental", "Register", "A soprano's whistle voice on 'Ah', nearly a pure tone. Play above the second D over middle C.", "Ah",
     dict(SOLOIST, voiceType=SOPRANO, voiceRegister=WHISTLE_VOICE, voiceStage=.4), hall(.28, 4.0, .95, .85), low(150)),
    ("Resu Anthem", "Trance", "Classic", "Choir", "Twenty singers a note call 'Resu'. Made for the big chord.", "Resu",
     dict(CROWD, voiceEffort=.6), hall(.22, 3.0, .9, .6), low(70, 1)),
    ("Domi Monks", "Trance", "Classic", "Choir", "Deep monks in the dark break: 'Domi'. Play below middle C.", "Domi",
     dict(MONKS), hall(.26, 3.4, 1.0, .5), low(45)),
    ("Anthem Ah", "Trance", "Unique", "Held vowel", "The whole choir on an open 'Ah', for as long as you hold the chord.", "Ah",
     dict(CROWD, voiceEffort=.58, voiceMouth=.6, choirVibrato=6.0, ampRelease=.4), hall(.26, 3.8, .95, .7), low(70, 1)),
    ("Gloria Mainstage", "Trance", "Morphing", "Verse", "A whole choir sings a Gloria, one word with every chord.", "Glori Caeli Pace Lauda Bene Magni Regna Amen",
     dict(CROWD, voiceEffort=.6), hall(.22, 3.4, .9), low(70, 1)),
    ("Lux et Nox", "Trance", "Morphing", "Verse", "Eight words of one syllable. Every chord strikes the next one.", "Rex Lux Crux Nox Vox Cor Sol Pax",
     dict(voiceSection=12, voiceStage=.85, voiceEffort=.62, voiceMouth=.6, voiceChantLength=.65), hall(.2, 2.6, .85), low(70, 1)),
    ("Aurrin Sunrise", "Trance", "Unique", "Elvish", "'Aurrin' is the sun in Elvish. Women and men, wide open.", "Aurrin",
     dict(voiceSection=12, voiceStage=.95, voiceGender=MIXED, voiceEffort=.58, voiceMouth=.62, voiceChantLength=.8), hall(.26, 3.6, .95, .6), low(80, 1)),
    ("Elven Dawn", "Trance", "Morphing", "Elvish verse", "Eight Elvish words about the morning, one with every chord.", "Sielva Aurrin Väirel Söinä Meiru Yllen Tuivor Öirin",
     dict(voiceSection=12, voiceStage=.9, voiceChantLength=.8), hall(.25, 3.6, .95), low(75, 1)),
    ("Stella Machine", "Trance", "Unique", "Robot", "A machine says 'Stella', wide and exactly in time.", "Stella",
     dict(SPEAKS, voiceEffort=.55, voiceChantLength=.6, choirTone=8000), hall(.2, 3.2, .9), low(120, 2)),
    ("Machine Storm", "Trance", "Experimental", "Robot verse", "Eight Elvish words for a storm, from a machine that never breathes.", "Torrak Vihkar Hurrok Murrok Tahkur Skarro Rekkor Korr",
     dict(SPEAKS, voiceSection=6, voiceEffort=.68, choirTone=8500), hall(.2, 3.0, .9), low(80, 1)),

    # ---- House ----
    ("Baritone Mise", "House", "Classic", "Voice type", "One warm baritone, close to the microphone: 'Mise'. Hold the key, and he holds the note.", "Mise",
     dict(SOLOIST, voiceStage=.2, voiceType=BARITONE, voiceChantLength=AS_LONG_AS_THE_KEY), hall(.17, 2.2, .6, .75), low(60)),
    ("Mezzo Lauda", "House", "Classic", "Voice type", "One mezzo-soprano with a round, full voice: 'Lauda'.", "Lauda",
     dict(SOLOIST, voiceStage=.2, voiceType=MEZZO, voiceChantLength=.8), hall(.17, 2.2, .6, .75), low(110)),
    ("Diva Alle", "House", "Unique", "Register", "A diva who takes her chest voice all the way up: 'Alle', full and weighty.", "Alle",
     dict(SOLOIST, voiceStage=.2, voiceType=MEZZO, voiceRegister=CHEST_VOICE, voiceEffort=.62, voiceChantLength=AS_LONG_AS_THE_KEY), hall(.16, 2.0, .6, .7), low(110)),
    ("Falsetto Oo", "House", "Classic", "Register", "A tenor in falsetto on 'Oo': soft, with a little air in the tone.", "Oo",
     dict(SOLOIST, voiceStage=.25, voiceType=TENOR, voiceRegister=FALSETTO, voiceEffort=.46, voiceBreath=.26), hall(.18, 2.4, .65, .75), low(90)),
    ("Incar Sisters", "House", "Classic", "Choir", "Four women at one microphone: 'Incar'.", "Incar",
     dict(FEW, voiceStage=.4, voiceGender=FEMALE, voiceEffort=.56, voiceHuman=.65), hall(.14, 1.7, .55, .7), low(110, 1)),
    ("Magni Kids", "House", "Classic", "Choir", "A handful of children: 'Magni'.", "Magni",
     dict(CHILDREN, voiceSection=2, voiceStage=.6), hall(.14, 1.6, .5, .7), low(140)),
    ("Kyrie Club", "House", "Morphing", "Verse", "Four voices, close and dry. Every chord is the next word of a Kyrie.", "Kyri Domi Mise Salve Libe Cor Pace Amen",
     dict(FEW, voiceStage=.45, voiceEffort=.56, voiceChantLength=.7), hall(.13, 1.6, .5), low(75, 1)),
    ("Soul Creed", "House", "Morphing", "Verse", "A warm group sings a Creed, one word with every chord.", "Credo Omni Caeli Domi Lumi Incar Resu Amen",
     dict(voiceSection=8, voiceStage=.7, voiceGender=MIXED, voiceEffort=.58), hall(.14, 1.8, .6), low(75, 1)),
    ("Raskor Strike", "House", "Unique", "Elvish", "'Raskor' is iron in Elvish: a hard R, a hard K, and gone.", "Raskor",
     dict(voiceSection=8, voiceStage=.65, voiceEffort=.58, voiceHuman=.42, voiceChantLength=.68), hall(.13, 1.6, .55), low(75, 1)),
    ("Elven Forge", "House", "Morphing", "Elvish verse", "Words from a forge: rolled R, long K, no two alike.", "Raskor Kettor Louhkan Rekkor Iskor Nahkor Verrak Skarro",
     dict(voiceSection=8, voiceStage=.65, voiceEffort=.58, voiceHuman=.42, voiceChantLength=.7), hall(.14, 1.7, .55), low(75, 1)),
    ("Vox Robot", "House", "Unique", "Robot", "A machine says 'Vox'. Always exact, always the same.", "Vox",
     dict(SPEAKS, voiceEffort=.6, choirTone=8000), hall(.1, 1.3, .5), low(110, 2)),
    ("Short Circuit", "House", "Experimental", "Robot verse", "Eight Elvish syllables from a machine, crushed to a few bits.", "Rahk Korr Nesk Murr Veihk Tsirr Järk Čahk",
     dict(SPEAKS, voiceEffort=.66, voiceChantLength=.3, choirTone=9000), rough("Bitcrush", .2, .35), hall(.1, 1.2, .5), low(100, 2)),

    # ---- Ambient ----
    ("Cantor Pace", "Ambient", "Classic", "Voice type", "One chapel tenor without vibrato: 'Pace'. Hold the key, and the last vowel stays.", "Pace",
     dict(SOLOIST, voiceStage=.5, voiceType=TENOR, voiceEffort=.44, voiceBreath=.12, choirVibrato=0.0, voiceChantLength=AS_LONG_AS_THE_KEY), hall(.36, 7.0, 1.0, .5), low(65)),
    ("Chapel Ave", "Ambient", "Classic", "Voice type", "One soprano without vibrato under a high ceiling: 'Ave'. Hold the key, and the last vowel stays.", "Ave",
     dict(SOLOIST, voiceStage=.5, voiceType=SOPRANO, voiceEffort=.44, voiceBreath=.12, choirVibrato=0.0, voiceChantLength=AS_LONG_AS_THE_KEY), hall(.36, 6.0, 1.0, .8), low(130)),
    ("Countertenor Lumi", "Ambient", "Unique", "Voice type", "A man in head voice, light and clear: 'Lumi'. Hold the key, and he holds the note.", "Lumi",
     dict(SOLOIST, voiceStage=.45, voiceType=COUNTERTENOR, voiceEffort=.46, voiceChantLength=AS_LONG_AS_THE_KEY), hall(.34, 5.0, 1.0, .75), low(90)),
    ("Head Voice Oo", "Ambient", "Classic", "Register", "Women in head voice on 'Oo', light and far away. Hold a chord.", "Oo",
     dict(voiceGender=FEMALE, voiceRegister=HEAD_VOICE, voiceSection=8, voiceStage=.95, voiceEffort=.42, choirVibrato=5.0, ampRelease=.6), hall(.4, 7.0, 1.0, .8), low(110)),
    ("Glass Ee", "Ambient", "Experimental", "Register", "A few high voices on 'Ee'. From the second D over middle C up they whistle.", "Ee",
     dict(FEW, voiceType=SOPRANO, voiceRegister=WHISTLE_VOICE, voiceStage=.9, voiceEffort=.4, choirVibrato=4.0, ampRelease=.6), hall(.42, 8.0, 1.0, .85), low(130)),
    ("Agnus at Dusk", "Ambient", "Morphing", "Verse", "An Agnus Dei, half aloud. Every chord sings the next word.", "Agnu Mise Dona Pace Lux Aeter Salve Amen",
     dict(voiceSection=8, voiceStage=.95, voiceEffort=.46, voiceChantLength=.85), hall(.36, 5.0, 1.0, .7), low(65)),
    ("Requiem for Women", "Ambient", "Morphing", "Verse", "Women in head voice sing a Requiem, word by word.", "Requi Aeter Dona Domi Lux Lumi Libe Amen",
     dict(voiceGender=FEMALE, voiceRegister=HEAD_VOICE, voiceSection=8, voiceStage=.95, voiceEffort=.46, voiceHuman=.65, voiceChantLength=.85), hall(.36, 5.0, 1.0, .8), low(110)),
    ("Compline", "Ambient", "Morphing", "Verse", "Monks at the end of the day, low and calm, a word with every key.", "Kyri Domi Salve Tene Noctu Pace Requi Amen",
     dict(MONKS, voiceEffort=.48, voiceMouth=.55, voiceChantLength=.9), hall(.32, 4.4, 1.0, .5), low(45)),
    ("Sielva Spring", "Ambient", "Unique", "Elvish", "'Sielva' is Elvish for clear. A few women, soft and near.", "Sielva",
     dict(FEW, voiceGender=FEMALE, voiceEffort=.44, voiceHuman=.6, voiceChantLength=.8), hall(.32, 4.2, .95, .8), low(110)),
    ("Elven Snow", "Ambient", "Morphing", "Elvish verse", "From the first snow to the spring in eight Elvish words, far away.", "Nievra Näirö Sielva Körryn Öirin Söinä Aurrin Kaivre",
     dict(voiceSection=12, voiceStage=1.0, voiceEffort=.46, voiceHuman=.45, voiceChantLength=.8), hall(.38, 6.0, 1.0, .75), low(75)),
    ("Elven Wanderer", "Ambient", "Unique", "Elvish verse", "A countertenor sings to himself on the road. Play a line: every key is the next word.", "Vierno Kaivre Väirel Meiru Aurrin Söinä Tuivor Öirin",
     dict(SOLOIST, voiceStage=.5, voiceType=COUNTERTENOR, voiceEffort=.48, voiceChantLength=.8), hall(.32, 4.4, 1.0, .8), low(90)),
    ("Machine at Rest", "Ambient", "Experimental", "Robot verse", "A machine says good night, softly and from far away.", "Dona Pace Lumi Requi Noctu Stella Salve Amen",
     dict(SPEAKS, voiceStage=.8, voiceEffort=.3, voiceChantLength=.65, choirTone=3200), hall(.4, 9.0, 1.0, .5), low(110)),

    # ---- Cinematic ----
    ("Basso Mors", "Cinematic", "Classic", "Voice type", "One bass, dark and unhurried: 'Mors'. Play low, and take your time.", "Mors",
     dict(SOLOIST, voiceType=BASS_VOICE, voiceEffort=.58, voiceChantLength=AS_LONG_AS_THE_KEY), hall(.24, 4.0, 1.0, .35), low(35)),
    ("Contralto Lacri", "Cinematic", "Classic", "Voice type", "One contralto, dark and rich: 'Lacri', a tear.", "Lacri",
     dict(SOLOIST, voiceType=CONTRALTO, voiceChantLength=.85), hall(.26, 4.2, 1.0, .65), low(95)),
    ("Hero Victo", "Cinematic", "Unique", "Register", "An opera tenor at full voice, in chest voice right to the top: 'Victo'. Hold the key for his vibrato.", "Victo",
     dict(SOLOIST, voiceType=TENOR, voiceRegister=CHEST_VOICE, voiceEffort=.66, voiceMouth=.6, choirVibrato=12.0, voiceChantLength=AS_LONG_AS_THE_KEY), hall(.22, 3.6, 1.0), low(65)),
    ("Prima Donna Glori", "Cinematic", "Classic", "Voice type", "An opera soprano at full voice: 'Glori'. Hold the key for her vibrato.", "Glori",
     dict(SOLOIST, voiceType=SOPRANO, voiceEffort=.64, voiceMouth=.6, choirVibrato=11.0, voiceChantLength=AS_LONG_AS_THE_KEY), hall(.24, 3.4, 1.0, .75), low(130)),
    ("Crypt Tene", "Cinematic", "Experimental", "Register", "A bass whose voice begins as a creak: 'Tene', the darkness. Play very low.", "Tene",
     dict(SOLOIST, voiceType=BASS_VOICE, voiceRegister=FRY_VOICE, voiceEffort=.5, voiceStage=.4, voiceChantLength=.9), hall(.28, 4.6, 1.0, .4), low(35)),
    ("Titan Oh", "Cinematic", "Classic", "Held vowel", "Twenty men on a broad 'Oh', for as long as you hold the chord.", "Oh",
     dict(CROWD, voiceGender=MALE, voiceEffort=.58, choirVibrato=5.0, ampRelease=.5), hall(.28, 4.4, 1.0, .5), low(40)),
    ("Day of Wrath", "Cinematic", "Morphing", "Verse", "The largest choir at full voice: Dies irae, one word with every chord.", "Dies Irae Lacri Mors Tene Crux Libe Requi",
     dict(CROWD, voiceEffort=.66, voiceMouth=.62, voiceHuman=.42), hall(.26, 3.8, 1.0), low(45)),
    ("Basilica Sanctus", "Cinematic", "Morphing", "Verse", "Basses, tenors, altos and sopranos sing a Sanctus, word by word.", "Sanctu Domi Caeli Glori Hosa Bene Alle Amen",
     dict(CROWD, voiceEffort=.54, voiceChantLength=.8), hall(.3, 4.6, 1.0, .6), low(45)),
    ("Lone Penitent", "Cinematic", "Unique", "Verse", "One baritone in an empty church. Play a line: every key is the next word.", "Mise Domi Libe Aeter Morti Tene Requi Amen",
     dict(SOLOIST, voiceStage=.5, voiceType=BARITONE, voiceEffort=.48, voiceChantLength=.8), hall(.3, 5.0, 1.0, .5), low(55)),
    ("Louhkan Under the Hill", "Cinematic", "Experimental", "Elvish", "'Louhkan' is rock. Deep men below ground, with stone all around them.", "Louhkan",
     dict(MONKS, voiceSection=16, voiceStage=1.0, voiceChantLength=.85), phased(.08, .5, .2, .3), hall(.32, 4.6, 1.0, .5), low(40)),
    ("Gathering Storm", "Cinematic", "Morphing", "Elvish verse", "Eight hard Elvish words from the largest choir, one with every chord.", "Torrak Vihkar Hurrok Murrok Tahkur Skarro Rekkor Korr",
     dict(CROWD, voiceEffort=.64, voiceMouth=.6, voiceHuman=.42), hall(.26, 3.8, 1.0), low(45)),
    ("Torrak Machine", "Cinematic", "Experimental", "Robot", "'Torrak', hard and buzzing, with a second voice an octave below.", "Torrak",
     dict(SPEAKS, voiceSection=12, voiceEffort=.75, choirTone=9000), hall(.22, 3.2, .95), low(50)),

    # ---- Pop ----
    ("Omni Solo", "Pop", "Classic", "Voice type", "One man for every key, from bass to countertenor: 'Omni'. He holds the note as long as you do.", "Omni",
     dict(SOLOIST, voiceStage=.2, voiceGender=MALE, voiceChantLength=AS_LONG_AS_THE_KEY), hall(.18, 2.4, .6, .75), low(60)),
    ("Dona Solo", "Pop", "Classic", "Voice type", "One woman for every key, from contralto to soprano: 'Dona', natural and near.", "Dona",
     dict(SOLOIST, voiceStage=.2, voiceGender=FEMALE, voiceChantLength=.85), hall(.17, 2.2, .6, .8), low(110)),
    ("Mixed Voice Bene", "Pop", "Unique", "Register", "Neither chest nor head: a tenor sings 'Bene' in the even mixed voice of a pop song.", "Bene",
     dict(SOLOIST, voiceStage=.2, voiceType=TENOR, voiceRegister=MIXED_VOICE, voiceEffort=.5, choirVibrato=5.0, voiceChantLength=AS_LONG_AS_THE_KEY), hall(.17, 2.2, .6, .75), low(75)),
    ("Morning Salve", "Pop", "Unique", "Register", "Every note begins with a little creak, as in a ballad: 'Salve'.", "Salve",
     dict(SOLOIST, voiceStage=.2, voiceType=CONTRALTO, voiceRegister=FRY_VOICE, voiceEffort=.44, voiceBreath=.24, choirVibrato=5.0, voiceChantLength=.85), hall(.16, 2.0, .6, .75), low(100)),
    ("Backing Eh", "Pop", "Classic", "Held vowel", "Backing singers on a bright 'Eh', for as long as you hold the chord.", "Eh",
     dict(FEW, voiceStage=.7, voiceGender=MIXED, voiceRegister=MIXED_VOICE, voiceEffort=.52, choirVibrato=4.0, ampRelease=.25), hall(.16, 2.0, .65), low(80, 1)),
    ("Regna Crowd", "Pop", "Classic", "Choir", "A stadium that knows the word: 'Regna'.", "Regna",
     dict(CROWD, voiceStage=.9, voiceGender=MIXED, voiceEffort=.62, voiceMouth=.6, voiceHuman=.55), hall(.18, 2.4, .85), low(75, 1)),
    ("Hosa Foursome", "Pop", "Classic", "Choir", "Two women and two men on every note: 'Hosa'.", "Hosa",
     dict(FEW, voiceStage=.45, voiceGender=MIXED, voiceEffort=.56), hall(.14, 1.8, .6), low(80, 1)),
    ("Sunday Gloria", "Pop", "Morphing", "Verse", "A warm choir in a bright room. Every chord is the next word.", "Glori Alle Lauda Hosa Exul Regna Bene Amen",
     dict(voiceSection=12, voiceStage=.75, voiceGender=MIXED, voiceEffort=.6, voiceMouth=.6), hall(.17, 2.2, .7), low(75, 1)),
    ("Latin Duet", "Pop", "Morphing", "Verse", "Two women sing your melody, a word on every key.", "Dona Lumi Stella Ave Caeli Salve Pace Amen",
     dict(SOLOIST, voiceSingers=2, voiceStage=.35, voiceGender=FEMALE, voiceEffort=.48, voiceChantLength=.8), hall(.17, 2.2, .65, .8), low(110)),
    ("Tsarrik Playground", "Pop", "Unique", "Elvish", "Children call 'Tsarrik', the crown. A game with one winner.", "Tsarrik",
     dict(CHILDREN, voiceSection=4, voiceStage=.75, voiceEffort=.6), hall(.16, 2.0, .65, .7), low(140)),
    ("Elven Lullaby", "Pop", "Morphing", "Elvish verse", "Two men in falsetto sing a child to sleep in Elvish, a word on every key.", "Söinä Näirö Yllen Öirin Meiru Tuivor Sielva Aurrin",
     dict(SOLOIST, voiceSingers=2, voiceStage=.35, voiceType=TENOR, voiceRegister=FALSETTO, voiceEffort=.42, voiceBreath=.24, choirVibrato=4.0, voiceChantLength=AS_LONG_AS_THE_KEY), hall(.2, 2.8, .75, .8), low(90)),
    ("Toy Robot", "Pop", "Experimental", "Robot", "'Ave' from the small speaker of a toy.", "Ave",
     dict(SPEAKS, voiceSingers=1, voiceStage=0.0, voiceSize=.6, voiceEffort=.5, choirTone=6000), rough("Lo-fi", .25, .4), hall(.1, 1.2, .5), low(420, 0, 5600)),
]

# Twenty-four more, for writing with several voices: sixteen words each, and the colour that a note has in FL Studio's piano
# roll (elsewhere its MIDI channel) says which of them it sings. What was written for one of them can be sung by the next: the
# eighth word closes a phrase, and the last four are the vowels Ah, Eh, Oh and Oo, to be held below the others (where it is
# all about vowels, they come first). A word lasts as long as its note. The words are those of a set of the window
# (kReadySets in Source/DSP/Chants.h), named here, or sixteen of their own.
CHANT_SETS = dict(re.findall(r'\{ "([\w ]+)", +"((?:\w+ ){15}\w+)" \}', open(os.path.join(ROOT, "Source/DSP/Chants.h"), encoding="utf-8").read()))
COLOURED = dict(voiceWordsBy=1, voiceChantLength=AS_LONG_AS_THE_KEY)
QUARTET  = dict(SOLOIST, voiceStage=.6, choirVibrato=6.0)          # (one singer for every note: whoever is at home on it)
# Singers one can tell apart, near the ear: a vibrato that comes after the note has begun, and singers who keep to the pitch
# (the owner on their first phrases: "too off pitch", "less vibrato pitchiness", "less vibrato on higher notes").
STEADY   = dict(voiceAlive=1.0, voiceVibBuild=.7, choirVibrato=4.0)

IN_COLOUR = [
    # ---- Trance ----
    ("Feast in Colour", "Trance", "Classic", "Twenty singers a note celebrate, a word for every note colour.", "A feast",
     dict(CROWD, voiceEffort=.6), hall(.23, 3.4, .95, .6), low(65, 1)),
    ("Hunt in Colour", "Trance", "Classic", "Hunters call to each other in Elvish, a word for every note colour.", "The hunt",
     dict(voiceSection=12, voiceStage=.9, voiceEffort=.6, voiceMouth=.58, voiceHuman=.42), hall(.22, 3.0, .9), low(65, 1)),
    ("Vowels in Colour", "Trance", "Classic", "The whole choir holds its vowels: Ah, Eh, Ee, Oh and Oo are the first five note colours.", "Vowels and Amen",
     dict(CROWD, voiceEffort=.55, choirVibrato=5.0, ampRelease=.35), hall(.26, 3.8, .95, .65), low(65, 1)),
    ("Machine in Colour", "Trance", "Experimental", "A machine with a word for every note colour, exact and always the same.",
     "Stella Vox Lumi Nox Crux Sol Omni Amen Rex Lux Noctu Fortu Ah Eh Oh Oo",
     dict(SPEAKS, voiceEffort=.55, choirTone=8000), hall(.2, 3.0, .9), low(100, 2)),

    # ---- House ----
    ("Club in Colour", "House", "Classic", "Four voices, close and dry, on short words, one for every note colour.",
     "Rex Lux Vox Cor Sol Pax Crux Dom Domi Resu Lumi Incar Ah Eh Oh Oo",
     dict(FEW, voiceStage=.45, voiceEffort=.58), hall(.13, 1.6, .5), low(75, 1)),
    ("Sisters in Colour", "House", "Unique", "Four women at one microphone, a word for every note colour.",
     "Incar Stella Dona Alle Lauda Salve Victo Amen Ave Omni Bene Glori Ah Eh Oh Oo",
     dict(FEW, voiceStage=.4, voiceGender=FEMALE, voiceEffort=.56, voiceHuman=.62), hall(.14, 1.7, .55, .7), low(110, 1)),
    ("Soul in Colour", "House", "Classic", "A warm group sings a Creed, a word for every note colour.",
     "Credo Omni Caeli Domi Lumi Incar Resu Amen Glori Alle Hosa Bene Ah Eh Oh Oo",
     dict(voiceSection=8, voiceStage=.7, voiceGender=MIXED, voiceEffort=.58), hall(.14, 1.8, .6), low(75, 1)),
    ("Forge in Colour", "House", "Unique", "Iron, stone and sparks in Elvish: a hard word for every note colour.",
     "Raskor Kettor Louhkan Rekkor Iskor Nahkor Särrök Šarr Torrak Uhkor Korr Tsirr Ah Eh Oh Oo",
     dict(voiceSection=8, voiceStage=.65, voiceEffort=.58, voiceHuman=.42), hall(.14, 1.7, .55), low(75, 1)),
    ("Elven Machine in Colour", "House", "Experimental", "A machine that has learnt Elvish, a word for every note colour.",
     "Tsarrik Tyrrek Drohkan Kauhtor Vihkar Nahkor Skarro Korr Verrak Murrok Rökk Järk Ah Eh Oh Oo",
     dict(SPEAKS, voiceSection=6, voiceEffort=.64, choirTone=8500), hall(.12, 1.6, .55), low(80, 1)),

    # ---- Ambient ----
    ("Requiem in Colour", "Ambient", "Classic", "A requiem, half aloud, a word for every note colour.", "A requiem",
     dict(voiceSection=8, voiceStage=.95, voiceEffort=.46), hall(.34, 4.8, 1.0, .65), low(60)),
    ("Convent in Colour", "Ambient", "Unique", "Women in head voice greet the morning star, a word for every note colour.",
     "Ave Stella Salve Regna Lumi Dona Pace Amen Glori Caeli Lauda Bene Ah Eh Oh Oo",
     dict(voiceGender=FEMALE, voiceRegister=HEAD_VOICE, voiceSection=8, voiceStage=.95, voiceEffort=.46, voiceHuman=.62), hall(.34, 4.8, 1.0, .8), low(110)),
    ("Dawn in Colour", "Ambient", "Classic", "An Elvish morning, soft and wide, a word for every note colour.", "The dawn",
     dict(voiceSection=12, voiceStage=1.0, voiceEffort=.47, voiceHuman=.46), hall(.34, 4.8, 1.0, .75), low(65)),
    ("Snow in Colour", "Ambient", "Unique", "A few women, near and quiet: Elvish for the winter, a word for every note colour.",
     "Nievra Näirö Rahk Vierno Sielva Körryn Yllen Čahk Kaivre Öirin Meiru Nesk Ah Eh Oh Oo",
     dict(FEW, voiceGender=FEMALE, voiceEffort=.44, voiceHuman=.25, **STEADY), hall(.32, 4.2, .95, .8), low(110)),
    ("High Vowels in Colour", "Ambient", "Unique", "Women in head voice hold Ah, Eh, Ee, Oh and Oo, the first five note colours.", "Vowels and Amen",
     dict(voiceGender=FEMALE, voiceRegister=HEAD_VOICE, voiceSection=8, voiceStage=.95, voiceEffort=.44, choirVibrato=5.0, ampRelease=.5), hall(.36, 5.4, 1.0, .8), low(110)),

    # ---- Cinematic ----
    ("Mass in Colour", "Cinematic", "Classic", "Basses, tenors, altos and sopranos sing a Mass, a word for every note colour.", "A Mass",
     dict(CROWD, voiceEffort=.54), hall(.29, 4.2, 1.0, .6), low(45)),
    ("Quartet in Colour", "Cinematic", "Unique", "Four soloists sing a Mass: a singer for every note, a word for every note colour.", "A Mass",
     dict(QUARTET, voiceEffort=.5), hall(.28, 4.0, 1.0, .65), low(45)),
    ("Monks in Colour", "Cinematic", "Classic", "Monks at the end of the day, a word for every note colour. Play below middle C.",
     "Kyri Domi Salve Tene Noctu Pace Requi Amen Mise Libe Nox Lux Ah Eh Oh Oo",
     dict(MONKS), hall(.28, 4.0, 1.0, .5), low(40)),
    ("Storm in Colour", "Cinematic", "Classic", "The largest choir calls up a storm in Elvish, a word for every note colour.", "The storm",
     dict(CROWD, voiceEffort=.64, voiceMouth=.6, voiceHuman=.42), hall(.26, 3.8, 1.0), low(45)),
    ("Deep Vowels in Colour", "Cinematic", "Unique", "Men, low and broad, hold Ah, Eh, Ee, Oh and Oo, the first five note colours.",
     "Ah Eh Ee Oh Oo Domi Requi Amen Tene Libe Noctu Lux Nox Cor Mors Pax",
     dict(CROWD, voiceGender=MALE, voiceEffort=.56, choirVibrato=4.0, ampRelease=.4), hall(.28, 4.2, 1.0, .5), low(40)),

    # ---- Pop ----
    ("Backing in Colour", "Pop", "Classic", "Backing singers for your song, a word for every note colour.",
     "Alle Dona Stella Salve Pace Lumi Bene Amen Ave Mise Cor Sol Ah Eh Oh Oo",
     dict(FEW, voiceStage=.65, voiceGender=MIXED, voiceRegister=MIXED_VOICE, voiceEffort=.52, voiceHuman=.3, **STEADY), hall(.16, 2.0, .65), low(80, 1)),
    ("Stadium in Colour", "Pop", "Classic", "A stadium that knows sixteen words, one for every note colour.",
     "Victo Regna Omni Glori Fortu Exul Magni Rex Alle Hosa Sol Vox Ah Eh Oh Oo",
     dict(CROWD, voiceStage=.9, voiceGender=MIXED, voiceEffort=.62, voiceMouth=.6, voiceHuman=.55), hall(.18, 2.4, .85), low(75, 1)),
    ("Elven Quartet in Colour", "Pop", "Unique", "Four travellers sing in Elvish: a word for every note colour, a syllable for every key.",
     "Vierno Kaivre Väirel Meiru Aurrin Söinä Tuivor Öirin Yllen Sielva Näirö Nievra Ah Eh Oh Oo",
     dict(QUARTET | STEADY, voiceStage=.45, voiceEffort=.5, voiceHuman=.3, voiceChantKeys=1), hall(.18, 2.4, .7, .75), low(60)),
    ("Elven Children in Colour", "Pop", "Unique", "Children at play in Elvish, a word for every note colour.",
     "Tsarrik Aurrin Yllen Väirel Kaivre Tuivor Meiru Veihk Söinä Näirö Tsirr Hyrr Ah Eh Oh Oo",
     dict(CHILDREN, voiceSection=4, voiceStage=.75, voiceEffort=.56), hall(.16, 2.0, .65, .7), low(140)),
    ("Solo Vowels in Colour", "Pop", "Unique", "One singer for every note. Ah, Eh, Ee, Oh and Oo are the first five note colours.", "Vowels and Amen",
     dict(QUARTET | STEADY, voiceStage=.4, voiceEffort=.5, voiceHuman=.35, ampRelease=.2), hall(.17, 2.2, .6, .75), low(60)),
]

def build_chants(taken):
    """The chants of 0.8.0: the sixty, then the twenty-four whose words go by colour. taken: the names that are already used."""
    presets = []
    rows = [(2, *row) for row in CHANTS] + [(3, *row[:3], "By colour", *row[3:]) for row in IN_COLOUR]
    for late, name, genre, character, kind, text, words, sung, *parts in rows:
        if name in taken: raise SystemExit(f"the name {name} is taken")
        taken.add(name)
        s = Sound(rng_for("chants", name), genre, CHANT_CATEGORY, .5)
        s.set(**CHANTED)
        for i, word in enumerate(CHANT_SETS.get(words, words).split()): s.p["voiceChant" + (str(i + 1) if i else "")] = CHANT_NUMBERS[word]
        s.set(**sung)
        if late == 3: s.set(**COLOURED)
        s.name, s.character, s.kind, s.recipe, s.fixed_text, s.late = name, character, kind, "chant_" + kind.lower().replace(" ", "_"), text, late
        for part in parts: part(s)
        if not any(s.p.get(f"mod{i}Src") == WHEEL for i in range(1, 9)): s.mod(WHEEL, CUTOFF, .35)
        presets.append(s)
    return presets

# ==============================================================================================
# Thirty held choirs of trained voices (0.8.0), at the very end of the bank, six for each genre
# ==============================================================================================
# The choirs above sing their vowels with the voices of 0.7.0. These hold a vowel with the voices of the chants: seven
# voice types with throats of their own, in the registers that trained singers use. They stand beside the others in the
# category Choirs. A row each, as for the chants, with the vowel that is held (Ah, Eh, Ee, Oh or Oo), or four of them: then
# every chord sings the next one. The voice stands in a room, and nothing else is done to it: no echo, no gate, no phrase.
# The mod wheel makes everybody sing harder and brighter.
# Human stands a little higher here than in the chants, for a section: a held note has no word that would tell a voice
# from an organ pipe, only the way it wanders and how far the singers stand from each other.
# Three or four on a note keep closer to the pitch than a section does (CLOSE): nothing hides how far each of them is from
# it, and voices a fifth of a semitone apart beat as fast as a vibrato swings. Three singers of a recorded choir on one
# note are 14 to 23 cents from their middle (root mean square: their vibratos, their wander and how far they stand apart,
# all together). Three are 26 here and four 34 to 41 (a section 35 to 47); closer than that, three on a held 'Oo' are
# one organ pipe to the listening program. Who sings alone with a vibrato has half to four fifths of what the voice type
# brings along: 121 cents from top to bottom for the soprano, 174 for the tenor, 159 for the contralto (recorded
# soloists: women 170 on soft notes and 227 on loud ones, men 136 and 184). Who sings straight keeps all of Human: it is
# the only thing that tells such a voice from a pipe. (docs/V08_CHANT_NOTES.md, "Thirty held choirs")
HELD = dict(CHANTED, voiceHuman=.6, choirVibrato=6.0, velSens=.4, ampAttack=.06, ampRelease=.6)
MANY = dict(CROWD, voiceHuman=.65)
CLOSE = dict(FEW, voiceHuman=.5)                         # three or four on a note

HELD_CHOIRS = [
    # ---- Trance ----
    ("Cathedral of Voices", "Trance", "Classic", "Large", "Twenty trained singers a note, men and women on every key, on a bright 'Ee'.", "Ee",
     dict(MANY, voiceGender=MIXED, voiceHuman=.7, voiceEffort=.6, voiceMouth=.6), amp(.08, 1.0), hall(.27, 4.8, 1.0, .6), low(70, 1)),
    ("Sopranos of the Sunrise", "Trance", "Classic", "Voice type", "A section of sopranos on a bright 'Ah'. Play above middle C.", "Ah",
     dict(voiceType=SOPRANO, voiceSection=8, voiceStage=.9, voiceEffort=.54), amp(.1, 1.0), hall(.28, 5.0, 1.0, .7), low(180)),
    ("Tenor Banner", "Trance", "Classic", "Voice type", "A section of tenors, proud and open, on 'Ah'.", "Ah",
     dict(voiceType=TENOR, voiceSection=8, voiceStage=.9, voiceEffort=.6, voiceMouth=.58), amp(.06, .8), hall(.25, 4.2, .95, .6), low(90, 1)),
    ("Vowel Tide", "Trance", "Morphing", "Vowels in turn", "A large choir that changes its vowel with every chord: Eh, Oh, Ah, Oo.", "Eh Oh Ah Oo",
     dict(MANY, voiceEffort=.56), amp(.1, 1.0), hall(.27, 4.6, 1.0, .6), low(70, 1)),
    ("Soprano over the Break", "Trance", "Unique", "Solo", "One trained soprano holds an 'Ah' with a calm vibrato.", "Ah",
     dict(SOLOIST, voiceType=SOPRANO, voiceHuman=.5, voiceEffort=.56, voiceStage=.45, choirVibrato=4.0), amp(.05, .7), hall(.3, 5.2, 1.0, .8), low(180)),
    ("Halo of Countertenors", "Trance", "Unique", "Voice type", "A few countertenors on a clear 'Ee', high and far away.", "Ee",
     dict(FEW, voiceType=COUNTERTENOR, voiceStage=.9, voiceHuman=.65, voiceEffort=.46, choirVibrato=4.0), amp(.15, 1.2), hall(.34, 6.0, 1.0, .8), low(160)),

    # ---- House ----
    ("Soul Choir Oh", "House", "Classic", "Large", "Men and women at full voice, close to the microphones, on 'Oh'.", "Oh",
     dict(voiceSection=12, voiceStage=.7, voiceGender=MIXED, voiceEffort=.66, voiceMouth=.62, choirVibrato=8.0), amp(.03, .4), hall(.14, 1.8, .6), low(100, 1)),
    ("Mezzo Trio", "House", "Classic", "Small", "Three mezzo-sopranos at one microphone on a round 'Oo'.", "Oo",
     dict(CLOSE, voiceSingers=3, voiceStage=.4, voiceType=MEZZO, voiceEffort=.46, voiceBreath=.24, choirVibrato=2.0), amp(.03, .35), hall(.13, 1.6, .5, .7), low(140, 1)),
    ("Baritone Bed", "House", "Classic", "Voice type", "A handful of baritones, warm and even, on 'Oh'.", "Oh",
     dict(voiceType=BARITONE, voiceSection=4, voiceStage=.6, voiceEffort=.5), amp(.05, .45), hall(.15, 2.0, .6, .6), low(70, 1)),
    ("Falsetto Stack", "House", "Unique", "Register", "Four tenors in falsetto on 'Ah', soft, with a little air.", "Ah",
     dict(CLOSE, voiceStage=.45, voiceType=TENOR, voiceRegister=FALSETTO, voiceEffort=.46, voiceBreath=.26, choirVibrato=3.0), amp(.03, .4), hall(.15, 2.0, .6, .75), low(110)),
    ("Belted Ah", "House", "Unique", "Register", "Four women who take their chest voice all the way up, on 'Ah'.", "Ah",
     dict(CLOSE, voiceStage=.4, voiceGender=FEMALE, voiceRegister=CHEST_VOICE, voiceEffort=.64, voiceMouth=.62, choirVibrato=5.0), amp(.02, .3), hall(.13, 1.5, .5, .7), low(140, 1)),
    ("Club Vowels", "House", "Morphing", "Vowels in turn", "Four singers, close and dry. Every chord sings the next vowel: Ee, Oh, Ah, Oo.", "Ee Oh Ah Oo",
     dict(CLOSE, voiceStage=.45, voiceGender=MIXED, voiceEffort=.56), amp(.02, .3), hall(.13, 1.6, .5), low(90, 1)),

    # ---- Ambient ----
    ("Mist of Voices", "Ambient", "Classic", "Large", "A whole choir, half aloud and far away, on 'Oh'. It comes slowly.", "Oh",
     dict(voiceSection=12, voiceStage=1.0, voiceHuman=.65, voiceEffort=.38, voiceBreath=.24, choirVibrato=4.0), amp(.6, 1.8), hall(.42, 8.0, 1.0, .8), low(80)),
    ("Crypt Basses", "Ambient", "Classic", "Voice type", "Basses in a stone vault on a dark 'Oh'. Play below middle C.", "Oh",
     dict(voiceType=BASS_VOICE, voiceSection=8, voiceStage=.95, voiceEffort=.44, choirVibrato=3.0), amp(.4, 1.6), hall(.4, 7.5, 1.0, .6), low(40)),
    ("Altos at Dusk", "Ambient", "Classic", "Voice type", "A section of contraltos, soft and warm, on 'Ah'.", "Ah",
     dict(voiceType=CONTRALTO, voiceSection=8, voiceStage=.95, voiceEffort=.42, choirVibrato=4.0), amp(.45, 1.6), hall(.4, 7.0, 1.0, .8), low(110)),
    ("Boys at Vespers", "Ambient", "Unique", "Small", "A few boys with straight, clear voices on 'Oo'.", "Oo",
     dict(CHILDREN, voiceSection=2, voiceStage=.9, voiceEffort=.42, choirVibrato=0.0), amp(.25, 1.4), hall(.42, 8.0, 1.0, .85), low(170)),
    ("Slow Vowel Drift", "Ambient", "Morphing", "Vowels in turn", "A soft choir. Every chord sings the next vowel: Oo, Oh, Ah, Eh.", "Oo Oh Ah Eh",
     dict(voiceSection=8, voiceStage=1.0, voiceHuman=.7, voiceEffort=.4, choirVibrato=4.0), amp(.5, 1.8), hall(.42, 8.0, 1.0, .8), low(80)),
    ("Straight Tone Mezzo", "Ambient", "Unique", "Solo", "One mezzo-soprano without vibrato, far down the nave, on 'Ah'.", "Ah",
     dict(SOLOIST, voiceType=MEZZO, voiceStage=.8, voiceHuman=.7, voiceEffort=.44, choirVibrato=0.0), amp(.2, 1.4), hall(.44, 8.5, 1.0, .85), low(150)),

    # ---- Cinematic ----
    ("Colossus Choir", "Cinematic", "Classic", "Large", "The largest choir at full voice on 'Oh', men and women on every key.", "Oh",
     dict(MANY, voiceGender=MIXED, voiceEffort=.68, voiceMouth=.64, choirVibrato=7.0), amp(.05, .8), hall(.28, 4.6, 1.0, .5), low(50, 1)),
    ("Dark Water Basses", "Cinematic", "Classic", "Voice type", "Sixteen basses on a closed 'Oo', low and wide. Play below middle C.", "Oo",
     dict(MONKS, voiceHuman=.55, voiceEffort=.5), amp(.2, 1.2), hall(.3, 5.0, 1.0, .5), low(35)),
    ("Northern Women", "Cinematic", "Unique", "Register", "Women in chest voice on a hard, bright 'Eh', as herding calls are sung.", "Eh",
     dict(voiceGender=FEMALE, voiceRegister=CHEST_VOICE, voiceSection=8, voiceStage=.9, voiceEffort=.66, voiceMouth=.64, choirVibrato=2.0), amp(.04, .9), hall(.3, 5.0, 1.0, .6), low(150)),
    ("Boy Soprano", "Cinematic", "Classic", "Solo", "One boy, a straight and clear 'Ah', alone in a large hall.", "Ah",
     dict(SOLOIST, voiceGender=FEMALE, voiceSize=.65, voiceStage=.7, voiceHuman=.75, voiceEffort=.46, choirVibrato=0.0), amp(.08, 1.0), hall(.36, 6.5, 1.0, .8), low(200)),
    ("Requiem Vowels", "Cinematic", "Morphing", "Vowels in turn", "A dark choir. Every chord sings the next vowel: Oh, Ah, Eh, Oo.", "Oh Ah Eh Oo",
     dict(MANY, voiceEffort=.6, choirVibrato=5.0), amp(.12, 1.2), hall(.3, 5.0, 1.0, .5), low(50, 1)),
    ("Tenor Lament", "Cinematic", "Unique", "Solo", "One tenor holds an 'Oh' with a warm vibrato.", "Oh",
     dict(SOLOIST, voiceType=TENOR, voiceStage=.5, voiceHuman=.5, voiceEffort=.54, choirVibrato=6.0), amp(.06, .8), hall(.3, 5.0, 1.0, .7), low(90)),

    # ---- Pop ----
    ("Studio Ahs", "Pop", "Classic", "Small", "Four session singers on a soft 'Ah', tight and even.", "Ah",
     dict(CLOSE, voiceStage=.5, voiceGender=MIXED, voiceRegister=MIXED_VOICE, voiceEffort=.48, choirVibrato=3.0), amp(.03, .3), hall(.15, 1.8, .6, .7), low(100, 1)),
    ("Studio Oohs", "Pop", "Classic", "Small", "Four session singers on 'Oo', with a little air in the tone.", "Oo",
     dict(CLOSE, voiceStage=.5, voiceGender=MIXED, voiceRegister=HEAD_VOICE, voiceHuman=.58, voiceEffort=.42, voiceBreath=.28, choirVibrato=3.0), amp(.04, .35), hall(.15, 1.8, .6, .75), low(100, 1)),
    ("Last Chorus Crowd", "Pop", "Classic", "Large", "A young crowd for the last chorus: men and women on a wide 'Ah'.", "Ah",
     dict(voiceSection=12, voiceStage=.85, voiceGender=MIXED, voiceSize=.3, voiceHuman=.65, voiceEffort=.64, voiceMouth=.6, choirVibrato=5.0), amp(.03, .5), hall(.18, 2.4, .75), low(90, 1)),
    ("Alto Lead", "Pop", "Unique", "Solo", "One contralto, close and warm, holds an 'Ah'.", "Ah",
     dict(SOLOIST, voiceType=CONTRALTO, voiceStage=.2, voiceHuman=.5, voiceEffort=.52, choirVibrato=6.5), amp(.03, .4), hall(.16, 2.0, .6, .75), low(120)),
    ("Tenors in the Mix", "Pop", "Classic", "Voice type", "Four tenors in a mixed voice on 'Eh', made to sit behind a lead.", "Eh",
     dict(CLOSE, voiceStage=.55, voiceType=TENOR, voiceRegister=MIXED_VOICE, voiceEffort=.5, choirVibrato=3.0), amp(.03, .35), hall(.15, 1.8, .6), low(110, 1)),
    ("Doo-Wop Vowels", "Pop", "Morphing", "Vowels in turn", "Four singers. Every chord sings the next vowel: Oo, Ah, Oh, Eh.", "Oo Ah Oh Eh",
     dict(CLOSE, voiceStage=.45, voiceGender=MIXED, voiceEffort=.5, choirVibrato=3.0), amp(.02, .3), hall(.14, 1.7, .55), low(90, 1)),
]

def build_held(taken):
    """The held choirs of trained voices. taken: the names that are already used."""
    presets = []
    for name, genre, character, kind, text, vowels, sung, *parts in HELD_CHOIRS:
        if name in taken: raise SystemExit(f"the name {name} is taken")
        taken.add(name)
        s = Sound(rng_for("held", name), genre, "Choirs", .5)
        s.set(**HELD)
        for i, vowel in enumerate(vowels.split()): s.p["voiceChant" + (str(i + 1) if i else "")] = CHANT_NUMBERS[vowel]
        s.set(**sung)
        s.name, s.character, s.kind, s.recipe, s.fixed_text, s.late = name, character, kind, "held_" + kind.lower().replace(" ", "_"), text, 4
        for part in parts: part(s)
        if not any(s.p.get(f"mod{i}Src") == WHEEL for i in range(1, 9)): s.mod(WHEEL, CUTOFF, .35)
        presets.append(s)
    return presets

# ==============================================================================================
# Intelligent Strings (1.0.0), at the end of the bank: the one sound that reads every note. How a note is played is
# settled by its length, its velocity, the notes around it and its colour (Source/DSP/AcousticReading.h), so the
# patch itself is plain: the orchestra by key, a desk of four with four more behind, the full bodies down low, a
# quick envelope (the reading brings a note in as its velocity says), and a hall. The mod wheel is the dynamics of
# its colour: it leans on the bow.
# ==============================================================================================
READING = [
    ("Intelligent Strings", "Cinematic", "Unique", "orchestra",
     "The players read every note: plucked, bounced, bowed or slurred. Its colour can choose the stroke.",
     dict(acIntelligent=1, acSection=4, acStage=.6, acLowStrings=1, acSoftStarts=0.0, acFrillAmount=.5,
          acStrokeSense=.5, acGlide=.5, acVibratoDelay=.4, acIntonation=.5, acBody=1.0,
          # (for a whole arrangement: nothing is plucked or shaken by mistake, and FL Studio's usual velocity is plain)
          acAutoShort=5, acAutoTremolo=0, acPlainAt=.78),       # (5: Staccato, marked)
     amp(.02, .3, 1.0, ampCurveR=-.3), hall(.24, 2.4, .8), more(velSens=.6, spread=.7)),
]

def build_reading(taken):
    """The sounds that read their notes. taken: the names that are already used."""
    presets = []
    for name, genre, character, start, text, moved, *parts in READING:
        if name in taken: raise SystemExit(f"the name {name} is taken")
        taken.add(name)
        s = Sound(rng_for("reading", name), genre, ACOUSTIC_CATEGORY, .5)
        s.set(**HEARD); s.set(**STARTS[start][1]); s.set(**moved)
        s.name, s.character, s.kind, s.start, s.recipe, s.fixed_text, s.late = name, character, "Reading", start, "acoustic_reading", text, 5
        for part in parts: part(s)
        s.mod(WHEEL, BOWPRESS, .3)
        presets.append(s)
    return presets

# ==============================================================================================
# Performance Strings (1.0.0), at the end of the bank: the reading of the notes made into sounds for one job each.
# A producer loads a preset, plays eight bars and keeps it or moves on, so every row has made the choices: who plays,
# two to four strokes and how they are reached, what short and long notes and soft and hard keys do, where it sits in
# a mix. Most need the first colour alone. Where the other colours earn it, colours 2 to 4 have the one or two other
# strokes of the job, and every colour after them plays as the first (a part of its own).
#
# All of them play FL Studio's usual velocity (78 %) plainly: acPlainAt. Each has a phrase it is made to play, in
# Tests/PerformancePhrases.h (tools/bench/phrases.cpp renders them, render test 35 holds them).
# ==============================================================================================
PERFORMANCE_CATEGORY = "Performance Strings"
L_AUTO, L_BOWED, L_STACCATO, L_SPICCATO, L_PIZZICATO, L_TREMOLO, L_MARCATO, L_HARMONICS, L_SNAP, L_LEGNO = range(10)     # StrokeLane
S_BOTH, S_PLUCK, S_BOUNCE, S_STACCATO, S_BOW, S_MARKED = range(6)                                                                  # ShortPlays
FL_PLAIN = .78

def reads(first=L_AUTO, others=(), short=S_BOTH, upto=1.0, tremolo=0, plain=FL_PLAIN, **kw):
    """The reading of a sound: the stroke of the first colour, of the colours after it, and what Auto does there.
    upto: how many times 400 ms a note may last and still be short (0.5 to 3)."""
    d = dict(acIntelligent=1, acAutoShort=short, acAutoLengths=upto - .5 if upto <= 1 else .5 + (upto - 1) / 4, acAutoTremolo=tremolo, acPlainAt=plain,
             acStrokeSense=.5, acGlide=.5, acVibratoDelay=.4, acIntonation=.5, acFrillAmount=.5, acLowStrings=1, acSoftStarts=0.0)
    lanes = [first] + list(others)
    for i in range(16): d[f"acLane{i + 1}"] = lanes[i] if i < len(lanes) else first
    d.update(kw)
    return d

def bowed(attack, release, **kw): return amp(attack, release, 1.0, ampCurveR=-.3, **kw)

PERFORMANCE = [
    # ---- Pop and ballad
    ("Pop Vocal Pad Strings", "Pop", "Classic", "orchestra", "The pad under the vocal. Every note is bowed, overlapping notes slur, soft keys swell in.",
     reads(short=S_BOW, acPlayers=4, acSection=8, acStage=.7, acBow=.45, acPosition=.42, acVibrato=.4, acSoftStarts=.6, acIntonation=.35, acFrillAmount=.2, acGlide=.4),
     bowed(.18, .9), more(cutoff=5200, spread=.85), hall(.3, 2.8, .85), low(180, 2.5)),
    ("Pop Chorus Lift", "Pop", "Classic", "violins", "A full section for the chorus. Long notes sing, short ones are clean staccato. Colour 2 is a tremolo.",
     reads(others=(L_TREMOLO,), short=S_STACCATO, acPlayers=6, acSection=12, acStage=.8, acBow=.62, acVibrato=.6, acFrillAmount=.4),
     bowed(.03, .6), more(spread=.9), hall(.3, 3.0, .85), low(150, 2)),
    ("Pop Verse Quartet", "Pop", "Classic", "solo violin", "A quartet for the verse, one player to a note. Close and dry.",
     reads(short=S_STACCATO, upto=.5, acInstrument=ORCHESTRA, acPlayers=1, acSolo=.6, acStage=.35, acHuman=.7, acVibrato=.32, acIntonation=.6),
     bowed(.03, .4), hall(.18, 1.6, .6), low(110, 1.5)),
    ("Pop Octave Hook", "Pop", "Classic", "violins", "Violins for the hook, bright enough to cut. Play it in octaves.",
     reads(short=S_STACCATO, upto=.85, acInstrument=VIOLINS, acPlayers=4, acSection=6, acStage=.6, acBow=.62, acPosition=.54, acVibrato=.45, acHuman=.65, acMovement=.7, acRosin=.6, acTexture=.6),
     bowed(.02, .35), more(spread=.8), hall(.22, 2.2, .75), low(220, 2.5)),
    ("Ballad Swell Strings", "Pop", "Classic", "orchestra", "Slow, wide swells for a ballad. Soft keys take their time, hard keys lean in.",
     reads(short=S_BOW, acPlayers=5, acSection=10, acStage=.85, acSoftStarts=.9, acVibrato=.6, acVibratoDelay=.5, acIntonation=.6),
     bowed(.3, 1.2), more(spread=.9), hall(.36, 3.6, .9), low(120, 1.5)),
    ("Pop Pizzicato Bounce", "Pop", "Classic", "violins", "Plucked strings that bounce along. Colour 2 bows a long note over them.",
     reads(L_PIZZICATO, (L_BOWED,), acInstrument=ORCHESTRA, acPlayers=4, acSection=4, acStage=.5, acLength=.5, acKnock=.5, acBody=1.0, acHuman=.6),
     struck(.4), hall(.2, 1.8, .7), low(130, 2)),

    # ---- Hip-hop, trap and R&B
    ("Trap Dark Staccato", "Hip-hop", "Classic", "cellos", "Dark low stabs for trap. Every note is short, hard keys hammer. Colour 2 holds a note, colour 3 shakes.",
     reads(L_STACCATO, (L_BOWED, L_TREMOLO), acPlayers=5, acSection=6, acStage=.55, acBow=.65, acPosition=.4, acLength=.45, acKnock=.3, acMute=.2, acSize=.3),
     struck(.3), more(cutoff=3800, saturation=1.5), hall(.16, 1.8, .7), low(60)),
    ("Trap Pizzicato Melody", "Hip-hop", "Classic", "violins", "A plucked melody that stays plucked, whatever its length. Hard keys snap.",
     reads(L_PIZZICATO, (L_SNAP,), acInstrument=VIOLINS, acPlayers=3, acSection=2, acStage=.4, acLength=.55, acKnock=.45),
     struck(.5), echo(DL8D, .3, .14), hall(.2, 2.0, .7), low(200, 2)),
    ("R&B Spiccato Riff", "Hip-hop", "Classic", "violins", "Light bounced bows for a riff of sixteenths. Colour 2 bows an answer.",
     reads(L_SPICCATO, (L_BOWED,), acInstrument=ORCHESTRA, acPlayers=4, acSection=4, acStage=.5, acBow=.68, acLength=.4, acKnock=.5),
     struck(.3), hall(.2, 1.6, .65), low(170, 2)),
    ("Soul Section Slides", "Hip-hop", "Classic", "violins", "A seventies soul section. Overlapping notes slide into each other, long ones slide in from below.",
     reads(short=S_STACCATO, acInstrument=ORCHESTRA, acPlayers=4, acSection=6, acStage=.6, acStrings=GUT, acGlide=.85, acFrillAmount=.75, acIntonation=.7, acVibrato=.6,
           acAlive=1, acTexture=0, acRosin=.2),       # (on the bowed string)
     bowed(.04, .5), more(saturation=2.0), hall(.24, 2.2, .75), low(140, 2, top=9000)),
    ("Trap Tremolo Tension", "Hip-hop", "Classic", "violins", "Shaking bows for tension. Soft keys shiver, hard keys bite. Colour 2 holds, colour 3 stabs.",
     reads(L_TREMOLO, (L_BOWED, L_STACCATO), acInstrument=ORCHESTRA, acPlayers=4, acSection=8, acStage=.7, acPosition=.62, acBow=.5),
     bowed(.08, .6), hall(.3, 3.2, .85), low(150, 2)),
    ("Boom Bap Chamber Stabs", "Hip-hop", "Classic", "violins", "Dusty chamber chords, as cut from a record. Notes up to a beat are stabs, longer ones are bowed.",
     reads(short=S_BOW, upto=2.0, acInstrument=ORCHESTRA, acPlayers=3, acSection=3, acStage=.45, acStrings=GUT, acIntonation=.65, acBody=1.0, acBow=.45),
     bowed(.02, .3), more(saturation=1.5), hall(.16, 1.4, .6), low(120, 2, top=11000)),

    # ---- House, disco and trance
    ("Disco Stabs", "House", "Classic", "violins", "Disco stabs: every note short and bright. Colour 2 holds a chord and lets it fall.",
     reads(L_STACCATO, (L_BOWED,), acInstrument=VIOLINS, acPlayers=6, acSection=10, acStage=.7, acBow=.8, acPosition=.62, acStrings=STEEL, acLength=.8, acFrill=FALL, acFrillAmount=.35,
           acAlive=1, acTexture=0, acRosin=.2),       # (its long notes are on the bowed string)
     struck(.3), more(spread=.95), hall(.24, 2.0, .75), low(220, 2.5)),
    ("House Off-Beat Staccato", "House", "Classic", "violins", "Tight chords for the off-beat. Colour 2 bounces lighter, for a run.",
     reads(L_STACCATO, (L_SPICCATO,), acInstrument=ORCHESTRA, acPlayers=5, acSection=6, acStage=.6, acBow=.7, acLength=.35, acKnock=.5),
     struck(.25), hall(.18, 1.6, .7), low(180, 2.5)),
    ("Breakdown Pad Strings", "House", "Morphing", "orchestra", "A long, filtered pad for the breakdown. The mod wheel opens it.",
     reads(short=S_BOW, acPlayers=6, acSection=16, acStage=.9, acSoftStarts=.7, acVibrato=.45),
     bowed(.4, 1.6), more(cutoff=2800, spread=.95), mod(WHEEL, CUTOFF, .6), hall(.4, 4.5, .95), echo(DL4D, .35, .14), low(160, 2)),
    ("Trance Run and Tremolo", "Trance", "Classic", "violins", "Runs into the drop: fast notes bounce, a repeated note shakes. Colour 2 is a tremolo to hold.",
     reads(others=(L_TREMOLO,), short=S_BOUNCE, tremolo=1, acInstrument=VIOLINS, acPlayers=6, acSection=10, acStage=.7, acBow=.7, acPosition=.6),
     bowed(.02, .4), hall(.28, 3.4, .85), echo(DL8D, .3, .12), low(200, 2)),
    ("Trance Pluck Arp", "Trance", "Classic", "violins", "A pluck for arpeggios, with an echo in time. Colour 2 is a bounced bow.",
     reads(L_PIZZICATO, (L_SPICCATO,), acInstrument=VIOLINS, acPlayers=4, acSection=4, acStage=.5, acStrings=STEEL, acLength=.4, acKnock=.4),
     struck(.3), echo(DL8D, .42, .2), hall(.24, 3.0, .8), low(180, 2)),
    ("Disco Lush Section", "House", "Classic", "violins", "High, sweeping lines over the groove. Overlap the notes and they glide.",
     reads(short=S_STACCATO, acInstrument=VIOLINS, acPlayers=6, acSection=12, acStage=.8, acVibrato=.6, acGlide=.7, acFrillAmount=.6),
     bowed(.04, .6), more(spread=.95), hall(.3, 2.8, .85), low(200, 2.5)),

    # ---- Film, game and trailer
    ("Film Ostinato Low", "Cinematic", "Classic", "cellos", "A driving low ostinato: bounced bows, hard keys dig in. Colour 2 is staccato, colour 3 marcato.",
     reads(L_SPICCATO, (L_STACCATO, L_MARCATO), acInstrument=ORCHESTRA, acPlayers=6, acSection=8, acStage=.8, acBow=.75, acLength=.4, acKnock=.65),
     struck(.3), hall(.28, 2.6, .9), low(45)),
    ("Film Ostinato High", "Cinematic", "Classic", "violins", "The ostinato for violins and violas. Colour 2 is staccato, colour 3 a tremolo.",
     reads(L_SPICCATO, (L_STACCATO, L_TREMOLO), acInstrument=ORCHESTRA, acPlayers=6, acSection=8, acStage=.8, acBow=.68, acLength=.38, acKnock=.5),
     struck(.25), hall(.26, 2.6, .9), low(160, 1.5)),
    ("Film Legato Violins", "Cinematic", "Classic", "violins", "A theme for the violins. Overlap the notes for legato: the finger slides.",
     reads(short=S_BOW, acInstrument=VIOLINS, acPlayers=6, acSection=12, acStage=.9, acVibrato=.65, acVibratoDelay=.35, acGlide=.65, acIntonation=.7, acFrillAmount=.6, acSoftStarts=.5),
     bowed(.06, .8), more(spread=.9), hall(.34, 3.4, .9), low(170, 1.5)),
    ("Film Legato Cellos", "Cinematic", "Classic", "cellos", "The theme for the cellos, warm and close to the voice.",
     reads(short=S_BOW, acPlayers=5, acSection=8, acStage=.85, acVibrato=.6, acVibratoDelay=.35, acGlide=.65, acIntonation=.7, acFrillAmount=.6, acSoftStarts=.5),
     bowed(.07, .8), hall(.32, 3.4, .9), low(60)),
    ("Film Sul Tasto Bed", "Cinematic", "Classic", "orchestra", "A soft bed, bowed over the fingerboard. Barely there under dialogue.",
     reads(short=S_BOW, plain=.86, acPlayers=6, acSection=12, acStage=.95, acPosition=.18, acBow=.35, acVibrato=.2, acSoftStarts=.8, acMute=.3),
     bowed(.5, 1.6), more(spread=.95), hall(.4, 4.2, .95), low(90, 1)),
    ("Film Suspense Tremolo", "Cinematic", "Classic", "violins", "Tremolo near the bridge, for suspense. Colour 2 is harmonics for the top, colour 3 holds a bass.",
     reads(L_TREMOLO, (L_HARMONICS, L_BOWED), acInstrument=ORCHESTRA, acPlayers=5, acSection=10, acStage=.9, acPosition=.7, acBow=.45),
     bowed(.15, .8), hall(.36, 3.8, .95), low(40)),
    ("Trailer Marcato Hits", "Cinematic", "Classic", "violins", "Hard hits for a trailer: every chord lands and holds. Colour 2 is staccato, colour 3 a tremolo.",
     reads(L_MARCATO, (L_STACCATO, L_TREMOLO), acInstrument=ORCHESTRA, acPlayers=6, acSection=16, acStage=.9, acBow=.9, acKnock=.8, acStrings=STEEL, acLength=.45),
     struck(.9, .9, .5), more(saturation=1.5), hall(.34, 3.6, .95), low(40)),
    ("Action Col Legno", "Cinematic", "Unique", "violins", "The wood of the bow for action cues. Colour 2 snaps a pluck, colour 3 bounces.",
     reads(L_LEGNO, (L_SNAP, L_SPICCATO), acInstrument=ORCHESTRA, acPlayers=6, acSection=6, acStage=.75, acKnock=.7, acLength=.45),
     struck(.3), hall(.26, 2.4, .85), low(50)),

    # ---- Indie, folk and singer-songwriter
    ("Indie Close Violin", "Indie", "Classic", "solo violin", "One violin, close to the microphone. It sings: only a tap is short, and it slurs and slides by itself.",
     reads(short=S_STACCATO, upto=.5, acInstrument=VIOLINS, acSolo=1.0, acStage=.2, acHuman=.7, acVibrato=.38, acIntonation=.8, acFrillAmount=.7, acGlide=.6, acRosin=.65, acTexture=.65),
     bowed(.03, .35), hall(.2, 1.8, .6), low(180, 1)),
    ("Indie Solo Cello", "Indie", "Classic", "cellos", "One cello, close and woody. Made for a line under a voice.",
     reads(short=S_STACCATO, upto=.5, acPlayers=1, acSolo=1.0, acStage=.2, acHuman=.42, acVibrato=.38, acIntonation=.8, acFrillAmount=.7, acGlide=.6, acRosin=.42, acTexture=.5,
           acBody=1.0, acStrings=STEEL),
     bowed(.04, .4), hall(.21, 2.0, .65), low(55)),
    ("Folk Uneven Quartet", "Indie", "Classic", "solo violin", "Four players who do not quite agree, on gut strings. Short soft notes are plucked.",
     reads(acInstrument=ORCHESTRA, acPlayers=1, acStage=.4, acHuman=.9, acIntonation=.9, acVibrato=.35, acStrings=GUT, acSolo=.4),
     bowed(.03, .35), hall(.14, 1.4, .55), low(90, 1)),
    ("Folk Fiddle Slides", "Indie", "Classic", "bright solo violin", "A fiddle: hardly any vibrato, every note on the string, a repeated note shakes.",
     reads(short=S_BOW, tremolo=1, acInstrument=VIOLINS, acSolo=.5, acStage=.25, acStrings=STEEL, acVibrato=.25, acGlide=.9, acFrillAmount=1.0, acIntonation=.85, acHuman=.7,
           acBody=1.0, acRosin=.2, acViolin=FULL_BODY),
     bowed(.015, .25), hall(.12, 1.2, .5), low(190, 1)),
    ("Indie Warm Pizzicato", "Indie", "Classic", "violins", "A warm pluck on gut strings, left to ring. Colour 2 bows.",
     reads(L_PIZZICATO, (L_BOWED,), acInstrument=ORCHESTRA, acPlayers=2, acStage=.3, acStrings=GUT, acLength=.65, acKnock=.6, acMute=.2, acBody=1.0, acRosin=.25),
     struck(.6), hall(.14, 1.4, .55), low(90, 1)),

    # ---- Ambient and modern classical
    ("Ambient Harmonics", "Ambient", "Unique", "violins", "Glassy harmonics that hang in the air. Colour 2 bows a low note under them.",
     reads(L_HARMONICS, (L_BOWED,), plain=.86, acInstrument=ORCHESTRA, acPlayers=4, acSection=8, acStage=.95),
     bowed(.6, 2.4), more(spread=.95), hall(.5, 6.0, 1.0, .5, .3), echo(DL4D, .5, .25), low(120, 1)),
    ("Ambient Slow Swell", "Ambient", "Morphing", "orchestra", "A very slow swell: hold a chord and wait for it.",
     reads(short=S_BOW, plain=.86, acPlayers=6, acSection=16, acStage=.95, acSoftStarts=1.0, acPosition=.3, acVibrato=.35),
     bowed(1.2, 3.0), more(spread=.95), hall(.5, 6.5, 1.0), low(70, 1)),
    ("Felt Quiet Quartet", "Ambient", "Classic", "solo violin", "A muted quartet, as quiet as felt. Nothing is ever short.",
     # (four soloists on the bowed string: on the drawn wave the overtones of a held note stood still against each other,
     # a drone. The vibrato is as wide and as slow as a recorded quartet's in a slow movement, and a note swells half as far)
     reads(short=S_BOW, plain=.9, acInstrument=ORCHESTRA, acPlayers=1, acStage=.5, acMute=.45, acPosition=.34, acBow=.42, acVibrato=.5, acVibratoDelay=.15,
           acRosin=.3, acIntonation=.6, acSoftStarts=.25, acAlive=1, acTexture=0),
     bowed(.2, .9), more(cutoff=7000, vibratoRate=3.8), hall(.3, 3.0, .8), low(80, 1)),
    ("Ambient Tremolo Shimmer", "Ambient", "Unique", "violins", "A high shimmer of quiet tremolo. Colour 2 is glass above it.",
     reads(L_TREMOLO, (L_HARMONICS,), plain=.9, acInstrument=VIOLINS, acPlayers=6, acSection=12, acStage=.95, acPosition=.7, acBow=.35),
     bowed(.8, 2.5), more(spread=.95), hall(.5, 6.0, 1.0, .5, .3), echo(DL4D, .45, .2), low(200, 1)),
    ("Modern Classical Sul Tasto", "Ambient", "Classic", "violins", "A small section without vibrato, over the fingerboard. Still and exact.",
     reads(short=S_BOW, plain=.84, acInstrument=ORCHESTRA, acPlayers=2, acSection=2, acStage=.6, acPosition=.15, acBow=.4, acVibrato=.08, acSoftStarts=.6, acFrillAmount=0.0, acGlide=.3),
     bowed(.25, 1.0), hall(.3, 2.8, .8), low(80, 1)),

    # ---- Ensembles by size: short notes short, long notes sung, nothing else
    ("All-Round Solo Violin", "Cinematic", "Classic", "solo violin", "One violin for anything: short notes short, long notes sung.",
     reads(short=S_STACCATO, upto=.5, acInstrument=VIOLINS, acSolo=.8, acStage=.35, acVibrato=.4, acBow=.58, acPosition=.54, acRosin=.65, acTexture=.65, acHuman=.7, acMovement=.75),
     bowed(.03, .35), hall(.25, 2.2, .7), low(180, 1)),
    ("All-Round Quartet", "Cinematic", "Classic", "solo violin", "A string quartet for anything: short notes short, long notes sung.",
     reads(short=S_STACCATO, upto=.5, acInstrument=ORCHESTRA, acPlayers=1, acSolo=.5, acStage=.45, acHuman=.68, acMovement=.65),
     bowed(.03, .4), hall(.2, 1.8, .65), low(70, 1)),
    ("All-Round Chamber Strings", "Cinematic", "Classic", "violins", "A chamber section for anything: short notes short, long notes sung.",
     # (five soloists and no desks behind them, on the bowed string, close by and in tune with each other)
     reads(short=S_MARKED, upto=.75, acInstrument=ORCHESTRA, acPlayers=1, acSection=0, acStage=.3, acHuman=.3, acMovement=.6,
           acIntonation=0, acVibrato=.6, acVibratoDelay=.15, acAlive=1, acTexture=0, acRosin=.2),
     bowed(.03, .45), hall(.24, 2.2, .75), more(fxRvDamp=.1, fxRvMix=.38), low(60, 1)),
    ("All-Round Full Section", "Cinematic", "Classic", "violins", "A full section for anything: short notes short, long notes sung.",
     reads(short=S_STACCATO, acInstrument=ORCHESTRA, acPlayers=6, acSection=14, acStage=.85),
     bowed(.04, .6), more(spread=.9), hall(.3, 2.8, .85), low(50, 1)),
]

def build_performance(taken):
    """The Performance Strings. taken: the names that are already used."""
    presets = []
    for name, genre, character, start, text, moved, *parts in PERFORMANCE:
        if name in taken: raise SystemExit(f"the name {name} is taken")
        taken.add(name)
        s = Sound(rng_for("performance", name), "Pop", PERFORMANCE_CATEGORY, .5)     # (nothing here is bent by the genre, and two genres are new)
        s.genre = genre
        s.set(**HEARD); s.set(**STARTS[start][1]); s.set(atCutoff=1.0, timbreCutoff=.5, atVibrato=10, velSens=.6, spread=.7); s.set(**moved)
        if s.p["acPlayers"] > 4: s.set(acQuality=2)
        s.name, s.character, s.kind, s.start, s.recipe, s.fixed_text, s.late = name, character, "Performance", start, "acoustic_performance", text, 6
        for part in parts: part(s)
        if not getattr(s, "make_up", False): made_up(s)       # (ready for a mix: the hardest is held back, and the levelling has room)
        if not any(s.p.get(f"mod{i}Src") == WHEEL for i in range(1, 9)): s.mod(WHEEL, BOWPRESS, .3)
        presets.append(s)
    return presets

# ==============================================================================================
# Cinematic Hits: 24 hits of the strings and 40 voices that belt, scream, growl, shriek and gasp (Hits.h, Cries.h)
# ==============================================================================================
HITS_CATEGORY = "Cinematic Hits"
ONE_NOTE, OCTAVES, FIFTH, MINOR, MAJOR, CLUSTER = range(6)                                     # hitChord
BELT, SCREAM, GROWL, SHRIEK, GASP = range(1, 6)                                                # voiceCry
AH, EH, OH, AY, OO, HAH, HEH, HOH, HEY, YAH, YEAH, YOH = range(12)                             # voiceCrySays

def hit(chord=ONE_NOTE, tail=.35, shot=1):
    return more(hitChord=chord, hitTail=tail, hitOneShot=shot)

def swells(seconds, amount, curve=-.4):
    """After the strike the note grows for so long."""
    def f(s):
        s.set(modEnvA=seconds, modEnvD=2.0, modEnvS=1.0, modEnvR=1.0, modCurveA=curve)
        s.mod(MODENV, VOLUME, amount)
    return f

FULL = dict(acInstrument=ORCHESTRA, acPlayers=6, acSection=16, acStage=.85, acBow=.85, acKnock=.8, acStrings=STEEL, acLowStrings=1, acHuman=.45, acQuality=2, spread=.9)
def sing_along(vowel, kind=0, **kw):
    """A choir on the same key (kind 0), or people who cry out on it."""
    return more(choirEngine=1, choirOn=1, xyY=.5, xyX=.3, voiceModel=1, voiceQuality=1, voiceSingers=4, voiceSection=12, voiceStage=.9, voiceEffort=.85, voiceBreath=.2, voiceHuman=.5,
                voiceMouth=.7, voiceGender=0, vowelA=vowel, vowelB=vowel, vowelMorph=0.0, vowelLfoDepth=0.0, choirAir=0.0, choirTone=12000, choirVibrato=6.0, granMix=0.0, voiceCry=kind, **kw)

STRING_HITS = [
    # ---- Short
    ("Section Strike", "violins", "The whole section strikes one short note in octaves.",
     dict(FULL, acArticulation=STACCATO, acLength=.55), struck(.3), hit(OCTAVES, .42), low(40)),
    ("Fifth Hammer", "violins", "An open fifth from basses to violins, hammered and gone.",
     dict(FULL, acArticulation=MARCATO, acLength=.35, acBow=.95), struck(.25, 0.0, .32), hit(FIFTH, .49), low(38)),
    ("Minor Hammer", "violins", "One key, a minor chord of the full strings, hard and short.",
     dict(FULL, acArticulation=STACCATO, acLength=.7, acBow=.95), struck(.3), hit(MINOR, .53), low(38)),
    ("Major Flash", "violins", "A bright major chord, over in a moment.",
     dict(FULL, acArticulation=STACCATO, acLength=.45, acPosition=.6), struck(.25), hit(MAJOR, .45), low(45)),
    ("Low Strings Punch", "cellos", "Cellos and basses dig in together. Play it low.",
     dict(FULL, acInstrument=CELLOS, acArticulation=STACCATO, acLength=.6, acBow=1.0, acKnock=1.0, acBody=.5), struck(.3), hit(OCTAVES, .35), low(32)),
    ("High Strings Stab", "violins", "Violins alone, thin and sharp. Play it high.",
     dict(FULL, acInstrument=VIOLINS, acArticulation=STACCATO, acLength=.35, acPosition=.72, acBow=.8), struck(.2), hit(ONE_NOTE, .49), low(180)),
    # ---- Hits that go on
    ("Strike into Tremolo", "violins", "A hard strike that shivers on for as long as the key is down.",
     dict(FULL, acArticulation=TREMOLO, acFrill=FORTEPIANO, acFrillAmount=.7), bowed(.005, .6), hit(FIFTH, .56, 0), low(40)),
    ("Strike and Swell", "violins", "Struck, dropped at once, then back up. The top comes 1.6 seconds after the key.",
     dict(FULL, acArticulation=TREMOLO, acFrill=FORTEPIANO, acFrillAmount=.9), bowed(.005, .35), swells(1.6, .85), hit(MINOR, .59, 0), low(40)),
    ("Hammer and Hold", "violins", "A hammered chord that stays, wide and steady.",
     dict(FULL, acArticulation=MARCATO, acLength=.8), struck(.8, .8, .6), hit(FIFTH, .56, 0), low(38)),
    ("Dread That Grows", "violins", "Close by the bridge, from nothing to all of it in two seconds.",
     dict(FULL, acArticulation=TREMOLO, acPosition=.78, acBow=.7), amp(2.0, .25, 1.0, .3, ampCurveA=-.45), hit(CLUSTER, .63, 0), low(45)),
    ("Strike and Fall", "violins", "A hard chord that slides down as the key comes up.",
     dict(FULL, acArticulation=SUSTAIN, acFrill=FALL, acFrillAmount=.9, acBow=.95), bowed(.012, .7), hit(OCTAVES, .56, 0), low(40)),
    ("Long Iron Chord", "violins", "A minor chord with a hard edge that dies away by itself over three seconds.",
     dict(FULL, acArticulation=MARCATO, acLength=.9, acBow=.9), struck(1.2, 0.0, 3.0), hit(MINOR, .7), low(38)),
    # ---- Wood and fingers
    ("Snapped Strings", "violins", "Strings pulled so hard that they slap the wood, in octaves.",
     dict(FULL, acArticulation=SNAP, acLength=.45, acKnock=1.0, acSection=10), struck(.4), hit(OCTAVES, .45), low(40)),
    ("Snapped Fifth", "violins", "The same slap on an open fifth, tight and dry.",
     dict(FULL, acArticulation=SNAP, acLength=.3, acKnock=.9, acSection=6, acStage=.5), struck(.25), hit(FIFTH, .21), low(45)),
    ("Col Legno Clatter", "violins", "The wood of forty bows on a cluster of strings.",
     dict(FULL, acArticulation=COL_LEGNO, acLength=.5, acKnock=.9, acHuman=.7), struck(.3), hit(CLUSTER, .56), low(60)),
    ("Pizzicato Thump", "cellos", "Low plucked octaves, round and heavy.",
     dict(FULL, acInstrument=ORCHESTRA, acArticulation=PIZZICATO, acLength=.6, acKnock=.7, acBody=.6, acStrings=GUT), struck(.6), hit(OCTAVES, .42), low(32)),
    # ---- Clusters
    ("Shriek Cluster", "violins", "Neighboring notes scream at the bridge. Play it high.",
     dict(FULL, acInstrument=VIOLINS, acArticulation=STACCATO, acPosition=.9, acLength=.8, acBow=.9), struck(.3), hit(CLUSTER, .59), low(150)),
    ("Low Cluster Blow", "cellos", "A dark knot of low strings, one heavy blow.",
     dict(FULL, acArticulation=MARCATO, acLength=.5, acSize=.3, acBow=1.0, acKnock=1.0), struck(.5, 0.0, .7), hit(CLUSTER, .63), low(30)),
    ("Shivering Cluster", "violins", "A cluster that shakes at the bridge for as long as you hold it.",
     dict(FULL, acArticulation=TREMOLO, acPosition=.85, acBow=.75, acFrill=FORTEPIANO, acFrillAmount=.4), bowed(.005, .5), hit(CLUSTER, .59, 0), low(70)),
    ("Sliding Cluster", "violins", "A cluster that every player slides into from below.",
     dict(FULL, acArticulation=SUSTAIN, acFrill=SLIDE_UP, acFrillAmount=1.0, acPosition=.65, acHuman=.8), bowed(.03, .4), hit(CLUSTER, .63, 0), low(60)),
    # ---- With a choir
    ("Hammer with Choir", "violins", "Strings and a choir of men and women on the same hard fifth.",
     dict(FULL, acArticulation=MARCATO, acLength=.7, acSection=12), struck(.6, .5, .8), sing_along(A_, voiceConsonant=C_D, voiceConStrength=1.0), hit(FIFTH, .63, 0), low(40)),
    ("Tremolo under Choir", "violins", "A choir sings Oh over shaking strings. It grows for a second and a half.",
     dict(FULL, acArticulation=TREMOLO, acSection=12), amp(1.5, .5, 1.0, .3, ampCurveA=-.35), sing_along(O_), hit(MINOR, .67, 0), low(45)),
    ("Last Chord", "violins", "Everybody, once: a minor chord with a choir that rings out for four seconds.",
     dict(FULL, acArticulation=MARCATO, acLength=1.0, acSection=12), struck(1.6, 0.0, 4.0), sing_along(A_, voiceConsonant=C_D, voiceConStrength=1.0), hit(MINOR, .75), low(38)),
    ("Strike and Shout", "violins", "Sixteen people shout on the strike of the strings.",
     dict(FULL, acArticulation=STACCATO, acLength=.7, acSection=12), struck(.4, decay=.5), sing_along(A_, BELT, voiceCrySays=HAH, voiceCryPeople=16, voiceCryWomen=.4, voiceCrySinger=9, voiceCryScoop=.3, voiceCryFall=.2, voiceCryFierce=.7), more(voiceEffort=1.0, xyY=.66), hit(OCTAVES, .56), low(40)),
]

CRYING = dict(choirEngine=1, choirOn=1, xyY=1.0, xyX=.3, choirAir=0.0, choirTone=12000, granMix=0.0, subLevel=0.0, drift=0.0, voiceModel=1, voiceEffort=.95, voiceBreath=.2, voiceSize=0.0,
              spread=.7, saturation=0.0, cutoff=12000, filterEnvAmt=0.0, keyTrack=0.0, atCutoff=1.0, atVibrato=25, timbreCutoff=1.0, choirVibrato=0.0, voiceVibSpeed=1.1, voiceVibBuild=.2,
              voiceCryPeople=1, voiceCrySinger=1, voiceCryWomen=0.0, voiceCryGrit=0.0, voiceCryScoop=.4, voiceCryFall=.2, voiceCryFierce=0.0, voiceCrySteady=0.0, voiceCryDiction=0.0)
def cries(kind, says=AH, who=1, people=1, women=0.0, grit=None, force=.95, scoop=.4, fall=.2, shake=0.0, air=.2, size=0.0, fierce=0.0, steady=0.0, diction=0.0, **kw):
    """Somebody (who: 1 to 64), some takes of them, or a crowd, on the note of the key. Real shouts rise into the note, stay, and fall away from it: scoop and fall are what makes a person of a tone."""
    grit = {BELT: 0.0, GASP: 0.0}.get(kind, .7) if grit is None else grit
    return more(voiceCry=kind, voiceCrySays=says, voiceCrySinger=who, voiceCryPeople=people, voiceCryWomen=women, voiceCryGrit=grit, voiceEffort=force, voiceCryScoop=scoop, voiceCryFall=fall,
                choirVibrato=shake, voiceBreath=air, voiceSize=size, voiceCryFierce=fierce, voiceCrySteady=steady, voiceCryDiction=diction, **kw)
def holds(release=.25):
    return amp(.005, release, 1.0, .3, velSens=.45)
def shot(seconds, release=.3):
    """One shot: over after so many seconds, whatever the key does."""
    return lambda s: (amp(.005, release, .9, seconds, velSens=.45)(s), s.set(hitOneShot=1))
def chord(kind): return more(hitChord=kind)
def tail(amount): return more(hitTail=amount)

# (voiceSize: under nothing a larger head, above it a smaller one. Three or four people of one kind are the takes of one voice, sung again and again on top of each other as on records.
#  A short bright note that rises and falls is a sheep's, whoever sings it: the screams, the shrieks and the high belts hardly fall.)

VOICE_HITS = [
    # ---- Film: calls, laments and crowds that fill a hall
    ("Hero's Call", "A man calls across the valley, and the hall answers.", cries(BELT, AH, 15, 3, force=1.0, shake=6), holds(.35), tail(.6), low(70)),
    ("Lone Woman Cries", "One cry, as hard as a strike, in a hall that keeps it. Short notes are its best.", cries(BELT, OH, 12, 2, women=1, force=1.0, shake=3, scoop=.18, fall=.3, size=-.2), holds(.25), echo(5, .3, .22), tail(.75), low(120)),
    ("Lament on the Hill", "A woman who starts under the note and falls away from it.", cries(BELT, OH, 23, 3, women=1, force=.85, shake=3, scoop=.6, fall=.45, air=.35), holds(.5), tail(.75), low(110)),
    ("Battle Line", "Twelve men shout one Yah, side by side, as angry as they get.", cries(BELT, YAH, 3, 12, force=1.0, scoop=.35, fall=.2, spread=.95, grit=0.0, fierce=1.0, steady=.55, diction=1.0), holds(.3), tail(.5), low(60)),
    ("Trailer Crowd Hit", "Forty-eight men and women shout one Hah in octaves.", cries(BELT, HAH, 19, 12, women=.4, force=1.0, fall=.15, spread=1.0, grit=.12), shot(.55), chord(OCTAVES), tail(.65), low(50)),
    ("Hoh of the Guard", "Twelve men, one Hoh. Play it low.", cries(BELT, HOH, 9, 12, force=1.0, fall=.1, spread=.9, grit=0.0, fierce=.8, diction=.4), shot(.42), tail(.5), low(45)),
    ("Hah in Canyon", "One Hah that comes back from the other side.", cries(BELT, HAH, 14, 3, fall=.1, fierce=.5, diction=.4), shot(.3), echo(5, .55, .34), tail(.45), low(110)),
    ("Minor Omen", "One key, a dark minor chord of men and women.", cries(BELT, OH, 17, 6, women=.5, force=.85, shake=3, scoop=.3, fall=.2, spread=.95, fierce=.3, steady=.5), holds(.5), chord(MINOR), tail(.65), low(70)),
    ("Army at Dawn", "Twenty voices rise into the note and hold it.", cries(BELT, YAH, 26, 20, women=.25, scoop=.9, fall=.2, spread=1.0, grit=0.0, fierce=.8, steady=.5, diction=.8), holds(.4), tail(.55), low(70)),
    # ---- Game: short, dry, and different in every hand
    ("Strike Hah", "One man strikes: Hah, and gone.", cries(BELT, HAH, 28, 3, force=1.0, scoop=.3, fall=.25, grit=.2), shot(.28, .2), tail(.2), low(80)),
    ("Blade Yah", "A woman's short Yah, as quick as the blade.", cries(BELT, YAH, 10, 3, women=1, force=1.0, fall=.25, fierce=.6, diction=.8), shot(.2, .2), tail(.16), low(150)),
    ("Heavy Hoh", "A large man swings something heavy.", cries(BELT, HOH, 8, 3, force=1.0, size=-.8, fall=.3, grit=0.0, fierce=.6, diction=.8), shot(.3, .2), tail(.3), low(50)),
    ("Squad Hey", "Eight of them shout Hey as one.", cries(BELT, HEY, 28, 8, women=.3, scoop=.5, fall=.1, spread=.9, grit=0.0, fierce=.7, diction=.8), shot(.38, .2), tail(.28), low(100)),
    ("Raid Horde", "Sixteen rough throats for as long as you hold the key.", cries(SCREAM, YAH, 13, 16, women=.2, scoop=.5, fall=.2, spread=1.0, grit=.55), holds(.25), chord(OCTAVES), tail(.35), low(60)),
    ("Falling Fighter", "It starts on the note and drops an octave when the key comes up.", cries(SCREAM, YAH, 15, 3, grit=.1, fall=1.0, fierce=.8, steady=.2, diction=.8), holds(.6), tail(.45), low(110)),
    ("Power Up", "Voices climb into the note and burst open on it.", cries(BELT, YAH, 38, 4, scoop=1.0, fall=.05, fierce=.7, steady=.3, diction=.8), holds(.2), echo(3, .35, .2), tail(.3), low(100)),
    ("Boss Roar", "Something large, very low. Play it at the bottom.", cries(GROWL, AH, 13, 4, size=-.6, scoop=.5, fall=.35, spread=.6, grit=.5, fierce=.3, steady=.35), holds(.4), tail(.6), low(30)),
    ("Combo Echo Yah", "A quick Yah that repeats in time with the song.", cries(BELT, YAH, 44, 3, force=1.0, fall=.2, fierce=.5, diction=.8), shot(.24, .2), echo(3, .5, .38), low(140)),
    # ---- Musical: belted, clean, made for tunes and chords
    ("Leading Man Belt", "He belts the note to the last row.", cries(BELT, AH, 2, 3, force=1.0, shake=6, scoop=.35, fall=.2), holds(.22), hall(.24, 2.4, .8), low(90)),
    ("Leading Lady Belt", "Her long Yeah at full voice, straight on the key, and there is fire in it.", cries(BELT, YEAH, 32, 3, women=1, force=1.0, shake=3, scoop=.35, fall=.1, fierce=.5, steady=.7, diction=.8), holds(.22), hall(.24, 2.4, .8), low(120)),
    ("Lady with an Edge", "A dark voice with a hard, clean edge that slides up into the note. No theater here, a small stage and an amplifier.", cries(BELT, OH, 27, 2, women=1, force=1.0, grit=0.0, size=-.5, scoop=.5, fall=.15, air=.35, fierce=.8, steady=.15), holds(.16), echo(3, .22, .16), hall(.2, 1.7, .6), low(110)),
    ("Rock Tenor", "A high man's belt, three takes of it.", cries(BELT, YAH, 18, 3, force=1.0, grit=0.0, shake=5, scoop=.3, fall=.05, size=.3, fierce=.5, steady=.35, diction=.8), holds(.2), echo(3, .3, .16), hall(.14, 1.7, .55), low(130)),
    ("Showstopper Ensemble", "Twelve singers belt out one Yeah together, all of them furious. Good for chords.", cries(BELT, YEAH, 20, 12, women=.5, force=1.0, shake=3, scoop=.35, fall=.2, spread=.95, grit=0.0, fierce=1.0, steady=.7, diction=1.0), holds(.3), hall(.26, 2.6, .85), low(110)),
    ("Finale Major", "One key, one Yeah of the whole company in a major chord.", cries(BELT, YEAH, 28, 6, women=.5, force=1.0, shake=3, scoop=.35, fall=.2, spread=1.0, grit=0.0, fierce=.8, steady=.5, diction=1.0), holds(.35), chord(MAJOR), tail(.5), low(70)),
    ("Chorus Line Hey", "Eight of them, one bright Hey.", cries(BELT, HEY, 1, 8, women=.6, fall=.1, spread=.9, fierce=.5, diction=.4), shot(.4, .2), hall(.2, 1.7, .65), low(130)),
    ("Belt Stab", "A short belted note for rhythm parts.", cries(BELT, YAH, 15, 4, women=1, fall=.2, fierce=.6, diction=.8), shot(.24, .2), echo(2, .3, .18), hall(.14, 1.4, .5), low(160)),
    ("Soft to Showtime", "Softly a call, hard a full belt.", cries(BELT, OH, 28, 4, force=.95, shake=6, fall=.08, velSens=.8), holds(.3), hall(.26, 2.5, .8), low(100)),
    # ---- Metal: screams, growls and shrieks that stay on their note
    ("Metal Scream", "Four takes of one scream, more fury than rasp. It stays on its key.", cries(SCREAM, YAH, 1, 4, spread=.6, scoop=.3, fall=.05, grit=.1, fierce=1.0, steady=.45, diction=1.0), holds(.16), hall(.12, 1.3, .45), low(130)),
    ("Metal Scream, Woman", "The same from a woman, an octave higher. Play it high.", cries(SCREAM, YAH, 9, 3, women=1, spread=.6, scoop=.55, fall=.05, grit=.08, fierce=1.0, steady=.35, diction=1.0), holds(.16), hall(.12, 1.3, .45), low(180)),
    ("Death Growl", "Six growlers as one, low in the chest. Play it low.", cries(GROWL, AH, 21, 6, scoop=.25, spread=.75, grit=.6, fierce=.5, steady=.35), holds(.18), hall(.25, 2.2, .7), low(40)),
    ("Death Growl, Woman", "Six of hers, dark and close, a little higher than his.", cries(GROWL, AH, 17, 6, women=1, scoop=.25, spread=.75, grit=.6, fierce=.5, steady=.35), holds(.18), hall(.25, 2.2, .7), low(60)),
    ("Black Shriek", "Thin, cold and high.", cries(SHRIEK, YAH, 13, 3, spread=.7, fall=.05, grit=.06, fierce=1.0, steady=.4, diction=1.0), holds(.2), hall(.22, 3.0, .8), low(200)),
    ("Black Shriek, Woman", "Colder still. Up to the C above the staff.", cries(SHRIEK, YAH, 21, 3, women=1, spread=.7, shake=2, fall=.05, grit=.06, fierce=.5, steady=.35, diction=1.0), holds(.2), hall(.22, 3.0, .8), low(250)),
    ("Gang Shout", "Twelve people at one microphone.", cries(BELT, YAH, 36, 12, women=.2, fall=.25, spread=.85, grit=0.0, fierce=1.0, steady=.4, diction=1.0), shot(.34, .2), hall(.12, 1.1, .45), low(110)),
    ("Pit of Growls", "Sixteen growlers in a pit, as low as you like.", cries(GROWL, AH, 29, 16, scoop=.5, fall=.3, spread=1.0, grit=.55, fierce=.3, steady=.35), holds(.25), tail(.35), low(35)),
    ("Shriek into the Void", "One shriek, and its echo for a long time.", cries(SHRIEK, YAH, 13, 3, fall=.05, grit=.06, fierce=.5, steady=.35, diction=1.0), shot(.9, .3), echo(5, .45, .36), tail(.45), low(200)),
    # ---- Gasps: they are over by themselves
    ("Startled Gasp", "She draws breath, the voice catches on the note, and it dies away slowly.", cries(GASP, AH, 10, women=1, air=.35, scoop=.35, fall=.35), holds(.2), tail(.75), low(150)),
    ("Gasp in the Dark", "A man's breath with an echo behind it.", cries(GASP, HAH, 38, air=.6, scoop=.3, fall=.3), holds(.2), echo(5, .5, .32), tail(.35), low(100)),
    ("Last Breath", "Mostly air, in a large empty room.", cries(GASP, HAH, 39, women=1, force=.7, air=.75, fall=.5), holds(.4), tail(.7), low(140)),
    ("Room That Gasps", "Fourteen people see it at once.", cries(GASP, AH, 40, 14, women=.5, air=.35, scoop=.3, fall=.3, spread=1.0), holds(.2), tail(.4), low(130)),
]

def build_hits(taken):
    presets = []
    def begin(name, text, recipe):
        if name in taken: raise SystemExit(f"the name {name} is taken")
        taken.add(name)
        s = Sound(rng_for("hits", name), "Pop", HITS_CATEGORY, .5)
        s.genre, s.character, s.kind, s.recipe, s.fixed_text, s.name, s.late = "Cinematic", "Classic", "Hit", recipe, text, name, 7
        presets.append(s)
        return s
    for name, start, text, moved, *parts in STRING_HITS:
        s = begin(name, text, "hit_strings")
        if name == "Strike and Shout": s.late = 8        # (made with the voices)
        s.set(**HEARD); s.set(**STARTS[start][1]); s.set(atCutoff=1.0, timbreCutoff=.5, atVibrato=10, velSens=.9); s.set(**moved)
        for part in parts: part(s)
        if not getattr(s, "make_up", False): made_up(s)
    for name, text, *parts in VOICE_HITS:
        s = begin(name, text, "hit_voice")
        s.late = 8
        s.set(**CRYING); made_up(s)
        for part in parts: part(s)
        s.mod(WHEEL, CUTOFF, .3)
    return presets

def moved_text(s):
    """What was moved away from the starting point, in the words of the window (for --list)."""
    p, was = s.p, s.start_p
    said = []
    percent = lambda v: f"{round(100 * v)} %"
    for key, caption, show in (
            ("acArticulation", "Articulation", lambda v: ["Sustain", "Staccato", "Spiccato", "Marcato", "Pizzicato", "Snap pizzicato", "Tremolo", "Harmonics", "Col legno"][v]),
            ("acFrill", "Frill", lambda v: ["None", "Scoop", "Slide up", "Fall", "Grace below", "Grace above", "Trill half step", "Trill whole step", "Swell", "Fortepiano"][v]), ("acFrillAmount", "Amount", percent),
            ("acInstrument", "Instrument", lambda v: ["Orchestra", "Violins", "Violas", "Cellos", "Basses"][v]), ("acPlayers", "Players", str),
            ("acStrings", "Strings", lambda v: ["Even", "Gut", "Synthetic", "Steel"][v]), ("acBow", "Bow", percent), ("acPosition", "Position", percent),
            ("acVibrato", "Vibrato", percent), ("acHuman", "Human", percent), ("acSize", "Size", lambda v: f"{round(100 * v):+d} %"), ("acMute", "Mute", percent),
            ("acRosin", "Rosin", percent), ("acMovement", "Movement", percent), ("acTexture", "Texture", percent), ("acSolo", "Solo", percent), ("acMachine", "Machine", percent),
            ("acLength", "Length", percent), ("acKnock", "Knock", percent), ("acSection", "Section", str), ("acStage", "Stage", percent)):
        if p[key] != was[key]: said.append(f"{caption} {show(p[key])}")
    if p["ampAttack"] <= .005: said.append(f"release {p['ampRelease']:g} s")       # (a stroke or a pluck: it starts itself)
    elif (p["ampAttack"], p["ampRelease"]) != (was["ampAttack"], was["ampRelease"]):
        said.append(f"attack {p['ampAttack']:g} s, release {p['ampRelease']:g} s")
    if p["filterEnvAmt"] > 0: said.append("the FILTER envelope on the bow")
    dests = {CUTOFF: "brightness", PITCH: "pitch", PAN: "pan", VOLUME: "volume", VOWEL: "vowel", GRANPOS: "grain position", XYX: "the XY pad's grains", XYY: "the XY pad's voices",
             BOWPRESS: "bow pressure", BOWPOS: "bow position"}
    for src, word in ((LFO1, "an LFO"), (LFO2, "a second LFO"), (MODENV, "the mod envelope"), (KEYTRACK, "the key"), (RANDOM, "chance per note")):
        to = [dests[p[f"mod{i}Dst"]] for i in range(1, 9) if p.get(f"mod{i}Src") == src]
        if to: said.append(f"{word} on {' and '.join(to)}")
    if p.get("choirEngine"):  said.append("Voices beside it")
    if p["granMix"] > 0:      said.append(f"grains ({p['granPitch']:+d} semitones)")
    if p.get("gateOn"):       said.append("the trance gate")
    if p.get("bowOn"):        said.append(f'Bowshots on, playing "{s.phrase}"')
    if p.get("fxDistOn"):     said.append(f"distortion ({DIST[p['fxDistType']]})")
    if p.get("fxPhOn"):       said.append("phaser")
    if p.get("fxDlOn"):       said.append("delay")
    if p.get("fxRvOn"):       said.append(f"reverb {p['fxRvDecay']:g} s")
    return ", ".join(said)

def write_list(presets, path):
    """The list of the Acoustic Strings presets: where each starts, and what was moved."""
    lines = [f"JOUSIMIES: the {len(presets)} Acoustic Strings presets", "Where each one starts and what was moved from there. All other controls stay where they were.", ""]
    for kind in dict.fromkeys(s.kind for s in presets):
        some = [s for s in presets if s.kind == kind]
        lines += [f"{kind.upper()} ({len(some)})", ""]
        for s in some:
            lines += [f"{s.name}  [{s.genre}, {s.character}]  {s.fixed_text}", f"    from: {STARTS[s.start][0]}", f"    moved: {moved_text(s)}", ""]
    open(path, "w").write("\n".join(lines))

# ==============================================================================================
# Forty of the first 900, made anew (0.8.0)
# ==============================================================================================
# tools/bench/weakest.py measures every preset of the string machine against the others of its kind: how uneven its
# loudness is along the keyboard, how thin a held chord is, and how close its nearest neighbour stands. The forty
# weakest are made anew here, a row each: what was weak, and what is done about it. The owner has heard old and new
# side by side and said yes, so since 0.8.0 the new ones stand in the bank, and render test 25 keeps them, and the
# 903 beside them, value for value. (The bank of 0.7.1, in the history of the repository, has the forty as they were.)
# One that is made anew keeps its name, its place and whatever the row does not touch. Its description is written
# from its values, as before.
# The figures of weakest.py are not ears: before a row is believed, the new preset is played beside the old one
# (and beside the twin it is to part from) and compared plainly, as tools/bench/README.md says under its traps.
# A row that is added later needs the owner's yes again: it changes a sound somebody may have built a song on.

def evened(amount):
    """The loudness along the keyboard, tilted around middle C: low notes louder, high notes quieter. At .5 a note two
    octaves below middle C is 1.9 dB louder than it was and one two octaves above it 2.5 dB quieter."""
    return mod(KEYTRACK, VOLUME, -amount)

def eased(dst, share):
    """Whatever moves this place of the mod matrix moves it by this share of before."""
    def f(s):
        for i in range(1, s.mods + 1):
            if s.p[f"mod{i}Dst"] == dst: s.p[f"mod{i}Amt"] *= share
    return f

def fewer_voices(y, share, a=None, b=None):
    """For a sound whose XY pad drifts between strings and choir. The classic choir is one filter of five resonances
    for all notes: a note whose own pitch meets the first of them (for A, E, O and AE around the C above middle C)
    comes out 4 to 10 dB louder than its neighbours. So: less of the choir (`y`, with the drift at `share` of
    before), and where that is not enough two vowels whose first resonance lies low."""
    def f(s):
        s.set(xyY=y); eased(XYY, share)(s)
        if a is not None: s.set(vowelA=a, vowelB=b)
    return f

def lighter_below(db):
    """The low shelf of the EQ (220 Hz where the sound had none) this many dB further down: less of the low mids."""
    def f(s):
        if not s.p.get("fxELoG"): s.set(fxELoF=220)
        s.set(fxEOn=1, fxELoG=s.p.get("fxELoG", 0.0) - db)
    return f

ANEW = [
    # name, what was weak, what is done about it
    # ---- Uneven along the keyboard: from the lowest C to the highest 4 to 7 dB further apart than the others of its kind
    ("Shifting Unfold Pad",       "uneven", fewer_voices(.25, .5), evened(.6)),
    ("Signature Snap Bass",       "uneven", more(keyTrack=.4), evened(.8)),
    ("Lament Flutter Strings",    "uneven", fewer_voices(.3, .6, I_, U_), evened(.5), more(ensMix=.52), lighter_below(1.0)),
    ("Sweet Plucked Strings",     "uneven", evened(.7)),
    ("Moving Warm Pad",           "uneven", fewer_voices(.3, .6, E_, U_), evened(.5), lighter_below(1.5)),
    ("Mist Night Pad",            "uneven", fewer_voices(.2, .4, U_, MM_), more(keyTrack=.6, cutoff=560), evened(.3), lighter_below(1.5)),
    ("Rising Bedrock",            "uneven", fewer_voices(.3, .6, MM_, U_), evened(.5), lighter_below(1.5)),
    ("Eclipse Inhale",            "uneven", fewer_voices(.25, .5, I_, E_), evened(.6), lighter_below(2.0)),
    ("Broken Reed Keys",          "uneven", evened(.6)),
    ("Tundra Phase Pad",          "uneven", fewer_voices(.3, .6), evened(.5)),
    ("Starlet Square Pad",        "uneven", fewer_voices(.25, .5), evened(.5)),
    ("Simple Angel Pad",          "uneven", more(xyY=.42), evened(.6)),
    ("Downtown Ensemble Strings", "uneven", fewer_voices(.3, .6, MM_, U_), evened(.4)),
    ("Pastel Arp Pluck",          "uneven", more(keyTrack=.55, fxELoCut=95)),
    # ---- Thin: a held chord fills fewer thirds of an octave, stands narrower or stiller than the others of its kind
    # (where grains had taken the ensemble away, it is back under them; a dark one opens a little; one gets a
    # filter envelope that moves; none of them gets more bass)
    ("Starlet String Machine",    "thin",   more(xyX=.6)),
    ("Hidden Poly Strings",       "thin",   more(fxChDepth=1.0, fxChMix=.75, ensMix=.42), evened(.3)),
    ("Citadel String Machine",    "thin",   more(ensMix=.8, ensDepth=3.4)),
    ("Pale Step Filter",          "thin",   more(xyX=.6), evened(.4)),
    ("Pulsar Adagio",             "thin",   more(xyX=.5)),
    ("Grand Pluck Bass",          "thin",   more(cutoff=360, fSustain=.35, fDecay=.35)),
    ("Anthem Synth Bass",         "thin",   more(cutoff=420, filterEnvAmt=3.2, fSustain=.32, fDecay=.7, resonance=.16, ampSustain=.4, ampDecay=.6)),
    ("Glacier Machine Strings",   "thin",   more(ensMix=.8, fxRvMix=.24, filterEnvAmt=1.2, fAttack=.6, fDecay=2.5, fSustain=.5), evened(.4)),
    ("Zenith Anthem Lead",        "thin",   more(ensMix=.55, detune=12, strSection=.2, subLevel=.1, cutoff=2600, filterEnvAmt=1.2, fxDlMix=.18, fxDistMix=.2), evened(.6)),
    ("Satin Chord Stab",          "thin",   more(xyX=.5, ensMix=.6)),
    ("Soulful Faded Pad",         "thin",   more(ensMix=.7, ensDepth=2.4, ensRate=.4), eased(PITCH, 2)),
    ("Lounge Breathing Pad",      "thin",   more(vowelB=A_, choirTone=7000), evened(.5)),
    ("Tension Double Bass",       "thin",   more(cutoff=700, strSection=.6, filterEnvAmt=2.0)),
    # ---- Alike: its nearest neighbour stood closer than 1.5 (in the middle the nearest one stands 2.5 away). Each
    # gets what its name promises, within what its description says it is.
    ("Shuffle Bowed Section",     "alike",  more(strBody=1.0, strSize=.7, strBow=.65, ensMix=.35, cutoff=3000, ampAttack=.08, ampRelease=.35), evened(.4)),
    ("Postcard Round Bass",       "alike",  more(sawLevel=.8, cutoff=300, filterEnvAmt=2.4, fDecay=.6, fSustain=.15, ampSustain=.5, ampDecay=1.0)),
    ("Analog Night Pad",          "alike",  more(resonance=.16, filterEnvAmt=1.4, fAttack=2.5, fDecay=5.0, fSustain=.4, subLevel=.3)),
    ("Moonlight Short Strings",   "alike",  more(ensMix=.3, ampSustain=.15, ampDecay=.3, strBody=1.0, strSize=.75, fxRvMix=.2), evened(.4)),
    ("Floating Sub Bass",         "alike",  more(ampAttack=.15, ampRelease=.9, filterEnvAmt=2.0, fAttack=.4, fDecay=1.2)),
    ("Dub Brass Stab",            "alike",  echo(3, .6, .35, cut=700, kind=5, res=.15), more(ampSustain=.4, ampDecay=.3, resonance=.2, fDecay=.28, ensMix=.45)),
    ("Dub High Strings",          "alike",  echo(6, .5, .32, cut=900, kind=5, res=.15), more(cutoff=7000, ampRelease=.6, strSection=.65, ensMix=.6)),
    ("Sugar Snap Bass",           "alike",  more(resonance=.08, filterEnvAmt=2.6, fDecay=.5, fSustain=.3, ampDecay=.8, ampSustain=.35, saturation=4.5)),
    ("Grand Riff Brass",          "alike",  more(ensMix=.45, ensDepth=3.0, detune=10, strSection=.8, subLevel=.05, cutoff=1300, fSustain=.4, fxRvMix=.22, fxRvDecay=3.2), evened(.5)),
    ("Orbit String Section",      "alike",  more(ampAttack=.6, ampRelease=2.2, cutoff=6000, ensMix=.55, fxRvMix=.28, fxRvDecay=5.0), evened(.4)),
    ("Kingdom Air Strings",       "alike",  more(strBody=.7, strSize=.5, strBow=.5, strVibrato=.5, ensMix=.45, filterEnvAmt=.7, fAttack=1.2)),
    ("Smooth Soaring Lead",       "alike",  more(resonance=.04, saturation=2.0, detune=5, cutoff=1300, filterEnvAmt=1.0, fSustain=.8, ampAttack=.1, fxRvMix=.22, fxRvDecay=3.5)),
    ("Golden Violins",            "alike",  more(strBright=.85, strBody=.7, strSize=.5), lighter_below(1.0)),
]

def make_anew(presets):
    """Puts the forty in the places of the presets they are made from."""
    by_name = {s.name: s for s in presets}
    for name, weak, *changes in ANEW:
        s = by_name[name]
        if getattr(s, "late", 0) or s.category in ("Choirs", ACOUSTIC_CATEGORY, CHANT_CATEGORY) or weak not in ("uneven", "thin", "alike"):
            raise SystemExit(f"{name}: not one of the presets of the string machine, or weak in no known way")
        for change in changes: change(s)
        s.anew = weak

# The singers of 1.0 with what was fitted to recorded ones since (ChantLife.h): no two notes alike, words said more plainly, voices that change color by
# themselves. The owner chose it by ear for nine sounds, each as it stands in HEARD_ALIVE; the others follow the same two rules.
APPROVED_ALONE = dict(voiceAlive=1.0, voiceVibBuild=.7, choirVibrato=5.0)
HEARD_ALIVE = {
    "Studio Ahs":             dict(voiceAlive=1.0),
    "Cathedral of Voices":    dict(voiceAlive=1.0),
    "Tenor Lament":           APPROVED_ALONE,
    "Soprano over the Break": APPROVED_ALONE,
    "Dona Solo":              dict(APPROVED_ALONE, choirVibrato=6.0, voiceChantLength=1.0),
    "Tenor Fortu":            dict(APPROVED_ALONE, voiceDetail=1.0),
    "Mezzo Lauda":            dict(APPROVED_ALONE, voiceDetail=1.0),
    "Choir of Dawn":          dict(voiceAlive=1.0, voiceDetail=1.0),
    "Winter Cloister":        dict(voiceAlive=1.0, voiceDetail=1.0),
}

# The owner's yes to the other choirs and chants (28 December). After a change here: --alive --level.
ALIVE_FOR_ALL = True

def bring_alive(presets, everyone):
    """Puts Alive into the nine, and with `everyone` into every other sound the new singers sing (machines stay machines, what has Alive already stays,
    and so do the chants with words by color: the owner approved their Bowshots phrases with the sound they have)."""
    left = set(HEARD_ALIVE)
    for s in presets:
        p = s.p
        if s.name in HEARD_ALIVE: s.set(**HEARD_ALIVE[s.name]); left.discard(s.name)
        elif everyone and p.get("choirEngine") and p.get("voiceModel") and s.category in ("Choirs", CHANT_CATEGORY) and not p.get("voiceRobot") and not p.get("voiceAlive") and not p.get("voiceWordsBy"):
            alone = p.get("voiceSingers", 4) <= 1 and p.get("voiceSection", 0) <= 0
            s.set(voiceAlive=1.0, voiceDetail=1.0, **(dict(voiceVibBuild=.7, choirVibrato=min(p.get("choirVibrato", 8.0), 5.0)) if alone else {}))
        else: continue
        s.alive = True
    if left: raise SystemExit(f"approved sounds that are not there: {', '.join(left)}")

# A preset that got another name stays where it stood under its first one.
WAS_CALLED = {"Boundless Pizzicato Loop": "Loose Pizzicato Loop"}

# ==============================================================================================
def in_the_bank(s):
    """Where a preset stands in the bank. Whatever came later follows what was there: a preset never changes its place."""
    order = {c: i for i, (c, _) in enumerate(CATEGORIES)}      # (a category that came later follows the 900)
    for later in (ACOUSTIC_CATEGORY, CHANT_CATEGORY, PERFORMANCE_CATEGORY, HITS_CATEGORY): order[later] = len(order)
    return getattr(s, "late", 0), order[s.category], WAS_CALLED.get(s.name, s.name)

def write(presets, out, trims):
    def attr(text): return escape(str(text), {'"': '&quot;'})
    lines = ['<?xml version="1.0" encoding="UTF-8"?>',
             '<!-- Jousimies factory presets. Freeware - free to use, free to share. Written by tools/make_presets.py. -->',
             '<JousimiesBank name="Factory" version="1">']
    for s in sorted(presets, key=in_the_bank):
        p = dict(s.p)
        trim = trims.get(s.name, 0.0)
        if getattr(s, "make_up", False): p["fxCOut"] += trim      # (see struck)
        else: p["outputGain"] = clamp(p["outputGain"] + trim, -24, 6)
        lines.append(f'  <JousimiesPreset name="{attr(s.name)}" category="{attr(s.category)}" genre="{s.genre}" character="{s.character}" version="1"')
        lines.append(f'                   description="{attr(american(describe(s)))}">')
        for k, v in p.items():
            if k not in RANGES: raise SystemExit(f"{s.name}: unknown parameter {k}")
            lo, hi = RANGES[k]
            v = clamp(v, lo, hi)
            lines.append(f'    <Param id="{k}" value="{round(v, 5) if isinstance(v, float) else v}"/>')
        lines.append('  </JousimiesPreset>')
    lines.append('</JousimiesBank>')
    open(os.path.join(out, "Factory.jbank"), "w").write("\n".join(lines) + "\n")

def main():
    out = sys.argv[1]
    trims = json.load(open(TRIMS)) if os.path.exists(TRIMS) else {}
    presets = build()
    acoustic = build_acoustic({s.name for s in presets})
    presets += acoustic + build_choirs({s.name for s in presets + acoustic})
    presets += build_chants({s.name for s in presets})
    presets += build_held({s.name for s in presets})
    presets += build_reading({s.name for s in presets})
    presets += build_performance({s.name for s in presets})
    presets += build_hits({s.name for s in presets})
    make_anew(presets)
    give_phrases(presets)
    bring_alive(presets, everyone=ALIVE_FOR_ALL)
    os.makedirs(out, exist_ok=True)
    write(presets, out, trims)
    from collections import Counter
    print(len(presets), "presets;", dict(Counter(s.genre for s in presets)), dict(Counter(s.character for s in presets)))
    print(dict(Counter(s.category for s in presets)))
    if "--meta" in sys.argv:      # for looking into the measurements: which recipe made which preset
        json.dump({s.name: dict(recipe=s.recipe, category=s.category, genre=s.genre, character=s.character) for s in presets},
                  open(sys.argv[sys.argv.index("--meta") + 1], "w"))
    if "--list" in sys.argv:      # the Acoustic Strings: where each starts and what was moved
        write_list(acoustic, sys.argv[sys.argv.index("--list") + 1])

    if "--level" in sys.argv:
        tool = sys.argv[sys.argv.index("--level") + 1]
        only = sys.argv[sys.argv.index("--only") + 1] if "--only" in sys.argv else None
        some = [s for s in presets if only in (None, s.category)]
        if "--last" in sys.argv: some = sorted(presets, key=in_the_bank)[-int(sys.argv[sys.argv.index("--last") + 1]):]
        if "--alive" in sys.argv: some = [s for s in presets if getattr(s, "alive", False)]
        kept = {s.name for s in presets}
        short = {s.name for s in presets if getattr(s, "make_up", False)}
        for round_ in range(3):
            csv = os.path.join("/tmp", "jousimies_preset_stats.csv")
            bank = tempfile.mkdtemp()
            write(some, bank, trims)
            subprocess.run([tool, os.path.join(bank, "Factory.jbank"), csv], check=True)
            shutil.rmtree(bank)
            rows = [l.rstrip("\n").split("\t") for l in open(csv)][1:]
            worst = 0.0
            for name, peak, loud, *_ in rows:
                off = TARGET_DB - float(loud)
                worst = max(worst, abs(off))
                # (one that sits right keeps its trim: levelling something new leaves the others value for value)
                if abs(off) > CLOSE_DB: trims[name] = round(clamp(trims.get(name, 0.0) + off, -18, 20 if name in short else 12), 2)
            trims = {k: v for k, v in trims.items() if k in kept}
            json.dump(trims, open(TRIMS, "w"), indent=0, sort_keys=True)
            write(presets, out, trims)
            print(f"levelling round {round_ + 1}: furthest from {TARGET_DB} dB was {worst:.1f} dB")
            if worst < 0.7: break

if __name__ == "__main__":
    main()
