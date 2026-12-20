/*
  ==============================================================================
    Jousimies - TranceGate.h

    Tempo-synced 16-step trance gate on the summed layers (before the master
    saturation). Each step has its own level (0 = closed, 1 = fully open);
    swing delays every second step; attack / release shape each opening so
    the gate can go from hard chopping to soft breathing pulses.

    Timing: locked to the host song position while the transport runs; when it
    is stopped the gate free-runs at the host tempo and restarts from step 1
    when you play into silence.
  ==============================================================================
*/
#pragma once

#include "DspUtils.h"
#include <array>

namespace jousimies::dsp
{

inline constexpr float kGateDivisionBeats[] = { 1.0f, 0.5f, 0.25f, 0.125f, 1.0f / 3.0f, 1.0f / 6.0f, 0.75f, 0.375f };
inline constexpr const char* kGateDivisionNames[] = { "1/4", "1/8", "1/16", "1/32", "1/8 T", "1/16 T", "1/8 D", "1/16 D" };
constexpr int kNumGateDivisions = (int) (sizeof (kGateDivisionBeats) / sizeof (float));
constexpr int kGateMaxSteps = 16;

struct TranceGateParams
{
    bool  on        = false;
    int   division  = 2;       // index into kGateDivisionBeats (1/16)
    int   steps     = 16;      // pattern length 1..16
    float depth     = 1.0f;    // 0 = no effect, 1 = full gating
    float length    = 0.6f;    // fraction of each step the gate stays open
    float swing     = 0.0f;    // 0 .. 0.5
    float attackMs  = 3.0f;
    float releaseMs = 40.0f;
    std::array<float, kGateMaxSteps> levels { 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0 };
};

/** Built-in step patterns. Picking one in the UI writes the 16 (automatable)
    step levels, which you can then edit freely. */
struct GatePattern { const char* name; float levels[kGateMaxSteps]; };

inline constexpr GatePattern kGatePatterns[] = {
    { "Classic 16ths",   { 1,0,1,0, 1,0,1,0, 1,0,1,0, 1,0,1,0 } },
    { "Trance Drive",    { 1,0,1,1, 0,1,0,1, 1,0,1,1, 0,1,1,0 } },
    { "Offbeat",         { 0,0,1,0, 0,0,1,0, 0,0,1,0, 0,0,1,0 } },
    { "Pump (sidechain)",{ 0.1f,0.45f,0.8f,1, 0.1f,0.45f,0.8f,1, 0.1f,0.45f,0.8f,1, 0.1f,0.45f,0.8f,1 } },
    { "Gallop",          { 1,0,1,1, 1,0,1,1, 1,0,1,1, 1,0,1,1 } },
    { "Dotted 3-3-2",    { 1,0,0,1, 0,0,1,0, 1,0,0,1, 0,0,1,0 } },
    { "Broken Beat",     { 1,0,0,1, 0,1,0,0, 1,0,1,0, 0,1,0,1 } },
    { "Stutter",         { 1,1,1,1, 0,0,0,0, 1,0,1,0, 1,1,0,0 } },
    { "Half Time",       { 1,1,1,0, 0,0,0,0, 1,1,1,0, 0,0,0,0 } },
    { "Accents",         { 1,0.3f,0.6f,0.3f, 1,0.3f,0.6f,0.3f, 1,0.3f,0.6f,0.3f, 1,0.3f,0.6f,0.3f } },
    { "Build Up",        { 0.1f,0,0.2f,0, 0.3f,0,0.4f,0.2f, 0.5f,0.3f,0.6f,0.4f, 0.8f,0.6f,0.9f,1 } },
    { "Fade Out",        { 1,0.9f,0.8f,0.7f, 0.6f,0.5f,0.45f,0.4f, 0.35f,0.3f,0.25f,0.2f, 0.15f,0.1f,0.05f,0 } },
    { "Morse",           { 1,0,1,1, 1,0,1,0, 0,1,1,1, 0,1,0,0 } },
    { "Swell Pulse",     { 0.2f,0.4f,0.6f,0.8f, 1,0.8f,0.6f,0.4f, 0.2f,0.4f,0.6f,0.8f, 1,0.8f,0.6f,0.4f } },
    { "Ghost Notes",     { 1,0.25f,0.25f,1, 0.25f,0.25f,1,0.25f, 1,0.25f,0.25f,1, 0.25f,1,0.25f,0.25f } },
    { "Open (all on)",   { 1,1,1,1, 1,1,1,1, 1,1,1,1, 1,1,1,1 } },
};
constexpr int kNumGatePatterns = (int) (sizeof (kGatePatterns) / sizeof (GatePattern));

class TranceGate
{
public:
    void prepare (float sampleRate) noexcept
    {
        sr = sampleRate;
        gain = 1.0f;
        currentStep = 0;
    }

    void reset() noexcept { gain = 1.0f; }

    /** beatPos = position in quarter notes at the first sample of this block. */
    void process (const TranceGateParams& p, float* left, float* right, int n, double beatPos, float bpm) noexcept
    {
        const float depthTarget = p.on ? clampf (p.depth, 0.0f, 1.0f) : 0.0f;
        const float depthStep = (depthTarget - depth) / (float) std::max (1, n);   // click-free on/off

        if (depthTarget <= 0.0f && depth <= 0.0f)
            return;

        const float atk = std::exp (-1.0f / (std::max (0.1f, p.attackMs)  * 0.001f * sr));
        const float rel = std::exp (-1.0f / (std::max (0.1f, p.releaseMs) * 0.001f * sr));
        const double beatsPerStep = (double) kGateDivisionBeats[std::min (std::max (p.division, 0), kNumGateDivisions - 1)];
        const double beatsPerSample = (double) bpm / 60.0 / (double) sr;
        const int steps = std::min (std::max (p.steps, 1), kGateMaxSteps);
        const float split = 1.0f + clampf (p.swing, 0.0f, 0.5f);   // where the odd step starts inside a pair

        for (int i = 0; i < n; ++i)
        {
            const double posSteps = (beatPos + beatsPerSample * i) / beatsPerStep;
            const double pairIndex = std::floor (posSteps * 0.5);
            const float pairPos = (float) (posSteps - pairIndex * 2.0);   // 0..2

            int stepInPair; float frac;
            if (pairPos < split) { stepInPair = 0; frac = pairPos / split; }
            else                 { stepInPair = 1; frac = (pairPos - split) / (2.0f - split); }

            const long long absStep = (long long) pairIndex * 2 + stepInPair;
            currentStep = (int) (((absStep % steps) + steps) % steps);

            const float level = clampf (p.levels[(size_t) currentStep], 0.0f, 1.0f);
            const float target = frac < p.length ? level : 0.0f;
            const float coef = target > gain ? atk : rel;
            gain = target + coef * (gain - target);

            depth += depthStep;
            const float g = 1.0f - depth * (1.0f - gain);
            left[i]  *= g;
            right[i] *= g;
        }
        depth = depthTarget;
    }

    int getCurrentStep() const noexcept { return currentStep; }

private:
    float sr = 48000.0f, gain = 1.0f, depth = 0.0f;
    int currentStep = 0;
};

} // namespace jousimies::dsp
