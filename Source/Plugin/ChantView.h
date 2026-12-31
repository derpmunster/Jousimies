/*
  ==============================================================================
    Jousimies - ChantView.h

    What the choir says, on the SYNTH page:

      ChantPicker   the first word in large letters, on the Voices side of the
                    instrument
      WordsView     all sixteen words, where the vowels are chosen otherwise; how
                    it is settled which of them a key sings (in turn, by the colour
                    of the note or its MIDI channel, by low keys); ready-made sets
                    of words; and four bars for four voices to begin with

    The syllable that sounds is gold in both. A word that has just been chosen is
    heard at once.
  ==============================================================================
*/
#pragma once

#include "PluginProcessor.h"
#include "Widgets.h"

namespace jousimies
{

/** One of the sixteen places: its number, or the low key that calls for it, and its word. A click on the word opens the list, the wheel goes
    through it, and a click on the number lets it be heard. */
class ChantPlace : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    ChantPlace (JousimiesProcessor&, int place);
    /** What sounds of it now: 0 nothing, 1 its first syllable, 2 its second one, 3 both. isCalled: a low key has called for it. */
    void setSung (int syllables, bool isCalled = false);
    /** How a key gets its word: the number, or the name of the key, is printed beside it, and the tool tip says what sings it. */
    void setChosenBy (dsp::WordsBy);
    void mouseEnter (const juce::MouseEvent&) override  { repaint(); }
    void mouseMove (const juce::MouseEvent&) override   { repaint(); }
    void mouseExit (const juce::MouseEvent&) override   { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void paint (juce::Graphics&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

protected:
    /** The word with its middle or its beginning at x, the syllables that sound in gold. */
    void printWord (juce::Graphics&, float x, float baseline, const juce::Font&, Align) const;
    void step (int delta);
    void showMenu (juce::Rectangle<int> under);

    JousimiesProcessor& processor;
    APVTS& state;
    const int place;
    juce::RangedAudioParameter& param;
    int current = 0, sung = 0;
    bool called = false;

private:
    static constexpr int numberRoom = 30;
    void timerCallback() override                       { stopTimer(); processor.hearWord (place); }
    void describe();

    juce::ParameterAttachment attachment;
    dsp::WordsBy by = dsp::WordsBy::turn;
    juce::String number;
};

/** The first word in large letters, with arrows to the one before and after it. */
class ChantPicker : public ChantPlace
{
public:
    explicit ChantPicker (JousimiesProcessor&);
    void mouseDown (const juce::MouseEvent&) override;
    void paint (juce::Graphics&) override;

private:
    static constexpr int arrow = 28;
    juce::Rectangle<int> field() const                  { return getLocalBounds().withTrimmedTop (Grid::named - Grid::field); }
};

/** All the words, in four lines of four. */
class WordsView : public Page
{
public:
    explicit WordsView (JousimiesProcessor&);
    /** Follows the voices: which words sound now, and which one a low key has called for. */
    void tick();

private:
    JousimiesProcessor& processor;
    std::array<ChantPlace*, dsp::ChantVerse::kMost> places {};
};

} // namespace jousimies
