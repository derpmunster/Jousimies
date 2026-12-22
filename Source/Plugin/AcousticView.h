/*
  ==============================================================================
    Jousimies - AcousticView.h

    The Acoustic side of the instrument: players on wooden instruments. At the top how
    they play a note (Articulation) and what decorates it (Frill and its Amount). Under
    it two pictures, each of them the way to one half of the controls:

      Playing      the bows on the string, as they travel. What the hands do: players,
                   bow, position, vibrato, movement, texture, rosin, human. In the last column
                   section and stage for held notes (who sits behind them, and where they are
                   heard from), length and knock for short strokes and plucks, all four for a
                   marcato
      Instrument   the wooden body and its resonances. What they play: instrument,
                   strings, violin, quality, size, mute, machine, solo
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

private:
    void showHalf (int half);                   // 0 playing, 1 instrument

    JousimiesProcessor& processor;
    APVTS& state;
    Page *playing = nullptr, *instrument = nullptr;
    Bows* bows = nullptr;
    Wood* wood = nullptr;
    Knob *bow = nullptr, *position = nullptr;
    std::array<Knob*, 4> lastKnobs {};          // section, stage, length and knock: two of them at a time,
    std::array<FineSetting*, 4> lastFine {};    // or all four in one column

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AcousticView)
};

} // namespace jousimies
