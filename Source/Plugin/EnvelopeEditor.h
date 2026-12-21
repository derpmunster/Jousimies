/*
  ==============================================================================
    Jousimies - EnvelopeEditor.h

    The drawn envelopes on the right of the SYNTH page.

      Tabs: AMP, FILTER, VOWEL, MOD. Each shows one envelope as a picture you
      edit with the mouse:
        - drag a point: attack time, decay time and sustain level, release time
        - drag a line up or down to bend that segment
        - the value shows next to the mouse while you drag
        - double-click a point or a line to set it back
        - a dot runs along the curve with the newest note
      Under the picture the same values are number fields you can drag or
      type into, for exact settings.

      VOWEL shows what the choir's vowel does over a note: it edits the
      envelope chosen in "Vowel follows" (filter, volume or mod envelope) and
      how far that envelope moves the vowel from A towards B.

    StringsPanel is the box under it: six big controls that define a string
    sound, with a picture of the body they shape.
  ==============================================================================
*/
#pragma once

#include "PluginProcessor.h"
#include "Widgets.h"

namespace jousimies
{

class EnvelopeEditor : public juce::Component, private juce::Timer
{
public:
    explicit EnvelopeEditor (JousimiesProcessor&);
    ~EnvelopeEditor() override;

    void resized() override;
    void setTab (int tab);              // 0 amp, 1 filter, 2 vowel, 3 mod
    int  getTab() const noexcept        { return tab; }

    class Graph;

private:
    void timerCallback() override;
    int  shownEnvelope() const;         // which of the engine's envelopes the tab edits: 0 amp, 1 filter, 2 mod, -1 none

    JousimiesProcessor& processor;
    APVTS& state;
    int tab = 0;

    std::array<juce::TextButton, 4> tabs;
    std::unique_ptr<Graph> graph;
    // Number fields: [envelope][0..3] = A D S R, [envelope][4..6] = bends
    std::array<std::array<std::unique_ptr<NumberField>, 7>, 3> fields;
    std::unique_ptr<NumberField> filterAmount, velocity, vowelAmount, vowelMorph;
    std::unique_ptr<ChoiceBox> vowelSource;
    juce::Label hint;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EnvelopeEditor)
};

//==============================================================================
class StringsPanel : public juce::Component, private juce::Timer
{
public:
    explicit StringsPanel (JousimiesProcessor&);
    ~StringsPanel() override;
    void resized() override;

    class Picture;

private:
    void timerCallback() override;

    APVTS& state;
    std::unique_ptr<Picture> picture;
    std::vector<std::unique_ptr<Knob>> knobs;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StringsPanel)
};

} // namespace jousimies
