/*
  ==============================================================================
    Jousimies - AcousticView.h

    The Acoustic side of the instrument: players on wooden instruments. At the top how
    they play a note (Articulation) and what decorates it (Frill and its Amount). Under
    it three pictures, each of them the way to one part of the controls:

      Playing      the bows on the string, as they travel. What the hands do: players,
                   bow, position, vibrato, movement, texture, rosin, human. In the last column
                   section and stage for held notes (who sits behind them, and where they are
                   heard from), length and knock for short strokes and plucks, all four for a
                   marcato and while the notes are read
      Instrument   the wooden body and its resonances. What they play: instrument,
                   strings, violin, quality, size, mute, machine, solo
      Notes        the sixteen note colours of the piano roll. Intelligent: the players
                   read every note (Source/DSP/AcousticReading.h). Then each colour has a
                   way of playing, shown and chosen here, and the stroke that sounds in
                   a colour is printed in gold. With it how soft a short note has to be
                   to be plucked, how slowly a finger slides, when the vibrato begins,
                   how far the tuning leaves the piano's, and how many play a note
  ==============================================================================
*/
#pragma once

#include "PluginProcessor.h"
#include "Widgets.h"

namespace jousimies
{

class AcousticView : public Page
{
public:
    explicit AcousticView (JousimiesProcessor&);
    ~AcousticView() override;
    void tick();                                // follows the parameters, the notes and the bows

    class PictureTab;
    class Bows;
    class Wood;
    class Lanes;
    class StrokePlace;
    class GroupSetting;
    class ShortNotes;

private:
    void showHalf (int half);                   // 0 playing, 1 instrument, 2 notes

    JousimiesProcessor& processor;
    APVTS& state;
    Page *playing = nullptr, *instrument = nullptr, *notes = nullptr;
    Bows* bows = nullptr;
    Wood* wood = nullptr;
    Lanes* lanes = nullptr;
    Choice* articulation = nullptr;             // greyed while the notes are read: then every colour has its own
    std::array<StrokePlace*, dsp::ReadingParams::kColours> places {};
    GroupSetting* group = nullptr;
    bool wasRead = false;
    Knob *bow = nullptr, *position = nullptr;
    std::array<Knob*, 4> lastKnobs {};          // section, stage, length and knock: two of them at a time,
    std::array<FineSetting*, 4> lastFine {};    // or all four in one column

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AcousticView)
};

} // namespace jousimies
