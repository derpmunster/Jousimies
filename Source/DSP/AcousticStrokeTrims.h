/*
  ==============================================================================
    Jousimies - AcousticStrokeTrims.h

    How much louder (in dB) every second note of an instrument has to be in a
    short stroke for all of them to come out equally loud. No box gives out all
    notes alike; what the rules in AcousticStrokes.h expect of it gets most of the
    way, this is the rest, measured on the finished sound.

    Written by tools/bench/stroke_trims.py. Do not edit by hand.
  ==============================================================================
*/
#pragma once

namespace jousimies::dsp
{

struct StrokeTrims
{
    static constexpr int   kNotes = 24;                                       // every second semitone, from kFrom on
    static constexpr float kFrom[4] = { 28.0f, 36.0f, 48.0f, 55.0f };
    static constexpr float kDb[3][4][kNotes] = {
    {   // bowed
        { -5.8f, -5.5f, -5.7f, -7.2f, -4.1f, -5.2f, -1.5f, -2.5f, -2.5f, -7.8f, -4.8f, -8.7f, -6.3f, -6.2f, -6.2f, -6.2f, -6.2f, -6.2f, -6.2f, -6.2f, -6.2f, -6.2f, -6.2f, -6.2f },     // basses
        { -2.7f, -3.5f, -2.7f, 0.2f, -1.1f, -1.3f, 0.5f, -1.3f, -1.2f, 0.2f, -0.8f, -0.8f, -2.1f, -2.3f, -1.1f, -0.4f, -0.6f, 0.6f, 0.3f, 0.3f, 1.0f, 1.0f, 1.0f, 1.0f },     // cellos
        { -3.2f, -1.0f, -1.6f, -0.4f, 0.1f, -1.3f, -0.3f, 0.7f, -1.2f, -0.2f, 0.0f, 1.5f, -0.6f, 0.8f, 0.3f, 1.7f, 1.0f, 1.8f, 3.3f, 4.2f, 4.7f, 4.7f, 4.7f, 4.7f },     // violas
        { -1.7f, -0.7f, -1.4f, -0.9f, 1.1f, 0.3f, -0.4f, 0.0f, 0.4f, 0.6f, -0.1f, -1.0f, 0.1f, 0.6f, 0.1f, 0.4f, 0.3f, 2.2f, 2.6f, 2.9f, 4.7f, 6.2f, 5.3f, 5.3f },     // violins
    },
    {   // plucked
        { 0.9f, 1.1f, -1.6f, -3.4f, -0.9f, -2.6f, 2.3f, 0.9f, -0.2f, -4.1f, -1.5f, -4.2f, 0.0f, 0.6f, 0.6f, 0.6f, 0.6f, 0.6f, 0.6f, 0.6f, 0.6f, 0.6f, 0.6f, 0.6f },     // basses
        { -1.5f, -2.5f, -1.9f, 0.5f, -1.5f, -2.7f, -0.7f, -2.8f, -1.1f, -0.1f, -0.4f, -1.4f, -2.4f, -1.9f, -0.7f, -0.3f, 0.0f, 1.3f, 1.2f, 0.5f, 2.3f, 2.3f, 2.3f, 2.3f },     // cellos
        { -2.1f, 0.0f, -0.9f, -1.0f, 0.2f, -1.0f, -1.3f, 0.4f, -1.2f, -1.0f, -0.3f, 1.2f, -1.2f, -0.0f, -0.4f, 1.4f, 0.9f, -0.5f, 2.4f, 3.4f, 3.4f, 3.4f, 3.4f, 3.4f },     // violas
        { -3.3f, -2.0f, -1.1f, -2.2f, -0.0f, -1.6f, -2.6f, -1.4f, -0.8f, -0.7f, -1.0f, -2.2f, -1.2f, -1.5f, -1.5f, -1.2f, -0.9f, 0.7f, 1.0f, 0.1f, 0.8f, 3.5f, 1.8f, 1.8f },     // violins
    },
    {   // struck
        { 2.0f, 4.2f, 1.3f, -0.3f, 2.8f, 1.3f, 4.8f, 4.9f, 4.5f, -0.3f, 0.8f, -2.5f, 1.2f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f },     // basses
        { 0.8f, -2.5f, -2.7f, 2.1f, -0.4f, -1.5f, 0.1f, -1.1f, -2.6f, -0.9f, -0.7f, -1.2f, -3.8f, -3.0f, -1.9f, -1.5f, -2.7f, -0.5f, -1.2f, -2.3f, 0.1f, 0.1f, 0.1f, 0.1f },     // cellos
        { -4.7f, -2.0f, -3.4f, -2.7f, -2.0f, -5.3f, -4.5f, -3.6f, -5.0f, -2.7f, -3.2f, -1.3f, -4.1f, -3.3f, -3.7f, -2.2f, -3.5f, -4.3f, -1.1f, -0.3f, 1.0f, 1.0f, 1.0f, 1.0f },     // violas
        { -1.8f, -2.4f, -2.0f, -2.3f, -0.3f, -1.4f, -0.9f, -1.9f, -3.2f, -2.2f, -5.4f, -4.4f, -5.0f, -4.2f, -4.7f, -3.3f, -5.4f, -2.3f, -1.3f, -1.9f, -1.6f, 1.3f, -1.2f, -1.2f },     // violins
    }
    };
};

} // namespace jousimies::dsp
