/*
  ==============================================================================
    Jousimies - AcousticSection.h

    THE SECTION AND THE STAGE of the Acoustic engine: more players behind the
    ones you shape, and the place they all sit in.

    The players of a note (AcousticNote) are close to you: each with a bow that
    travels and habits of their own, all of a family through one pair of boxes.
    Four of them are four players. They are not yet a section, and measured
    against recorded sections of violins, violas and cellos it shows:

      - what the two ears get has next to nothing in common in a hall (the two
        channels of the violins go together by 0.06, where 1 is one point in the
        middle). Four players through one pair of boxes came to 0.57: a small
        spot between the speakers, however far apart they were panned,
      - a section comes in one after the other and takes its time: loud violins
        are 7 dB under their level after 150 ms, cellos there after 100 ms. It
        also stops one after the other,
      - many bows have a silk above 4 kHz that one box with a steep top leaves
        out (10 to 15 dB of it, at 5 to 9 kHz).

    So there are two things here, and each has its own control:

      SectionPlayers: up to sixteen MORE PLAYERS to every held note (Section).
          The same string, bow and vibrato as the players in front, with less to
          them: no turns of the bow, no bite, no noise of their own. What makes
          them a section is that no two agree: in pitch (8 cents, as measured),
          in the speed, the depth and the start of the vibrato, in how firm the
          bow is and when it sets in. They go in rows of eight, so that a
          processor plays several at once: eight cost less than one in front.
      SectionStage: THE STAGE (Stage). Every instrument family has four desks,
          each with a box of its own (no two violins have their resonances in the
          same places) and a place of its own: left and right hear it at different
          moments, as two microphones two metres apart do, and the walls and the
          ceiling answer from other sides for every desk. Stage moves the players
          in front from close by to their desks. The section behind them is always
          heard from there.

    At nothing both are gone, and the engine plays as if they were not there, to
    the last bit.

    The figures were set by measuring recordings of sections and of single
    players. None of those recordings is in here: boxes and stage are worked out
    from the numbers below.
  ==============================================================================
*/
#pragma once

#include "AcousticStrokes.h"
#include "DspUtils.h"
#include "Four.h"
#include <array>
#include <complex>
#include <vector>

namespace jousimies::dsp
{

/** What the desks of every instrument family play in one control block, side by side: the pull of the
    strings on the bridge, before any box. */
struct SectionBus
{
    static constexpr int kFamilies = 4, kDesks = 4;   // 0 basses, 1 cellos, 2 violas, 3 violins

    void begin() noexcept { for (auto& u : used) u = false; }

    /** Clears a family's desks the first time a note asks for them in a block. */
    void open (int family) noexcept
    {
        if (used[family]) return;
        for (auto& row : x[family]) std::fill (row, row + kDesks, 0.0f);
        used[family] = true;
    }

    float x[kFamilies][kControlBlock][kDesks];
    bool  used[kFamilies] = { false, false, false, false };
};

/** Who sits where when a note has a single player who is not a soloist: a quartet. The highest note goes to
    the first violin on the left, the lowest to the cello on the right, and a line stays on the chair that
    played its last note. */
class SectionChairs
{
public:
    void reset() noexcept { *this = SectionChairs(); }
    /** Time goes by, once per control block. */
    void advance() noexcept { ++now; }

    /** A note begins: the chair that is free and played nearest to it last. */
    int take (float pitch) noexcept
    {
        int best = 0;
        float least = 1.0e9f;
        for (int i = 0; i < SectionBus::kDesks; ++i)
        {
            const float far = std::abs (pitch - played[i]) + (now - seen[i] <= 2 ? 200.0f : 0.0f);
            if (far < least) { least = far; best = i; }
        }
        played[best] = pitch;
        stay (best);
        return best;
    }
    /** The note on this chair still sounds with its key down. */
    void stay (int chair) noexcept { seen[(size_t) chair & 3] = now; }

private:
    float    played[SectionBus::kDesks] = { 67.0f, 58.0f, 76.0f, 45.0f };     // (by where the desks stand: see SectionStage::kSide)
    uint32_t seen[SectionBus::kDesks] = { 0, 0, 0, 0 }, now = 100;
};

//==============================================================================
/** The players behind one note. */
class SectionPlayers
{
public:
    static constexpr int kRow = 8, kMost = 16, kDesks = SectionBus::kDesks;
    static constexpr float kSoft = 0.8f;           // how loud each of them is, against a player in front

    /** What the note tells them, once per control block. */
    struct Moment
    {
        int   count = 0;                   // how many are to play
        bool  first = false;               // the note begins
        float seconds = 0.0f, dt = 0.0f;   // since it began, and since the last time
        float human = 1.0f;                // 1 at the usual 50 %
        const float* hz = nullptr;         // where the fingers of the players in front are, and how much of the note's level an ornament
        const float* level = nullptr;      // leaves them: everybody behind goes with one of them
        int   leaders = 1;
        float vibHz = 6.0f, vibWidth = 0.75f, vibCents = 15.0f, vibSpeed = 1.0f;
        float corner = 3000.0f;            // the corner of the wave, in Hz
        float beta = 1.0f / 12.0f, comb = 0.4f;       // where the bow sits, and how much the still points there hold back
        float catches = 0.05f;             // how long a string takes to settle under the bow, in seconds
        float loud = 1.0f;                 // the level of every one of them
        float wanders = 1.0f;              // how far their pitch wanders (gut more, steel less)
    };

    void prepare (float sampleRate, int index) noexcept
    {
        sr = sampleRate;
        dice.setSeed (0xD807AA9u * (uint32_t) (index + 23) ^ 0x243185BEu);
        controlDt = 0.0f;
        reset();
    }

    void reset() noexcept
    {
        for (auto& q : rows) q = Row();
        turn = live = 0;
    }

    /** A note begins: who is behind it this time. */
    void start (bool fresh) noexcept
    {
        if (fresh) reset();
        for (auto& q : rows)
        {
            float mean = 0.0f;
            for (int i = 0; i < kRow; ++i)
            {
                if (fresh)
                {
                    q.phase[i] = dice.nextUnipolar();
                    q.vib[i]   = dice.nextUnipolar();
                }
                // (three draws added up: most are near the note, few are far off)
                float off = dice.nextBipolar();
                off += dice.nextBipolar();
                off += dice.nextBipolar();
                q.tune[i]    = 8.0f * clampf (off, -2.0f, 2.0f);
                q.rate[i]    = dice.nextBipolar();
                q.depth[i]   = 1.0f + 0.45f * dice.nextBipolar();
                q.delay[i]   = 0.06f + 0.34f * dice.nextUnipolar();
                q.entry[i]   = dice.nextUnipolar();
                q.firm[i]    = dice.nextBipolar();
                q.own[i]     = 0.2f * dice.nextBipolar();
                q.to[i]      = dice.nextBipolar();
                q.toLevel[i] = dice.nextBipolar();
                q.left[i]    = 10 + (int) (60.0f * dice.nextUnipolar());
                if (fresh) { q.drift1[i] = q.drift2[i] = 0.6f * q.to[i]; q.level[i] = 0.6f * q.toLevel[i]; }
                mean += q.tune[i] * (1.0f / (float) kRow);
            }
            for (auto& t : q.tune) t -= mean;            // (every row is in tune as a whole)
        }
    }

    /** True while somebody is still to be heard. */
    bool playing() const noexcept { return live > 0; }
    /** How many play now, the ones who come or go counted in part. */
    float crowd() const noexcept
    {
        float sum = 0.0f;
        for (int k = 0; k < live; ++k) sum += rows[k / kRow].present[k % kRow];
        return sum;
    }

    /** Adds n (<= kControlBlock) samples to the desks. (No branches in the loops over a row: four players are worked
        out in one go, see Four.) */
    void render (const Moment& m, float (*desks)[kDesks], int n) noexcept
    {
        if (m.dt != controlDt)
        {
            controlDt = m.dt;
            presentA  = 1.0f - std::exp (-m.dt / 0.02f);
            driftA    = 1.0f - std::exp (-m.dt / 0.12f);
        }
        const int count = std::clamp (m.count, 0, kMost), playersNow = std::max (live, count);
        // Nobody holds a bow dead still: one after the other they get somewhere new to drift to, every quarter
        // of a second or so.
        {
            const int k = turn++ & (kMost - 1), i = k % kRow;
            auto& q = rows[k / kRow];
            if (--q.left[i] <= 0)
            {
                q.to[i]      = dice.nextBipolar();
                q.toLevel[i] = dice.nextBipolar();
                q.left[i]    = 30 + (int) (60.0f * dice.nextUnipolar());
            }
        }

        const float onsetA   = 1.0f - std::exp (-m.dt / std::max (0.004f, m.catches)), stays = m.first ? 0.0f : 1.0f - presentA;
        const float w        = kTwoPi * std::min (m.corner, 0.4f * sr) / sr, still = std::exp (-w), a0 = 1.0f - still, aBy = w * still;
        const float perRound = m.dt * m.vibSpeed, over = 1.0f / sr, step = 1.0f / (float) n, late = 0.055f * m.human;
        const float apart    = std::min (1.0f, m.human), comb = m.comb;
        int last = 0, lead = 0;                          // (who is still to be heard; which player in front the next one goes with)

        for (int r = 0; r * kRow < playersNow; ++r)
        {
            auto& q = rows[r];
            float hzOf[kRow], levelOf[kRow], wantedOf[kRow];
            for (int i = 0; i < kRow; ++i)
            {
                hzOf[i]     = m.hz[lead];
                levelOf[i]  = m.level != nullptr ? m.level[lead] : 1.0f;
                wantedOf[i] = r * kRow + i < count ? 1.0f : 0.0f;
                if (++lead >= m.leaders) lead = 0;
            }

            // What stays as it is for this block, and what moves: four players and four more.
            constexpr int kHalves = kRow / Four::kSize;
            Four inc[kHalves], inv[kHalves], a[kHalves], beta[kHalves], ampStep[kHalves];
            Four place[kHalves], z1[kHalves], z2[kHalves], amps[kHalves];
            for (int h = 0; h < kHalves; ++h)
            {
                const int  i  = h * Four::kSize;
                const auto of = [i] (const float* row) noexcept { return Four::from (row + i); };
                const Four drift1 = of (q.drift1) + driftA * (of (q.to) - of (q.drift1)), drift2 = of (q.drift2) + driftA * (drift1 - of (q.drift2));
                const Four louder = of (q.level) + driftA * (of (q.toLevel) - of (q.level)), firm = of (q.firm), since = m.seconds - late * of (q.entry);
                drift1.to (q.drift1 + i);
                drift2.to (q.drift2 + i);
                louder.to (q.level + i);
                Four v = of (q.vib) + perRound * (m.vibHz + 1.4f * m.vibWidth * of (q.rate) * m.human);
                v = v - whole (v);
                v.to (q.vib + i);
                // (a sine, near enough: two bows of a parabola, rounded once more)
                const Four t = 2.0f * v - 1.0f, bow = 4.0f * t * (1.0f - abs (t)), sine = bow * (0.775f + 0.225f * abs (bow));
                const Four in = between (0.0f, (since - of (q.delay)) * (1.0f / 0.35f), 1.0f);
                const Four cents = of (q.tune) * m.human + 5.0f * m.wanders * m.human * drift2 + sine * in * in * (3.0f - 2.0f * in) * m.vibCents * of (q.depth);
                const Four bent  = cents * 5.7762265e-4f;
                inc[h] = between (0.0f, of (hzOf) * over * (1.0f + bent + 0.5f * bent * bent), 0.45f);
                inv[h] = 1.0f / inc[h];
                // (in from the moment they set in: within a thousandth of a second, so that nobody has to ask)
                const Four onset = of (q.onset) + onsetA * (between (0.0f, since * 1000.0f, 1.0f) - of (q.onset)), wanted = of (wantedOf);
                const Four present = wanted + stays * (of (q.present) - wanted);
                onset.to (q.onset + i);
                present.to (q.present + i);
                // a stroke opens from dark, and no two bows press alike
                a[h]    = between (0.25f * a0, a0 + aBy * (0.16f * firm * apart - 0.5f * (1.0f - onset)), 1.0f);
                beta[h] = m.beta * (1.0f + 0.2f * firm * apart);
                const Four target = onset * present * of (levelOf) * m.loud * (1.0f + apart * of (q.own)) * (1.0f + 0.12f * apart * louder);
                ampStep[h] = (target - of (q.amp)) * step;
                place[h] = of (q.phase); z1[h] = of (q.lp1); z2[h] = of (q.lp2); amps[h] = of (q.amp);
            }

            static_assert (kHalves == 2 && kDesks == Four::kSize);
            for (int j = 0; j < n; ++j)
            {
                Four out[kHalves];
                for (int h = 0; h < kHalves; ++h)
                {
                    // The string's pull on the bridge, less its copy shifted by the bow's place (as in
                    // AcousticNote): two sawtooths, their corners rounded off against aliases.
                    Four t = place[h] + inc[h];
                    t = t - whole (t);
                    place[h] = t;
                    Four u = t + beta[h];
                    u = u - whole (u);
                    const Four b0 = over0 (1.0f - t * inv[h]), b1 = over0 (1.0f - (1.0f - t) * inv[h]), b2 = over0 (1.0f - u * inv[h]), b3 = over0 (1.0f - (1.0f - u) * inv[h]);
                    // (twice what is over nothing: hence the quarters)
                    const Four y = 2.0f * t - 1.0f + 0.25f * (b0 * b0 - b1 * b1) - comb * (2.0f * u - 1.0f + 0.25f * (b2 * b2 - b3 * b3));
                    z1[h]   = z1[h] + a[h] * (y - z1[h]);
                    z2[h]   = z2[h] + a[h] * (z1[h] - z2[h]);
                    amps[h] = amps[h] + ampStep[h];
                    out[h]  = z2[h] * amps[h];
                }
                (Four::from (desks[j]) + (out[0] + out[1])).to (desks[j]);
            }
            for (int h = 0; h < kHalves; ++h)
            {
                const int i = h * Four::kSize;
                place[h].to (q.phase + i); z1[h].to (q.lp1 + i); z2[h].to (q.lp2 + i); amps[h].to (q.amp + i);
            }
            for (int i = 0; i < kRow; ++i)
            {
                if (wantedOf[i] == 0.0f && q.present[i] < 1.0e-3f) q.present[i] = q.amp[i] = 0.0f;
                if (q.present[i] > 0.0f) last = r * kRow + i + 1;
            }
        }
        live = last;
    }

private:
    /** Twice x, or nothing where x is under nothing. */
    static Four over0 (Four x) noexcept { return x + abs (x); }
    /** x, but no less than low and no more than high. */
    static Four between (Four low, Four x, Four high) noexcept
    {
        const Four y = 0.5f * (x + low + abs (x - low));
        return 0.5f * (y + high - abs (y - high));
    }

    /** Eight players. */
    struct Row
    {
        // who they are on this note: their pitch (cents), the speed, depth and start of their vibrato, when they come
        // in, how firm their bow is, how much louder or softer they are
        float tune[kRow] = {}, rate[kRow] = {}, depth[kRow] = {}, delay[kRow] = {}, entry[kRow] = {}, firm[kRow] = {}, own[kRow] = {};
        // what moves: the wave, the vibrato, the two low-passes, the level, how far the stroke has set in, who is there
        float phase[kRow] = {}, vib[kRow] = {}, lp1[kRow] = {}, lp2[kRow] = {}, amp[kRow] = {}, onset[kRow] = {}, present[kRow] = {};
        // where pitch and level drift to, where they are, and how long until there is somewhere new to go
        float to[kRow] = {}, drift1[kRow] = {}, drift2[kRow] = {}, toLevel[kRow] = {}, level[kRow] = {};
        int   left[kRow] = {};
    };

    float  sr = 48000.0f, controlDt = 0.0f, presentA = 1.0f, driftA = 1.0f;
    Row    rows[kMost / kRow];
    int    turn = 0, live = 0;
    Random dice;
};

//==============================================================================
/** The desks: a box for each, a place for each, and the hall around them. One for all notes. */
class SectionStage
{
public:
    static constexpr int kFamilies = SectionBus::kFamilies, kDesks = SectionBus::kDesks, kModes = 48, kThirds = 27;

    /** Once per control block. */
    struct Setting
    {
        float size  = 0.0f;     // -1 smaller .. +1 larger instruments
        float mute  = 0.0f;     // 0..1, the mute on the bridge
        float width = 1.0f;     // 0 everybody in the middle .. 1 as they sit
    };

    /** Where the desks sit, -1 left .. +1 right, in the order in which they are filled. (Not in pairs about the
        middle: then two of them would cancel out in the same places, and left would be right upside down there.) */
    static constexpr float kSide[kDesks] = { -0.33f, 0.1f, -0.95f, 0.8f };

    //==============================================================================
    /** How loud a note comes out of the desks of a family, in dB (all four together): the players even most of
        that out, as they do in front (AcousticBodies::NoteLevels). */
    struct NoteLevels
    {
        static constexpr int kLowNote = 12, kHighNote = 108, kPerSemitone = 2, kSize = (kHighNote - kLowNote) * kPerSemitone + 1;
        float bowed[kFamilies][kSize], touched[kFamilies][kSize], meanBowed[kFamilies], meanTouched[kFamilies];

        float gainFor (int family, float pitch, bool harmonic) const noexcept
        {
            const auto* t = harmonic ? touched[family] : bowed[family];
            const float mean = harmonic ? meanTouched[family] : meanBowed[family];
            const float x = clampf ((pitch - (float) kLowNote) * (float) kPerSemitone, 0.0f, (float) (kSize - 1) - 0.001f);
            const int   i = (int) x;
            const float own = t[i] + (t[i + 1] - t[i]) * (x - (float) i) - mean;
            return std::exp2 (-(mean + kEvenOut * own) * 0.16609640f);
        }
    };
    static constexpr float kEvenOut = 0.75f;

    struct Mode { float hz = 100.0f, gain = 0.0f, q = 10.0f; };
    using Box = std::array<Mode, (size_t) kModes>;
    using Book = std::array<std::array<Box, (size_t) kDesks>, (size_t) kFamilies>;

    /** Both are worked out once, the first time they are asked for (prepare asks, so never while playing). */
    static const Book& book() noexcept { static const Book made = makeBook(); return made; }
    static const NoteLevels& noteLevels() noexcept { static const NoteLevels made = makeNoteLevels(); return made; }

    /** What one desk's box does to a frequency (the usual size). */
    static std::complex<float> boxGain (int family, int desk, float hz) noexcept
    {
        const int f = std::clamp (family, 0, kFamilies - 1);
        return response (book()[(size_t) f][(size_t) desk & 3], kShapes[f], hz);
    }

    //==============================================================================
    void prepare (float sampleRate)
    {
        sr = sampleRate;
        lastSize = lastMute = 1.0e9f;
        (void) noteLevels();
        size_t size = 64;
        while ((float) size < sr * 0.1f + (float) kControlBlock) size <<= 1;
        mask = size - 1;
        for (auto& family : place) for (auto& p : family)
        {
            p.near.assign (size, 0.0f);
            p.far.assign (size, 0.0f);
        }
        tailBlocks = (int) (0.8f * sr / (float) kControlBlock);
        duller = 1.0f - std::exp (-kTwoPi * 5200.0f / sr);
        widthA = 1.0f - std::exp (-(float) kControlBlock / (0.02f * sr));
        buildStage();
        reset();
    }

    void reset() noexcept
    {
        for (auto& family : bank) for (auto& b : family) b.clear();
        for (auto& family : place) for (auto& p : family)
        {
            std::fill (p.near.begin(), p.near.end(), 0.0f);
            std::fill (p.far.begin(), p.far.end(), 0.0f);
            p.soft = 0.0f;
        }
        for (auto& t : tail) t = 0;
        at = 0;
        width = -1.0f;
    }

    /** True while there is something to put on the stage, or something on it still to be heard. */
    bool sounds (const SectionBus& bus) const noexcept
    {
        for (int f = 0; f < kFamilies; ++f) if (bus.used[f] || tail[f] > 0) return true;
        return false;
    }

    /** Puts every desk through its box and onto the stage, and adds what left and right hear into outL / outR. */
    void process (const SectionBus& bus, const Setting& set, float* outL, float* outR, int n) noexcept
    {
        if (std::abs (set.size - lastSize) > 1.0e-4f || std::abs (set.mute - lastMute) > 1.0e-4f)
        {
            lastSize = set.size; lastMute = set.mute;
            for (auto& d : dirty) d = true;
        }
        float l[kControlBlock] = {}, r[kControlBlock] = {};
        for (int f = 0; f < kFamilies; ++f)
        {
            if (bus.used[f]) tail[f] = tailBlocks;
            else if (tail[f] == 0) continue;
            else if (--tail[f] == 0) { clearFamily (f); continue; }
            if (dirty[f]) { tune (f); dirty[f] = false; }
            for (int d = 0; d < kDesks; ++d)
            {
                auto& p = place[f][d];
                float x[kControlBlock], y[kControlBlock], dull[kControlBlock];
                for (int j = 0; j < n; ++j) x[j] = bus.used[f] ? bus.x[f][j][d] : 0.0f;
                bank[f][d].process (x, y, n);
                for (int j = 0; j < n; ++j) { p.soft += duller * (y[j] - p.soft); dull[j] = p.soft; }
                if (std::abs (p.soft) < 1.0e-15f) p.soft = 0.0f;
                intoRing (p.near.data(), mask, at, y, n);
                intoRing (p.far.data(),  mask, at, dull, n);
                hear (p, p.ear[0], l, n);
                hear (p, p.ear[1], r, n);
            }
        }
        at += (size_t) n;
        // Spread brings everybody to the middle: what left and right have in common stays as it is.
        const float to = clampf (set.width, 0.0f, 1.0f);
        if (width < 0.0f) width = to;
        const float next = width + (to - width) * widthA, step = (next - width) / (float) n;
        for (int j = 0; j < n; ++j)
        {
            width += step;
            const float mid = 0.5f * (l[j] + r[j]), side = 0.5f * (l[j] - r[j]) * width;
            outL[j] += mid + side;
            outR[j] += mid - side;
        }
        width = next;
    }

private:
    static constexpr float kSqrt2 = 1.41421356f;
    static constexpr int   kPaths = 8;            // the way straight from the desk, and seven that the walls and the ceiling send back

    /** A family's boxes. first: the resonances that everyone knows (the air in the box, the first bendings of front
        and back): every maker puts them elsewhere by a few per cent. From there up to topHz the others follow,
        closer and closer together, none where a rule would have it. qLow, qHigh: how long the lowest and the highest
        ring. lowCutHz: under the air resonance a box gives out little. colour: how loud each third of an octave
        from 35 Hz to 14 kHz comes out, measured on recorded sections against the wave of our strings (dB). */
    struct Shape { float first[6]; float topHz, qLow, qHigh, lowCutHz; float colour[kThirds]; };
    static constexpr Shape kShapes[kFamilies] = {
        // basses
        { { 62.0f, 84.0f, 103.0f, 124.0f, 160.0f, 205.0f }, 7000.0f, 8.0f, 18.0f, 38.0f,
          { -22.0f, -14.0f, -3.0f, 1.0f, 1.0f, 7.0f, 2.0f, 1.0f, -0.5f, -4.0f, -4.0f, -1.0f, -1.5f, -2.0f, -1.5f, 2.0f, 2.0f, 0.0f, -2.5f, -4.0f, -6.5f, -9.0f, -12.0f, -16.0f, -20.0f, -25.0f, -30.0f } },
        // cellos
        { { 97.0f, 133.0f, 176.0f, 200.0f, 236.0f, 290.0f }, 9000.0f, 11.0f, 20.0f, 66.0f,
          { -40.0f, -34.0f, -27.0f, -16.0f, -5.0f, -1.0f, -1.5f, -0.5f, -1.0f, -0.5f, 2.0f, -2.0f, -1.5f, 1.5f, 0.3f, 0.0f, -0.5f, 0.8f, 2.0f, 1.2f, -0.5f, -3.0f, -5.5f, -8.5f, -12.0f, -16.0f, -21.0f } },
        // violas
        { { 226.0f, 262.0f, 352.0f, 396.0f, 448.0f, 520.0f }, 11000.0f, 11.0f, 20.0f, 160.0f,
          { -60.0f, -60.0f, -52.0f, -44.0f, -37.0f, -30.0f, -23.0f, -13.0f, -1.0f, -0.5f, 1.5f, 3.0f, 0.0f, -1.0f, -2.0f, -2.0f, 0.0f, 1.2f, 1.6f, 2.0f, 0.8f, -1.8f, -4.8f, -8.0f, -12.0f, -16.0f, -21.0f } },
        // violins
        { { 278.0f, 405.0f, 458.0f, 552.0f, 640.0f, 705.0f }, 12500.0f, 12.0f, 22.0f, 195.0f,
          { -70.0f, -65.0f, -58.0f, -50.0f, -42.0f, -34.0f, -27.0f, -20.0f, -13.0f, -4.0f, -3.5f, 1.5f, 3.0f, -1.0f, 0.4f, -1.5f, -1.5f, -0.8f, 2.0f, 1.4f, 0.8f, -0.4f, -3.8f, -7.0f, -11.5f, -15.0f, -19.0f } },
    };
    static constexpr float kMuteHz[kFamilies] = { 700.0f, 1000.0f, 1500.0f, 2000.0f };
    // how large the four boxes of a family are against the book
    static constexpr float kSizes[kDesks] = { 1.0f, 0.972f, 1.031f, 0.989f };
    // How far to either side a family sits, and how far from the middle its two microphones stand (metres). The violins'
    // stand far apart: left and right have nothing in common, as measured. Low notes stay together (basses and cellos
    // by 0.8 at 60 to 125 Hz, 0.5 at 250 Hz, nothing from 1 kHz on), or they would be thin on one speaker.
    static constexpr float kFar[kFamilies] = { 1.6f, 2.0f, 2.6f, 3.2f }, kMics[kFamilies] = { 0.45f, 0.4f, 0.45f, 0.8f };

    static float thirdHz (int third) noexcept { return 35.076955f * std::exp2 ((float) third * (1.0f / 3.0f)); }

    static float colourDb (const Shape& s, float hz) noexcept
    {
        const float x = clampf (std::log2 (hz / thirdHz (0)) * 3.0f, 0.0f, (float) kThirds - 1.001f);
        const int   i = (int) x;
        return s.colour[i] + (s.colour[i + 1] - s.colour[i]) * (x - (float) i);
    }

    static std::complex<float> response (const Box& box, const Shape& shape, float hz) noexcept
    {
        std::complex<float> h (0.0f, 0.0f);
        for (const auto& m : box) h += m.gain / std::complex<float> (1.0f, m.q * (hz / m.hz - m.hz / hz));
        const std::complex<float> s (0.0f, hz / shape.lowCutHz);
        return h * (s * s / (s * s + kSqrt2 * s + 1.0f));
    }

    static Book makeBook() noexcept
    {
        Book all;
        Random dice (0x5EC7104Eu);                   // (the same boxes every time)
        for (int f = 0; f < kFamilies; ++f)
        {
            const auto& s = kShapes[f];
            constexpr int kFirst = 6;
            for (int d = 0; d < kDesks; ++d)
            {
                auto& box = all[(size_t) f][(size_t) d];
                const float last = s.first[kFirst - 1], ratio = std::pow (s.topHz / last, 1.0f / (float) (kModes - kFirst));
                const float slope = std::log (s.qHigh / s.qLow) / std::log (s.topHz / s.first[0]);
                for (int i = 0; i < kModes; ++i)
                {
                    auto& m = box[(size_t) i];
                    const float off = dice.nextBipolar();
                    m.hz = (i < kFirst ? s.first[i] * (1.0f + 0.022f * off) : last * std::pow (ratio, (float) (i - kFirst + 1) + 0.42f * off)) * kSizes[d];
                    m.q  = s.qLow * std::pow (m.hz / s.first[0], slope) * (1.0f + 0.2f * dice.nextBipolar());
                    m.gain = (dice.nextBipolar() < 0.0f ? -1.0f : 1.0f) * dbToGain (colourDb (s, m.hz));
                }
                // (each resonance is made louder or softer until the third of an octave around it is as loud as asked)
                for (int round = 0; round < 5; ++round)
                    for (auto& m : box)
                    {
                        float is = 0.0f, wanted = 0.0f;
                        for (int j = -4; j <= 4; ++j)
                        {
                            const float hz = m.hz * std::exp2 ((float) j * (1.0f / 24.0f));
                            is     += std::norm (response (box, s, hz));
                            wanted += dbToGain (2.0f * colourDb (s, hz));
                        }
                        m.gain *= clampf (std::pow (wanted / std::max (1.0e-12f, is), 0.35f), 0.4f, 2.5f);
                    }
            }
        }
        return all;
    }

    static NoteLevels makeNoteLevels() noexcept
    {
        constexpr int kSteps = 48, kOctaves = 10;
        constexpr float kLowHz = 14.0f, kLowest[kFamilies] = { 28.0f, 36.0f, 48.0f, 55.0f }, kHighest[kFamilies] = { 60.0f, 76.0f, 88.0f, 100.0f };
        NoteLevels t {};
        std::vector<float> lets ((size_t) (kSteps * kOctaves) + 2);
        for (int f = 0; f < kFamilies; ++f)
        {
            for (size_t i = 0; i < lets.size(); ++i)
            {
                lets[i] = 0.0f;
                for (int d = 0; d < kDesks; ++d) lets[i] += 0.25f * std::norm (response (book()[(size_t) f][(size_t) d], kShapes[f], kLowHz * std::exp2 ((float) i / (float) kSteps)));
            }
            float sums[2] = { 0.0f, 0.0f };
            int   notes = 0;
            for (int i = 0; i < NoteLevels::kSize; ++i)
            {
                const float pitch = (float) NoteLevels::kLowNote + (float) i / (float) NoteLevels::kPerSemitone, f0 = midiNoteToHz (pitch);
                const float corner = 12.5f * f0 * std::exp2 (0.025f * std::max (0.0f, 57.0f - pitch));
                float in = 1.0e-12f, out = 1.0e-12f, flutes = 1.0e-12f;
                for (int k = 1; k <= 80 && (float) k * f0 < 13000.0f; ++k)
                {
                    const float hz = (float) k * f0, x = std::max (0.0f, std::log2 (hz / kLowHz) * (float) kSteps);
                    const auto  g  = (size_t) x;
                    const float through = lets[g] + (lets[g + 1] - lets[g]) * (x - (float) g), one = 1.0f / (float) (k * k);
                    const float roll = 1.0f / (1.0f + (hz / corner) * (hz / corner)), flute = 1.0f / (1.0f + (float) (k * k) * 0.3156f);
                    in     += one * roll * roll;
                    out    += one * roll * roll * through;
                    flutes += one * flute * flute * through;
                }
                t.bowed[f][i]   = 10.0f * std::log10 (out / in);
                t.touched[f][i] = 10.0f * std::log10 (flutes / in);
                if (pitch >= kLowest[f] && pitch <= kHighest[f]) { sums[0] += t.bowed[f][i]; sums[1] += t.touched[f][i]; ++notes; }
            }
            t.meanBowed[f]   = sums[0] / (float) notes;
            t.meanTouched[f] = sums[1] / (float) notes;
        }
        return t;
    }

    /** One desk's box: its resonances in rows of eight, each a point that turns and falls in (as in StrokeBodies). */
    struct Bank
    {
        static constexpr int kRow = 8;
        float turnC[kModes] = {}, turnS[kModes] = {}, gain[kModes] = {}, x[kModes] = {}, y[kModes] = {};
        float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, z1 = 0.0f, z2 = 0.0f;

        void clear() noexcept
        {
            std::fill (x, x + kModes, 0.0f);
            std::fill (y, y + kModes, 0.0f);
            z1 = z2 = 0.0f;
        }

        void process (const float* in, float* out, int n) noexcept
        {
            for (int j = 0; j < n; ++j)
            {
                const float v3 = in[j] - z2, v1 = a1 * z1 + a2 * v3, v2 = z2 + a2 * z1 + a3 * v3;
                z1 = 2.0f * v1 - z1;
                z2 = 2.0f * v2 - z2;
                const Four pull = in[j] - kSqrt2 * v1 - v2;              // (nothing under the air resonance)
                Four sum[kRow / Four::kSize] = { 0.0f, 0.0f };
                for (int row = 0; row < kModes; row += kRow)
                    for (int h = 0; h < kRow / Four::kSize; ++h)
                    {
                        const int  i = row + h * Four::kSize;
                        const Four c = Four::from (turnC + i), s = Four::from (turnS + i), was = Four::from (x + i), across = Four::from (y + i);
                        const Four now = c * was - s * across + Four::from (gain + i) * pull;
                        (s * was + c * across).to (y + i);
                        now.to (x + i);
                        sum[h] = sum[h] + now;
                    }
                out[j] = sum[0].sum() + sum[1].sum();
            }
            // (a box that rings out must end at nothing: numbers too small to hear cost a lot to add up)
            for (int i = 0; i < kModes; i += Four::kSize)
            {
                unlessUnder (1.0e-15f, Four::from (x + i)).to (x + i);
                unlessUnder (1.0e-15f, Four::from (y + i)).to (y + i);
            }
            if (std::abs (z1) < 1.0e-15f) z1 = 0.0f;
            if (std::abs (z2) < 1.0e-15f) z2 = 0.0f;
        }
    };

    void tune (int f) noexcept
    {
        const float mute = clampf (lastMute, 0.0f, 1.0f), size = std::exp2 (-clampf (lastSize, -1.0f, 1.0f) * 0.263f);
        for (int d = 0; d < kDesks; ++d)
        {
            auto& b = bank[f][d];
            for (int i = 0; i < kModes; ++i)
            {
                const auto& m = book()[(size_t) f][(size_t) d][(size_t) i];
                const float w = kTwoPi * std::min (m.hz * size, 0.45f * sr) / sr, r = std::exp (-0.5f * w / m.q);
                // (muted: up to 14 dB less at the top, 2 dB less at the bottom)
                const float over = clampf (std::log2 (m.hz / kMuteHz[f]) + 0.5f, 0.0f, 1.0f), db = -(2.0f + 12.0f * over) * mute;
                b.turnC[i] = r * std::cos (w);
                b.turnS[i] = r * std::sin (w);
                b.gain[i]  = m.hz * size > 0.45f * sr ? 0.0f : 2.0f * (1.0f - r) * m.gain * (db != 0.0f ? dbToGain (db) : 1.0f);
            }
            const float g = std::tan (kPi * kShapes[f].lowCutHz * size / sr);
            b.a1 = 1.0f / (1.0f + g * (g + kSqrt2));
            b.a2 = g * b.a1;
            b.a3 = g * b.a2;
        }
    }

    //==============================================================================
    /** What one ear gets from a desk: straight from there, and by the walls. */
    struct Ear { size_t delay[kPaths] = {}; float gain[kPaths] = {}; };
    struct Place { std::vector<float> near, far; float soft = 0.0f; Ear ear[2]; };

    /** Where everybody sits, and what the hall sends back. Two microphones stand in front, one looks 60 degrees to the
        left, one to the right (each hears half as much from its side as from where it looks, and nothing from behind).
        A sound that comes back from a wall comes as if from behind it: from the mirror image of the desk. */
    void buildStage()
    {
        constexpr float kSound = 343.0f, kLookSide = 0.8660254f, kLookAhead = 0.5f;  // m/s; where the microphones look
        constexpr float kLeft = -8.2f, kRight = 9.1f, kBack = 9.6f, kUp = 7.3f;      // the walls and the ceiling, in metres
        for (int f = 0; f < kFamilies; ++f)
        {
            float heard[2] = { 0.0f, 0.0f };
            for (int d = 0; d < kDesks; ++d)
            {
                const float x = kSide[d] * kFar[f], y = 3.1f + 0.5f * (float) (kFamilies - 1 - f) + (d < 2 ? 0.0f : 0.45f) + 0.17f * (float) d;
                struct Image { float x, y, z, keeps; };
                const Image from[kPaths] = {
                    { x, y, 0.0f, 1.0f },
                    { 2.0f * kLeft - x, y, 0.0f, 0.8f },  { 2.0f * kRight - x, y, 0.0f, 0.8f },
                    { x, 2.0f * kBack - y, 0.0f, -0.75f }, { x, y, 2.0f * kUp, 0.7f },
                    { 2.0f * kLeft - x, 2.0f * kBack - y, 0.0f, -0.6f }, { 2.0f * kRight - x, 2.0f * kBack - y, 0.0f, 0.6f },
                    { x, 2.0f * kBack - y, 2.0f * kUp, -0.55f } };
                float power = 0.0f, soonest = 1.0e9f, away[2][kPaths];
                for (int side = 0; side < 2; ++side)
                    for (int i = 0; i < kPaths; ++i)
                    {
                        const float to = side == 0 ? -1.0f : 1.0f, dx = from[i].x - to * kMics[f];
                        const float r  = std::sqrt (dx * dx + from[i].y * from[i].y + from[i].z * from[i].z);
                        const float g  = from[i].keeps / r * (0.5f + 0.5f * (to * dx * kLookSide + from[i].y * kLookAhead) / r);
                        away[side][i]  = r;
                        place[f][d].ear[side].gain[i] = g;
                        power  += 0.5f * g * g;
                        soonest = std::min (soonest, r);
                    }
                // (Every desk is as loud as the next. And nobody has to wait for the sound to cross the hall: every
                // desk is heard at once.)
                for (int side = 0; side < 2; ++side)
                    for (int i = 0; i < kPaths; ++i)
                    {
                        auto& ear = place[f][d].ear[side];
                        ear.gain[i] *= 1.0f / std::sqrt (power);
                        ear.delay[i] = (size_t) std::lround (sr * (away[side][i] - soonest) / kSound);
                        heard[side] += ear.gain[i] * ear.gain[i] * (1.0f / (float) kDesks);
                    }
            }
            // (and left hears as much of the whole family as right)
            for (auto& desk : place[f])
                for (int side = 0; side < 2; ++side)
                    for (auto& g : desk.ear[side].gain) g *= 1.0f / std::sqrt (heard[side]);
        }
    }

    /** Adds to out what one ear gets of the n samples that a desk has just played: straight from there, and by every
        wall. */
    void hear (const Place& p, const Ear& ear, float* out, int n) const noexcept
    {
        const float* x[kPaths];
        float seam[kPaths][kControlBlock];                      // (where a line comes round in the middle of a block)
        for (int i = 0; i < kPaths; ++i)
        {
            const float* ring = i == 0 ? p.near.data() : p.far.data();
            const size_t from = (at - ear.delay[i]) & mask;
            x[i] = ring + from;
            if (from + (size_t) kControlBlock <= mask + 1) continue;
            for (int j = 0; j < n; ++j) seam[i][j] = ring[(from + (size_t) j) & mask];
            x[i] = seam[i];
        }
        int j = 0;
        for (; j + Four::kSize <= n; j += Four::kSize)
        {
            Four sum = Four::from (out + j);
            for (int i = 0; i < kPaths; ++i) sum = sum + ear.gain[i] * Four::from (x[i] + j);
            sum.to (out + j);
        }
        for (; j < n; ++j)
            for (int i = 0; i < kPaths; ++i) out[j] += ear.gain[i] * x[i][j];
    }

    void clearFamily (int f) noexcept
    {
        for (int d = 0; d < kDesks; ++d)
        {
            bank[f][d].clear();
            std::fill (place[f][d].near.begin(), place[f][d].near.end(), 0.0f);
            std::fill (place[f][d].far.begin(), place[f][d].far.end(), 0.0f);
            place[f][d].soft = 0.0f;
        }
    }

    Bank   bank[kFamilies][kDesks];
    Place  place[kFamilies][kDesks];
    int    tail[kFamilies] = { 0, 0, 0, 0 }, tailBlocks = 2400;
    bool   dirty[kFamilies] = { true, true, true, true };
    size_t mask = 0, at = 0;
    float  sr = 48000.0f, duller = 1.0f, width = -1.0f, widthA = 1.0f, lastSize = 1.0e9f, lastMute = 1.0e9f;
};

} // namespace jousimies::dsp
