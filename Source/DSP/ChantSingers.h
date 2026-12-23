/*
  ==============================================================================
    Jousimies - ChantSingers.h

    WHO SINGS THE CHANTS: six singers, each of them a man and a woman.

    A choir is made of people who hide their voices in each other's. Somebody who
    sings alone does not. A trained man sings every note with the chest, his folds
    close firmly, his larynx is low, and the third, the fourth and the fifth resonance
    of his throat stand so close together that they ring: an orchestra has little to
    say there. A trained woman has a shorter throat and a clear head voice whose lowest
    resonance goes along with the note, and a shine that is wider and softer than his
    ring. (Measured: nineteen recorded professionals beside the choristers that the
    choir of VoicesChoir.h was fitted to.)

    Character says which of them it is. "By note" is the voice whose notes these are:
    a bass far down, a soprano high up. The others keep to their own kind of voice.
  ==============================================================================
*/
#pragma once

namespace jousimies::dsp
{

/** A voice as it chants. Where there are two numbers the first one is a man's, the second a woman's. */
struct ChantVoice
{
    float kind[2]   = { -1.0f, -1.0f };     // which kind of voice (0 a bass, 1 a tenor, 2 an alto, 3 a soprano); under nothing: the one whose notes these are
    float large     = 0.0f;                 // how much larger the throat is than that kind has it (0.04: four in a hundred)
    float ring      = 0.0f;                 // how much of a trained throat it is: 0 as in a choir .. 1
    float bright[2] = { 0.0f, 0.0f };       // how much sooner the folds close, and brighter the voice gets (octaves of their slope)
    float open[2]   = { 0.0f, 0.0f };       // how much longer they are open in every cycle: there is more of the ground tone
    float air       = 1.0f;                 // how much breath gets by, against the usual
    float unrest    = 1.0f;                 // how restless pitch, loudness and throat are, against the usual
    float swing[2]  = { 0.0f, 0.0f };       // the vibrato of a vowel that lasts: how far (cents either way) ..
    float speed[2]  = { 5.2f, 5.2f };       // .. and how quick (Hz)
    float bites     = 1.0f;                 // how strong the consonants are, against the usual
    float louder[2] = { 0.0f, 0.0f };       // what makes them as loud as the first of them (dB)

    /** Somewhere between two of them. */
    static ChantVoice between (const ChantVoice& a, const ChantVoice& b, float t) noexcept
    {
        const auto mix = [t] (float x, float y) { return x + (y - x) * t; };
        ChantVoice v = t < 0.5f ? a : b;
        v.large = mix (a.large, b.large);   v.ring  = mix (a.ring, b.ring);     v.air   = mix (a.air, b.air);     v.unrest = mix (a.unrest, b.unrest);
        v.bites = mix (a.bites, b.bites);
        for (int i = 0; i < 2; ++i) { v.bright[i] = mix (a.bright[i], b.bright[i]); v.open[i] = mix (a.open[i], b.open[i]); v.swing[i] = mix (a.swing[i], b.swing[i]); v.speed[i] = mix (a.speed[i], b.speed[i]); v.louder[i] = mix (a.louder[i], b.louder[i]); }
        return v;
    }
};

struct ChantSinger
{
    const char* name;
    float presses, takesTime;               // how hard the lungs press, and how much time a word gets, against the usual
    ChantVoice alone, inChoir;              // somebody who sings alone, and one of a choir
};

/** New ones only ever go at the end: presets and automation store the index. ("By note" has nothing to say about a choir: that one is the measured
    choir as it is.) */
inline constexpr ChantSinger kChantSingers[] = {
    //              presses, time      kind           large   ring    bright             open              air    unrest  swing               speed           bites  louder
    { "By note", 1.0f,  1.0f,  { { -1.0f, -1.0f },  0.00f,  1.00f, {  0.0f,   0.0f  }, {  0.00f, 0.09f }, 1.00f, 0.75f, {  58.0f,  78.0f }, { 5.0f, 5.4f }, 1.00f, {  0.0f,  0.0f } },
                               {} },
    { "Deep",    1.0f,  1.15f, { {  0.0f,  2.0f  },  0.08f,  0.80f, { -0.45f, -0.60f }, { -0.02f, 0.03f }, 0.90f, 0.70f, {  50.0f,  64.0f }, { 4.7f, 5.0f }, 0.90f, {   2.1f,   1.9f } },
                               { {  0.0f,  2.0f  },  0.07f,  0.25f, { -0.40f, -0.40f }, {  0.00f, 0.00f }, 0.90f, 0.95f, {  12.0f,  15.0f }, { 4.7f, 5.0f }, 0.90f, {   1.0f,   1.3f } } },
    { "Warm",    1.0f,  1.05f, { {  0.5f,  2.5f  },  0.03f,  0.70f, { -0.30f, -0.30f }, {  0.05f, 0.12f }, 1.20f, 0.75f, {  55.0f,  72.0f }, { 4.9f, 5.2f }, 0.80f, {   0.8f,   1.0f } },
                               { {  0.5f,  2.5f  },  0.03f,  0.20f, { -0.20f, -0.20f }, {  0.03f, 0.04f }, 1.20f, 1.00f, {  15.0f,  18.0f }, { 4.9f, 5.2f }, 0.80f, {  -0.1f,   0.6f } } },
    { "Bright",  1.0f,  0.95f, { {  1.0f,  3.0f  }, -0.04f,  1.00f, {  0.55f,  0.60f }, { -0.05f, 0.00f }, 0.75f, 0.75f, {  52.0f,  70.0f }, { 5.3f, 5.7f }, 1.40f, {  -3.9f,  -2.4f } },
                               { {  1.0f,  3.0f  }, -0.04f,  0.35f, {  0.45f,  0.45f }, { -0.03f, 0.00f }, 0.75f, 0.95f, {  12.0f,  15.0f }, { 5.3f, 5.7f }, 1.40f, {  -3.4f,  -1.7f } } },
    { "Pure",    0.92f, 1.0f,  { {  0.8f,  3.0f  }, -0.02f,  0.50f, { -0.25f, -0.70f }, {  0.07f, 0.16f }, 0.40f, 1.00f, {   8.0f,  12.0f }, { 5.0f, 5.3f }, 0.85f, {   3.4f,   4.3f } },
                               { {  0.8f,  3.0f  }, -0.02f,  0.00f, { -0.20f, -0.40f }, {  0.05f, 0.08f }, 0.40f, 0.90f, {   0.0f,   0.0f }, { 5.0f, 5.3f }, 0.85f, {   3.1f,   3.6f } } },
    { "Heroic",  1.22f, 1.08f, { {  0.4f,  2.3f  },  0.04f,  1.00f, {  0.60f,  0.60f }, { -0.06f, 0.00f }, 0.70f, 0.75f, {  80.0f, 100.0f }, { 5.1f, 5.5f }, 1.55f, {  -6.3f,  -4.4f } },
                               { {  0.4f,  2.3f  },  0.04f,  0.60f, {  0.45f,  0.45f }, { -0.03f, 0.00f }, 0.70f, 0.95f, {  45.0f,  55.0f }, { 5.1f, 5.5f }, 1.50f, {  -5.7f,  -3.4f } } },
};
constexpr int kNumChantSingers = (int) (sizeof (kChantSingers) / sizeof (kChantSingers[0]));

/** Who sings: so many people chant a note together. (From four on it is a choir.) */
inline ChantVoice chantVoice (int singer, int people) noexcept
{
    const auto& s = kChantSingers[singer < 0 ? 0 : singer < kNumChantSingers ? singer : kNumChantSingers - 1];
    return ChantVoice::between (s.alone, s.inChoir, people >= 4 ? 1.0f : (float) (people - 1) / 3.0f);
}

} // namespace jousimies::dsp
