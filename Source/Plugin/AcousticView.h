/*
  ==============================================================================
    Jousimies - AcousticView.h

    The ACOUSTIC side of the Instrument panel: the switch of the Acoustic engine
    (players on wooden instruments, in place of the string machine), how they play
    a note (Articulation) and what decorates it (Frill and its Amount), a picture of
    the instrument that plays with its players' bows, and the engine's controls on
    two pages:

      PLAYING      what the hands do: players, bow, position, vibrato,
                   movement, texture, rosin, human; and length and knock
                   while a short stroke or a pluck is chosen
      INSTRUMENT   what they play: instrument, strings, violin, quality,
                   size, mute, machine, solo
  ==============================================================================
*/
#pragma once

#include <array>

#include "PluginProcessor.h"
#include "Widgets.h"

namespace jousimies
{

class AcousticView : public juce::Component
{
public:
    explicit AcousticView (JousimiesProcessor&);
    ~AcousticView() override;

    void resized() override;
    void tick();                        // 20 times a second: follows the parameters, the notes and the bows

    class Picture;

private:
    void showPage (int page);           // 0 playing, 1 instrument
    bool playsStrokes() const;          // a way of playing that has a length and a knock of its own
    void placeHands();
    void switchEngine();

    APVTS& state;
    juce::TextButton engineButton;      // plays the Acoustic engine in place of the string machine
    std::unique_ptr<ChoiceBox> articulation, frill;
    std::unique_ptr<NumberField> frillAmount;
    std::unique_ptr<Picture> picture;
    std::array<juce::TextButton, 2> pages;
    std::vector<std::unique_ptr<Knob>> playing, strokes, instrument;
    std::vector<std::unique_ptr<ChoiceBox>> choices;
    juce::Rectangle<int> handArea;      // where the knobs of PLAYING stand
    int lastEngine = -1;
    bool lastStrokes = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AcousticView)
};

} // namespace jousimies
