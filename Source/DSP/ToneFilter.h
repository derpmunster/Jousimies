/*
  ==============================================================================
    Jousimies - ToneFilter.h

    The kinds of filter that Type offers beside the ladder of LadderFilter.h, and
    the filter of a note that others than the string machine play or sing.

    ToneCurve is one control block of a filter: a state variable filter (Zavalishin,
    "The Art of VA Filter Design", ch. 4), or two of them one after the other for
    24 dB per octave. Its numbers are worked out once per sample and used for any
    number of channels.

    NoteFilter is what a note of the Voices engine or of the Acoustic engine goes
    through. A singer has a throat and a player a bow, and no filter: their presets
    were made, and approved, without one, whatever their Cutoff says. So a low-pass
    rests as long as Cutoff stands where the preset has it (its home), and every
    sample stays what it was. From there down it closes, all the way to the left end
    of the knob; from there up the sound gets brighter. The other kinds are always
    there once they are chosen, at the frequency that Cutoff names.
  ==============================================================================
*/
#pragma once

#include "DspUtils.h"
#include "Four.h"

namespace jousimies::dsp
{

/** New kinds at the end only: projects and presets store the number. */
enum class FilterType { lowpass24 = 0, lowpass12, bandpass, highpass, notch, count };
inline constexpr const char* kFilterTypeNames[(size_t) FilterType::count] = { "Low-pass 24 dB", "Low-pass 12 dB", "Band-pass", "High-pass", "Notch" };
inline constexpr bool isLowpass (int type) noexcept { return type == (int) FilterType::lowpass24 || type == (int) FilterType::lowpass12; }

/** Where a filter stands that is asked for so many Hertz by a note of that pitch. No setting is silent: a low-pass and
    a band-pass never go below the note, and a high-pass and a band-pass never leave it altogether. */
inline float filterStandsAt (int type, float wantedHz, float noteHz, float sr) noexcept
{
    float hz = std::max (10.0f, wantedHz);
    const auto notUnder = [&hz] (float least) { hz = std::sqrt (hz * hz + least * least); };
    const auto notOver  = [&hz] (float most)  { hz = hz * most / std::sqrt (hz * hz + most * most); };
    if (type == (int) FilterType::highpass) notOver (6.0f * noteHz);
    else if (type == (int) FilterType::bandpass) { notOver (std::max (12.0f * noteHz, 3000.0f)); notUnder (0.8f * noteHz); }
    else if (isLowpass (type)) notUnder (0.8f * noteHz);
    return std::min (sr * 0.45f, hz);
}

/** What is left of a sound comes up a little, so that a turn of the knob changes the color more than the loudness. */
inline float filterLift (int type, float standsAt, float noteHz) noexcept
{
    if (type == (int) FilterType::highpass) return dbToGain (2.0f * clampf (std::log2 (standsAt / noteHz), 0.0f, 4.0f));
    if (type == (int) FilterType::bandpass) return dbToGain (4.0f + 1.5f * clampf (std::log2 (standsAt / noteHz), 0.0f, 4.0f));
    return 1.0f;
}

//==============================================================================
class ToneCurve
{
public:
    /** What one stage remembers, of one channel (float) or of four side by side (Four). */
    template <typename X> struct State { X a { 0.0f }, b { 0.0f }; };

    void reset() noexcept { primed = false; }

    /** Once per control block, before any channel. */
    void setBlock (int filterType, float hz, float resonance01, float sr, int n) noexcept
    {
        type = filterType;
        const float to = std::tan (kPi * clampf (hz, 10.0f, sr * 0.45f) / sr), r = 1.0f - std::exp (-5.0f * clampf (resonance01, 0.0f, 0.95f));      // (the knob goes to 0.2: 0.63 of the way)
        if (! primed) { g = to; primed = true; }
        const float step = (to - g) / (float) std::max (1, n);
        // (24 dB: the two halves of a Butterworth filter, the first of which can ring)
        k[0] = type == (int) FilterType::lowpass24 ? 0.7654f * (1.0f - 0.8f * r) : 1.4142f * (1.0f - 0.85f * r);
        k[1] = 1.8478f;
        for (int s = 0; s < stages(); ++s)
        {
            float at = g;
            for (int i = 0; i < n; ++i)
            {
                at += step;
                a1[s][i] = 1.0f / (1.0f + at * (at + k[s]));
                a2[s][i] = at * a1[s][i];
                a3[s][i] = at * a2[s][i];
            }
        }
        g = to;
    }

    int stages() const noexcept { return type == (int) FilterType::lowpass24 ? 2 : 1; }

    /** Sample i of this block. state: one for every stage. */
    template <typename X>
    X process (X x, State<X>* state, int i) const noexcept
    {
        const X two (2.0f), ring (k[0]);
        for (int s = 0; s < stages(); ++s)
        {
            auto& z = state[s];
            const X c1 (a1[s][i]), c2 (a2[s][i]), c3 (a3[s][i]);
            const X v3 = x - z.b, v1 = c1 * z.a + c2 * v3, v2 = z.b + c2 * z.a + c3 * v3;
            z.a = two * v1 - z.a;
            z.b = two * v2 - z.b;
            x = isLowpass (type) ? v2 : type == (int) FilterType::bandpass ? ring * v1 : type == (int) FilterType::highpass ? x - ring * v1 - v2 : x - ring * v1;
        }
        return x;
    }

private:
    int   type = 0;
    float g = 0.1f, k[2] = { 1.4142f, 1.8478f };
    float a1[2][kControlBlock] = {}, a2[2][kControlBlock] = {}, a3[2][kControlBlock] = {};
    bool  primed = false;
};

//==============================================================================
class NoteFilter
{
public:
    static constexpr int kLanes = 4;            // channels that go through it side by side

    /** What the filter is asked for, in this control block. */
    struct Ask
    {
        int   type = 0;
        float cutoffHz = 3500.0f, homeHz = 0.0f;       // Cutoff now, and where the preset has it (0: here)
        float resonance = 0.0f;
        float octaves = 0.0f;                          // what pressure, brightness, matrix and key follow add
        float envelope = 0.0f, envelopeOctaves = 0.0f; // the filter envelope now, and its amount
        float velocity = 1.0f, velocityOctaves = 0.0f;
        float noteHz = 261.6f;
    };

    void prepare (float sampleRate) noexcept { sr = sampleRate; shelfStep = 1.0f - std::exp (-kTwoPi * kShelfHz / sr); rest(); }

    /** A new note on a voice that was silent. */
    void rest() noexcept { wet = 0.0f; fresh = true; hush = 1.0f; clear(); }

    /** Once per control block. False: it rests, and the note is to be left as it is. */
    bool setBlock (const Ask& ask, int n) noexcept
    {
        const float home  = ask.homeHz > 0.0f ? ask.homeHz : ask.cutoffHz;
        const float moved = std::log2 (std::max (10.0f, ask.cutoffHz) / std::max (10.0f, home));
        const bool  works = ! isLowpass (ask.type) || std::abs (moved) > kStill;
        if (! works && wet <= 0.0f) { fresh = false; return false; }
        if (wet <= 0.0f) { clear(); hush = 1.0f; type = ask.type; }

        // (in or out within a hundredth of a second; another kind comes in after a moment of silence)
        const float by = (float) n / (kTakes * sr);
        wetFrom  = fresh ? (works ? 1.0f : 0.0f) : wet;
        wet      = fresh ? wetFrom : clampf (wet + (works ? by : -by), 0.0f, 1.0f);
        hushFrom = hush;
        // (a low-pass that goes back to its rest does so as it is: it is open by then)
        if (works && type != ask.type) { hush = std::max (0.0f, hush - 2.0f * by); }
        else                           hush = std::min (1.0f, hush + 2.0f * by);
        if (type != ask.type && hushFrom <= 0.0f) { type = ask.type; clear(); }
        fresh = false;

        float hz, shelf = 0.0f, lift = 1.0f;
        if (isLowpass (type))
        {
            // Closing: from wide open at home to 40 Hz at the left end, whatever home is. Most of a voice lies below 3 kHz:
            // the filter is soon down there, so that the first turn of the knob is heard.
            const float down = clampf (std::log (std::max (kLeast, ask.cutoffHz) / kLeast) / std::max (0.1f, std::log (home / kLeast)), 0.0f, 1.0f);
            const float in   = clampf (-moved, 0.0f, 1.0f);           // (how much of a filter it is by now: all of one an octave down)
            // The envelope and the velocity close it from where the knob has it, where they open the string machine's: so
            // Cutoff is heard from the first turn on, however far the envelope would open a filter.
            const float env  = ask.envelopeOctaves > 0.0f ? (ask.envelope - 1.0f) * ask.envelopeOctaves : ask.envelope * ask.envelopeOctaves;
            const float adds = ask.octaves + env + (ask.velocity - 1.0f) * ask.velocityOctaves;
            hz = kLeast * std::pow (kTop / kLeast, down) * std::exp2 (in * adds + (1.0f - in) * 2.0f);
            shelf = dbToGain (kBrighter * std::max (0.0f, moved) / std::max (0.3f, std::log2 (18000.0f / home))) - 1.0f;
        }
        else hz = ask.cutoffHz * std::exp2 (ask.octaves + ask.envelope * ask.envelopeOctaves + ask.velocity * ask.velocityOctaves);
        const float at = filterStandsAt (type, hz, ask.noteHz, sr);
        lift = isLowpass (type) ? dbToGain (1.2f * clampf (std::log2 (1500.0f / at), 0.0f, 5.0f)) : filterLift (type, at, ask.noteHz);
        curve.setBlock (type, at, ask.resonance, sr, n);

        if (! primed) { shelfNow = shelf; liftNow = lift; primed = true; }
        const float step = 1.0f / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) (i + 1) * step;
            shelves[i] = shelfNow + t * (shelf - shelfNow);
            wets[i]    = wetFrom + t * (wet - wetFrom);
            gains[i]   = (liftNow + t * (lift - liftNow)) * (hushFrom + t * (hush - hushFrom));
        }
        shelfNow = shelf; liftNow = lift;
        return true;
    }

    struct Row { ToneCurve::State<Four> state[2]; Four low { 0.0f }; };
    static constexpr int kRowsMost = 21;        // (ChoirBus: 8 rows and those close by; the three buses of the Acoustic engine: 12)

    /** Four channels of a row, one behind the other for every sample, in place. */
    void process (int row, float* x, int n) noexcept
    {
        static_assert (kLanes == Four::kSize);
        Row& mine = rows[row];
        const Four a (shelfStep);
        for (int i = 0; i < n; ++i)
        {
            const Four dry = Four::from (x + i * kLanes);
            mine.low = mine.low + a * (dry - mine.low);
            const Four f = curve.process (dry + Four (shelves[i]) * (dry - mine.low), mine.state, i) * Four (gains[i]);
            (dry + Four (wets[i]) * (f - dry)).to (x + i * kLanes);
        }
    }

    /** The same for four channels that lie apart. */
    void process (int row, float* c0, float* c1, float* c2, float* c3, int n) noexcept
    {
        float x[kControlBlock * kLanes];
        float* from[kLanes] = { c0, c1, c2, c3 };
        for (int c = 0; c < kLanes; ++c) for (int i = 0; i < n; ++i) x[i * kLanes + c] = from[c] != nullptr ? from[c][i] : 0.0f;
        process (row, x, n);
        for (int c = 0; c < kLanes; ++c) if (from[c] != nullptr) for (int i = 0; i < n; ++i) from[c][i] = x[i * kLanes + c];
    }

private:
    static constexpr float kStill = 0.01f;       // octaves: a knob that a host has rounded has not been moved
    static constexpr float kTakes = 0.01f;       // seconds
    static constexpr float kLeast = 40.0f;       // Hz, the left end of Cutoff
    static constexpr float kTop = 4000.0f;       // Hz, where it closes from
    static constexpr float kShelfHz = 2000.0f, kBrighter = 9.0f;     // above it a voice gets so many dB more with Cutoff at the right end

    void clear() noexcept { for (auto& row : rows) row = Row(); curve.reset(); primed = false; }

    float sr = 48000.0f, shelfStep = 0.23f;
    int   type = 0;
    float wet = 0.0f, wetFrom = 0.0f, hush = 1.0f, hushFrom = 1.0f, shelfNow = 0.0f, liftNow = 1.0f;
    bool  fresh = true, primed = false;
    ToneCurve curve;
    float shelves[kControlBlock] = {}, wets[kControlBlock] = {}, gains[kControlBlock] = {};
    Row   rows[kRowsMost];
};

} // namespace jousimies::dsp
