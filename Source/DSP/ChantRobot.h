/*
  ==============================================================================
    Jousimies - ChantRobot.h

    THE ROBOT speaks the chants of Chants.h, and is everything the choir of
    VoicesChoir.h is not:

      pitch      exact from the first moment to the last
      together   whatever it says, the vowel stands at the same time after the key,
                 and the second vowel on the beat of the song, free or not
      mouth      jumps from sound to sound: five formants that stand still, and then
                 stand somewhere else
      breath     none. An S or a T is a hiss of one bit, like that of the first
                 machines that spoke
      voice      a hard, buzzing wave: two saws at either side, and two more an octave
                 below them, through the same mouth
      repeats    the same word is the same sound, sample for sample

    One note is one pass through four waves at once, so it costs a small part of
    what a choir does.
  ==============================================================================
*/
#pragma once

#include "Chants.h"
#include "Four.h"
#include "Voices.h"
#include "VoicesChoir.h"

namespace jousimies::dsp
{

/** One sound of the robot, for as long as nothing else comes. */
struct RobotStep
{
    float at = 0.0f;                    // seconds after the key
    float hz[3] = { 500.0f, 1500.0f, 2500.0f };             // the first three formants of a man
    float voice = 0.0f;                 // how loud: the buzz ...
    float air = 0.0f;                   // ... noise that comes through the mouth ...
    float hiss = 0.0f, hissHz = 3000.0f, hissQ = 1.0f;      // ... and noise made between tongue and teeth
    float damp = 1.0f;                  // how much wider the formants are (behind a closed mouth)
};

/** What the robot does for a word. The times are those of a person who speaks clearly, and always the same. */
class RobotPlan
{
public:
    static constexpr int   kMost = 48;
    static constexpr float kFirstVowel = 0.040f;            // the first vowel of every word stands here, whatever comes before it: that is what makes it exact
    static constexpr float kLeast = 0.05f;                  // so much of a vowel is always left
    static constexpr float kOutBefore = 0.02f;
    static constexpr float kNever = 1.0e9f;

    int   size() const noexcept                         { return count; }
    const RobotStep& operator[] (int s) const noexcept  { return row[(size_t) s]; }
    float moment (int s) const noexcept                 { return row[(size_t) s].at + (s >= heldFrom ? keyUp : 0.0f); }
    bool  holds() const noexcept                        { return heldFrom < kMost && keyUp >= kNever; }
    void  letGo (float at) noexcept                     { if (holds()) keyUp = std::max (at, lastVowelAt + kLeast); }
    float over() const noexcept                         { return holds() ? kNever : overAt + (heldFrom < kMost ? keyUp : 0.0f); }
    bool  isAlone() const noexcept                      { return alone >= 0; }
    int   syllableAt (float at) const noexcept          { return at >= over() ? -1 : alone >= 0 ? alone : at >= secondFrom ? 1 : 0; }
    void  endNow (float at, int step) noexcept          { const auto last = silent (row[(size_t) std::clamp (step, 0, kMost - 1)]); count = 0; heldFrom = kMost; keyUp = kNever; add (at, last); overAt = at; }

    /** Puts a time to everything (see ChantPlan::make, whose rules of when hold here too). */
    void make (const ChantCall& call) noexcept
    {
        const auto& w = kChantWords[(size_t) std::clamp (call.chant - 1, 0, kNumChants - 1)];
        alone = call.syllable >= 0 ? call.syllable % w.syllables : -1;
        const int from = alone >= 0 ? w.begins[alone] : 0, to = alone >= 0 ? w.begins[alone + 1] : w.count;
        count = 0;
        heldFrom = kMost;
        keyUp = secondFrom = kNever;
        int at[2] = { from, -1 }, found = 0;
        for (int i = from; i < to; ++i) if (isVowel (w.sound[i]) && found < 2) at[found++] = i;
        if (found < 2) at[1] = at[0];
        const int  last = found == 2 ? at[1] : at[0];
        const auto sound = [&] (int i) { return i >= from && i < to ? plain (w.sound[i]) : Sound::count; };

        // Before the first vowel: always as long as that takes.
        float need = 0.0f;
        for (int i = from; i < at[0]; ++i) need += lasts (sound (i), i == from);
        const float squeeze = need > 0.0f ? std::min (1.3f, kFirstVowel / need) : 1.0f;
        float t = kFirstVowel - squeeze * need;
        for (int i = from; i < at[0]; ++i) { const float d = squeeze * lasts (sound (i), i == from); speak (sound (i), t, d, sound (i - 1), sound (i + 1), sound (at[0]), squeeze); t += d; }
        t = kFirstVowel;
        vowel (t, sound (at[0]), sound (at[0] - 1));

        // From vowel to vowel: a beat, and the consonants stand right before the second one.
        float length = ChantPlan::vowelSeconds (call.length), behind = 0.0f, between = 0.0f;
        for (int i = last + 1; i < to; ++i) behind += lasts (sound (i), false);
        for (int i = at[0] + 1; i < last; ++i) between += lasts (sound (i), false);
        const float apart = found == 2 ? std::max (0.12f, call.beat) : 0.0f;
        const bool  held = ChantPlan::lastsWithKey (call.length);
        if (call.next > 0.0f && ! held) length = std::min (length, std::max (kLeast, call.next - kOutBefore - t - apart - behind));
        if (found == 2)
        {
            const float fit = between > 0.0f ? std::min (1.0f, (apart - kLeast) / between) : 1.0f, second = t + apart;
            float shut = second - fit * between;
            if (t + length + 0.10f < shut) stop (t + length);                        // (a long way to the next syllable: this one stops dead)
            secondFrom = shut;
            for (int i = at[0] + 1; i < last; ++i) { const float d = fit * lasts (sound (i), false); speak (sound (i), shut, d, sound (i - 1), sound (i + 1), sound (last), fit); shut += d; }
            t = second;
            vowel (t, sound (last), sound (last - 1));
        }
        lastVowelAt = t;

        // The end: what is still to be spoken, and then nothing.
        if (held) { heldFrom = count; t = 0.0f; }
        else t += std::max (kLeast, length);
        for (int i = last + 1; i < to; ++i) { const float d = lasts (sound (i), false); speak (sound (i), t, d, sound (i - 1), sound (i + 1), sound (last), 1.0f); t += d; }
        stop (t);
        overAt = t;
    }

private:
    /** A machine has no accent: the sounds of Finnish are the ones next to them. */
    static constexpr Sound plain (Sound s) noexcept { return s == Sound::Ie ? Sound::Y : s == Sound::Uo ? Sound::W : s == Sound::Vv ? Sound::V : s; }

    /** How long a consonant takes: at the start of a word, or anywhere else. */
    static float lasts (Sound s, bool first) noexcept
    {
        switch (s)
        {
            case Sound::T: case Sound::K: case Sound::P:      return first ? 0.034f : 0.078f;
            case Sound::Tt: case Sound::Kk: case Sound::Pp:   return first ? 0.034f : 0.135f;
            case Sound::D: case Sound::B: case Sound::G:      return first ? 0.034f : 0.052f;
            case Sound::S: case Sound::Sh:                    return first ? 0.050f : 0.080f;
            case Sound::Ss:                                   return 0.125f;
            case Sound::F:                                    return first ? 0.050f : 0.070f;
            case Sound::Kh:                                   return 0.066f;
            case Sound::H:                                    return 0.045f;
            case Sound::Ch:                                   return first ? 0.050f : 0.095f;
            case Sound::R:                                    return first ? 0.044f : 0.040f;
            case Sound::Rr:                                   return first ? 0.055f : 0.125f;
            case Sound::W: case Sound::Y:                     return 0.042f;
            default:                                          return first ? 0.046f : 0.062f;       // M, N, L, V, Ng, Ny
        }
    }

    static RobotStep silent (RobotStep step) noexcept { step.voice = step.air = step.hiss = 0.0f; return step; }
    /** The mouth stays as it is, and nothing comes out of it. */
    void stop (float at) noexcept { if (count > 0) add (at, silent (row[(size_t) count - 1])); }

    void add (float at, const RobotStep& step) noexcept
    {
        if (count >= kMost) return;                          // (never: the longest word has about thirty)
        row[(size_t) count] = step;
        row[(size_t) count++].at = std::max (0.0f, at);
    }

    static constexpr float kMan[kNumChantVowels][3] = { { 650, 1090, 2700 }, { 430, 1850, 2600 }, { 290, 2150, 2850 }, { 430, 800, 2550 }, { 320, 690, 2400 },
                                                        { 620, 1550, 2500 }, { 420, 1450, 2250 }, { 280, 1750, 2200 }, { 430, 1180, 2400 } };      // A E I O U Ä Ö Ü Õ

    /** Where the tongue lets go of the roof of the mouth is heard in the second and third formant: the vowel comes from there. */
    static void place (Sound s, Sound near, float* hz) noexcept
    {
        const float* v = kMan[(size_t) (isVowel (near) ? near : Sound::A)];
        switch (s)
        {
            case Sound::B: case Sound::P: case Sound::Pp: case Sound::M: case Sound::V: case Sound::F:                       hz[0] = 300; hz[1] = 0.55f * v[1] + 380; hz[2] = 2250; break;
            case Sound::G: case Sound::K: case Sound::Kk: case Sound::Ng: case Sound::Kh:                                    hz[0] = 290; hz[1] = std::min (2350.0f, 1.12f * v[1] + 90); hz[2] = std::max (hz[1] + 260, 2150.0f); break;
            case Sound::Y: case Sound::Ny: case Sound::Sh: case Sound::Ch:                                                   hz[0] = 280; hz[1] = 0.35f * v[1] + 1450; hz[2] = 2800; break;
            case Sound::W:                                                                                                    hz[0] = 310; hz[1] = 680; hz[2] = 2300; break;
            case Sound::L:                                                                                                    hz[0] = 360; hz[1] = 0.3f * v[1] + 850; hz[2] = 2750; break;
            case Sound::R: case Sound::Rr:                                                                                    hz[0] = 460; hz[1] = 0.4f * v[1] + 800; hz[2] = 2050; break;
            default:                                                                                                          hz[0] = 300; hz[1] = 0.3f * v[1] + 1250; hz[2] = 2650; break;      // D, T, S, N
        }
    }

    /** A vowel, and for the first 16 ms of it the way there from the consonant. */
    void vowel (float at, Sound v, Sound before) noexcept
    {
        RobotStep s;
        s.voice = 1.0f;
        if (before != Sound::count && ! isVowel (before) && before != Sound::H)
        {
            float from[3];
            place (before, v, from);
            for (int f = 0; f < 3; ++f) s.hz[f] = 0.5f * (from[f] + kMan[(size_t) v][f]);
            s.voice = 0.8f;
            add (at, s);
            at += 0.016f;
            s.voice = 1.0f;
        }
        for (int f = 0; f < 3; ++f) s.hz[f] = kMan[(size_t) v][f];
        add (at, s);
    }

    /** One consonant, from t on, for d seconds. pace: how much quicker than usual it is. */
    void speak (Sound sound, float t, float d, Sound before, Sound after, Sound near, float pace) noexcept
    {
        RobotStep s;
        place (sound, near, s.hz);
        const auto hiss = [&] (float loud, float hz, float q) { RobotStep x = s; x.hiss = loud; x.hissHz = hz; x.hissQ = q; return x; };
        const bool voiceless = after == Sound::S || after == Sound::Ss || after == Sound::T || after == Sound::Tt || after == Sound::K || after == Sound::Kk;      // (X is a K that lets go into its S)
        (void) before;
        switch (sound)
        {
            case Sound::T: case Sound::K: case Sound::P: case Sound::Tt: case Sound::Kk: case Sound::Pp:
            {
                const bool  t1 = sound == Sound::T || sound == Sound::Tt, k1 = sound == Sound::K || sound == Sound::Kk, end = after == Sound::count;
                const float burst = (k1 ? 0.014f : 0.010f) * pace, puff = voiceless ? 0.0f : end ? 0.022f : 0.016f * pace;
                const float bites = t + std::max (0.0f, d - burst - puff);
                add (t, silent (s));
                add (bites, hiss (k1 ? 1.0f : t1 ? 0.95f : 0.8f, t1 ? 4300.0f : k1 ? s.hz[1] : 900.0f, t1 ? 0.8f : k1 ? 1.6f : 0.7f));
                if (puff > 0.0f) { auto x = silent (s); x.air = 0.35f; add (bites + burst, x); }
                break;
            }
            case Sound::D: case Sound::B: case Sound::G:
            {
                auto shut = s;                                                       // (behind a closed mouth: a hum in the throat)
                shut.hz[0] = 190.0f;
                shut.damp = 2.0f;
                shut.voice = 0.16f;
                add (t, shut);
                auto bite = s;
                bite.voice = 0.55f; bite.hiss = 0.4f;
                bite.hissHz = sound == Sound::D ? 3600.0f : sound == Sound::G ? s.hz[1] : 900.0f;
                add (t + d - 0.009f, bite);
                break;
            }
            case Sound::S: case Sound::Ss:    add (t, hiss (0.75f, 6400.0f, 1.1f)); break;
            case Sound::Sh:                   add (t, hiss (0.95f, 2900.0f, 1.3f)); break;
            case Sound::F:                    add (t, hiss (0.40f, 4800.0f, 0.35f)); break;
            case Sound::Ch:
                add (t, silent (s));
                add (t + 0.36f * d, hiss (1.05f, 3000.0f, 1.3f));
                break;
            case Sound::H:                    { auto x = silent (s); for (int f = 0; f < 3; ++f) x.hz[f] = kMan[(size_t) near][f]; x.air = 0.5f; add (t, x); break; }
            case Sound::Kh:                   { auto x = hiss (0.6f, s.hz[1], 1.2f); x.air = 0.4f; add (t, x); break; }
            case Sound::M: case Sound::N: case Sound::Ng: case Sound::Ny:
                s.hz[0] = 265.0f;
                if (sound == Sound::M) s.hz[1] = 1050.0f;
                if (sound == Sound::N) s.hz[1] = 1500.0f;
                s.damp = 1.8f;
                s.voice = 0.50f;
                add (t, s);
                break;
            case Sound::L:                    s.voice = 0.62f; s.damp = 1.3f; add (t, s); break;
            case Sound::W: case Sound::Y:     s.voice = 0.60f; add (t, s); break;
            case Sound::V:                    s.voice = 0.40f; s.hiss = 0.18f; s.hissHz = 4800.0f; s.hissQ = 0.35f; add (t, s); break;
            case Sound::R: case Sound::Rr:
            {
                // The tongue of a machine is a gate: it shuts and opens 27 times in a second.
                const int taps = sound == Sound::Rr ? std::max (2, (int) std::lround (d / 0.036f)) : 1;
                for (int i = 0; i < taps; ++i)
                {
                    const float each = d / (float) taps, from = t + (float) i * each;
                    auto shut = s;
                    shut.voice = 0.10f;
                    s.voice = 0.75f;
                    add (from, shut);
                    add (from + 0.5f * each, s);
                }
                break;
            }
            default: break;
        }
    }

    std::array<RobotStep, (size_t) kMost> row {};
    int   count = 0, heldFrom = kMost, alone = -1;
    float keyUp = kNever, overAt = 0.0f, lastVowelAt = 0.0f, secondFrom = kNever;
};

/** One note of the robot. */
class RobotNote
{
public:
    void prepare (float sampleRate) noexcept
    {
        sr = sampleRate;
        shelfA = 1.0f - std::exp (-kTwoPi * kShelfHz / sr);
        dense = std::sqrt (sr * (1.0f / 48000.0f));
        hardReset();
    }

    void hardReset() noexcept
    {
        for (auto& s : first) for (auto& x : s) x = 0.0f;
        for (auto& s : second) for (auto& x : s) x = 0.0f;
        for (int i = 0; i < kFour; ++i) low[i] = band[i] = under[i] = 0.0f;
        voice = air = hiss = 0.0f;
        now = -1;
        speaks = false;
        fromNothing = true;
    }

    /** fresh: nothing of an earlier note is heard any more. */
    void start (bool fresh, const ChantCall& call) noexcept
    {
        if (fresh) hardReset();
        plan.make (call);
        clock = call.ahead;
        now = -1;
        speaks = begins = true;
        overtaken = false;
        bits.setSeed (0x5EEDB175u + 0x9E3779B9u * (uint32_t) call.place);       // (always the same hiss, but not the same one in every note of a chord)
    }

    bool isOver() const noexcept        { return speaks && clock > plan.over() + kRingsOut; }
    void keyIsUp() noexcept
    {
        if (! speaks || ! plan.holds()) return;
        if (overtaken) { endNow(); return; }
        plan.letGo (clock);
    }
    /** See ChoirNote::nextWordComes: a word is spoken to its end, a single syllable makes way for the next one. */
    bool nextWordComes (bool held) noexcept
    {
        if (! speaks) return false;
        if (clock >= plan.over()) return true;
        overtaken = plan.isAlone();
        if (overtaken && ! (held && plan.holds())) endNow();
        return false;
    }
    bool isInAWord() const noexcept     { return speaks && ! plan.isAlone() && clock < plan.over(); }
    int  syllableNow() const noexcept   { return speaks ? plan.syllableAt (clock) : -1; }

    /** Adds n (<= kControlBlock) samples (see ChoirNote::render for what the figures are). */
    void render (const VoicesParams& p, float pitch, float level, float velocity01, float brighter, float gainL, float gainR,
                 float* outL, float* outR, ChoirBus& bus, int n) noexcept
    {
        const float dt = (float) n / sr;
        clock += dt;
        bool jumps = now < 0;
        while (now + 1 < plan.size() && clock >= plan.moment (now + 1)) { ++now; jumps = true; }
        if (now < 0) return;
        const auto& step = plan[now];

        // ---- The machine: how many waves, how hard, how deep ------------------------------------
        const float hard   = clampf (p.effort + (velocity01 - 0.7f) * 0.35f + 0.2f * brighter, 0.0f, 1.0f);
        const float apart  = kApart * (float) (std::clamp (p.singers, 1, 6) - 1) * 0.2f;
        const float below  = std::sqrt (clampf ((float) p.section * (1.0f / 16.0f), 0.0f, 1.0f));
        const bool  octave = pitch >= kLowest, one = p.singers <= 1;
        if (jumps || std::abs (pitch - wasPitch) > 0.4f || std::abs (hard - wasHard) > 0.05f || std::abs (below - wasBelow) > 0.02f) shape (step, p, pitch, hard, below, octave);
        if (begins)
        {
            // (two waves on one pitch would take each other's overtones away: a single voice has them as one)
            const float from[kFour] = { 0.0f, one ? 0.0f : 0.37f, 0.62f, 0.12f };
            std::copy (from, from + kFour, phase);
            if (fromNothing) { std::copy (loud, loud + kFour, gain); std::copy (wantB, wantB + kPoles, nowB); std::copy (wantC, wantC + kPoles, nowC); wasLevel = level; }
            begins = fromNothing = false;
        }

        float inc[kFour];
        const float f0 = midiNoteToHz (pitch) / sr;
        const float cents[kFour] = { -apart, apart, 0.7f * apart + 2.0f * below, -0.7f * apart - 2.0f * below };
        for (int i = 0; i < kFour; ++i) inc[i] = std::min (0.45f, f0 * std::exp2 (cents[i] * (1.0f / 1200.0f)) * (i >= 2 && octave ? 0.5f : 1.0f));

        // ---- From sound to sound at once, only not with a click -----------------------------------
        const float quickly = 1.0f - std::exp (-dt / kJumps), moves = 1.0f - std::exp (-dt / kMoves), each = 1.0f / (float) n;
        const auto  go = [&] (float& x, float to) { const float was = x; x += (to - x) * quickly; if (std::abs (x) < 1.0e-6f) x = 0.0f; return (x - was) * each; };
        const bool  noisy = step.air > 0.0f || step.hiss > 0.0f || air > 0.0f || hiss > 0.0f;
        float v = voice, a = air, h = hiss, l = wasLevel;
        const float dv = go (voice, step.voice), da = go (air, step.air), dh = go (hiss, step.hiss), dl = (level - wasLevel) * each;
        wasLevel = level;
        Four g = Four::from (gain);
        const Four dg = (Four::from (loud) - g) * (quickly * each);

        const float push = kDrive * (0.4f + hard);
        const Four  by = Four::from (inc), inv = 1.0f / by, shelf = kShelf * (0.35f + 0.65f * hard), back = std::sqrt (0.8f + 1.0f / (push * push));
        const Four  hissA = Four (hissG), hissK = 1.0f / hissQ, hissN = 1.0f / (1.0f + hissA * (hissA + hissK));
        Four ph = Four::from (phase), u = Four::from (under), lo = Four::from (low), bd = Four::from (band), x[kControlBlock];
        Four y1[kPoles], y2[kPoles], A[kPoles], B[kPoles], C[kPoles];
        for (int f = 0; f < kPoles; ++f)
        {
            // (whatever lies between two mouths that stand still is one, too)
            nowB[f] += (wantB[f] - nowB[f]) * moves;
            nowC[f] += (wantC[f] - nowC[f]) * moves;
            A[f] = 1.0f - nowB[f] - nowC[f];
            B[f] = nowB[f];
            C[f] = nowC[f];
            y1[f] = Four::from (first[f]);
            y2[f] = Four::from (second[f]);
        }
        for (int j = 0; j < n; ++j)
        {
            v += dv; a += da; h += dh; l += dl;
            g = g + dg;
            // Four saws, without the overtones that would fold back.
            ph = ph + by;
            ph = ph - whole (ph);
            const Four t = ph * inv, s = (ph - 1.0f) * inv;
            const Four saw = 2.0f * ph - 1.0f - whereUnder (ph, by, t + t - t * t - 1.0f) - whereUnder (1.0f - by, ph, s * s + s + s + 1.0f);
            u = u + (saw - u) * shelfA;
            Four source = (saw + shelf * (saw - u)) * v, own = 0.0f;
            if (noisy)
            {
                // One bit of noise for each of them.
                const uint32_t r = bits.nextU32();
                const float bit[kFour] = { (r & 0x100u) != 0 ? 1.0f : -1.0f, (r & 0x1000u) != 0 ? 1.0f : -1.0f, (r & 0x10000u) != 0 ? 1.0f : -1.0f, (r & 0x100000u) != 0 ? 1.0f : -1.0f };
                const Four white = Four::from (bit);
                source = source + white * (dense * kAir * a);
                const Four high = (white - (hissA + hissK) * bd - lo) * hissN, b = bd + hissA * high, w = lo + hissA * b;
                bd = b + hissA * high;
                lo = w + hissA * b;
                own = b * (dense * kHiss * h) * hissK;
            }
            // (the highest formant first: what happens in the lower ones when the mouth jumps is not blown up by those above)
            for (int f = kPoles - 1; f >= 0; --f)
            {
                const Four y = A[f] * source + B[f] * y1[f] + C[f] * y2[f];
                y2[f] = y1[f];
                y1[f] = y;
                source = y;
            }
            // (a loudspeaker that is driven hard)
            const Four pushed = greater (-3.0f, lesser (3.0f, source * g * push)), square = pushed * pushed;
            x[j] = (pushed * (27.0f + square) / (27.0f + 9.0f * square) * back + own) * (kLevel * l);
        }
        ph.to (phase); u.to (under); lo.to (low); bd.to (band); g.to (gain);
        for (int f = 0; f < kPoles; ++f) { (y1[f] + kTiny).to (first[f]); y2[f].to (second[f]); }

        // ---- Where it stands: left and right, the deep ones in the middle, close by or on the stage ---------
        const float stage = clampf (p.stage, 0.0f, 1.0f), here = std::cos (stage * kPi * 0.5f), there = std::sin (stage * kPi * 0.5f);
        if (here > 1.0e-3f)
        {
            constexpr float aside[kFour] = { 0.90f, 0.10f, 0.70f, 0.30f }, across[kFour] = { 0.10f, 0.90f, 0.30f, 0.70f };
            const Four gl = (one ? Four (0.5f) : Four::from (aside)) * (gainL * here), gr = (one ? Four (0.5f) : Four::from (across)) * (gainR * here);
            for (int j = 0; j < n; ++j) { outL[j] += (x[j] * gl).sum(); outR[j] += (x[j] * gr).sum(); }
        }
        if (there > 1.0e-3f)
        {
            // (at the outer places of the two groups that stand to the left and to the right of the middle, see ChoirNote::kSide)
            const float gain4 = there * kThere * 0.5f * (gainL + gainR);
            float *left = bus.open (1, 0), *right = bus.open (0, 0);
            for (int j = 0; j < n; ++j, left += kFour, right += kFour)
            {
                float y[kFour];
                (x[j] * gain4).to (y);
                left[one ? 0 : 3] += y[0];
                right[one ? 0 : 3] += y[1];
                left[0] += y[2];
                right[0] += y[3];
            }
        }
    }

private:
    static constexpr int   kFour = Four::kSize, kPoles = 8;
    static constexpr float kApart = 11.0f;                              // how far the waves at the sides stand from the pitch (cents, six singers)
    static constexpr float kLowest = 38.0f, kDeep = 0.85f;              // under this note nothing sounds an octave lower; how loud that is at the most
    static constexpr float kShelfHz = 1100.0f, kShelf = 3.2f;           // the buzz: so much more of everything above that
    static constexpr float kDrive = 0.5f;                               // how hard the loudspeaker is driven: much more, and the words are lost
    static constexpr float kJumps = 0.0009f, kMoves = 0.0015f, kRingsOut = 0.05f;      // how quickly it starts and stops, and how quickly the mouth jumps
    static constexpr float kAir = 0.5f, kHiss = 0.25f, kLevel = 0.496f, kThere = 0.9f, kTiny = 1.0e-18f;

    void endNow() noexcept { plan.endNow (clock, now); now = -1; }

    /** The mouth for this sound, and how loud its waves have to be so that every one is as loud as the others. */
    void shape (const RobotStep& step, const VoicesParams& p, float pitch, float hard, float below, bool octave) noexcept
    {
        wasPitch = pitch; wasHard = hard; wasBelow = below;
        // Who speaks: 0 a bass, 1 a tenor, 2 an alto, 3 a soprano, and all that lies between.
        const auto  who  = (VoiceGender) std::clamp (p.gender, 0, (int) VoiceGender::count - 1);
        const float size = clampf (p.size, -1.0f, 1.0f);
        const float kind = who == VoiceGender::male   ? clampf ((pitch - 45.0f) * (1.0f / 24.0f), 0.0f, 1.0f)
                         : who == VoiceGender::female ? 2.0f + clampf ((pitch - 60.0f) * (1.0f / 18.0f), 0.0f, 1.0f)
                         : who == VoiceGender::mixed  ? 1.0f + clampf ((pitch - 52.0f) * (1.0f / 24.0f), 0.0f, 1.0f)
                                                      : clampf ((pitch - 45.0f) * (1.0f / 12.0f), 0.0f, 3.0f);
        constexpr float throats[5] = { 0.97f, 1.0f, 1.13f, 1.19f, 1.19f };
        const int   k = std::min (3, (int) kind);
        const float throat = throats[k] + (throats[k + 1] - throats[k]) * (kind - (float) k), scale = throat * std::exp2 (0.25f * size);
        float hz[kPoles] = { step.hz[0] * (1.0f + 0.25f * (clampf (p.mouth, 0.0f, 1.0f) - 0.5f)), step.hz[1], step.hz[2], 3300.0f, 3750.0f, 4700.0f, 5900.0f, 7300.0f };
        float bw[kPoles] = { 90.0f, 110.0f, 150.0f, 190.0f, 230.0f, 350.0f, 500.0f, 700.0f };
        for (int f = 0; f < 3; ++f) bw[f] *= step.damp;
        for (int f = 0; f < kPoles; ++f)
        {
            hz[f] *= scale;
            const float r = std::exp (-kPi * bw[f] / sr);
            wantB[f] = 2.0f * r * std::cos (kTwoPi * std::min (0.47f, hz[f] / sr));
            wantC[f] = -r * r;
        }
        // How loud: a voice and the ones an octave below it, as many as stand behind the others (Section).
        const float f0 = midiNoteToHz (pitch), top = 1.0f + kShelf * (0.35f + 0.65f * hard);
        const auto  asLoud = [&] (float at) { return 1.0f / std::sqrt (std::max (1.0e-9f, heard (hz, bw, at, top))); };
        const float plain = asLoud (f0), deep = octave ? asLoud (0.5f * f0) : plain;
        const float share = octave ? kDeep * below : p.singers >= 3 ? 0.6f : 0.0f, all = 1.0f / std::sqrt (1.0f + share * share);
        loud[0] = loud[1] = plain * all;
        loud[2] = loud[3] = deep * share * all;
        hissG = std::tan (kPi * std::min (0.45f, step.hissHz * std::sqrt (throat) / sr));
        hissQ = step.hissQ;
    }

    /** How loud a saw of that pitch comes out of this mouth to the ear (power). top: how much more there is of what is high. */
    static float heard (const float* hz, const float* bw, float f0, float top) noexcept
    {
        float sum = 0.0f;
        for (int i = 1; i <= 90; ++i)
        {
            const float f = (float) i * f0, ff = f * f;
            if (f > 9000.0f) break;
            float x = (kShelfHz * kShelfHz + top * top * ff) / ((kShelfHz * kShelfHz + ff) * (float) (i * i));
            for (int q = 0; q < kPoles; ++q)
            {
                const float w = 0.25f * bw[q] * bw[q], all = hz[q] * hz[q] + w;
                x *= all * all / (((f - hz[q]) * (f - hz[q]) + w) * ((f + hz[q]) * (f + hz[q]) + w));
            }
            sum += x * (1500.0f * 1500.0f + 2.5f * ff) / (1500.0f * 1500.0f + ff) * ff / (ff + 60.0f * 60.0f);      // (what is high is heard better, what is very low worse)
        }
        return sum;
    }

    RobotPlan plan;
    Random    bits;
    float sr = 48000.0f, shelfA = 0.1f, dense = 1.0f, clock = 0.0f;                             // dense: a hiss has the same share of what can be heard at any sample rate
    float phase[kFour] = {}, under[kFour] = {}, low[kFour] = {}, band[kFour] = {}, loud[kFour] = {}, gain[kFour] = {};
    float first[kPoles][kFour] = {}, second[kPoles][kFour] = {}, nowB[kPoles] = {}, nowC[kPoles] = {}, wantB[kPoles] = {}, wantC[kPoles] = {};
    float voice = 0.0f, air = 0.0f, hiss = 0.0f, hissG = 0.1f, hissQ = 1.0f, wasLevel = 0.0f, wasPitch = -1.0f, wasHard = -1.0f, wasBelow = -1.0f;
    int   now = -1;
    bool  speaks = false, overtaken = false, begins = true, fromNothing = true;
};

} // namespace jousimies::dsp
