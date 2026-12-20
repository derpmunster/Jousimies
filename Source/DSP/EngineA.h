/*
  ==============================================================================
    Jousimies - EngineA.h

    ENGINE A: virtual analog subtractive string body (one voice of DSP).

      2x PolyBLEP saw, detuned +/- N cents
      1x PolyBLEP sub square, -1 octave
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
    float resonance          = 0.1f;    // 0..1 of self-oscillation (UI limits to 0..0.2)
    float keyTrack           = 0.5f;    // 0..1
    float filterEnvOctaves   = 2.0f;    // filter envelope depth
    float velocityToCutoff   = 1.0f;    // octaves at full velocity (scaled by velocitySens)
    float velocitySens       = 0.5f;    // 0..1

    float ampAttack = 0.25f, ampDecay = 0.3f, ampSustain = 0.8f, ampRelease = 1.0f;
    float filtAttack = 0.4f, filtDecay = 0.8f, filtSustain = 0.5f, filtRelease = 1.2f;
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
            sub .setPhase (rng.nextUnipolar());
            filter.reset();
            bodyPrimed = choirPrimed = false;
            driftCommon.randomiseStart();
            driftSaw1.randomiseStart();
            driftSaw2.randomiseStart();
            driftSub.randomiseStart();
        }

        ampEnv.noteOn();
        filtEnv.noteOn();
    }

    void releaseNote (float releaseScale) noexcept
    {
        ampEnv.noteOff (releaseScale);
        filtEnv.noteOff (releaseScale);
    }

    void kill() noexcept         { ampEnv.kill(); }
    void hardReset() noexcept    { ampEnv.reset(); filtEnv.reset(); filter.reset(); bodyPrimed = choirPrimed = false; choirZ1 = choirZ2 = 0.0f; }
    float getFilterEnvLevel() const noexcept { return filtEnv.getLevel(); }

    bool  isActive() const noexcept     { return ampEnv.isActive(); }
    bool  isReleasing() const noexcept  { return ampEnv.isReleasing(); }
    bool  isKilled() const noexcept     { return ampEnv.getStage() == AdsrEnvelope::Stage::fastKill; }
    float getLevel() const noexcept     { return ampEnv.getLevel(); }

    /** Last computed oscillator frequency of saw 1 (Hz) - used by the tests. */
    float getDebugFrequency() const noexcept { return debugFreq; }

    /** Adds n (<= kControlBlock) samples of this voice into outL / outR (the
        filtered string body). If choirL / choirR are not null, the unfiltered
        oscillator mix (same envelope and pan) is also added there: that is the
        bright source the formant choir needs. */
    void render (const EngineAParams& p, const VoiceModulation& m, float* outL, float* outR,
                 float* choirL, float* choirR, int n) noexcept
    {
        ampEnv.setParameters  (p.ampAttack,  p.ampDecay,  p.ampSustain,  p.ampRelease);
        filtEnv.setParameters (p.filtAttack, p.filtDecay, p.filtSustain, p.filtRelease);

        // ---- Pitch (control rate) -------------------------------------------------
        // Drift: up to the default it is the gentle +/- 2 cents of a healthy instrument; past
        // it the walk widens quickly to +/- 12 cents (an old machine that needs a service).
        const float drift = clampf (p.driftAmount, 0.0f, 1.0f);
        const float over  = std::max (0.0f, drift - 0.5f);
        const float driftCents = 4.0f * drift + 32.0f * over * over;
        const float dc = driftCommon.next();
        const float d1 = driftSaw1.next(), d2 = driftSaw2.next(), ds = driftSub.next();
        const float cents1 = -p.detuneCents + driftCents * (0.75f * dc + 0.25f * d1);
        const float cents2 =  p.detuneCents + driftCents * (0.75f * dc + 0.25f * d2);
        const float centsS =                  driftCents * (0.75f * dc + 0.25f * ds);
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

        // ---- Filter (control rate, interpolated per sample) -----------------------
        const float fenv = filtEnv.getLevel();
        const float octaves = p.keyTrack * (m.pitchNote - 60.0f) / 12.0f
                            + fenv * p.filterEnvOctaves
                            + velocity * p.velocityToCutoff * p.velocitySens
                            + m.cutoffOctaves
                            + cutoffTolerance + cutoffWander;

        // A wide sweet spot for the Cutoff knob:
        //  - the filter never closes below the note itself (a soft floor at 0.8 x its pitch), so
        //    the lowest settings give a soft, round tone instead of silence;
        //  - a dark sound is quieter to the ear than a bright one of the same level, so the level
        //    comes up gently as the filter closes (1.6 dB per octave below 4 kHz, +8 dB at most).
        const float noteHz  = midiNoteToHz (m.pitchNote);
        const float wanted  = p.cutoffHz * std::exp2 (octaves);
        const float floorHz = 0.8f * noteHz;
        const float fc      = std::min (sr * 0.45f, std::sqrt (wanted * wanted + floorHz * floorHz));
        filter.setBlockTarget (fc, p.resonance, n);
        const float darkOctaves = clampf (std::log2 (4000.0f / fc), 0.0f, 5.0f);
        const float bodyTarget  = dbToGain (1.6f * darkOctaves) * levelWander;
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

        for (int i = 0; i < n; ++i)
        {
            filtEnv.process();
            const float env = ampEnv.process();

            const float saws = saw1.process() + saw2.process();
            float x = saws * sawGain + sub.process() * subGain;
            x *= 0.3f;                              // keep the ladder's tanh in its soft region
            body += bodyStep;
            const float y = filter.process (x) * 1.6f * env * body;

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
                const float c = v2 * 0.5f * env * levelWander;
                choirL[i] += c * m.gainL;
                choirR[i] += c * m.gainR;
            }
        }
    }

private:
    float sr = 48000.0f;
    float velocity = 1.0f;
    float cutoffTolerance = 0.0f;
    float debugFreq = 0.0f;
    float body = 1.0f;                       // level lift for dark settings (and the drift's level walk)
    bool  bodyPrimed = false, choirPrimed = false;
    float choirG = 0.1f, choirGStep = 0.0f, choirZ1 = 0.0f, choirZ2 = 0.0f;   // the choir source's lowpass

    PolyBlepSaw saw1, saw2;
    PolyBlepSquare sub;
    AnalogDrift driftCommon, driftSaw1, driftSaw2, driftSub;
    LadderFilter filter;
    AdsrEnvelope ampEnv, filtEnv;
    Random rng;
};

} // namespace jousimies::dsp
