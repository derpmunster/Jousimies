/*
  ==============================================================================
    Jousimies - Modulation.h

    Global LFOs (free or tempo-synced), and the 8-slot modulation matrix.

    Sources are either GLOBAL (LFO 1, LFO 2, Mod Wheel) or PER-VOICE (Mod Env,
    Velocity, Pressure, Timbre/Slide, Key Track, Random-per-note).
    Destinations are either PER-VOICE (Cutoff, Resonance, Pitch, Pan, Volume,
    Drift, and the Acoustic engine's Bow Pressure and Bow Position) or GLOBAL
    (Vowel Morph, Granular Position, Granular Mix, Ensemble Mix, the XY pad).

      per-voice source -> per-voice dest : evaluated inside each voice, so e.g.
                                           pressure -> cutoff stays per-note.
      global source    -> any dest       : the same value for every voice.
      per-voice source -> global dest    : uses the most recently played voice
                                           (like a mono synth would).
  ==============================================================================
*/
#pragma once

#include "DspUtils.h"
#include <array>

namespace jousimies::dsp
{

enum class ModSource : int { none = 0, lfo1, lfo2, modEnv, velocity, pressure, timbre, modWheel, keyTrack, random,
                             filterEnv, ampEnv, count };   // new entries only ever go at the end (presets store the index)
enum class ModDest   : int { none = 0, cutoff, resonance, pitch, pan, volume, drift,
                             vowelMorph, granularPosition, granularMix, ensembleMix,
                             xyX, xyY, bowPressure, bowPosition, count };

inline constexpr const char* kModSourceNames[] = { "None", "LFO 1", "LFO 2", "Mod Env", "Velocity", "Pressure",
                                                   "Slide (Timbre)", "Mod Wheel", "Key Track", "Random",
                                                   "Filter Env", "Amp Env" };
inline constexpr const char* kModDestNames[]   = { "None", "Cutoff", "Resonance", "Pitch", "Pan", "Volume", "Drift",
                                                   "Vowel Morph", "Gran Position", "Granular Mix", "Ensemble Mix",
                                                   "XY Ens-Gran", "XY Str-Choir", "Bow Pressure", "Bow Position" };

constexpr int kNumModSources = (int) ModSource::count;
constexpr int kNumModDests   = (int) ModDest::count;
constexpr int kNumModSlots   = 8;

constexpr bool isGlobalSource (ModSource s) noexcept
{
    return s == ModSource::lfo1 || s == ModSource::lfo2 || s == ModSource::modWheel;
}

constexpr bool isPerVoiceDest (ModDest d) noexcept
{
    return d == ModDest::cutoff || d == ModDest::resonance || d == ModDest::pitch
        || d == ModDest::pan || d == ModDest::volume || d == ModDest::drift
        || d == ModDest::bowPressure || d == ModDest::bowPosition;
}

/** Full-scale range of each destination for amount = +/-1. */
constexpr float modDestScale (ModDest d) noexcept
{
    switch (d)
    {
        case ModDest::cutoff:           return 5.0f;   // octaves
        case ModDest::resonance:        return 0.2f;
        case ModDest::pitch:            return 24.0f;  // semitones
        case ModDest::pan:              return 1.0f;
        case ModDest::volume:           return 1.0f;
        case ModDest::drift:            return 1.0f;
        case ModDest::vowelMorph:       return 1.0f;
        case ModDest::granularPosition: return 1.0f;
        case ModDest::granularMix:      return 0.4f;
        case ModDest::ensembleMix:      return 1.0f;
        case ModDest::xyX:              return 1.0f;
        case ModDest::xyY:              return 1.0f;
        case ModDest::bowPressure:      return 1.0f;   // the whole way of the Acoustic engine's Bow knob
        case ModDest::bowPosition:      return 1.0f;   // and of its Position knob
        case ModDest::none:
        case ModDest::count:
        default:                        return 0.0f;
    }
}

struct ModSlot
{
    ModSource source = ModSource::none;
    ModDest   dest   = ModDest::none;
    float     amount = 0.0f;   // -1..1
};

using ModMatrix = std::array<ModSlot, kNumModSlots>;
using ModSourceValues = std::array<float, kNumModSources>;
using ModDestValues   = std::array<float, kNumModDests>;

//==============================================================================
enum class LfoShape : int { sine = 0, triangle, sawUp, sawDown, square, sampleHold, smoothRandom, count };
inline constexpr const char* kLfoShapeNames[] = { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "S&H", "Smooth Rnd" };

/** Tempo-sync divisions, in beats (quarter notes) per LFO cycle. */
inline constexpr float kLfoSyncBeats[] = { 32.0f, 16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 0.5f, 0.25f, 3.0f, 1.5f, 0.75f, 4.0f / 3.0f, 2.0f / 3.0f, 1.0f / 3.0f };
inline constexpr const char* kLfoSyncNames[] = { "8 bars", "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/16",
                                                 "1/2 D", "1/4 D", "1/8 D", "1/2 T", "1/4 T", "1/8 T" };
constexpr int kNumLfoSyncDivisions = (int) (sizeof (kLfoSyncBeats) / sizeof (float));

struct LfoParams
{
    LfoShape shape   = LfoShape::sine;
    float    rateHz  = 0.5f;
    bool     sync    = false;
    int      syncDiv = 5;      // index into kLfoSyncBeats
};

class Lfo
{
public:
    void prepare (uint32_t seed) noexcept { rng.setSeed (seed); phase = 0.0f; held = target = prev = 0.0f; }

    /** Free-running: advance by dt seconds at the given rate. */
    float advance (const LfoParams& p, float dtSeconds, float bpm) noexcept
    {
        const float rate = p.sync ? (bpm / 60.0f) / kLfoSyncBeats[clampIndex (p.syncDiv)] : p.rateHz;
        setPhase (phase + rate * dtSeconds);
        return value (p.shape);
    }

    /** Host transport running + sync: lock phase to song position (ppq). */
    float locked (const LfoParams& p, double ppq) noexcept
    {
        const double cycles = ppq / (double) kLfoSyncBeats[clampIndex (p.syncDiv)];
        setPhase ((float) (cycles - std::floor (cycles)));
        return value (p.shape);
    }

private:
    static int clampIndex (int i) noexcept { return std::min (std::max (i, 0), kNumLfoSyncDivisions - 1); }

    void setPhase (float newPhase) noexcept
    {
        float wrapped = newPhase - std::floor (newPhase);
        if (wrapped < phase - 0.5f || newPhase >= 1.0f)   // wrapped around: new random values
        {
            prev = target;
            target = rng.nextBipolar();
            held = target;
        }
        phase = wrapped;
    }

    float value (LfoShape s) const noexcept
    {
        switch (s)
        {
            case LfoShape::sine:         return std::sin (kTwoPi * phase);
            case LfoShape::triangle:     return 1.0f - 4.0f * std::abs (phase - 0.5f);
            case LfoShape::sawUp:        return 2.0f * phase - 1.0f;
            case LfoShape::sawDown:      return 1.0f - 2.0f * phase;
            case LfoShape::square:       return phase < 0.5f ? 1.0f : -1.0f;
            case LfoShape::sampleHold:   return held;
            case LfoShape::smoothRandom: { const float t = 0.5f - 0.5f * std::cos (kPi * phase); return prev + (target - prev) * t; }
            case LfoShape::count:
            default:                     return 0.0f;
        }
    }

    Random rng;
    float phase = 0.0f, held = 0.0f, target = 0.0f, prev = 0.0f;
};

} // namespace jousimies::dsp
