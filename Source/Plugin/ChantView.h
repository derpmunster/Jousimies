/*
  ==============================================================================
    Jousimies - ChantView.h

    What the choir says, on the SYNTH page:

      ChantPicker   the chant in large letters, on the Voices side of the instrument
      VerseView     the eight places of the verse, where the vowels are chosen
                    otherwise: every key, or every chord, sings the next word

    The syllable that sounds is gold in both.
  ==============================================================================
*/
#pragma once

#include "PluginProcessor.h"
#include "Widgets.h"

namespace jousimies
{

/** One place of the verse. A click opens the list of chants, the wheel goes through it. */
class ChantPlace : public juce::Component, public juce::SettableTooltipClient
{
public:
    ChantPlace (APVTS& state, int place);
    /** The syllable that sounds now (0 or 1), or -1. */
    void setSung (int syllable);
    void mouseEnter (const juce::MouseEvent&) override  { repaint(); }
    void mouseMove (const juce::MouseEvent&) override   { repaint(); }
    void mouseExit (const juce::MouseEvent&) override   { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void paint (juce::Graphics&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

protected:
    /** The word with its middle or its beginning at x, the syllable that sounds in gold. */
    void printWord (juce::Graphics&, float x, float baseline, const juce::Font&, Align) const;
    void step (int delta);
    void showMenu (juce::Rectangle<int> under);

    APVTS& state;
    const int place;
    juce::RangedAudioParameter& param;
    int current = 0, sung = -1;

private:
    juce::ParameterAttachment attachment;
};

/** The first chant in large letters, with arrows to the one before and after it. */
class ChantPicker : public ChantPlace
{
public:
    explicit ChantPicker (APVTS& state);
    void mouseDown (const juce::MouseEvent&) override;
    void paint (juce::Graphics&) override;

private:
    static constexpr int arrow = 28;
    juce::Rectangle<int> field() const                  { return getLocalBounds().withTrimmedTop (Grid::named - Grid::field); }
};

/** The whole verse, in two lines of four words, and a list of ready-made ones. */
class VerseView : public Page
{
public:
    explicit VerseView (APVTS& state);
    /** Which word of the verse sounds now, and which syllable of it (-1: none). */
    void setSung (int turn, int syllable);

private:
    std::array<ChantPlace*, dsp::ChantVerse::kMost> places {};
};

} // namespace jousimies
