/*
  ==============================================================================
    Jousimies - Parameters.cpp
  ==============================================================================
*/
#include "Parameters.h"

namespace jousimies
{

namespace
{
    using Range = juce::NormalisableRange<float>;
    using Attr  = juce::AudioParameterFloatAttributes;

    Range skewed (float lo, float hi, float centre, float step = 0.0f)
    {
        Range r (lo, hi, step);
        r.setSkewForCentre (centre);
        return r;
    }

    // Values can be typed (click a knob's read-out, double-click a number field). What is typed
    // may have a unit or not, and a comma for the decimal point. "nan" and "inf" are numbers to
    // the one that reads the text: here they are words like any other, and count as nothing.
    float typedNumber (const juce::String& text)
    {
        const float v = text.replaceCharacter (',', '.').trimStart().getFloatValue();
        return std::isfinite (v) ? v : 0.0f;
    }

    Attr withLabel (const juce::String& label, int decimals = 2)
    {
        return Attr().withLabel (label)
                     .withStringFromValueFunction ([decimals, label] (float v, int)
                     {
                         return label.isEmpty() ? juce::String (v, decimals) : juce::String (v, decimals) + " " + label;
                     })
                     .withValueFromStringFunction ([] (const juce::String& t) { return typedNumber (t); });
    }

    Attr seconds()
    {
        return Attr().withLabel ("s").withStringFromValueFunction ([] (float v, int)
        {
            return v < 1.0f ? juce::String (juce::roundToInt (v * 1000.0f)) + " ms"
                            : juce::String (v, 2) + " s";
        })
        .withValueFromStringFunction ([] (const juce::String& t)
        {
            const float v = typedNumber (t);
            const auto lower = t.toLowerCase();
            if (lower.contains ("ms")) return v * 0.001f;
            if (lower.containsChar ('s')) return v;
            return v > 30.0f ? v * 0.001f : v;      // a bare number: 250 means ms, 2.5 means seconds
        });
    }

    Attr hertz()
    {
        return Attr().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
        {
            return v < 10.0f   ? juce::String (v, 2) + " Hz"
                 : v < 100.0f  ? juce::String (v, 1) + " Hz"
                 : v < 1000.0f ? juce::String (juce::roundToInt (v)) + " Hz"
                               : juce::String (v / 1000.0f, 2) + " kHz";
        })
        .withValueFromStringFunction ([] (const juce::String& t)
        {
            return typedNumber (t) * (t.toLowerCase().containsChar ('k') ? 1000.0f : 1.0f);
        });
    }

    Attr percent()
    {
        return Attr().withLabel ("%").withStringFromValueFunction ([] (float v, int)
        {
            return juce::String (juce::roundToInt (v * 100.0f)) + " %";
        })
        .withValueFromStringFunction ([] (const juce::String& t) { return typedNumber (t) * 0.01f; });
    }

    /** A percentage with a word after it for where on the knob it is ("55 %  Violas"). */
    Attr named (std::vector<std::pair<float, juce::String>> upTo)
    {
        return Attr().withLabel ("%").withStringFromValueFunction ([upTo] (float v, int)
        {
            juce::String name;
            for (auto& [limit, n] : upTo) { name = n; if (v <= limit) break; }
            return juce::String (juce::roundToInt (v * 100.0f)) + " %  " + name;
        })
        .withValueFromStringFunction ([] (const juce::String& t) { return typedNumber (t) * 0.01f; });
    }

    /** Exponential range (TapparSAW's "Log" kind): value = lo * (hi / lo) ^ normalised. */
    Range logRange (float lo, float hi)
    {
        return Range (lo, hi,
                      [] (float a, float b, float n) { return a * std::pow (b / a, n); },
                      [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); },
                      [] (float a, float b, float v) { return juce::jlimit (a, b, v); });
    }

    Attr fxAttr (const dsp::fx::FxParamInfo& info)
    {
        const juce::String unit (info.unit);
        if (unit == "%")  return info.kind == dsp::fx::FxKind::bipolar
                                   ? Attr().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return std::abs (v) < 0.005f ? juce::String ("C") : (v < 0 ? "L " : "R ") + juce::String (juce::roundToInt (std::abs (v) * 100.0f)); })
                                           .withValueFromStringFunction ([] (const juce::String& t)
                                           {
                                               const auto u = t.trim().toUpperCase();
                                               if (u.startsWithChar ('C')) return 0.0f;
                                               const float v = std::abs (typedNumber (u.trimCharactersAtStart ("LR "))) * 0.01f;
                                               return u.startsWithChar ('L') || u.startsWithChar ('-') ? -v : v;
                                           })
                                   : percent();
        if (unit == "Hz") return hertz();
        if (unit == "ms") return Attr().withLabel ("ms").withStringFromValueFunction ([] (float v, int) { return v < 10.0f ? juce::String (v, 1) + " ms" : v < 1000.0f ? juce::String (juce::roundToInt (v)) + " ms" : juce::String (v / 1000.0f, 2) + " s"; })
                                 .withValueFromStringFunction ([] (const juce::String& t) { const auto l = t.toLowerCase(); return typedNumber (t) * (l.containsChar ('s') && ! l.contains ("ms") ? 1000.0f : 1.0f); });
        if (unit == "s")  return Attr().withLabel ("s").withStringFromValueFunction ([] (float v, int) { return juce::String (v, v < 10.0f ? 2 : 1) + " s"; })
                                 .withValueFromStringFunction ([] (const juce::String& t) { return typedNumber (t) * (t.toLowerCase().contains ("ms") ? 0.001f : 1.0f); });
        if (unit == ":1") return Attr().withLabel (":1").withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + ":1"; })
                                 .withValueFromStringFunction ([] (const juce::String& t) { return typedNumber (t); });
        if (unit == "dB") return withLabel ("dB", 1);
        return withLabel ("", 2);
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace ParamIDs;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    int since = 1;   // JUCE's version hint: Logic lists the parameters by it, so later ones stand behind the released. 1 up to 1.3.0, 2 for 1.4.0. Never change that of a released one
    auto addFloat = [&p, &since] (const juce::String& id, const juce::String& name, Range range, float def, Attr attr)
    {
        p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, since }, name, range, def, std::move (attr)));
    };

    // ---- Engine A: oscillators ----------------------------------------------------
    addFloat (sawLevel, "Saw Level",   Range (0.0f, 1.0f),  1.0f,  percent());
    addFloat (subLevel, "Sub Level",   Range (0.0f, 1.0f),  0.3f,  percent());
    addFloat (detune,   "Detune",      Range (0.0f, 12.0f), 6.0f,  withLabel ("cents", 1));
    addFloat (drift,    "Drift",       Range (0.0f, 1.0f),  0.5f,  percent());

    // ---- Engine A: filter ---------------------------------------------------------
    addFloat (cutoff,       "Cutoff",       skewed (40.0f, 18000.0f, 1500.0f), 3500.0f, hertz());
    addFloat (resonance,    "Resonance",    Range (0.0f, 0.2f),  0.08f, withLabel ("", 3));
    addFloat (keyTrack,     "Key Track",    Range (0.0f, 1.0f),  0.4f,  percent());
    addFloat (filterEnvAmt, "Filter Env",   Range (0.0f, 5.0f),  1.0f,  withLabel ("oct", 2));
    addFloat (fAttack,      "Filter Attack",  skewed (0.005f, 5.0f, 0.4f), 0.3f, seconds());
    addFloat (fDecay,       "Filter Decay",   skewed (0.01f,  5.0f, 0.6f), 0.8f, seconds());
    addFloat (fSustain,     "Filter Sustain", Range (0.0f, 1.0f), 0.5f, percent());
    addFloat (fRelease,     "Filter Release", skewed (0.05f,  8.0f, 1.2f), 1.2f, seconds());

    // ---- Engine A: amp ------------------------------------------------------------
    // The brief asks for attack 80-800 ms and release 0.4-2 s on string patches;
    // the knob ranges are wider so pads (4 s release) and plucks also work.
    addFloat (ampAttack,  "Attack",   skewed (0.005f, 5.0f, 0.4f), 0.25f, seconds());
    addFloat (ampDecay,   "Decay",    skewed (0.01f,  5.0f, 0.6f), 0.3f,  seconds());
    addFloat (ampSustain, "Sustain",  Range (0.0f, 1.0f), 0.8f, percent());
    addFloat (ampRelease, "Release",  skewed (0.05f,  8.0f, 1.2f), 1.0f,  seconds());
    addFloat (velSens,    "Velocity", Range (0.0f, 1.0f), 0.4f, percent());

    // ---- Engine B: BBD ensemble ---------------------------------------------------
    addFloat (ensMix,   "Ensemble Mix",   Range (0.0f, 1.0f), 0.5f, percent());
    addFloat (ensRate,  "Ensemble Rate",  skewed (0.05f, 1.2f, 0.4f), 0.4f, withLabel ("Hz", 2));
    addFloat (ensDepth, "Ensemble Depth", Range (1.0f, 4.0f), 2.5f, withLabel ("ms", 2));

    // ---- Per-note expression ------------------------------------------------------
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { mpeEnabled, 1 }, "MPE", true));
    p.push_back (std::make_unique<juce::AudioParameterInt>  (juce::ParameterID { bendRange, 1 },  "Per-Note Bend Range", 1, 48, 48,
                                                             juce::AudioParameterIntAttributes().withLabel ("st")));
    p.push_back (std::make_unique<juce::AudioParameterInt>  (juce::ParameterID { masterBend, 1 }, "Master Bend Range", 0, 24, 2,
                                                             juce::AudioParameterIntAttributes().withLabel ("st")));
    addFloat (atCutoff,     "AT > Cutoff",    Range (0.0f, 4.0f),  1.5f,  withLabel ("oct", 2));
    addFloat (atVibrato,    "AT > Vibrato",   Range (0.0f, 50.0f), 15.0f, withLabel ("cents", 1));
    addFloat (timbreCutoff, "Slide > Cutoff", Range (0.0f, 3.0f),  1.0f,  withLabel ("oct", 2));
    addFloat (vibratoRate,  "Vibrato Rate",   Range (3.0f, 8.0f),  5.0f,  withLabel ("Hz", 2));

    // ---- Engine C: granular pad send ----------------------------------------------
    addFloat (granMix,     "Granular Mix",     Range (0.0f, 0.4f),   0.15f, percent());
    addFloat (grainSize,   "Grain Size",       Range (0.2f, 0.5f),   0.35f, seconds());
    addFloat (granPitch,   "Granular Pitch",   Range (-24.0f, 12.0f, 1.0f), -12.0f, withLabel ("st", 0));
    addFloat (granDensity, "Granular Density", Range (2.0f, 8.0f),   6.0f,  withLabel ("x", 1));
    addFloat (granSpread,  "Granular Drift",   Range (0.1f, 1.5f),   0.6f,  seconds());

    // ---- Engine C: formant choir --------------------------------------------------
    juce::StringArray vowels;
    for (auto* n : dsp::kVowelNames) vowels.add (n);
    p.push_back (std::make_unique<juce::AudioParameterBool>   (juce::ParameterID { choirOn, 1 }, "Choir", false));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { vowelA, 1 },  "Vowel A", vowels, 0));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { vowelB, 1 },  "Vowel B", vowels, 3));
    addFloat (vowelMorph,    "Vowel Morph",     Range (0.0f, 1.0f),    0.5f,  percent());
    addFloat (vowelLfoRate,  "Vowel LFO Rate",  Range (0.05f, 0.2f),   0.1f,  withLabel ("Hz", 3));
    addFloat (vowelLfoDepth, "Vowel LFO Depth", Range (0.0f, 1.0f),    0.5f,  percent());
    addFloat (choirAir,      "Choir Air",       Range (0.0f, 1.0f),    0.35f, percent());
    addFloat (choirTone,     "Choir Tone",      skewed (1000.0f, 12000.0f, 4000.0f), 6000.0f, hertz());
    addFloat (choirVibrato,  "Choir Vibrato",   Range (0.0f, 20.0f),   8.0f,  withLabel ("cents", 1));

    // ---- XY pad -------------------------------------------------------------------
    addFloat (xyX, "XY Ensemble-Granular", Range (0.0f, 1.0f), 0.5f, percent());
    addFloat (xyY, "XY Strings-Choir",     Range (0.0f, 1.0f), 0.5f, percent());

    // ---- Modulation ---------------------------------------------------------------
    juce::StringArray shapes, divisions, sources, dests;
    for (auto* n : dsp::kLfoShapeNames)  shapes.add (n);
    for (auto* n : dsp::kLfoSyncNames)   divisions.add (n);
    for (auto* n : dsp::kModSourceNames) sources.add (n);
    for (auto* n : dsp::kModDestNames)   dests.add (n);

    for (int i = 0; i < 2; ++i)
    {
        const juce::String prefix = "LFO " + juce::String (i + 1) + " ";
        p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { lfoShape (i), 1 }, prefix + "Shape", shapes, 0));
        p.push_back (std::make_unique<juce::AudioParameterFloat>  (juce::ParameterID { lfoRate (i), 1 },  prefix + "Rate",
                                                                   skewed (0.01f, 20.0f, 1.0f), i == 0 ? 0.2f : 2.0f, withLabel ("Hz", 2)));
        p.push_back (std::make_unique<juce::AudioParameterBool>   (juce::ParameterID { lfoSync (i), 1 },  prefix + "Sync", false));
        p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { lfoDiv (i), 1 },   prefix + "Division", divisions, 3));
    }

    addFloat (modEnvA, "Mod Env Attack",  skewed (0.001f, 8.0f, 0.5f), 0.5f, seconds());
    addFloat (modEnvD, "Mod Env Decay",   skewed (0.01f,  8.0f, 1.0f), 1.0f, seconds());
    addFloat (modEnvS, "Mod Env Sustain", Range (0.0f, 1.0f), 0.0f, percent());
    addFloat (modEnvR, "Mod Env Release", skewed (0.01f,  8.0f, 1.0f), 1.0f, seconds());

    for (int i = 0; i < dsp::kNumModSlots; ++i)
    {
        const juce::String prefix = "Mod " + juce::String (i + 1) + " ";
        p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { modSrc (i), 1 }, prefix + "Source", sources, 0));
        p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { modDst (i), 1 }, prefix + "Destination", dests, 0));
        addFloat (modAmt (i), prefix + "Amount", Range (-1.0f, 1.0f), 0.0f, percent());
    }

    // ---- Trance gate ---------------------------------------------------------------
    juce::StringArray gateDivs, bowRates, bowKeys, bowScales, flairPositions;
    for (auto* n : dsp::kGateDivisionNames) gateDivs.add (n);
    for (auto* n : dsp::kBowSpeedNames)     bowRates.add (n);
    for (auto* n : dsp::kBowKeyNames)       bowKeys.add (n);
    bowScales.add ("As written");
    for (auto* n : dsp::kBowScaleNames)     bowScales.add (n);
    for (auto* n : dsp::kFlairPositions)    flairPositions.add (n);

    p.push_back (std::make_unique<juce::AudioParameterBool>   (juce::ParameterID { gateOn, 1 },  "Gate", false));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { gateDiv, 1 }, "Gate Rate", gateDivs, 2));
    p.push_back (std::make_unique<juce::AudioParameterInt>    (juce::ParameterID { gateSteps, 1 }, "Gate Steps", 1, dsp::kGateMaxSteps, 16));
    addFloat (gateDepth,   "Gate Depth",   Range (0.0f, 1.0f),     1.0f,  percent());
    addFloat (gateLength,  "Gate Length",  Range (0.05f, 1.0f),    0.6f,  percent());
    addFloat (gateSwing,   "Gate Swing",   Range (0.0f, 0.5f),     0.0f,  percent());
    addFloat (gateAttack,  "Gate Attack",  skewed (0.5f, 100.0f, 8.0f),  3.0f,  withLabel ("ms", 1));
    addFloat (gateRelease, "Gate Release", skewed (1.0f, 500.0f, 50.0f), 40.0f, withLabel ("ms", 1));
    {
        const float defaults[] = { 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0 };
        for (int i = 0; i < dsp::kGateMaxSteps; ++i)
            addFloat (gateStep (i), "Gate Step " + juce::String (i + 1), Range (0.0f, 1.0f), defaults[i], percent());
    }

    // ---- Bowshots -----------------------------------------------------------------
    p.push_back (std::make_unique<juce::AudioParameterBool>   (juce::ParameterID { bowOn, 1 },     "Bowshots", false));
    // The phrase by its number in the library. The parameter has room for 4,096, so the library
    // can grow at its end without moving a phrase's place in a host's automation.
    p.push_back (std::make_unique<juce::AudioParameterInt>    (juce::ParameterID { bowPhrase, 1 }, "Bowshots Phrase", 0, dsp::kBowPhraseSlots - 1, 0,
                     juce::AudioParameterIntAttributes()
                         .withStringFromValueFunction ([] (int v, int) { return v >= 0 && v < dsp::kNumBowPhrases ? juce::String (dsp::kBowPhrases[v].name) : juce::String ("-"); })
                         .withValueFromStringFunction ([] (const juce::String& text)
                         {
                             for (int i = 0; i < dsp::kNumBowPhrases; ++i)
                                 if (text.trim().equalsIgnoreCase (dsp::kBowPhrases[i].name)) return i;
                             return juce::jlimit (0, dsp::kNumBowPhrases - 1, text.getIntValue());
                         })));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { bowRate, 1 },   "Bowshots Speed", bowRates, 1));
    addFloat (bowSwell,  "Bowshots Swell",  Range (0.0f, 1.0f),   0.6f,  percent());
    addFloat (bowLegato, "Bowshots Length", Range (0.25f, 1.25f), 0.95f, percent());
    p.push_back (std::make_unique<juce::AudioParameterInt>    (juce::ParameterID { bowOctave, 1 }, "Bowshots Octave", -2, 2, 0));
    p.push_back (std::make_unique<juce::AudioParameterBool>   (juce::ParameterID { bowLatch, 1 },  "Bowshots Hold", false));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { bowKey, 1 },    "Bowshots Key", bowKeys, 0));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { bowScale, 1 },  "Bowshots Scale", bowScales, 0));
    p.push_back (std::make_unique<juce::AudioParameterInt>    (juce::ParameterID { bowSwing, 1 },  "Bowshots Swing", -1, 100, -1,
                     juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return v < 0 ? juce::String ("As written") : juce::String (v) + " %"; })));
    p.push_back (std::make_unique<juce::AudioParameterBool>   (juce::ParameterID { bowLoose, 1 },  "Bowshots Loose", false));
    p.push_back (std::make_unique<juce::AudioParameterBool>   (juce::ParameterID { bowFlair, 1 },  "Bowshots Flair", false));
    p.push_back (std::make_unique<juce::AudioParameterInt>    (juce::ParameterID { bowSeed, 1 },   "Bowshots Flair Seed", 1, 9999, 1));
    {
        const dsp::BowSettings defaults;
        for (int i = 0; i < 4; ++i)
        {
            const juce::String part = juce::String ("Bowshots ") + dsp::kFlairParts[i];
            const auto& d = defaults.part[i];
            p.push_back (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { bowFlairEvery (i), 1 }, part + " Every", 0, 8, (int) d.every,
                             juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return v == 0 ? juce::String ("Never") : v == 1 ? juce::String ("Every bar") : juce::String (v) + " bars"; })));
            p.push_back (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { bowFlairLen (i), 1 }, part + " Length", 1, 16, (int) d.len,
                             juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return juce::String (v) + "/16"; })));
            p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { bowFlairPos (i), 1 }, part + " Position", flairPositions, (int) d.pos));
            p.push_back (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { bowFlairAmt (i), 1 }, part + " Amount", 0, 100, (int) d.amount,
                             juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return juce::String (v) + " %"; })));
        }
    }

    // ---- FX suite (ported from TapparSAW; table in DSP/FxParams.h) ----------------
    for (int f = 0; f < dsp::fx::kNumFx; ++f)
        if (f != dsp::fx::FxEq)
            p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { dsp::fx::kFxOnIds[f], 1 },
                                                                     juce::String (dsp::fx::kFxNames[f]) + " On", false));
    auto addFx = [&] (int i)
    {
        const auto& info = dsp::fx::kFxParams[i];
        const juce::ParameterID pid { info.id, 1 };
        if (info.choices == dsp::fx::kOffOnNames)
        {
            p.push_back (std::make_unique<juce::AudioParameterBool> (pid, info.name, info.def > 0.5f));
        }
        else if (info.kind == dsp::fx::FxKind::choice)
        {
            juce::StringArray names;
            for (int c = 0; c <= (int) info.hi && info.choices[c] != nullptr; ++c) names.add (info.choices[c]);
            p.push_back (std::make_unique<juce::AudioParameterChoice> (pid, info.name, names, (int) info.def));
        }
        else
        {
            const Range range = info.kind == dsp::fx::FxKind::log ? logRange (info.lo, info.hi) : Range (info.lo, info.hi);
            addFloat (info.id, info.name, range, info.def, fxAttr (info));
        }
    };
    for (int i = 0; i < dsp::fx::kNumFxParamsV1; ++i)
        addFx (i);

    // ---- Master -------------------------------------------------------------------
    addFloat (spread,     "Stereo Spread", Range (0.0f, 1.0f),    0.3f, percent());
    addFloat (saturation, "Saturation",    Range (0.0f, 12.0f),   2.5f, withLabel ("", 1));   // an amount, 0 to 12 (it was dB of drive up to 0.3.1)
    addFloat (outputGain, "Output",        Range (-24.0f, 6.0f),  0.0f, withLabel ("dB", 1));

    // ==== Added in 0.4.0. From here on, new parameters only ever go at the END: FL Studio ====
    // ==== stores automation and controller links by a parameter's position in this list.  ====
    for (int i = dsp::fx::kNumFxParamsV1; i < dsp::fx::kNumFxParams; ++i)
        addFx (i);
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { vowelEnvSrc, 1 }, "Vowel Envelope",
                                                               juce::StringArray { "Off", "Filter Env", "Volume Env", "Mod Env" }, 0));
    addFloat (vowelEnvAmt, "Vowel Envelope Amount", Range (-1.0f, 1.0f), 0.5f, percent());

    // Envelope bends: 0 is the analog shape, +100 % moves early, -100 % moves late.
    {
        const char* const envName[] = { "Amp", "Filter", "Mod Env" };
        const char* const segName[] = { "Attack", "Decay", "Release" };
        for (int e = 0; e < 3; ++e)
            for (int g = 0; g < 3; ++g)
                addFloat (envCurve (e, g), juce::String (envName[e]) + " " + segName[g] + " Curve", Range (-1.0f, 1.0f), 0.0f, percent());
    }

    // The Strings panel (the defaults leave sounds from 0.3.x as they were)
    addFloat (strSection, "Strings Section",    Range (0.0f, 1.0f), 0.5f, named ({ { 0.08f, "Solo" }, { 0.4f, "Duo" }, { 0.62f, "Desk" }, { 0.85f, "Section" }, { 1.0f, "Full" } }));
    addFloat (strBow,     "Strings Bow",        Range (0.0f, 1.0f), 0.0f, named ({ { 0.05f, "Off" }, { 0.35f, "Soft" }, { 0.7f, "Firm" }, { 1.0f, "Hard" } }));
    addFloat (strBody,    "Strings Body",       Range (0.0f, 1.0f), 0.0f, named ({ { 0.05f, "Off" }, { 0.35f, "Light" }, { 0.7f, "Wood" }, { 1.0f, "Full" } }));
    addFloat (strBright,  "Strings Brightness", Range (0.0f, 1.0f), 0.5f, named ({ { 0.25f, "Fingerboard" }, { 0.42f, "Soft" }, { 0.58f, "Natural" }, { 0.78f, "Bright" }, { 1.0f, "Bridge" } }));
    addFloat (strSize,    "Strings Size",       Range (0.0f, 1.0f), 0.5f, named ({ { 0.2f, "Small" }, { 0.45f, "Violins" }, { 0.68f, "Violas" }, { 0.9f, "Cellos" }, { 1.0f, "Basses" } }));
    addFloat (strVibrato, "Strings Vibrato",    Range (0.0f, 1.0f), 0.0f, named ({ { 0.03f, "Off" }, { 0.35f, "Light" }, { 0.7f, "Warm" }, { 1.0f, "Wide" } }));

    // ==== Added in 0.5.0: the Voices engine (the defaults leave every older sound as it was) ====
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { choirEngine, 1 }, "Choir Engine",
                                                               juce::StringArray { "Classic", "Voices" }, 0));
    p.push_back (std::make_unique<juce::AudioParameterInt>    (juce::ParameterID { voiceSingers, 1 }, "Voices Singers", 1, dsp::VoicesNote::kMaxSingers, 4));
    addFloat (voiceEffort, "Voices Effort", Range (0.0f, 1.0f), 0.5f, named ({ { 0.15f, "Whisper" }, { 0.38f, "Soft" }, { 0.62f, "Sung" }, { 0.85f, "Strong" }, { 1.0f, "Shout" } }));
    addFloat (voiceBreath, "Voices Breath", Range (0.0f, 1.0f), 0.3f, percent());
    addFloat (voiceHuman,  "Voices Human",  Range (0.0f, 1.0f), 0.5f, named ({ { 0.2f, "Tight" }, { 0.6f, "Choir" }, { 0.85f, "Loose" }, { 1.0f, "Crowd" } }));
    addFloat (voiceSize,   "Voices Size",   Range (-1.0f, 1.0f), 0.0f, named ({ { -0.6f, "Giants" }, { -0.2f, "Men" }, { 0.2f, "Mixed" }, { 0.6f, "Women" }, { 1.0f, "Children" } }));
    {
        juce::StringArray consonants;
        for (auto* n : dsp::kConsonantNames) consonants.add (n);
        p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { voiceConsonant, 1 }, "Voices Consonant", consonants, 0));
    }
    addFloat (voiceConStrength, "Voices Consonant Strength", Range (0.0f, 1.0f), 0.7f, percent());
    {
        juce::StringArray who;
        for (auto* n : dsp::kVoiceGenderNames) who.add (n);
        p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { voiceGender, 1 }, "Voices Male / Female", who, 0));
    }
    addFloat (voiceMouth, "Voices Mouth", Range (0.0f, 1.0f), 0.5f, named ({ { 0.15f, "Closed" }, { 0.4f, "Covered" }, { 0.6f, "Natural" }, { 0.85f, "Open" }, { 1.0f, "Wide" } }));
    addFloat (voiceVibVar, "Voices Vibrato Variation", Range (0.0f, 1.0f), 0.5f, percent());
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { voiceQuality, 1 }, "Voices Quality", juce::StringArray { "Eco", "Normal", "High" }, 1));

    // ==== The Acoustic engine (the defaults leave every older sound as it was: String Engine is Classic) ====
    auto addChoice = [&p] (const juce::String& id, const juce::String& name, const char* const* words, int count, int def)
    {
        juce::StringArray list;
        for (int i = 0; i < count; ++i) list.add (juce::String::fromUTF8 (words[i]));
        p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, list, def));
    };
    static const char* const engines[] = { "Classic", "Acoustic" };
    static const char* const quality[] = { "Eco", "Normal", "High" };
    addChoice (stringEngine, "String Engine", engines, 2, 0);
    p.push_back (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { acPlayers, 1 }, "Acoustic Players", 1, dsp::AcousticNote::kMaxPlayers, 4));
    addFloat (acBow,      "Acoustic Bow",      Range (0.0f, 1.0f),  0.55f, named ({ { 0.2f, "Airy" }, { 0.42f, "Soft" }, { 0.65f, "Natural" }, { 0.85f, "Firm" }, { 1.0f, "Hard" } }));
    addFloat (acPosition, "Acoustic Position", Range (0.0f, 1.0f),  0.5f,  named ({ { 0.25f, "Fingerboard" }, { 0.42f, "Soft" }, { 0.58f, "Natural" }, { 0.78f, "Bright" }, { 1.0f, "Bridge" } }));
    addFloat (acVibrato,  "Acoustic Vibrato",  Range (0.0f, 1.0f),  0.5f,  named ({ { 0.03f, "Off" }, { 0.35f, "Light" }, { 0.7f, "Warm" }, { 1.0f, "Wide" } }));
    addFloat (acHuman,    "Acoustic Human",    Range (0.0f, 1.0f),  0.5f,  named ({ { 0.02f, "As one" }, { 0.25f, "Tight" }, { 0.6f, "Section" }, { 0.85f, "Loose" }, { 1.0f, "Crowd" } }));
    addFloat (acSize,     "Acoustic Size",     Range (-1.0f, 1.0f), 0.0f,  named ({ { -0.6f, "Tiny" }, { -0.2f, "Small" }, { 0.2f, "Natural" }, { 0.6f, "Large" }, { 1.0f, "Giant" } }));
    addFloat (acMute,     "Acoustic Mute",     Range (0.0f, 1.0f),  0.0f,  named ({ { 0.03f, "Off" }, { 0.6f, "Veiled" }, { 1.0f, "Muted" } }));
    addFloat (acRosin,    "Acoustic Rosin",    Range (0.0f, 1.0f),  0.5f,  named ({ { 0.03f, "None" }, { 0.35f, "Clean" }, { 0.65f, "Natural" }, { 1.0f, "Rough" } }));
    addFloat (acMachine,  "Acoustic Machine",  Range (0.0f, 1.0f),  0.0f,  percent());
    addChoice (acArticulation, "Acoustic Articulation", dsp::kAcousticArticulationNames, (int) dsp::AcousticArticulation::count, 0);
    addChoice (acFrill,        "Acoustic Frill",        dsp::kAcousticFrillNames,        (int) dsp::AcousticFrill::count, 0);
    addFloat (acFrillAmount, "Acoustic Frill Amount", Range (0.0f, 1.0f), 0.5f, percent());
    addChoice (acInstrument,   "Acoustic Instrument",   dsp::kAcousticInstrumentNames,   (int) dsp::AcousticInstrument::count, 0);
    addChoice (acQuality,      "Acoustic Quality",      quality, 3, 1);
    addFloat (acMovement, "Acoustic Movement", Range (0.0f, 1.0f), 0.5f, named ({ { 0.02f, "Still" }, { 0.35f, "Calm" }, { 0.65f, "Natural" }, { 1.0f, "Restless" } }));
    addFloat (acTexture,  "Acoustic Texture",  Range (0.0f, 1.0f), 0.5f, named ({ { 0.02f, "Smooth" }, { 0.35f, "Fine" }, { 0.65f, "Natural" }, { 1.0f, "Gritty" } }));
    addChoice (acStrings,      "Acoustic Strings",      dsp::kAcousticStringSetNames,    (int) dsp::AcousticStringSet::count, 0);
    addChoice (acViolin,       "Acoustic Violin",       dsp::kAcousticViolinNames,       (int) dsp::AcousticViolin::count, 0);
    addFloat (acSolo,     "Acoustic Solo",     Range (0.0f, 1.0f), 0.0f, percent());
    // (short strokes only: how long they sound, and how much of the wooden box is heard in them)
    addFloat (acLength,   "Acoustic Length",   Range (0.0f, 1.0f), 0.5f, named ({ { 0.15f, "Clipped" }, { 0.4f, "Short" }, { 0.6f, "Natural" }, { 0.85f, "Long" }, { 1.0f, "Ringing" } }));
    addFloat (acKnock,    "Acoustic Knock",    Range (0.0f, 1.0f), 0.5f, named ({ { 0.03f, "None" }, { 0.35f, "Light" }, { 0.65f, "Natural" }, { 0.85f, "Strong" }, { 1.0f, "Heavy" } }));
    // (held notes only: how many more players sit behind those of Players, and how much of everybody is heard from the stage)
    auto addMore = [&p] (const juce::String& id, const juce::String& name, int most)
    {
        p.push_back (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { id, 1 }, name, 0, most, 0,
                     juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return v == 0 ? juce::String ("Off") : "+" + juce::String (v); })
                                                        .withValueFromStringFunction ([] (const juce::String& t) { return juce::roundToInt (typedNumber (t)); })));
    };
    addMore (acSection, "Acoustic Section", dsp::SectionPlayers::kMost);
    addFloat (acStage,    "Acoustic Stage",    Range (0.0f, 1.0f), 0.0f, named ({ { 0.03f, "Close" }, { 0.45f, "Near" }, { 0.85f, "On stage" }, { 1.0f, "Far" } }));

    // ==== Added in 0.7.0: the choir of the Voices engine (at nothing every older sound is as it was) ====
    addMore (voiceSection, "Voices Section", dsp::ChoirNote::kMaxBehind);
    addFloat (voiceStage, "Voices Stage", Range (0.0f, 1.0f), 0.0f, named ({ { 0.03f, "Close" }, { 0.45f, "Near" }, { 0.85f, "On stage" }, { 1.0f, "Far" } }));
    addFloat (voiceNose,  "Voices Nose",  Range (0.0f, 1.0f), 0.0f, named ({ { 0.03f, "Shut" }, { 0.45f, "A little" }, { 0.85f, "Nasal" }, { 1.0f, "Through the nose" } }));
    // (which singers take a note when all three are at nothing: those a song was made with. It has no control in the window)
    static const char* const models[] = { "0.6", "0.7" };
    addChoice (voiceModel, "Voices Model", models, 2, 0);

    // ==== Added in 0.8.0: the short chants of that choir (at None every older sound is as it was) ====
    static const std::array<const char*, (size_t) dsp::kNumChants + 1> chants = []
    {
        std::array<const char*, (size_t) dsp::kNumChants + 1> names { "None" };
        for (int i = 0; i < dsp::kNumChants; ++i) names[(size_t) i + 1] = dsp::kChants[i].name;
        return names;
    }();
    addChoice (voiceChant,     "Voices Word 1",     chants.data(), dsp::kNumChants + 1, 0);
    addChoice (voiceChantPace, "Voices Chant Pace", dsp::kChantPaceNames, dsp::kNumChantPaces, 0);
    addFloat (voiceChantLength, "Voices Chant Length", Range (0.0f, 1.0f), 0.75f, named ({ { 0.15f, "Clipped" }, { 0.5f, "Short" }, { 0.75f, "Full" }, { 0.994f, "Long" }, { 1.0f, "With the key" } }));
    addChoice (voiceChantKeys, "Voices Each Key",   dsp::kChantKeyNames, 2, 0);
    // (the words after the first, how it is settled which of them a key sings, and who sings them)
    for (int i = 1; i < dsp::ChantVerse::kMost; ++i) addChoice (voiceChantAt (i), "Voices Word " + juce::String (i + 1), chants.data(), dsp::kNumChants + 1, 0);
    addChoice (voiceWordsBy, "Voices Words By", dsp::kWordsByNames, dsp::kNumWordsBy, 0);
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { voiceRobot, 1 }, "Voices Robot", false));
    static const std::array<const char*, (size_t) dsp::kNumVoiceTypes> types = []
    {
        std::array<const char*, (size_t) dsp::kNumVoiceTypes> names {};
        for (int i = 0; i < dsp::kNumVoiceTypes; ++i) names[(size_t) i] = dsp::voiceTypeName (i);
        return names;
    }();
    addChoice (voiceType,     "Voices Type",     types.data(), dsp::kNumVoiceTypes, 0);
    addChoice (voiceRegister, "Voices Register", dsp::kChantRegisterNames, dsp::kNumChantRegisters, 0);
    // (the bodies of the lower strings: older songs keep those they were made with)
    addChoice (acLowStrings,  "Acoustic Low Strings", dsp::kAcousticLowStringsNames, (int) dsp::AcousticLowStrings::count, 0);
    // (off: every key is a new bow, as in older songs, unless a soloist plays)
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { acLegato, 1 }, "Acoustic Legato", false));
    // (at nothing a soft key starts as quickly as a loud one, as in older songs)
    addFloat (acSoftStarts, "Acoustic Soft Starts", Range (0.0f, 1.0f), 0.0f, percent());

    // ---- Intelligent strings (1.0.0): off, as in older songs, every note is played as the panel says ----
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { acIntelligent, 1 }, "Acoustic Intelligent", false));
    // How the notes of each colour are played, by the lane's number in its list. The parameter has room for 32, so
    // the list can grow at its end without moving a lane's place in a host's automation.
    for (int colour = 0; colour < dsp::ReadingParams::kColours; ++colour)
        p.push_back (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { acLaneAt (colour), 1 }, "Acoustic Colour " + juce::String (colour + 1),
                         0, dsp::kStrokeLaneSlots - 1, dsp::kLaneOfColour[colour],
                         juce::AudioParameterIntAttributes()
                             .withStringFromValueFunction ([] (int v, int) { return v >= 0 && v < (int) dsp::StrokeLane::count ? juce::String (dsp::kStrokeLaneNames[v]) : juce::String ("-"); })
                             .withValueFromStringFunction ([] (const juce::String& text)
                             {
                                 for (int i = 0; i < (int) dsp::StrokeLane::count; ++i)
                                     if (text.trim().equalsIgnoreCase (dsp::kStrokeLaneNames[i])) return i;
                                 return juce::jlimit (0, (int) dsp::StrokeLane::count - 1, text.getIntValue());
                             })));
    // (the velocity at which a very short note turns from a pluck into a bounced bow)
    addFloat (acStrokeSense, "Acoustic Stroke Sensitivity", Range (0.0f, 1.0f), 0.5f,
              Attr().withStringFromValueFunction ([] (float v, int) { return "Velocity " + juce::String (juce::roundToInt (v * 127.0f)); })
                    .withValueFromStringFunction ([] (const juce::String& t) { return typedNumber (t.retainCharacters ("0123456789.,-")) * (1.0f / 127.0f); }));
    addFloat (acGlide,        "Acoustic Legato Glide",  Range (0.0f, 1.0f),   0.5f, percent());
    addFloat (acVibratoDelay, "Acoustic Vibrato Delay", Range (0.15f, 0.6f),  0.4f,
              Attr().withLabel ("ms").withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 1000.0f)) + " ms"; })
                    .withValueFromStringFunction ([] (const juce::String& t) { const float v = typedNumber (t); return v < 5.0f ? v : v * 0.001f; }));      // (seconds, or milliseconds)
    addFloat (acIntonation,   "Acoustic Intonation",    Range (0.0f, 1.0f),   0.5f, named ({ { 0.02f, "Perfect" }, { 0.35f, "Close" }, { 0.65f, "Natural" }, { 1.0f, "Expressive" } }));

    // 1.0.0, what a sound made for one job settles about Auto. The first as a number with room to grow, as the colours.
    p.push_back (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { acAutoShort, 1 }, "Acoustic Auto Short Notes", 0, 15, 0,
                     juce::AudioParameterIntAttributes()
                         .withStringFromValueFunction ([] (int v, int) { return v >= 0 && v < (int) dsp::ShortPlays::count ? juce::String (dsp::kShortPlaysNames[v]) : juce::String ("-"); })
                         .withValueFromStringFunction ([] (const juce::String& text)
                         {
                             for (int i = 0; i < (int) dsp::ShortPlays::count; ++i)
                                 if (text.trim().equalsIgnoreCase (dsp::kShortPlaysNames[i])) return i;
                             return juce::jlimit (0, (int) dsp::ShortPlays::count - 1, text.getIntValue());
                         })));
    // (how long a note may be and still be short: half as long as written .. three times)
    addFloat (acAutoLengths, "Acoustic Auto Note Lengths", Range (0.0f, 1.0f), 0.5f,
              Attr().withLabel ("ms").withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (400.0f * dsp::ReadingParams::lengthsTimes (v))) + " ms"; })
                    .withValueFromStringFunction ([] (const juce::String& t)
                    {
                        const float times = juce::jlimit (0.5f, 3.0f, typedNumber (t) * (1.0f / 400.0f));     // (the length under which a note is short, in milliseconds)
                        return times <= 1.0f ? times - 0.5f : 0.5f + (times - 1.0f) * 0.25f;
                    }));
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { acAutoTremolo, 1 }, "Acoustic Auto Tremolo", true));
    addFloat (acPlainAt, "Acoustic Plain Velocity", Range (0.2f, 0.95f), dsp::ReadingParams::kPlainKey,
              Attr().withStringFromValueFunction ([] (float v, int) { return "Velocity " + juce::String (juce::roundToInt (v * 127.0f)); })
                    .withValueFromStringFunction ([] (const juce::String& t) { return typedNumber (t.retainCharacters ("0123456789.,-")) * (1.0f / 127.0f); }));

    addFloat (acBody,         "Acoustic Body",          Range (0.0f, 1.0f), 0.0f, percent());
    addFloat (acTremoloDepth, "Acoustic Tremolo Depth", Range (0.0f, 1.0f), 0.5f, percent());

    // The string under the bow (BowedString.h): at nothing the wave of a player is drawn as it always was.
    addFloat (acAlive, "Acoustic Bowed String", Range (0.0f, 1.0f), 0.0f, percent());

    // A fall (the frill): how long the note stays on its pitch after the key is let go. At nothing it falls at once, as it always did.
    addFloat (acFallAfter, "Acoustic Fall After", Range (0.0f, 0.8f), 0.0f,
              Attr().withLabel ("ms").withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 1000.0f)) + " ms"; })
                    .withValueFromStringFunction ([] (const juce::String& t) { const float v = typedNumber (t); return v <= 1.0f ? v : v * 0.001f; }));      // (seconds, or milliseconds)

    // How fast a frill goes, apart from how far (Amount): half as fast to twice as fast. In the middle it is as it always was.
    addFloat (acFrillSpeed, "Acoustic Frill Speed", Range (0.0f, 1.0f), 0.5f,
              Attr().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (100.0f * std::exp2 (2.0f * v - 1.0f))) + " %"; })
                    .withValueFromStringFunction ([] (const juce::String& t) { return 0.5f + 0.5f * std::log2 (juce::jlimit (50.0f, 200.0f, typedNumber (t)) * 0.01f); }));

    // The singers (VoicesChoir.h, ChantLife.h): how much no two of their notes are alike, how fast their vibrato is against the usual, and how
    // long it takes to grow. As they stand here nothing is changed about any sound.
    addFloat (voiceAlive, "Voices Alive", Range (0.0f, 1.0f), 0.0f, percent());
    addFloat (voiceVibSpeed, "Voices Vibrato Speed", skewed (0.5f, 2.0f, 1.0f), 1.0f,
              Attr().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (100.0f * v)) + " %"; })
                    .withValueFromStringFunction ([] (const juce::String& t) { return typedNumber (t) * 0.01f; }));
    addFloat (voiceVibBuild, "Voices Vibrato Build", Range (0.0f, 2.0f), 0.0f,
              Attr().withLabel ("s").withStringFromValueFunction ([] (float v, int) { return v < 0.005f ? juce::String ("Natural") : juce::String (v, 2) + " s"; })
                    .withValueFromStringFunction ([] (const juce::String& t) { return typedNumber (t); }));

    // Bowshots Automation: as the phrase was written (most have none), off, or four lanes of the player's own that move something
    // of the sound along with the phrase. A lane that moves nothing leaves no trace.
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { bowAuto, 1 }, "Bowshots Automation", juce::StringArray { "As written", "Off", "Your own" }, 0));
    {
        juce::StringArray targets, shapes, times;
        for (auto* n : dsp::kBowMoveNames)  targets.add (n);
        for (auto* n : dsp::kBowShapeNames) shapes.add (n);
        for (auto* n : dsp::kBowOverNames)  times.add (n);
        for (int i = 0; i < dsp::kBowLanes; ++i)
        {
            const juce::String lane = "Bowshots Automation " + juce::String (i + 1);
            p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { bowLaneTo (i), 1 },    lane, targets, 0));
            p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { bowLaneShape (i), 1 }, lane + " Shape", shapes, 0));
            p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { bowLaneOver (i), 1 },  lane + " Over", times, 0));
            addFloat (bowLaneAmt (i), lane + " Amount", Range (-1.0f, 1.0f), 0.5f, percent());
        }
    }

    // What Alive leaves out (ChantLife.h, Chants.h): how plainly a singer alone says the words, and how much a choir's voices change color by themselves.
    addFloat (voiceDetail, "Voices Detail", Range (0.0f, 1.0f), 0.0f, percent());

    // What kind of filter Cutoff turns (ToneFilter.h)
    {
        juce::StringArray kinds;
        for (auto* n : dsp::kFilterTypeNames) kinds.add (n);
        p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { filterType, 1 }, "Filter Type", kinds, 0));
    }

    since = 2;

    // What makes a hit of one key (Hits.h)
    {
        juce::StringArray chords;
        for (auto* n : dsp::kHitChordNames) chords.add (n);
        p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { hitChord, since }, "Chord on a Key", chords, 0));
        p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { hitOneShot, since }, "One Shot", false));
        addFloat (hitTail, "Tail", Range (0.0f, 1.0f), 0.0f, percent());
    }

    // Who cries out in place of the singers (Cries.h)
    {
        juce::StringArray kinds, says;
        for (auto* n : dsp::kCryKindNames) kinds.add (n);
        for (auto* n : dsp::kCrySaysNames) says.add (n);
        p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { voiceCry, since }, "Cry", kinds, 0));
        p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { voiceCrySays, since }, "Cry Says", says, 0));
        p.push_back (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { voiceCryPeople, since }, "Cry People", 1, dsp::CryNote::kMost, 1));
        addFloat (voiceCryWomen, "Cry Women", Range (0.0f, 1.0f), 0.0f, percent());
        addFloat (voiceCryGrit, "Cry Grit", Range (0.0f, 1.0f), 0.0f, percent());
        addFloat (voiceCryScoop, "Cry Scoop", Range (0.0f, 1.0f), 0.15f, percent());
        addFloat (voiceCryFall, "Cry Fall", Range (0.0f, 1.0f), 0.15f, percent());
        p.push_back (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { voiceCrySinger, since }, "Cry Singer", 1, 64, 1));
        addFloat (voiceCryFierce, "Cry Fierce", Range (0.0f, 1.0f), 0.0f, percent());
        addFloat (voiceCrySteady, "Cry Steady", Range (0.0f, 1.0f), 0.0f, percent());
        addFloat (voiceCryDiction, "Cry Diction", Range (0.0f, 1.0f), 0.0f, percent());
    }

    return { p.begin(), p.end() };
}

//==============================================================================
ParameterReader::ParameterReader (juce::AudioProcessorValueTreeState& s)
{
    for (auto* param : s.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
            if (auto* value = s.getRawParameterValue (ranged->getParameterID()))
                kept.push_back ({ value, ranged->convertFrom0to1 (ranged->getDefaultValue()) });

    sawLevel = get (s, ParamIDs::sawLevel);   subLevel = get (s, ParamIDs::subLevel);
    detune   = get (s, ParamIDs::detune);     drift    = get (s, ParamIDs::drift);
    cutoff   = get (s, ParamIDs::cutoff);     resonance = get (s, ParamIDs::resonance);
    keyTrack = get (s, ParamIDs::keyTrack);   filterEnvAmt = get (s, ParamIDs::filterEnvAmt);
    fAttack  = get (s, ParamIDs::fAttack);    fDecay   = get (s, ParamIDs::fDecay);
    fSustain = get (s, ParamIDs::fSustain);   fRelease = get (s, ParamIDs::fRelease);
    ampAttack = get (s, ParamIDs::ampAttack); ampDecay = get (s, ParamIDs::ampDecay);
    ampSustain = get (s, ParamIDs::ampSustain); ampRelease = get (s, ParamIDs::ampRelease);
    velSens  = get (s, ParamIDs::velSens);
    ensMix   = get (s, ParamIDs::ensMix);     ensRate  = get (s, ParamIDs::ensRate);
    ensDepth = get (s, ParamIDs::ensDepth);
    mpe      = get (s, ParamIDs::mpeEnabled); bend     = get (s, ParamIDs::bendRange);
    masterBendRaw = get (s, ParamIDs::masterBend);
    atCutoff = get (s, ParamIDs::atCutoff);   atVibrato = get (s, ParamIDs::atVibrato);
    timbreCutoff = get (s, ParamIDs::timbreCutoff); vibratoRate = get (s, ParamIDs::vibratoRate);
    spread   = get (s, ParamIDs::spread);     saturation = get (s, ParamIDs::saturation);
    outputGain = get (s, ParamIDs::outputGain);
    vowelEnvSrc = get (s, ParamIDs::vowelEnvSrc); vowelEnvAmt = get (s, ParamIDs::vowelEnvAmt);
    strSection = get (s, ParamIDs::strSection); strBow = get (s, ParamIDs::strBow);
    strBody = get (s, ParamIDs::strBody);       strBright = get (s, ParamIDs::strBright);
    strSize = get (s, ParamIDs::strSize);       strVibrato = get (s, ParamIDs::strVibrato);
    choirEngine = get (s, ParamIDs::choirEngine);     voiceSingers = get (s, ParamIDs::voiceSingers);
    voiceEffort = get (s, ParamIDs::voiceEffort);     voiceBreath = get (s, ParamIDs::voiceBreath);
    voiceHuman = get (s, ParamIDs::voiceHuman);       voiceSize = get (s, ParamIDs::voiceSize);
    voiceConsonant = get (s, ParamIDs::voiceConsonant); voiceConStrength = get (s, ParamIDs::voiceConStrength);
    voiceGender = get (s, ParamIDs::voiceGender);   voiceMouth = get (s, ParamIDs::voiceMouth);   voiceVibVar = get (s, ParamIDs::voiceVibVar);   voiceQuality = get (s, ParamIDs::voiceQuality);
    stringEngine = get (s, ParamIDs::stringEngine);     acPlayers = get (s, ParamIDs::acPlayers);
    acBow = get (s, ParamIDs::acBow);                   acPosition = get (s, ParamIDs::acPosition);
    acVibrato = get (s, ParamIDs::acVibrato);           acHuman = get (s, ParamIDs::acHuman);
    acSize = get (s, ParamIDs::acSize);                 acMute = get (s, ParamIDs::acMute);
    acRosin = get (s, ParamIDs::acRosin);               acMachine = get (s, ParamIDs::acMachine);
    acArticulation = get (s, ParamIDs::acArticulation); acFrill = get (s, ParamIDs::acFrill);
    acFrillAmount = get (s, ParamIDs::acFrillAmount);   acInstrument = get (s, ParamIDs::acInstrument);
    acQuality = get (s, ParamIDs::acQuality);           acMovement = get (s, ParamIDs::acMovement);
    acTexture = get (s, ParamIDs::acTexture);           acStrings = get (s, ParamIDs::acStrings);
    acViolin = get (s, ParamIDs::acViolin);             acLowStrings = get (s, ParamIDs::acLowStrings);
    acSolo = get (s, ParamIDs::acSolo);                 acLegato = get (s, ParamIDs::acLegato);
    acSoftStarts = get (s, ParamIDs::acSoftStarts);
    acIntelligent = get (s, ParamIDs::acIntelligent);   acStrokeSense = get (s, ParamIDs::acStrokeSense);
    acGlide = get (s, ParamIDs::acGlide);               acVibratoDelay = get (s, ParamIDs::acVibratoDelay);
    acIntonation = get (s, ParamIDs::acIntonation);
    acAutoShort = get (s, ParamIDs::acAutoShort);       acAutoLengths = get (s, ParamIDs::acAutoLengths);
    acAutoTremolo = get (s, ParamIDs::acAutoTremolo);   acPlainAt = get (s, ParamIDs::acPlainAt);
    acBody = get (s, ParamIDs::acBody);                 acTremoloDepth = get (s, ParamIDs::acTremoloDepth);
    acAlive = get (s, ParamIDs::acAlive);               acFallAfter = get (s, ParamIDs::acFallAfter);
    acFrillSpeed = get (s, ParamIDs::acFrillSpeed);     voiceAlive = get (s, ParamIDs::voiceAlive);
    voiceVibSpeed = get (s, ParamIDs::voiceVibSpeed);   voiceVibBuild = get (s, ParamIDs::voiceVibBuild);
    voiceDetail = get (s, ParamIDs::voiceDetail);   filterType = get (s, ParamIDs::filterType);
    hitChord = get (s, ParamIDs::hitChord);
    hitOneShot = get (s, ParamIDs::hitOneShot);
    hitTail = get (s, ParamIDs::hitTail);
    voiceCry = get (s, ParamIDs::voiceCry);
    voiceCrySays = get (s, ParamIDs::voiceCrySays);
    voiceCryPeople = get (s, ParamIDs::voiceCryPeople);
    voiceCryWomen = get (s, ParamIDs::voiceCryWomen);
    voiceCryGrit = get (s, ParamIDs::voiceCryGrit);
    voiceCryScoop = get (s, ParamIDs::voiceCryScoop);
    voiceCryFall = get (s, ParamIDs::voiceCryFall);
    voiceCrySinger = get (s, ParamIDs::voiceCrySinger);
    voiceCryFierce = get (s, ParamIDs::voiceCryFierce);
    voiceCrySteady = get (s, ParamIDs::voiceCrySteady);
    voiceCryDiction = get (s, ParamIDs::voiceCryDiction);
    for (size_t i = 0; i < acLane.size(); ++i) acLane[i] = get (s, ParamIDs::acLaneAt ((int) i));
    acLength = get (s, ParamIDs::acLength);             acKnock = get (s, ParamIDs::acKnock);
    acSection = get (s, ParamIDs::acSection);           acStage = get (s, ParamIDs::acStage);
    voiceSection = get (s, ParamIDs::voiceSection);     voiceStage = get (s, ParamIDs::voiceStage);
    voiceNose = get (s, ParamIDs::voiceNose);           voiceModel = get (s, ParamIDs::voiceModel);
    voiceChant = get (s, ParamIDs::voiceChant);         voiceChantPace = get (s, ParamIDs::voiceChantPace);
    voiceChantLength = get (s, ParamIDs::voiceChantLength);   voiceChantKeys = get (s, ParamIDs::voiceChantKeys);
    for (size_t i = 0; i < voiceVerse.size(); ++i) voiceVerse[i] = get (s, ParamIDs::voiceChantAt ((int) i + 1));
    voiceRobot = get (s, ParamIDs::voiceRobot);
    voiceType = get (s, ParamIDs::voiceType);           voiceRegister = get (s, ParamIDs::voiceRegister);
    voiceWordsBy = get (s, ParamIDs::voiceWordsBy);
    for (int e = 0; e < 3; ++e)
        for (int g = 0; g < 3; ++g)
            envCurve[(size_t) e][(size_t) g] = get (s, ParamIDs::envCurve (e, g));

    using namespace ParamIDs;
    granMix = get (s, ParamIDs::granMix);       grainSize = get (s, ParamIDs::grainSize);
    granPitch = get (s, ParamIDs::granPitch);   granDensity = get (s, ParamIDs::granDensity);
    granSpread = get (s, ParamIDs::granSpread);
    choirOn = get (s, ParamIDs::choirOn);       vowelA = get (s, ParamIDs::vowelA);
    vowelB = get (s, ParamIDs::vowelB);         vowelMorph = get (s, ParamIDs::vowelMorph);
    vowelLfoRate = get (s, ParamIDs::vowelLfoRate); vowelLfoDepth = get (s, ParamIDs::vowelLfoDepth);
    choirAir = get (s, ParamIDs::choirAir);     choirTone = get (s, ParamIDs::choirTone);
    choirVibrato = get (s, ParamIDs::choirVibrato);
    xyX = get (s, ParamIDs::xyX);               xyY = get (s, ParamIDs::xyY);
    modEnvA = get (s, ParamIDs::modEnvA);       modEnvD = get (s, ParamIDs::modEnvD);
    modEnvS = get (s, ParamIDs::modEnvS);       modEnvR = get (s, ParamIDs::modEnvR);
    for (int i = 0; i < 2; ++i)
    {
        lfoShape[(size_t) i] = get (s, ParamIDs::lfoShape (i));
        lfoRate [(size_t) i] = get (s, ParamIDs::lfoRate (i));
        lfoSync [(size_t) i] = get (s, ParamIDs::lfoSync (i));
        lfoDiv  [(size_t) i] = get (s, ParamIDs::lfoDiv (i));
    }
    for (int i = 0; i < dsp::kNumModSlots; ++i)
    {
        modSrc[(size_t) i] = get (s, ParamIDs::modSrc (i));
        modDst[(size_t) i] = get (s, ParamIDs::modDst (i));
        modAmt[(size_t) i] = get (s, ParamIDs::modAmt (i));
    }

    gateOn = get (s, ParamIDs::gateOn);           gateDiv = get (s, ParamIDs::gateDiv);
    gateSteps = get (s, ParamIDs::gateSteps);     gateDepth = get (s, ParamIDs::gateDepth);
    gateLength = get (s, ParamIDs::gateLength);   gateSwing = get (s, ParamIDs::gateSwing);
    gateAttack = get (s, ParamIDs::gateAttack);   gateRelease = get (s, ParamIDs::gateRelease);
    for (int i = 0; i < dsp::kGateMaxSteps; ++i)
        gateStep[(size_t) i] = get (s, ParamIDs::gateStep (i));
    bowOn = get (s, ParamIDs::bowOn);             bowPhrase = get (s, ParamIDs::bowPhrase);
    bowRate = get (s, ParamIDs::bowRate);         bowSwell = get (s, ParamIDs::bowSwell);
    bowLegato = get (s, ParamIDs::bowLegato);     bowOctave = get (s, ParamIDs::bowOctave);
    bowLatch = get (s, ParamIDs::bowLatch);
    bowKey = get (s, ParamIDs::bowKey);           bowScale = get (s, ParamIDs::bowScale);
    bowSwing = get (s, ParamIDs::bowSwing);       bowLoose = get (s, ParamIDs::bowLoose);
    bowFlair = get (s, ParamIDs::bowFlair);       bowSeed = get (s, ParamIDs::bowSeed);
    bowAuto = get (s, ParamIDs::bowAuto);
    for (int i = 0; i < 4; ++i)
    {
        bowFEvery[(size_t) i] = get (s, ParamIDs::bowFlairEvery (i));
        bowFLen  [(size_t) i] = get (s, ParamIDs::bowFlairLen (i));
        bowFPos  [(size_t) i] = get (s, ParamIDs::bowFlairPos (i));
        bowFAmt  [(size_t) i] = get (s, ParamIDs::bowFlairAmt (i));
        bowLTo   [(size_t) i] = get (s, ParamIDs::bowLaneTo (i));
        bowLShape[(size_t) i] = get (s, ParamIDs::bowLaneShape (i));
        bowLOver [(size_t) i] = get (s, ParamIDs::bowLaneOver (i));
        bowLAmt  [(size_t) i] = get (s, ParamIDs::bowLaneAmt (i));
    }

    for (int i = 0; i < dsp::fx::kNumFxParams; ++i)
        fxValue[(size_t) i] = get (s, dsp::fx::kFxParams[i].id);
    for (int f = 0; f < dsp::fx::kNumFx; ++f)
        fxOn[(size_t) f] = get (s, dsp::fx::kFxOnIds[f]);
}

std::atomic<float>* ParameterReader::get (juce::AudioProcessorValueTreeState& s, const juce::String& id)
{
    auto* raw = s.getRawParameterValue (id);
    jassert (raw != nullptr);
    return raw;
}

dsp::ChantVerse ParameterReader::verse() const noexcept
{
    dsp::ChantVerse v;
    if (choirEngine->load() < 0.5f || voiceChant->load() < 0.5f) return v;
    v.add ((int) std::lround (voiceChant->load()), 0);
    for (size_t i = 0; i < voiceVerse.size(); ++i) v.add ((int) std::lround (voiceVerse[i]->load()), (int) i + 1);
    return v;
}

void ParameterReader::read (dsp::EngineParameters& out) const noexcept
{
    for (const auto& k : kept)
        if (! std::isfinite (k.value->load (std::memory_order_relaxed)))
            k.value->store (k.usual);

    auto& a = out.engineA;
    a.sawLevel         = sawLevel->load();
    a.subLevel         = subLevel->load();
    a.detuneCents      = detune->load();
    a.driftAmount      = drift->load();
    a.cutoffHz         = cutoff->load();
    a.resonance        = resonance->load();
    a.filterType       = juce::jlimit (0, (int) dsp::FilterType::count - 1, juce::roundToInt (filterType->load()));
    a.keyTrack         = keyTrack->load();
    a.filterEnvOctaves = filterEnvAmt->load();
    a.filtAttack       = fAttack->load();
    a.filtDecay        = fDecay->load();
    a.filtSustain      = fSustain->load();
    a.filtRelease      = fRelease->load();
    a.ampAttack        = ampAttack->load();
    a.ampDecay         = ampDecay->load();
    a.ampSustain       = ampSustain->load();
    a.ampRelease       = ampRelease->load();
    a.velocitySens     = velSens->load();
    a.ampCurveA  = envCurve[0][0]->load();  a.ampCurveD  = envCurve[0][1]->load();  a.ampCurveR  = envCurve[0][2]->load();
    a.filtCurveA = envCurve[1][0]->load();  a.filtCurveD = envCurve[1][1]->load();  a.filtCurveR = envCurve[1][2]->load();
    a.section    = strSection->load();
    a.bow        = strBow->load();
    out.strings.body       = strBody->load();
    out.strings.size       = strSize->load();
    out.strings.brightness = strBright->load();

    out.ensemble.mix     = ensMix->load();
    out.ensemble.rateHz  = ensRate->load();
    out.ensemble.depthMs = ensDepth->load();

    auto& e = out.expression;
    e.pressureToCutoffOct    = atCutoff->load();
    e.pressureToVibratoCents = atVibrato->load();
    e.timbreToCutoffOct      = timbreCutoff->load();
    e.vibratoRateHz          = vibratoRate->load();
    e.voiceSpread            = spread->load();
    e.stringVibratoCents     = strVibrato->load() * 40.0f;

    out.master.driveDb      = saturation->load();
    out.master.outputGainDb = outputGain->load();

    auto choice = [] (std::atomic<float>* v) { return (int) std::lround (v->load()); };

    auto& L = out.layers;
    L.granularMix     = granMix->load();
    L.grainSeconds    = grainSize->load();
    L.granularPitch   = granPitch->load();
    L.granularDensity = granDensity->load();
    L.granularSpread  = granSpread->load();
    L.choirOn         = choirOn->load() > 0.5f;
    L.vowelA          = (dsp::Vowel) juce::jlimit (0, dsp::kNumVowels - 1, choice (vowelA));
    L.vowelB          = (dsp::Vowel) juce::jlimit (0, dsp::kNumVowels - 1, choice (vowelB));
    L.vowelMorph      = vowelMorph->load();
    L.vowelLfoRateHz  = vowelLfoRate->load();
    L.vowelLfoDepth   = vowelLfoDepth->load();
    L.choirAir        = choirAir->load();
    L.choirToneHz     = choirTone->load();
    L.vowelEnvSource  = choice (vowelEnvSrc);
    L.vowelEnvAmount  = vowelEnvAmt->load();
    L.choirEngine     = juce::jlimit (0, 1, choice (choirEngine));
    L.voiceSingers    = juce::jlimit (1, dsp::VoicesNote::kMaxSingers, choice (voiceSingers));
    L.voiceEffort     = voiceEffort->load();
    L.voiceBreath     = voiceBreath->load();
    L.voiceHuman      = voiceHuman->load();
    L.voiceSize       = voiceSize->load();
    L.voiceConsonant  = juce::jlimit (0, dsp::kNumConsonants - 1, choice (voiceConsonant));
    L.voiceConsonantStrength = voiceConStrength->load();
    L.voiceMouth      = voiceMouth->load();
    L.voiceVibVariation = voiceVibVar->load();
    L.voiceQuality    = juce::jlimit (0, 2, choice (voiceQuality));
    L.voiceGender     = juce::jlimit (0, (int) dsp::VoiceGender::count - 1, choice (voiceGender));
    L.stringEngine    = juce::jlimit (0, 1, choice (stringEngine));
    L.acPlayers       = juce::jlimit (1, dsp::AcousticNote::kMaxPlayers, choice (acPlayers));
    L.acBow           = acBow->load();
    L.acPosition      = acPosition->load();
    L.acVibrato       = acVibrato->load();
    L.acHuman         = acHuman->load();
    L.acSize          = acSize->load();
    L.acMute          = acMute->load();
    L.acRosin         = acRosin->load();
    L.acMachine       = acMachine->load();
    L.acArticulation  = juce::jlimit (0, (int) dsp::AcousticArticulation::count - 1, choice (acArticulation));
    L.acFrill         = juce::jlimit (0, (int) dsp::AcousticFrill::count - 1, choice (acFrill));
    L.acFrillAmount   = acFrillAmount->load();
    L.acInstrument    = juce::jlimit (0, (int) dsp::AcousticInstrument::count - 1, choice (acInstrument));
    L.acQuality       = juce::jlimit (0, 2, choice (acQuality));
    L.acMovement      = acMovement->load();
    L.acTexture       = acTexture->load();
    L.acStrings       = juce::jlimit (0, (int) dsp::AcousticStringSet::count - 1, choice (acStrings));
    L.acViolin        = juce::jlimit (0, (int) dsp::AcousticViolin::count - 1, choice (acViolin));
    L.acLowStrings    = juce::jlimit (0, (int) dsp::AcousticLowStrings::count - 1, choice (acLowStrings));
    L.acSolo          = acSolo->load();
    L.acLegato        = acLegato->load() > 0.5f;
    L.acSoftStarts    = acSoftStarts->load();
    L.acIntelligent   = acIntelligent->load() > 0.5f;
    for (size_t i = 0; i < acLane.size(); ++i) L.acLanes[i] = juce::jlimit (0, (int) dsp::StrokeLane::count - 1, choice (acLane[i]));
    L.acStrokeSense   = acStrokeSense->load();
    L.acGlide         = acGlide->load();
    L.acVibratoDelay  = acVibratoDelay->load();
    L.acIntonation    = acIntonation->load();
    L.acAutoShort     = juce::jlimit (0, (int) dsp::ShortPlays::count - 1, choice (acAutoShort));
    L.acAutoLengths   = acAutoLengths->load();
    L.acAutoTremolo   = acAutoTremolo->load() > 0.5f;
    L.acPlainAt       = acPlainAt->load();
    L.acBody          = acBody->load();
    L.acTremoloDepth  = acTremoloDepth->load();
    L.acAlive         = acAlive->load();
    L.acFallAfter     = acFallAfter->load();
    L.acFrillSpeed    = acFrillSpeed->load();
    L.voiceAlive      = voiceAlive->load();
    L.voiceVibSpeed   = std::abs (voiceVibSpeed->load() - 1.0f) < 1.0e-3f ? 1.0f : voiceVibSpeed->load();      // (the way through the host rounds it)
    L.voiceVibBuild   = voiceVibBuild->load();
    L.voiceDetail     = voiceDetail->load();
    out.hits.chord    = juce::jlimit (0, (int) dsp::HitChord::count - 1, choice (hitChord));
    out.hits.oneShot  = hitOneShot->load() > 0.5f;
    out.hits.tail     = hitTail->load();
    L.voiceCry        = juce::jlimit (0, (int) dsp::CryKind::count - 1, choice (voiceCry));
    L.voiceCrySays    = juce::jlimit (0, (int) dsp::CrySays::count - 1, choice (voiceCrySays));
    L.voiceCryPeople  = juce::jlimit (1, dsp::CryNote::kMost, choice (voiceCryPeople));
    L.voiceCrySinger  = juce::jlimit (1, 64, choice (voiceCrySinger));
    L.voiceCryWomen   = voiceCryWomen->load();
    L.voiceCryGrit    = voiceCryGrit->load();
    L.voiceCryScoop   = voiceCryScoop->load();
    L.voiceCryFall    = voiceCryFall->load();
    L.voiceCryFierce  = voiceCryFierce->load();
    L.voiceCrySteady  = voiceCrySteady->load();
    L.voiceCryDiction = voiceCryDiction->load();
    L.acLength        = acLength->load();
    L.acKnock         = acKnock->load();
    L.acSection       = juce::jlimit (0, dsp::SectionPlayers::kMost, choice (acSection));
    L.acStage         = acStage->load();
    L.voiceSection    = juce::jlimit (0, dsp::ChoirNote::kMaxBehind, choice (voiceSection));
    L.voiceStage      = voiceStage->load();
    L.voiceNose       = voiceNose->load();
    L.voiceModel      = juce::jlimit (0, 1, choice (voiceModel));
    L.voiceChant      = juce::jlimit (0, dsp::kNumChants, choice (voiceChant));
    L.voiceChantPace  = juce::jlimit (0, dsp::kNumChantPaces - 1, choice (voiceChantPace));
    L.voiceChantLength = voiceChantLength->load();
    L.voiceChantKeys  = juce::jlimit (0, 1, choice (voiceChantKeys));
    for (size_t i = 0; i < voiceVerse.size(); ++i) L.voiceVerse[i] = juce::jlimit (0, dsp::kNumChants, choice (voiceVerse[i]));
    L.voiceRobot      = voiceRobot->load() > 0.5f;
    L.voiceType       = juce::jlimit (0, dsp::kNumVoiceTypes - 1, choice (voiceType));
    L.voiceRegister   = juce::jlimit (0, dsp::kNumChantRegisters - 1, choice (voiceRegister));
    L.voiceWordsBy    = juce::jlimit (0, dsp::kNumWordsBy - 1, choice (voiceWordsBy));
    L.xyX             = xyX->load();
    L.xyY             = xyY->load();
    e.choirVibratoCents = choirVibrato->load();

    for (size_t i = 0; i < 2; ++i)
    {
        auto& lp = out.lfo[i];
        lp.shape   = (dsp::LfoShape) juce::jlimit (0, (int) dsp::LfoShape::count - 1, choice (lfoShape[i]));
        lp.rateHz  = lfoRate[i]->load();
        lp.sync    = lfoSync[i]->load() > 0.5f;
        lp.syncDiv = choice (lfoDiv[i]);
    }

    auto& m = out.modulation;
    m.modEnvAttack  = modEnvA->load();
    m.modEnvDecay   = modEnvD->load();
    m.modEnvSustain = modEnvS->load();
    m.modEnvRelease = modEnvR->load();
    m.modEnvCurveA  = envCurve[2][0]->load();
    m.modEnvCurveD  = envCurve[2][1]->load();
    m.modEnvCurveR  = envCurve[2][2]->load();
    for (size_t i = 0; i < (size_t) dsp::kNumModSlots; ++i)
    {
        m.matrix[i].source = (dsp::ModSource) juce::jlimit (0, dsp::kNumModSources - 1, choice (modSrc[i]));
        m.matrix[i].dest   = (dsp::ModDest)   juce::jlimit (0, dsp::kNumModDests - 1,   choice (modDst[i]));
        m.matrix[i].amount = modAmt[i]->load();
    }

    auto& gt = out.gate;
    gt.on        = gateOn->load() > 0.5f;
    gt.division  = choice (gateDiv);
    gt.steps     = choice (gateSteps);
    gt.depth     = gateDepth->load();
    gt.length    = gateLength->load();
    gt.swing     = gateSwing->load();
    gt.attackMs  = gateAttack->load();
    gt.releaseMs = gateRelease->load();
    for (size_t i = 0; i < (size_t) dsp::kGateMaxSteps; ++i)
        gt.levels[i] = gateStep[i]->load();

    auto& b = out.bowshots;
    b.on     = bowOn->load() > 0.5f ? 1 : 0;
    b.phrase = juce::jlimit (0, dsp::kNumBowPhrases - 1, choice (bowPhrase));
    b.speed  = juce::jlimit (0, 2, choice (bowRate));
    b.swell  = bowSwell->load();
    b.length = bowLegato->load();
    b.octave = juce::jlimit (-2, 2, choice (bowOctave));
    b.hold   = bowLatch->load() > 0.5f ? 1 : 0;
    b.key    = juce::jlimit (0, 12, choice (bowKey)) - 1;        // 0 = held key -> -1
    b.scale  = juce::jlimit (0, dsp::kBowScales, choice (bowScale));
    b.swing  = juce::jlimit (-1, 100, choice (bowSwing));
    b.loose  = bowLoose->load() > 0.5f ? 1 : 0;
    b.flair  = bowFlair->load() > 0.5f ? 1 : 0;
    b.seed   = juce::jmax (1, choice (bowSeed));
    b.automation = juce::jlimit (0, 2, choice (bowAuto));
    for (size_t i = 0; i < 4; ++i)
    {
        b.part[i].every  = juce::jlimit (0, 8, choice (bowFEvery[i]));
        b.part[i].len    = juce::jlimit (1, 16, choice (bowFLen[i]));
        b.part[i].pos    = juce::jlimit (0, 2, choice (bowFPos[i]));
        b.part[i].amount = juce::jlimit (0, 100, choice (bowFAmt[i]));
        b.lane[i].target = juce::jlimit (0, (int) dsp::BowMove::count - 1,  choice (bowLTo[i]));
        b.lane[i].shape  = juce::jlimit (0, (int) dsp::BowShape::count - 1, choice (bowLShape[i]));
        b.lane[i].over   = juce::jlimit (0, (int) dsp::BowOver::count - 1,  choice (bowLOver[i]));
        b.lane[i].amount = juce::jlimit (-1.0f, 1.0f, bowLAmt[i]->load());
    }

    // FX: values in real units; an effect that is switched off gets mix 0 (= bypassed).
    for (size_t i = 0; i < (size_t) dsp::fx::kNumFxParams; ++i)
        out.fx.v[i] = fxValue[i]->load();
    for (int f = 0; f < dsp::fx::kNumFx; ++f)
        if (dsp::fx::kFxMixParam[f] >= 0 && fxOn[(size_t) f]->load() < 0.5f)
            out.fx.v[(size_t) dsp::fx::kFxMixParam[f]] = 0.0f;
    for (int bell = 0; bell < 2; ++bell)   // a bell of the suite that is switched off does nothing
        if (out.fx.v[(size_t) dsp::fx::eqBellOn (bell)] < 0.5f)
            out.fx.v[(size_t) dsp::fx::eqBellG (bell)] = 0.0f;
}

} // namespace jousimies
