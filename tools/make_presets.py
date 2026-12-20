# Usage: python3 tools/make_presets.py Presets
# Writes the factory .preset files (real units; missing parameters use their defaults).
import sys, os
out = sys.argv[1]
base = dict(sawLevel=1.0, subLevel=0.25, detune=6.0, drift=0.5, cutoff=3500, resonance=0.08, keyTrack=0.4, filterEnvAmt=0.8,
   fAttack=0.3, fDecay=0.8, fSustain=0.5, fRelease=1.2, ampAttack=0.25, ampDecay=0.3, ampSustain=0.8, ampRelease=1.0,
   velSens=0.4, ensMix=0.5, ensRate=0.6, ensDepth=2.5, mpeEnabled=1, bendRange=48, masterBend=2, atCutoff=1.5,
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
   ampAttack=0.09, ampSustain=0.85, ampRelease=0.9, velSens=0.3, ensMix=0.7, ensRate=0.62, ensDepth=3.0, xyX=0.3))
P["Vapor Strings"] = dict(order=2, category="Strings", desc="Wide +12 cent detune, heavy tape saturation, slow drift. Faded VHS strings.", p=dict(
   subLevel=0.35, detune=12.0, drift=0.85, cutoff=2600, resonance=0.1, keyTrack=0.3, filterEnvAmt=0.4, fAttack=0.8, fDecay=1.5, fSustain=0.6, fRelease=2.5,
   ampAttack=0.6, ampDecay=0.5, ampSustain=0.9, ampRelease=2.5, velSens=0.2, ensMix=0.6, ensRate=0.42, ensDepth=3.6, atVibrato=12, vibratoRate=4.6,
   spread=0.6, saturation=9.0, outputGain=-2.0, granMix=0.06,
   **reverb(0.2, 0.7, 3.5, 0.6, 0.1), fxELoCut=60))
P["Analog Choir Pad"] = dict(order=3, category="Choir", desc="Formant choir morphing A to O, slow attack, heavy ensemble. Push the XY pad down for strings.", p=dict(
   subLevel=0.2, cutoff=3000, drift=0.5, ampAttack=1.2, ampSustain=0.9, ampRelease=2.5, ensMix=0.9, ensRate=0.55, ensDepth=3.6,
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
P["TEST Trance Gate Strings"] = dict(order=6, category="Feature Tests", desc="Trance gate showcase: 1/16 pattern with swing, synced to the host tempo.", p=dict(
   subLevel=0.3, cutoff=4200, filterEnvAmt=0.5, ampAttack=0.02, ampSustain=1.0, ampRelease=0.4, ensMix=0.7,
   gateOn=1, gateDiv=2, gateSteps=16, gateDepth=1.0, gateLength=0.55, gateSwing=0.12, gateAttack=2.0, gateRelease=35.0,
   **{f"gateStep{i+1}": v for i, v in enumerate([1,0,0.6,1, 0,1,0.6,0, 1,0,0.6,1, 0,0.8,1,0.5])},
   granMix=0.08, xyX=0.5, saturation=4.0,
   fxDlOn=1, fxDlTime=3, fxDlFeed=0.45, fxDlRoute=0, fxDlFilter=3, fxDlCut=400, fxDlRes=0.2, fxDlMix=0.22, **reverb(0.15, 0.6, 2.5, 0.5, 0.2)))
P["TEST Bowshots Melancholy"] = dict(order=7, category="Feature Tests", desc="Bowshots showcase: hold one key - chords swell in through a i-VI-III-VII progression. Hold and Flair are on; hold a minor or major third to change the mood.", p=dict(
   subLevel=0.25, cutoff=2800, ampAttack=0.3, ampSustain=0.9, ampRelease=2.2, ensMix=0.8, ensDepth=3.2,
   choirOn=1, vowelA=0, vowelB=3, vowelMorph=0.3, vowelLfoDepth=0.6, xyY=0.35, granMix=0.15, xyX=0.5,
   bowOn=1, bowPhrase=0, bowRate=1, bowSwell=0.75, bowLegato=1.0, bowOctave=0, bowLatch=1, bowFlair=1, bowSeed=7, saturation=3.0,
   **reverb(0.3, 0.85, 5.0, 0.5, 0.35)))
P["TEST Mod Matrix Motion"] = dict(order=8, category="Feature Tests", desc="Mod matrix showcase: synced LFOs on cutoff, vowel and grain position; mod env pitch swoop; pressure / slide per note.", p=dict(
   cutoff=1800, resonance=0.15, filterEnvAmt=0.3, ampAttack=0.4, ampRelease=1.8, ensMix=0.6,
   choirOn=1, xyY=0.5, granMix=0.25, xyX=0.6, vowelLfoDepth=0.0,
   lfo1Shape=1, lfo1Sync=1, lfo1Div=3, lfo2Shape=5, lfo2Sync=1, lfo2Div=6,
   modEnvA=0.001, modEnvD=0.35, modEnvS=0.0, modEnvR=0.3,
   mod1Src=1, mod1Dst=1, mod1Amt=0.35, mod2Src=1, mod2Dst=7, mod2Amt=0.9, mod3Src=2, mod3Dst=8, mod3Amt=0.5,
   mod4Src=3, mod4Dst=3, mod4Amt=-0.04, mod5Src=5, mod5Dst=1, mod5Amt=0.3, mod6Src=6, mod6Dst=4, mod6Amt=0.4,
   fxPhOn=1, fxPhRate=0.2, fxPhDepth=0.7, fxPhFeed=0.5, fxPhMix=0.4))
P["TEST FX Chain"] = dict(order=9, category="Feature Tests", desc="FX showcase: tape distortion, Jove 4 chorus, phaser, EQ and glue compressor, then ping-pong delay and an airy reverb - in a custom order (see the FX page).", order_fx=pack([0, 2, 1, 6, 5, 3, 4]), p=dict(
   subLevel=0.25, cutoff=3800, ampAttack=0.15, ampSustain=0.9, ampRelease=1.6, ensMix=0.5, granMix=0.1, saturation=2.0, outputGain=-1.0,
   fxDistOn=1, fxDistType=4, fxDistDrive=0.35, fxDistTone=0.7, fxDistMix=0.6,
   fxChOn=1, fxChType=4, fxChRate=0.5, fxChDepth=0.5, fxChMix=0.5,
   fxPhOn=1, fxPhRate=0.15, fxPhDepth=0.6, fxPhFeed=0.3, fxPhPan=0.0, fxPhMix=0.3,
   fxELoCut=80, fxE1F=300, fxE1G=-3.0, fxE1Q=1.0, fxEHiF=8000, fxEHiG=3.0,
   fxCompOn=1, **GLUE,
   fxDlOn=1, fxDlTime=5, fxDlFeed=0.4, fxDlRoute=0, fxDlFilter=1, fxDlCut=3000, fxDlRes=0.2, fxDlMix=0.25,
   **reverb(0.3, 0.75, 4.0, 0.45, 0.4)))
P["TEST Bowshots Dark Pulse"] = dict(order=10, category="Feature Tests", desc="Bowshots showcase: a swung, syncopated i - bII push in Phrygian that locks to the song. Press Play in your DAW and hold a key.", p=dict(
   subLevel=0.35, cutoff=2200, resonance=0.12, filterEnvAmt=1.2, fAttack=0.01, fDecay=0.35, fSustain=0.4, ampAttack=0.01, ampDecay=0.4, ampSustain=0.8, ampRelease=0.35,
   ensMix=0.6, granMix=0.05, saturation=4.0,
   bowOn=1, bowPhrase=2, bowRate=1, bowSwell=0.15, bowLegato=0.9, bowFlair=1, bowSeed=3,
   fxDistOn=1, fxDistType=0, fxDistDrive=0.3, fxDistTone=0.6, fxDistMix=0.35,
   fxDlOn=1, fxDlTime=3, fxDlFeed=0.35, fxDlRoute=0, fxDlFilter=3, fxDlCut=500, fxDlMix=0.2, **reverb(0.18, 0.6, 2.5, 0.6, 0.3)))
for name, d in P.items():
    vals = dict(base); vals.update(d["p"])
    lines = ['<?xml version="1.0" encoding="UTF-8"?>',
             '<!-- Jousimies factory preset. Freeware - free to use, free to share. -->',
             f'<JousimiesPreset name="{name}" category="{d["category"]}" order="{d["order"]}" version="1"' + (f' fxOrder="{d["order_fx"]}"' if "order_fx" in d else ''),
             f'                 description="{d["desc"]}">']
    for k, v in vals.items():
        lines.append(f'  <Param id="{k}" value="{v}"/>')
    lines.append('</JousimiesPreset>')
    open(os.path.join(out, f"{name}.preset"), "w").write("\n".join(lines) + "\n")
print(len(P))
