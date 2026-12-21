# Usage: python3 tools/make_presets.py Presets
# Writes the factory .preset files (real units; missing parameters use their defaults).
import sys, os
from xml.sax.saxutils import escape

def attr(text):
    """Text made safe for an XML attribute: & < > and quotes escaped (JUCE refuses a bare &)."""
    return escape(str(text), {'"': '&quot;'})

out = sys.argv[1]
base = dict(sawLevel=1.0, subLevel=0.25, detune=6.0, drift=0.5, cutoff=3500, resonance=0.08, keyTrack=0.4, filterEnvAmt=0.8,
   fAttack=0.3, fDecay=0.8, fSustain=0.5, fRelease=1.2, ampAttack=0.25, ampDecay=0.3, ampSustain=0.8, ampRelease=1.0,
   velSens=0.4, ensMix=0.5, ensRate=0.33, ensDepth=2.5, mpeEnabled=1, bendRange=48, masterBend=2, atCutoff=1.5,
   atVibrato=15, timbreCutoff=1.0, vibratoRate=5.0, spread=0.3, saturation=2.5, outputGain=0.0,
   granMix=0.0, grainSize=0.35, granPitch=-12, granDensity=6, granSpread=0.6,
   choirOn=0, vowelA=0, vowelB=3, vowelMorph=0.5, vowelLfoRate=0.1, vowelLfoDepth=0.5, choirAir=0.35, choirTone=6000, choirVibrato=8,
   xyX=0.5, xyY=0.5, gateOn=0, bowOn=0)
P = {}
def reverb(mix, size=0.7, decay=3.5, damp=0.5, air=0.2):
    return dict(fxRvOn=1, fxRvMix=mix, fxRvSize=size, fxRvDecay=decay, fxRvDamp=damp, fxRvAir=air)
def pack(order):
    return sum(o << (4 * i) for i, o in enumerate(order))
GLUE = dict(zip(["fxCPush","fxCMix","fxCLow","fxCHigh","fxCKnee","fxCOut",
                 "fxC1Thr","fxC1Ratio","fxC1Att","fxC1Rel","fxC1Up","fxC1Gain",
                 "fxC2Thr","fxC2Ratio","fxC2Att","fxC2Rel","fxC2Up","fxC2Gain",
                 "fxC3Thr","fxC3Ratio","fxC3Att","fxC3Rel","fxC3Up","fxC3Gain"],
                [0, 1, 120, 2500, 12, 3.5, -15, 2, 30, 200, 0, 0, -16, 2, 30, 180, 0, 0, -20, 2, 15, 120, 0, 0]))
P["Solina Strings 77"] = dict(order=1, category="Strings", desc="Pure VA + triple BBD ensemble, fast attack. The 1977 string machine.", p=dict(
   subLevel=0.22, detune=6.0, drift=0.4, cutoff=5200, resonance=0.06, filterEnvAmt=0.6, fAttack=0.12, fDecay=0.6, fSustain=0.7, fRelease=1.0,
   ampAttack=0.09, ampSustain=0.85, ampRelease=0.9, velSens=0.3, ensMix=0.7, ensRate=0.34, ensDepth=3.0, xyX=0.3))
P["Vapor Strings"] = dict(order=2, category="Strings", desc="Wide +12 cent detune, heavy tape saturation, slow drift. Faded VHS strings.", p=dict(
   subLevel=0.35, detune=12.0, drift=0.85, cutoff=2600, resonance=0.1, keyTrack=0.3, filterEnvAmt=0.4, fAttack=0.8, fDecay=1.5, fSustain=0.6, fRelease=2.5,
   ampAttack=0.6, ampDecay=0.5, ampSustain=0.9, ampRelease=2.5, velSens=0.2, ensMix=0.6, ensRate=0.23, ensDepth=3.6, atVibrato=12, vibratoRate=4.6,
   spread=0.6, saturation=9.0, outputGain=-2.0, granMix=0.06,
   **reverb(0.2, 0.7, 3.5, 0.6, 0.1), fxELoCut=60))
P["Analog Choir Pad"] = dict(order=3, category="Choir", desc="Formant choir morphing A to O, slow attack, heavy ensemble. Push the XY pad down for strings.", p=dict(
   subLevel=0.2, cutoff=3000, drift=0.5, ampAttack=1.2, ampSustain=0.9, ampRelease=2.5, ensMix=0.9, ensRate=0.3, ensDepth=3.6,
   choirOn=1, vowelA=0, vowelB=3, vowelMorph=0.5, vowelLfoRate=0.08, vowelLfoDepth=1.0, choirAir=0.4, choirTone=5500, choirVibrato=8,
   granMix=0.12, xyX=0.4, xyY=0.85, saturation=3.0,
   lfo1Shape=0, lfo1Rate=0.12, mod1Src=1, mod1Dst=1, mod1Amt=0.06,
   **reverb(0.22, 0.8, 4.0, 0.5, 0.3)))
P["Glass Pad"] = dict(order=4, category="Pads", desc="Granular-heavy shimmer (+12 st grains), 4 s release. LFOs wander the grain position and filter.", p=dict(
   subLevel=0.1, detune=5.0, cutoff=6500, resonance=0.12, filterEnvAmt=0.8, ampAttack=0.7, ampSustain=0.85, ampRelease=4.0, fRelease=4.0,
   ensMix=0.7, granMix=0.4, granPitch=12, grainSize=0.45, granDensity=7, granSpread=1.2, xyX=0.85,
   lfo1Shape=6, lfo1Rate=0.07, lfo2Shape=0, lfo2Rate=0.15,
   mod1Src=1, mod1Dst=8, mod1Amt=0.6, mod2Src=2, mod2Dst=1, mod2Amt=0.08, saturation=2.0,
   fxDlOn=1, fxDlTime=6, fxDlFeed=0.45, fxDlTone=0.5, fxDlRoute=0, fxDlMix=0.18, **reverb(0.3, 0.85, 6.0, 0.4, 0.3)))
P["Dark Choir"] = dict(order=5, category="Choir", desc="Formant U to O, lowpassed, -12 st granular underneath. Mod wheel opens the vowel.", p=dict(
   subLevel=0.4, cutoff=1400, drift=0.6, ampAttack=1.5, ampSustain=0.9, ampRelease=3.0, ensMix=0.8, ensDepth=3.2,
   choirOn=1, vowelA=4, vowelB=3, vowelMorph=0.4, vowelLfoRate=0.06, vowelLfoDepth=0.8, choirTone=2200, choirAir=0.3,
   granMix=0.3, granPitch=-12, xyX=0.6, xyY=0.9, saturation=3.5, mod1Src=7, mod1Dst=7, mod1Amt=0.5,
   **reverb(0.25, 0.8, 5.0, 0.7, 0.2)))
P["TEST Trance Gate Strings"] = dict(order=90, category="Feature Tests", desc="Trance gate showcase: 1/16 pattern with swing, synced to the host tempo.", p=dict(
   subLevel=0.3, cutoff=4200, filterEnvAmt=0.5, ampAttack=0.02, ampSustain=1.0, ampRelease=0.4, ensMix=0.7,
   gateOn=1, gateDiv=2, gateSteps=16, gateDepth=1.0, gateLength=0.55, gateSwing=0.12, gateAttack=2.0, gateRelease=35.0,
   **{f"gateStep{i+1}": v for i, v in enumerate([1,0,0.6,1, 0,1,0.6,0, 1,0,0.6,1, 0,0.8,1,0.5])},
   granMix=0.08, xyX=0.5, saturation=4.0,
   fxDlOn=1, fxDlTime=3, fxDlFeed=0.45, fxDlRoute=0, fxDlFilter=3, fxDlCut=400, fxDlRes=0.2, fxDlMix=0.22, **reverb(0.15, 0.6, 2.5, 0.5, 0.2)))
P["TEST Bowshots Melancholy"] = dict(order=91, category="Feature Tests", desc="Bowshots showcase: hold one key - chords swell in through a i-VI-III-VII progression. Hold and Flair are on; hold a minor or major third to change the mood. Stop on the BOWSHOTS page ends it.", p=dict(
   subLevel=0.25, cutoff=2800, ampAttack=0.3, ampSustain=0.9, ampRelease=2.2, ensMix=0.8, ensDepth=3.2,
   choirOn=1, vowelA=0, vowelB=3, vowelMorph=0.3, vowelLfoDepth=0.6, xyY=0.35, granMix=0.15, xyX=0.5,
   bowOn=1, bowPhrase=0, bowRate=1, bowSwell=0.75, bowLegato=1.0, bowOctave=0, bowLatch=1, bowFlair=1, bowSeed=7, saturation=3.0,
   **reverb(0.3, 0.85, 5.0, 0.5, 0.35)))
P["TEST Mod Matrix Motion"] = dict(order=93, category="Feature Tests", desc="Mod matrix showcase: synced LFOs on cutoff, vowel and grain position; mod env pitch swoop; pressure / slide per note.", p=dict(
   cutoff=1800, resonance=0.15, filterEnvAmt=0.3, ampAttack=0.4, ampRelease=1.8, ensMix=0.6,
   choirOn=1, xyY=0.5, granMix=0.25, xyX=0.6, vowelLfoDepth=0.0,
   lfo1Shape=1, lfo1Sync=1, lfo1Div=3, lfo2Shape=5, lfo2Sync=1, lfo2Div=6,
   modEnvA=0.001, modEnvD=0.35, modEnvS=0.0, modEnvR=0.3,
   mod1Src=1, mod1Dst=1, mod1Amt=0.35, mod2Src=1, mod2Dst=7, mod2Amt=0.9, mod3Src=2, mod3Dst=8, mod3Amt=0.5,
   mod4Src=3, mod4Dst=3, mod4Amt=-0.04, mod5Src=5, mod5Dst=1, mod5Amt=0.3, mod6Src=6, mod6Dst=4, mod6Amt=0.4,
   fxPhOn=1, fxPhRate=0.2, fxPhDepth=0.7, fxPhFeed=0.5, fxPhMix=0.4))
P["TEST FX Chain"] = dict(order=94, category="Feature Tests", desc="FX showcase: tape distortion, Jove 4 chorus, phaser, EQ and glue compressor, then ping-pong delay and an airy reverb - in a custom order (see the FX page).", order_fx=pack([0, 2, 1, 6, 5, 3, 4]), p=dict(
   subLevel=0.25, cutoff=3800, ampAttack=0.15, ampSustain=0.9, ampRelease=1.6, ensMix=0.5, granMix=0.1, saturation=2.0, outputGain=-1.0,
   fxDistOn=1, fxDistType=4, fxDistDrive=0.35, fxDistTone=0.7, fxDistMix=0.6,
   fxChOn=1, fxChType=4, fxChRate=0.5, fxChDepth=0.5, fxChMix=0.5,
   fxPhOn=1, fxPhRate=0.15, fxPhDepth=0.6, fxPhFeed=0.3, fxPhPan=0.0, fxPhMix=0.3,
   fxELoCut=80, fxE1F=300, fxE1G=-3.0, fxE1Q=1.0, fxEHiF=8000, fxEHiG=3.0,
   fxCompOn=1, **GLUE,
   fxDlOn=1, fxDlTime=5, fxDlFeed=0.4, fxDlRoute=0, fxDlFilter=1, fxDlCut=3000, fxDlRes=0.2, fxDlMix=0.25,
   **reverb(0.3, 0.75, 4.0, 0.45, 0.4)))
P["TEST Bowshots Dark Pulse"] = dict(order=92, category="Feature Tests", desc="Bowshots showcase: a swung, syncopated i - bII push in Phrygian that locks to the song. Press Play in your DAW and hold a key.", p=dict(
   subLevel=0.35, cutoff=2200, resonance=0.12, filterEnvAmt=1.2, fAttack=0.01, fDecay=0.35, fSustain=0.4, ampAttack=0.01, ampDecay=0.4, ampSustain=0.8, ampRelease=0.35,
   ensMix=0.6, granMix=0.05, saturation=4.0,
   bowOn=1, bowPhrase=2, bowRate=1, bowSwell=0.15, bowLegato=0.9, bowFlair=1, bowSeed=3,
   fxDistOn=1, fxDistType=0, fxDistDrive=0.3, fxDistTone=0.6, fxDistMix=0.35,
   fxDlOn=1, fxDlTime=3, fxDlFeed=0.35, fxDlRoute=0, fxDlFilter=3, fxDlCut=500, fxDlMix=0.2, **reverb(0.18, 0.6, 2.5, 0.6, 0.3)))

P["TEST Vowel Envelope"] = dict(order=95, category="Feature Tests", desc="Vowel envelope showcase: every note opens from a hum (MM) to A with the filter envelope and closes again. Try Volume Env or Mod Env in the Choir box, and the Env Amt knob.", p=dict(
   subLevel=0.15, cutoff=3200, filterEnvAmt=1.0, fAttack=0.9, fDecay=1.6, fSustain=0.25, fRelease=1.5, ampAttack=0.05, ampSustain=0.9, ampRelease=1.6,
   ensMix=0.7, ensDepth=3.0, choirOn=1, vowelA=9, vowelB=0, vowelMorph=0.0, vowelLfoDepth=0.0, vowelEnvSrc=1, vowelEnvAmt=1.0,
   choirAir=0.3, choirTone=6000, xyY=1.0, xyX=0.3, saturation=2.5, **reverb(0.2, 0.7, 3.5, 0.5, 0.3)))

# ---- Sound-quality set (v0.3.1): one of each kind of sound the engine makes -------------------------
def delay(time, feed, mix, route=0, filt=0, cut=2000, res=0.2, tone=0.6):
    return dict(fxDlOn=1, fxDlTime=time, fxDlFeed=feed, fxDlMix=mix, fxDlRoute=route, fxDlFilter=filt, fxDlCut=cut, fxDlRes=res, fxDlTone=tone)
P["Omni Strings 79"] = dict(order=6, category="Strings", desc="Bright, busy string ensemble in the spirit of the late-70s polyphonic string machines: fast ensemble, open filter, short room.", p=dict(
   subLevel=0.15, detune=7.0, drift=0.45, cutoff=6500, resonance=0.04, keyTrack=0.5, filterEnvAmt=0.4, fAttack=0.15, fDecay=0.9, fSustain=0.8, fRelease=1.3,
   ampAttack=0.12, ampDecay=0.4, ampSustain=0.9, ampRelease=1.3, velSens=0.35, ensMix=0.85, ensRate=0.47, ensDepth=3.4, spread=0.35, saturation=2.0, outputGain=2.0,
   granMix=0.05, xyX=0.25, **reverb(0.18, 0.65, 2.8, 0.5, 0.25)))
P["Synthex Silk"] = dict(order=7, category="Strings", desc="Slow, silky strings: wide detune, the ensemble plus a dual chorus, long hall. Pressure adds vibrato.", p=dict(
   subLevel=0.25, detune=9.0, drift=0.55, cutoff=3800, resonance=0.06, filterEnvAmt=0.5, fAttack=0.5, fDecay=1.2, fSustain=0.7, fRelease=2.2,
   ampAttack=0.45, ampSustain=0.9, ampRelease=2.2, velSens=0.3, ensMix=0.75, ensRate=0.28, ensDepth=3.0, atVibrato=18, spread=0.7, saturation=2.5, outputGain=3.0,
   fxChOn=1, fxChType=3, fxChRate=0.5, fxChDepth=0.5, fxChMix=0.35, **reverb(0.25, 0.8, 4.5, 0.5, 0.3)))
P["Cello Section"] = dict(order=8, category="Strings", desc="Low, dark section strings with a bowed attack. Velocity is the bow pressure, the mod wheel opens the filter, aftertouch adds vibrato.", p=dict(
   subLevel=0.45, detune=5.0, drift=0.4, cutoff=1100, resonance=0.08, keyTrack=0.7, filterEnvAmt=0.9, fAttack=0.35, fDecay=1.2, fSustain=0.6, fRelease=1.4,
   ampAttack=0.35, ampDecay=0.5, ampSustain=0.9, ampRelease=1.4, velSens=0.6, ensMix=0.55, ensRate=0.25, ensDepth=2.2,
   granMix=0.1, granPitch=-12, xyX=0.5, saturation=4.0, atCutoff=2.0, atVibrato=20, vibratoRate=5.2, outputGain=2.0,
   mod1Src=7, mod1Dst=1, mod1Amt=0.25, fxELoCut=40, **reverb(0.22, 0.75, 3.8, 0.6, 0.2)))
P["Pizzicato Machine"] = dict(order=9, category="Keys & Plucks", desc="Plucked strings: a snappy filter envelope, no sustain, a dotted-eighth echo. Play it hard or soft.", p=dict(
   subLevel=0.2, detune=4.0, drift=0.3, cutoff=900, resonance=0.12, keyTrack=0.8, filterEnvAmt=3.2, fAttack=0.005, fDecay=0.22, fSustain=0.0, fRelease=0.25,
   ampAttack=0.005, ampDecay=0.55, ampSustain=0.0, ampRelease=0.35, velSens=0.7, ensMix=0.5, saturation=3.0, granMix=0.0, outputGain=6.0,
   **delay(3, 0.3, 0.18, route=0, filt=3, cut=600), **reverb(0.2, 0.55, 2.0, 0.5, 0.3)))
P["Phased Strings 76"] = dict(order=10, category="Strings", desc="The classic string machine through a slow, deep phaser - the sweeping sound of late-70s electronic albums.", p=dict(
   subLevel=0.2, detune=6.0, drift=0.45, cutoff=4800, resonance=0.05, filterEnvAmt=0.5, fAttack=0.2, fSustain=0.75,
   ampAttack=0.2, ampSustain=0.9, ampRelease=1.5, velSens=0.3, ensMix=0.7, ensRate=0.33, ensDepth=3.0, spread=0.5, saturation=2.5, outputGain=4.0,
   fxPhOn=1, fxPhRate=0.12, fxPhDepth=0.85, fxPhFeed=0.6, fxPhPan=0.0, fxPhMix=0.55, **reverb(0.25, 0.8, 4.0, 0.5, 0.3)))
P["Analog Brass Swell"] = dict(order=11, category="Brass & Leads", desc="Saw brass: the filter opens slowly behind each note, so chords swell. Harder notes are brighter; pressure opens it further.", p=dict(
   subLevel=0.3, detune=8.0, drift=0.5, cutoff=520, resonance=0.1, keyTrack=0.6, filterEnvAmt=3.0, fAttack=0.45, fDecay=1.1, fSustain=0.45, fRelease=0.6,
   ampAttack=0.08, ampDecay=0.6, ampSustain=0.85, ampRelease=0.6, velSens=0.6, ensMix=0.35, ensRate=0.39, ensDepth=1.8, saturation=6.5,
   atCutoff=2.5, atVibrato=20, vibratoRate=5.5, granMix=0.0, mod1Src=4, mod1Dst=1, mod1Amt=0.2,
   fxCompOn=1, **GLUE, **reverb(0.16, 0.6, 2.2, 0.5, 0.2)))
P["Expressive Lead"] = dict(order=12, category="Brass & Leads", desc="A singing lead for single lines. Made for slides and per-note pitch in FL Studio: pressure (Mod Y) adds vibrato and brightness, Mod X opens the filter.", p=dict(
   subLevel=0.35, detune=10.0, drift=0.35, cutoff=1500, resonance=0.13, keyTrack=0.8, filterEnvAmt=1.6, fAttack=0.06, fDecay=0.5, fSustain=0.55, fRelease=0.5,
   ampAttack=0.03, ampDecay=0.3, ampSustain=0.95, ampRelease=0.5, velSens=0.5, ensMix=0.4, granMix=0.0, saturation=5.0,
   atCutoff=2.5, atVibrato=30, timbreCutoff=2.0, vibratoRate=5.8, spread=0.1, outputGain=-2.0,
   fxDistOn=1, fxDistType=3, fxDistDrive=0.3, fxDistTone=0.7, fxDistMix=0.4,
   **delay(6, 0.35, 0.22, route=0, filt=1, cut=3500), **reverb(0.18, 0.6, 2.6, 0.5, 0.2)))
P["Angel Choir"] = dict(order=13, category="Choir", desc="Bright choir drifting between E and A, airy breath, shimmer grains an octave up, a big hall.", p=dict(
   subLevel=0.1, cutoff=5200, drift=0.5, ampAttack=0.9, ampSustain=0.9, ampRelease=3.5, ensMix=0.85, ensDepth=3.5,
   choirOn=1, vowelA=1, vowelB=0, vowelMorph=0.5, vowelLfoRate=0.07, vowelLfoDepth=0.6, choirAir=0.6, choirTone=8500, choirVibrato=10,
   xyY=0.95, xyX=0.55, granMix=0.15, granPitch=12, grainSize=0.45, saturation=2.0, fxELoCut=120,
   **delay(5, 0.3, 0.12, route=0, filt=3, cut=800), **reverb(0.35, 0.9, 7.0, 0.45, 0.5)))
P["Monk Drone"] = dict(order=14, category="Choir", desc="Deep U-O chant over grains two octaves down. Hold one low note and let the vowels wander.", p=dict(
   subLevel=0.5, cutoff=900, drift=0.7, ampAttack=2.5, ampSustain=0.95, ampRelease=5.0, fRelease=5.0, ensMix=0.7, ensRate=0.19, ensDepth=3.8,
   choirOn=1, vowelA=4, vowelB=3, vowelMorph=0.3, vowelLfoRate=0.05, vowelLfoDepth=0.7, choirAir=0.2, choirTone=1800, choirVibrato=4,
   xyY=0.85, xyX=0.7, granMix=0.35, granPitch=-24, grainSize=0.5, granDensity=7, granSpread=1.2, saturation=4.0,
   lfo1Shape=6, lfo1Rate=0.08, mod1Src=1, mod1Dst=7, mod1Amt=0.3, **reverb(0.3, 0.95, 9.0, 0.7, 0.2)))
P["Frozen Cathedral"] = dict(order=15, category="Pads", desc="A vast, slowly moving pad: shimmer grains at full blend, a breath of choir, a 14-second space. Long attack and release.", p=dict(
   subLevel=0.15, detune=7.0, cutoff=4500, resonance=0.05, filterEnvAmt=0.4, ampAttack=2.0, ampSustain=0.9, ampRelease=6.0, fRelease=6.0,
   ensMix=0.8, granMix=0.4, granPitch=12, grainSize=0.5, granDensity=8, granSpread=1.5, xyX=1.0,
   choirOn=1, xyY=0.3, vowelA=0, vowelB=1, choirAir=0.5, choirTone=9000, saturation=2.0, outputGain=-4.0,
   lfo1Shape=6, lfo1Rate=0.05, lfo2Shape=0, lfo2Rate=0.11, mod1Src=1, mod1Dst=8, mod1Amt=0.7, mod2Src=2, mod2Dst=4, mod2Amt=0.25,
   fxELoCut=90, **delay(7, 0.5, 0.15, route=0, filt=0, tone=0.4), **reverb(0.45, 1.0, 14.0, 0.35, 0.6)))
P["Worn Tape Pad"] = dict(order=16, category="Pads", desc="A pad from an old cassette: wow and flutter, heavy drift, lo-fi grit, rolled-off highs.", p=dict(
   subLevel=0.3, detune=11.0, drift=1.0, cutoff=2200, resonance=0.05, filterEnvAmt=0.4, ampAttack=0.5, ampSustain=0.9, ampRelease=2.5,
   ensMix=0.6, ensRate=0.22, ensDepth=3.8, saturation=9.0, granMix=0.08, xyX=0.5,
   lfo1Shape=6, lfo1Rate=0.6, lfo2Shape=0, lfo2Rate=6.5, mod1Src=1, mod1Dst=3, mod1Amt=0.002, mod2Src=2, mod2Dst=3, mod2Amt=0.0005,
   fxDistOn=1, fxDistType=11, fxDistDrive=0.25, fxDistTone=0.5, fxDistMix=0.35,
   fxELoCut=110, fxEHiCut=5500, fxE1F=400, fxE1G=2.0, fxE1Q=0.8, **reverb(0.2, 0.6, 2.5, 0.7, 0.0)))
P["Pumping Pad"] = dict(order=17, category="Pads", desc="A dance pad that ducks on every beat (the trance gate at 1/4 with a slow attack), synced to the host tempo.", p=dict(
   subLevel=0.3, detune=9.0, cutoff=3000, resonance=0.1, filterEnvAmt=0.6, ampAttack=0.15, ampSustain=1.0, ampRelease=0.9, velSens=0.2,
   ensMix=0.7, granMix=0.1, xyX=0.5, saturation=4.0,
   gateOn=1, gateDiv=0, gateSteps=4, gateDepth=0.75, gateLength=0.85, gateSwing=0.0, gateAttack=100.0, gateRelease=40.0,
   **{f"gateStep{i+1}": 1 for i in range(16)},
   fxCompOn=1, **GLUE, **delay(2, 0.3, 0.12, route=0, filt=3, cut=500), **reverb(0.2, 0.6, 2.5, 0.5, 0.2)))
# What each preset is filed under in the browser, besides its category.
TAGS = {"Solina Strings 77": ("Pop", "Classic"), "Vapor Strings": ("Ambient", "Unique"), "Analog Choir Pad": ("Ambient", "Morphing"),
        "Glass Pad": ("Ambient", "Unique"), "Dark Choir": ("Cinematic", "Morphing"), "Omni Strings 79": ("Pop", "Classic"),
        "Synthex Silk": ("Pop", "Classic"), "Cello Section": ("Cinematic", "Classic"), "Pizzicato Machine": ("Pop", "Classic"),
        "Phased Strings 76": ("Pop", "Classic"), "Analog Brass Swell": ("Cinematic", "Classic"), "Expressive Lead": ("Trance", "Classic"),
        "Angel Choir": ("Cinematic", "Morphing"), "Monk Drone": ("Ambient", "Experimental"), "Frozen Cathedral": ("Ambient", "Experimental"),
        "Worn Tape Pad": ("Ambient", "Unique"), "Pumping Pad": ("House", "Classic")}

def preset_xml(name, d, indent=""):
    vals = dict(base); vals.update(d["p"])
    genre, character = TAGS.get(name, ("", ""))
    head = f'{indent}<JousimiesPreset name="{attr(name)}" category="{attr(d["category"])}"'
    if genre:     head += f' genre="{attr(genre)}"'
    if character: head += f' character="{attr(character)}"'
    head += f' order="{d["order"]}" version="1"' + (f' fxOrder="{d["order_fx"]}"' if "order_fx" in d else '')
    lines = [head, f'{indent}                 description="{attr(d["desc"])}">']
    for k, v in vals.items():
        lines.append(f'{indent}  <Param id="{k}" value="{v}"/>')
    lines.append(f'{indent}</JousimiesPreset>')
    return lines

for name, d in P.items():
    lines = ['<?xml version="1.0" encoding="UTF-8"?>',
             '<!-- Jousimies factory preset. Freeware - free to use, free to share. -->'] + preset_xml(name, d)
    open(os.path.join(out, f"{name}.preset"), "w").write("\n".join(lines) + "\n")

# The bank that is compiled into the plug-in: every preset above, in browser order.
bank = ['<?xml version="1.0" encoding="UTF-8"?>',
        '<!-- Jousimies factory presets. Freeware - free to use, free to share. Written by tools/make_presets.py. -->',
        '<JousimiesBank name="Factory" version="1">']
for name, d in sorted(P.items(), key=lambda kv: kv[1]["order"]):
    bank += preset_xml(name, d, "  ")
bank.append('</JousimiesBank>')
open(os.path.join(out, "Factory.jbank"), "w").write("\n".join(bank) + "\n")
print(len(P))
