/*
  ==============================================================================
    Jousimies - EngineA.h

    ENGINE A: virtual analog subtractive string body (one voice of DSP).

      2x PolyBLEP saw, detuned +/- N cents (Section: from one player to four)
      1x PolyBLEP sub square, -1 octave
      Bow: rosin noise in step with the string, a harder and brighter start
      Per-voice analog drift (independent random walks, see AnalogDrift.h)
      24 dB/oct ladder lowpass with its own ADSR
      Analog-style amp ADSR

    This class knows nothing about MIDI, MPE or hosts. It is told a pitch (in
    fractional MIDI notes), a cutoff offset and output gains every control
    block by PerNoteVoice, which owns the per-note expression state.
  ==============================================================================
*/
#pragma once

#include "AnalogDrift.h"
#include "Envelope.h"
#include "LadderFilter.h"
#include "ToneFilter.h"

namespace jousimies::dsp
{

/** Snapshot of the (already smoothed) global parameters for Engine A. */
struct EngineAParams
{
    float sawLevel           = 1.0f;    // 0..1
    float subLevel           = 0.35f;   // 0..1
    float detuneCents        = 6.0f;    // each saw is offset by +/- this amount
    float driftAmount        = 0.5f;    // 0..1 -> +/- 2 cents at the default, +/- 12 at full, and the
                                        //         filter and level of every voice wander with it
    float cutoffHz           = 3500.0f;
    float cutoffHomeHz       = 0.0f;    // where the preset has Cutoff (0: where it is now); for who sings: see NoteFilter
    int   filterType         = 0;       // FilterType
    float resonance          = 0.1f;    // 0..1 of self-oscillation (UI limits to 0..0.2)
    float keyTrack           = 0.5f;    // 0..1
    float filterEnvOctaves   = 2.0f;    // filter envelope depth
    float velocityToCutoff   = 1.0f;    // octaves at full velocity (scaled by velocitySens)
    float velocitySens       = 0.5f;    // 0..1

    float ampAttack = 0.25f, ampDecay = 0.3f, ampSustain = 0.8f, ampRelease = 1.0f;
    float filtAttack = 0.4f, filtDecay = 0.8f, filtSustain = 0.5f, filtRelease = 1.2f;
    float ampCurveA = 0.0f, ampCurveD = 0.0f, ampCurveR = 0.0f;      // -1..1, see Envelope.h
    float filtCurveA = 0.0f, filtCurveD = 0.0f, filtCurveR = 0.0f;

    // The Strings panel
    float section            = 0.5f;    // 0 = one player (one saw), 0.5 = two (as up to 0.3.9), 1 = four, spread wider
    float bow                = 0.0f;    // 0..1: rosin noise, and a harder, brighter start of every note
};

/** Per-voice, per-control-block modulation computed by PerNoteVoice. */
struct VoiceModulation
{
    float pitchNote      = 60.0f;  // fractional MIDI note incl. per-note bend + vibrato
    float cutoffOctaves  = 0.0f;   // per-note offset (pressure, timbre, ...)
    float gainL          = 1.0f;
    float gainR          = 1.0f;
};

//==============================================================================
class PolyBlepSaw
{
public:
    void  setPhase (float p) noexcept     { phase = p; }
    void  setIncrement (float i) noexcept { inc = i; }

    float process() noexcept
    {
        const float y = 2.0f * phase - 1.0f - polyBlep (phase, inc);
        phase += inc;
        if (phase >= 1.0f) phase -= 1.0f;
        return y;
    }

private:
    float phase = 0.0f, inc = 0.0f;
};

class PolyBlepSquare
{
public:
    void  setPhase (float p) noexcept     { phase = p; }
    void  setIncrement (float i) noexcept { inc = i; }

    float process() noexcept
    {
        float y = phase < 0.5f ? 1.0f : -1.0f;
        y += polyBlep (phase, inc);
        float t2 = phase + 0.5f;
        if (t2 >= 1.0f) t2 -= 1.0f;
        y -= polyBlep (t2, inc);
        phase += inc;
        if (phase >= 1.0f) phase -= 1.0f;
        return y;
    }

private:
    float phase = 0.0f, inc = 0.0f;
};

//==============================================================================
class EngineAVoice
{
public:
    void prepare (float sampleRate, int voiceIndex) noexcept
    {
        sr = sampleRate;
        const float controlRate = sr / (float) kControlBlock;
        const uint32_t base = 0xA511E9B3u * (uint32_t) (voiceIndex + 1);

        driftCommon.prepare (controlRate, base ^ 0x1234567u, 3.0f);
        driftSaw1  .prepare (controlRate, base ^ 0x2468ACEu, 1.7f);
        driftSaw2  .prepare (controlRate, base ^ 0x369CF03u, 1.9f);
        driftSub   .prepare (controlRate, base ^ 0x48D159Eu, 2.3f);
        driftSaw3  .prepare (controlRate, base ^ 0x5A17C3Du, 2.1f);
        driftSaw4  .prepare (controlRate, base ^ 0x6B3E5F1u, 1.5f);
        noiseSeed = (base ^ 0x7F4A7C15u) | 1u;

        rng.setSeed (base ^ 0xDEADBEEFu);
        // "Voice card" tolerance: every voice's filter sits slightly differently.
        cutoffTolerance = rng.nextBipolar() * 0.08f;   // +/- 0.08 octave

        filter.prepare (sr);
        ampEnv.prepare (sr);
        filtEnv.prepare (sr);
        ampEnv.reset();
        filtEnv.reset();
    }

    void startNote (float vel) noexcept
    {
        velocity = vel;

        if (! ampEnv.isActive())
        {
            // Free-running oscillators: random start phase, like real VCOs.
            saw1.setPhase (rng.nextUnipolar());
            saw2.setPhase (rng.nextUnipolar());
            saw3.setPhase (rng.nextUnipolar());
            saw4.setPhase (rng.nextUnipolar());
            sub .setPhase (rng.nextUnipolar());
            filter.reset();
            clearTone();
            typeNow = -1;
            bodyPrimed = choirPrimed = false;
            driftCommon.randomiseStart();
            driftSaw1.randomiseStart();
            driftSaw2.randomiseStart();
            driftSub.randomiseStart();
            driftSaw3.randomiseStart();
            driftSaw4.randomiseStart();
        }

        noteTime = 0.0f;
        ampEnv.noteOn();
        filtEnv.noteOn();
    }

    /** This note has just started, and goes on from another voice's: its envelopes set out from where those of
        that note are (or were, when it was let go a moment ago), not from nothing. share: of its loudness. */
    void goOnFrom (const EngineAVoice& before, float share) noexcept
    {
        auto levelOf = [] (const AdsrEnvelope& e) noexcept { return e.getStage() == AdsrEnvelope::Stage::release ? std::max (e.getLevel(), e.getReleaseStart()) : e.getLevel(); };
        ampEnv.startFrom (levelOf (before.ampEnv) * share);
        filtEnv.startFrom (levelOf (before.filtEnv));
        ampEnv.noteOn();
        filtEnv.noteOn();
    }

    void releaseNote (float releaseScale) noexcept
    {
        ampEnv.noteOff (releaseScale);
        filtEnv.noteOff (releaseScale);
    }

    void kill() noexcept         { ampEnv.kill(); }
    void hardReset() noexcept    { ampEnv.reset(); filtEnv.reset(); filter.reset(); clearTone(); typeNow = -1; bodyPrimed = choirPrimed = false; choirZ1 = choirZ2 = 0.0f; noise = 0.0f; }
    float getFilterEnvLevel() const noexcept { return filtEnv.getLevel(); }
    const AdsrEnvelope& getAmpEnv() const noexcept    { return ampEnv; }
    const AdsrEnvelope& getFilterEnv() const noexcept { return filtEnv; }

    bool  isActive() const noexcept     { return ampEnv.isActive(); }
    bool  isReleasing() const noexcept  { return ampEnv.isReleasing(); }
    bool  isKilled() const noexcept     { return ampEnv.getStage() == AdsrEnvelope::Stage::fastKill; }
    float getLevel() const noexcept     { return ampEnv.getLevel(); }
    /** The note is still on its way up to its full level. */
    bool  isSwellingIn() const noexcept { return ampEnv.getStage() == AdsrEnvelope::Stage::attack; }

    /** Last computed oscillator frequency of saw 1 (Hz) - used by the tests. */
    float getDebugFrequency() const noexcept { return debugFreq; }

    /** Adds n (<= kControlBlock) samples of this voice into outL / outR (the
        filtered string body). If choirL / choirR are not null, the unfiltered
        oscillator mix (same envelope and pan) is also added there: that is the
        bright source the formant choir needs. */
    void render (const EngineAParams& p, const VoiceModulation& m, float* outL, float* outR,
                 float* choirL, float* choirR, int n) noexcept
    {
        ampEnv.setParameters  (p.ampAttack,  p.ampDecay,  p.ampSustain,  p.ampRelease,  p.ampCurveA,  p.ampCurveD,  p.ampCurveR);
        filtEnv.setParameters (p.filtAttack, p.filtDecay, p.filtSustain, p.filtRelease, p.filtCurveA, p.filtCurveD, p.filtCurveR);

        // ---- The Strings panel: Section and Bow -----------------------------------
        // Section: below the middle the second player fades out and moves into tune (one
        // instrument); above it two more join, a little further out of tune and a little softer.
        const float section = clampf (p.section, 0.0f, 1.0f);
        const float pairAmount  = std::min (1.0f, section * 2.0f);
        const float outerAmount = clampf (section * 2.0f - 1.0f, 0.0f, 1.0f);
        const float secondGain  = pairAmount, outerGain = 0.8f * outerAmount * (2.0f - outerAmount);
        const float sawNorm     = std::sqrt (2.0f / (1.0f + secondGain * secondGain + 2.0f * outerGain * outerGain));
        // Bow: the start of a bowed note is a little flat, bright and noisy before it settles.
        const float bow       = clampf (p.bow, 0.0f, 1.0f);
        const float dtBlock   = (float) n / sr;
        const float onset     = std::exp (-noteTime / 0.07f);
        const float bowScoop  = -22.0f * bow * std::exp (-noteTime / 0.045f);          // cents
        const float bowBright = 1.3f * bow * onset;                                     // octaves
        const float noiseTarget = bow * bow * (0.10f + 0.5f * onset);
        noteTime += dtBlock;

        // ---- Pitch (control rate) -------------------------------------------------
        // Drift: up to the default it is the gentle +/- 2 cents of a healthy instrument; past
        // it the walk widens quickly to +/- 12 cents (an old machine that needs a service).
        const float drift = clampf (p.driftAmount, 0.0f, 1.0f);
        const float over  = std::max (0.0f, drift - 0.5f);
        const float driftCents = 4.0f * drift + 32.0f * over * over;
        const float dc = driftCommon.next();
        const float d1 = driftSaw1.next(), d2 = driftSaw2.next(), ds = driftSub.next();
        const float d3 = driftSaw3.next(), d4 = driftSaw4.next();
        const float detune = p.detuneCents * (0.25f + 0.75f * pairAmount) * (1.0f + 0.35f * outerAmount);
        const float cents1 = -detune + bowScoop + driftCents * (0.75f * dc + 0.25f * d1);
        const float cents2 =  detune + bowScoop + driftCents * (0.75f * dc + 0.25f * d2);
        const float cents3 = -detune * 2.35f + bowScoop + driftCents * (0.55f * dc + 0.45f * d3);
        const float cents4 =  detune * 2.10f + bowScoop + driftCents * (0.55f * dc + 0.45f * d4);
        const float centsS =                   bowScoop + driftCents * (0.75f * dc + 0.25f * ds);
        // The same walks move each voice's filter (up to +/- 0.4 octave) and level (+/- 1.5 dB)
        // a little: no two notes of a chord sit still together, which is the life in old strings.
        const float cutoffWander = drift * drift * 0.4f * ds;
        const float levelWander  = 1.0f + drift * drift * 0.17f * d1;

        const float f1 = midiNoteToHz (m.pitchNote + cents1 * 0.01f);
        const float f2 = midiNoteToHz (m.pitchNote + cents2 * 0.01f);
        const float fs = midiNoteToHz (m.pitchNote - 12.0f + centsS * 0.01f);
        debugFreq = f1;

        const float maxInc = 0.45f;
        saw1.setIncrement (std::min (maxInc, f1 / sr));
        saw2.setIncrement (std::min (maxInc, f2 / sr));
        sub .setIncrement (std::min (maxInc, fs / sr));
        const bool outer = outerGain > 0.0f;
        if (outer)
        {
            saw3.setIncrement (std::min (maxInc, midiNoteToHz (m.pitchNote + cents3 * 0.01f) / sr));
            saw4.setIncrement (std::min (maxInc, midiNoteToHz (m.pitchNote + cents4 * 0.01f) / sr));
        }

        // ---- Filter (control rate, interpolated per sample) -----------------------
        const float fenv = filtEnv.getLevel();
        const float octaves = p.keyTrack * (m.pitchNote - 60.0f) / 12.0f
                            + fenv * p.filterEnvOctaves
                            + velocity * p.velocityToCutoff * p.velocitySens
                            + m.cutoffOctaves + bowBright
                            + cutoffTolerance + cutoffWander;

        // A wide sweet spot for the Cutoff knob:
        //  - the filter never closes below the note itself (a soft floor at 0.8 x its pitch), so
        //    the lowest settings give a soft, round tone instead of silence;
        //  - a dark sound is quieter to the ear than a bright one of the same level, so the level
        //    comes up gently as the filter closes (1.6 dB per octave below 4 kHz, +8 dB at most).
        const float noteHz  = midiNoteToHz (m.pitchNote);
        const float wanted  = p.cutoffHz * std::exp2 (octaves);
        const float floorHz = 0.8f * noteHz;
        // Another Type than the ladder comes in after a few milliseconds of silence, so that it does not click.
        if (typeNow < 0) { typeNow = p.filterType; typeGain = 1.0f; }
        else if (typeNow != p.filterType && typeGain <= 0.0f) { typeNow = p.filterType; filter.reset(); clearTone(); bodyPrimed = choirPrimed = false; }
        const float typeStep = (typeNow != p.filterType ? -1.0f : typeGain < 1.0f ? 1.0f : 0.0f) / (0.005f * sr);
        const bool  ladder = typeNow == (int) FilterType::lowpass24, lowpass = isLowpass (typeNow);
        const float fc      = lowpass ? std::min (sr * 0.45f, std::sqrt (wanted * wanted + floorHz * floorHz)) : filterStandsAt (typeNow, wanted, noteHz, sr);
        if (ladder) filter.setBlockTarget (fc, p.resonance, n);
        else        tone.setBlock (typeNow, fc, p.resonance, sr, n);
        const float darkOctaves = clampf (std::log2 (4000.0f / fc), 0.0f, 5.0f);
        const float bodyTarget  = (lowpass ? dbToGain (1.6f * darkOctaves) : filterLift (typeNow, fc, noteHz)) * levelWander;
        const float sawLift = lowpass ? 1.0f : filterLift (typeNow, fc, noteHz);
        if (! bodyPrimed) { body = bodyTarget; bodyPrimed = true; }
        const float bodyStep = (bodyTarget - body) / (float) n;

        // The choir's source follows the same filter, a good octave above it, so the Cutoff knob
        // and the filter envelope shape the choir as they shape the strings.
        if (choirL != nullptr)
        {
            const float g = std::tan (kPi * std::min (sr * 0.45f, fc * 2.5f) / sr);
            if (! choirPrimed) { choirG = g; choirPrimed = true; choirZ1 = choirZ2 = 0.0f; }
            choirGStep = (g - choirG) / (float) n;
        }
        else choirPrimed = false;

        // ---- Audio rate -----------------------------------------------------------
        const float sawGain = p.sawLevel;
        const float subGain = p.subLevel;
        const float noiseStep = (noiseTarget - noise) / (float) n;
        const bool  noisy = noiseTarget > 1.0e-5f || noise > 1.0e-5f;

        for (int i = 0; i < n; ++i)
        {
            filtEnv.process();
            const float env = ampEnv.process();

            const float first = saw1.process();
            float saws = first + secondGain * saw2.process();
            if (outer) saws += outerGain * (saw3.process() + saw4.process());
            saws *= sawNorm;
            if (noisy)
            {
                // Rosin: noise that comes and goes with the string's own movement (it sticks, then slips)
                noiseSeed = noiseSeed * 1664525u + 1013904223u;
                noise += noiseStep;
                saws += (float) (int32_t) noiseSeed * (1.0f / 2147483648.0f) * (0.5f + 0.5f * first) * noise * 2.0f;
            }
            float x = saws * sawGain + sub.process() * subGain;
            x *= 0.3f;                              // keep the ladder's tanh in its soft region
            body += bodyStep;
            float y = (ladder ? filter.process (x) : tone.process (fastTanh (x), toneState[0], i)) * 1.6f * env * body;
            if (typeStep != 0.0f) { typeGain = clampf (typeGain + typeStep, 0.0f, 1.0f); y *= typeGain; }

            outL[i] += y * m.gainL;
            outR[i] += y * m.gainR;

            if (choirL != nullptr)
            {
                // saws only (the sub muddies the vowels), through a 12 dB lowpass that follows the filter
                choirG += choirGStep;
                const float a1 = 1.0f / (1.0f + choirG * (choirG + 1.4142f)), a2 = choirG * a1, a3 = choirG * a2;
                const float v3 = saws - choirZ2, v1 = a1 * choirZ1 + a2 * v3, v2 = choirZ2 + a2 * choirZ1 + a3 * v3;
                choirZ1 = 2.0f * v1 - choirZ1;
                choirZ2 = 2.0f * v2 - choirZ2;
                float c = (lowpass ? v2 : tone.process (saws, toneState[1], i) * sawLift) * 0.5f * env * levelWander;
                if (typeStep != 0.0f) c *= typeGain;
                choirL[i] += c * m.gainL;
                choirR[i] += c * m.gainR;
            }
        }
    }

    /** The note's envelopes and clock without its sound, for a note that another engine plays
        alone (the Acoustic engine with Machine at nothing): the players still follow the AMP and
        FILTER envelopes. When the string machine comes back in, it starts clean. */
    void idle (const EngineAParams& p, int n) noexcept
    {
        ampEnv.setParameters  (p.ampAttack,  p.ampDecay,  p.ampSustain,  p.ampRelease,  p.ampCurveA,  p.ampCurveD,  p.ampCurveR);
        filtEnv.setParameters (p.filtAttack, p.filtDecay, p.filtSustain, p.filtRelease, p.filtCurveA, p.filtCurveD, p.filtCurveR);
        noteTime += (float) n / sr;
        for (int i = 0; i < n; ++i)
        {
            filtEnv.process();
            ampEnv.process();
        }
        filter.reset();
        clearTone();
        typeNow = -1;
        bodyPrimed = choirPrimed = false;
        noise = 0.0f;
    }

private:
    float sr = 48000.0f;
    float velocity = 1.0f;
    float cutoffTolerance = 0.0f;
    float debugFreq = 0.0f;
    float body = 1.0f;                       // level lift for dark settings (and the drift's level walk)
    bool  bodyPrimed = false, choirPrimed = false;
    float choirG = 0.1f, choirGStep = 0.0f, choirZ1 = 0.0f, choirZ2 = 0.0f;   // the choir source's lowpass

    float noteTime = 0.0f, noise = 0.0f;
    uint32_t noiseSeed = 1u;

    PolyBlepSaw saw1, saw2, saw3, saw4;
    PolyBlepSquare sub;
    AnalogDrift driftCommon, driftSaw1, driftSaw2, driftSub, driftSaw3, driftSaw4;
    LadderFilter filter;
    // Every other Type: its curve, what the strings and the classic choir's saws remember of it, which one sounds, and its fade
    ToneCurve tone;
    ToneCurve::State<float> toneState[2][2];
    int   typeNow = -1;
    float typeGain = 1.0f;
    void clearTone() noexcept { tone.reset(); for (auto& part : toneState) for (auto& s : part) s = {}; }
    AdsrEnvelope ampEnv, filtEnv;
    Random rng;
};

} // namespace jousimies::dsp
