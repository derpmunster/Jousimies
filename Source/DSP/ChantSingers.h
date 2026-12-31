/*
  ==============================================================================
    Jousimies - ChantSingers.h

    WHO SINGS THE CHANTS, and with which register.

    A choir master knows seven kinds of voices. They differ in three things that nobody
    can train away: how long the throat is and how it is shaped, how thick the folds are,
    and where along the keyboard they change from one way of swinging to the next. All
    seven throats are fitted to recorded professionals (ChantShapes.h), but for the
    contralto's, which is a longer mezzo-soprano's.

    Voice type says which of them it is. "By note" is a voice that is at home on the key:
    a bass far down, a soprano high up. Every other one sings all keys it can reach, and
    the next one that can sings the rest: no key is silent.

    A register is how the folds swing. In the chest voice (M1) they are thick, touch along
    all their depth and stay shut for half of every cycle: rich and weighty. In the head
    voice (M2) only their thin edges swing: they close later and more softly, and the lowest
    overtones carry the sound. Falsetto is the same without quite meeting, so that a little
    air goes along. In the whistle voice (M3) only the front of the folds moves, and what
    is heard is next to nothing but the note itself. Fry (M0) is the opposite end: slack
    folds that let go one pulse at a time. Nobody hears where a trained singer goes from the chest to
    the head: the two are mixed over a few notes, the passage, which lies elsewhere in every kind
    of voice.
  ==============================================================================
*/
#pragma once

#include "DspUtils.h"
#include <algorithm>

namespace jousimies::dsp
{

/** One kind of voice. */
struct ChantVoice
{
    const char* name;
    bool  woman;
    float part;                             // whom it stands with in a choir: 0 the basses, 1 the tenors, 2 the altos, 3 the sopranos
    float from, to;                         // the lowest and the highest key it is asked to sing
    float passage[2];                       // the keys around which the chest voice gives way, and from which on the head voice is all there is
    float thin[3];                          // what a trained singer of this kind does there, below, between and above: 0 chest .. 1 head
    float bright;                           // how much more there is above a thousand Hertz than in the middle of them (octaves): thick folds are dark
    float swing, speed;                     // the vibrato of a vowel that lasts: how far (cents either way) and how quick (Hz)
    float takesTime;                        // how much time a word gets, against the usual
    float gives;                            // what of its loudness it gives up to be as loud as the others (dB)
};

/** In the order of ChantShapes.h. New ones only ever go at the end: presets and automation store the index. */
inline constexpr ChantVoice kChantVoices[] = {
    //                 woman  part  from   to      passage            chest, between, head      bright  swing  speed  time   gives
    { "Bass",          false, 0.0f, 40.0f, 64.0f, { 56.0f, 61.0f }, { 0.00f, 0.15f, 0.40f },   0.10f, 50.0f, 4.7f, 1.05f, 0.0f },
    { "Baritone",      false, 0.5f, 45.0f, 69.0f, { 59.0f, 64.0f }, { 0.00f, 0.20f, 0.45f },   0.25f, 54.0f, 5.0f, 1.02f, 0.0f },
    { "Tenor",         false, 1.0f, 48.0f, 72.0f, { 62.0f, 67.0f }, { 0.00f, 0.20f, 0.45f },   0.60f, 58.0f, 5.4f, 1.00f, 0.0f },
    { "Countertenor",  false, 2.0f, 52.0f, 74.0f, { 56.0f, 60.0f }, { 0.35f, 0.75f, 0.92f },  -0.20f, 42.0f, 5.5f, 1.00f, 2.0f },
    { "Contralto",     true,  2.0f, 53.0f, 77.0f, { 65.0f, 74.0f }, { 0.05f, 0.65f, 0.90f },  -0.25f, 74.0f, 5.0f, 1.04f, 0.0f },
    { "Mezzo-soprano", true,  2.5f, 57.0f, 81.0f, { 65.0f, 76.0f }, { 0.08f, 0.78f, 0.95f },   0.15f, 80.0f, 5.3f, 1.00f, 0.0f },
    { "Soprano",       true,  3.0f, 60.0f, 84.0f, { 64.5f, 78.0f }, { 0.10f, 0.85f, 1.00f },   0.10f, 86.0f, 5.7f, 0.98f, 0.0f },
};
constexpr int kNumChantVoices = (int) (sizeof (kChantVoices) / sizeof (kChantVoices[0]));
constexpr int kFirstWoman = 4;              // whoever comes before that is a man

/** What Voice type can be set to: 0 by note, then the seven of them. */
constexpr int kNumVoiceTypes = 1 + kNumChantVoices;
constexpr const char* voiceTypeName (int type) noexcept { return type <= 0 || type >= kNumVoiceTypes ? "By note" : kChantVoices[type - 1].name; }

/** Which of them sings a key when it is to be this one: itself, or the next one that can. Over a few keys at the end of its reach a voice is
    on its way to that one, so that nobody hears where the one ends and the other begins. */
constexpr float whoSings (int voice, float key) noexcept
{
    constexpr float kInside = 1.0f, kOver = 4.0f;               // (it begins so many keys before the last one, and takes so many)
    for (; voice + 1 < kNumChantVoices; ++voice)
        if (const float gone = (key - kChantVoices[voice].to + kInside) / kOver; gone < 1.0f) { if (gone > 0.0f) return (float) voice + gone; break; }
    for (; voice > 0; --voice)
        if (const float gone = (kChantVoices[voice].from + kInside - key) / kOver; gone < 1.0f) return (float) voice - (gone > 0.0f ? gone : 0.0f);
    return (float) voice;
}

//==============================================================================
/** The registers. New ones only ever go at the end. */
enum class ChantRegister { byNote = 0, chest, mixed, head, falsetto, whistle, fry, count };
constexpr int kNumChantRegisters = (int) ChantRegister::count;
constexpr const char* kChantRegisterNames[kNumChantRegisters] = { "By note", "Chest", "Mixed", "Head", "Falsetto", "Whistle", "Fry" };

/** How folds swing on a note. */
struct ChantSwing
{
    float thin  = 0.0f;                     // 0 all of their depth, as in the chest voice .. 1 their edges, as in the head voice
    float apart = 0.0f;                     // 0 they meet .. 1 they do not quite, as in falsetto
    float tip   = 0.0f;                     // 1: only their front moves, as in the whistle voice
    float slack = 0.0f;                     // 1: they begin with single pulses, as in vocal fry
    float weight = 0.0f;                    // 1: all of the chest voice there is, as far up as it goes
};

/** What this kind of voice (and all that lies between two of them) does on this note in that register. A register that does not reach so far
    goes over into the one next to it, over a few notes: nothing breaks. */
inline ChantSwing swingOf (float kind, float key, ChantRegister wanted) noexcept
{
    const float at = clampf (kind, 0.0f, (float) (kNumChantVoices - 1) - 0.001f), t = at - (float) (int) at;
    const auto& a = kChantVoices[(int) at];
    const auto& b = kChantVoices[(int) at + 1];
    const auto  mix  = [t] (float x, float y) { return x + (y - x) * t; };
    const auto  over = [key] (float middle, float width) { const float x = clampf ((key - middle) / width + 0.5f, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); };      // (0 below .. 1 above)
    constexpr float kPassage = 5.0f;                                                                    // (so many keys wide)
    const float first = mix (a.passage[0], b.passage[0]), second = mix (a.passage[1], b.passage[1]);
    const float low = mix (a.thin[0], b.thin[0]), middle = mix (a.thin[1], b.thin[1]), high = mix (a.thin[2], b.thin[2]);
    ChantSwing s;
    s.thin = low + (middle - low) * over (first, kPassage) + (high - middle) * over (second, kPassage);
    s.tip = over (91.0f, 5.0f);                                                                         // (nobody has a head voice that goes on for ever)
    switch (wanted)
    {
        case ChantRegister::fry:      s.slack = 1.0f; [[fallthrough]];
        case ChantRegister::chest:    s.weight = 1.0f - over (std::min (first + 9.0f, second + 6.0f), kPassage); s.thin *= 1.0f - s.weight; break;
        case ChantRegister::mixed:    s.thin = 0.45f + 0.1f * over (second, 12.0f); break;
        case ChantRegister::head:     s.thin += (1.0f - s.thin) * over (first - 10.0f, kPassage); break;
        case ChantRegister::falsetto: s.apart = over (first - 10.0f, kPassage); s.thin += (1.0f - s.thin) * s.apart; break;
        case ChantRegister::whistle:  s.tip = over (83.5f, 4.0f); s.thin += (1.0f - s.thin) * over (first - 10.0f, kPassage); break;
        default: break;
    }
    return s;
}

} // namespace jousimies::dsp
