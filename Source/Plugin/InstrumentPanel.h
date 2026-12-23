/*
  ==============================================================================
    Jousimies - InstrumentPanel.h

    What plays, at the top left of the SYNTH page. It has three sides, each behind
    a word with a lamp:

      Strings    the string machine: its section, bow and body, and its oscillators
      Acoustic   players on wooden instruments, in place of the string machine
                 (AcousticView.h)
      Voices     singers on every note, in place of the classic choir

    The lamp says that a side plays, the raised word whose controls are shown.
    Strings and Acoustic take turns: one of the two always plays the strings.
  ==============================================================================
*/
#pragma once

#include "PluginProcessor.h"
#include "Widgets.h"

namespace jousimies
{

class AcousticView;
class ChantPicker;

/** The word of an instrument and its lamp. The lamp switches it, the word shows its controls (and a second click on the
    word of one that is off switches it on). */
class InstrumentTab : public juce::Component, public juce::SettableTooltipClient
{
public:
    InstrumentTab (const juce::String& word, std::function<void()> show, std::function<void()> switchIt);
    int bestWidth() const;
    void set (bool isShown, bool isOn);
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override  { repaint(); }
    void mouseMove (const juce::MouseEvent&) override   { repaint(); }
    void mouseExit (const juce::MouseEvent&) override   { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    static constexpr int lampRoom = 30;
    const juce::String word;
    std::function<void()> onShow, onSwitch;
    bool shown = false, on = false;
};

class InstrumentPanel : public Page
{
public:
    explicit InstrumentPanel (JousimiesProcessor&);
    ~InstrumentPanel() override;
    void tick();                                // follows the parameters, the notes and the bows

private:
    enum Side { strings = 0, acoustic, voices };
    class BodyPicture;
    void showSide (int side);
    void switchSide (int side);
    int  sideThatPlays() const;                 // what the switches (and with two of them on, the pad) make heard
    void showChant (bool singersPlay);

    JousimiesProcessor& processor;
    APVTS& state;
    std::array<InstrumentTab*, 3> tabs {};
    std::array<Page*, 3> sides {};
    AcousticView* acousticView = nullptr;
    BodyPicture* body = nullptr;
    ChantPicker* chant = nullptr;
    juce::Component *chantPace = nullptr, *chantLength = nullptr, *chantKeys = nullptr, *robot = nullptr;
    juce::Component *voiceKind = nullptr, *variety = nullptr;    // in one place: who sings the chant, or how unlike each other the vibratos of a held note are
    juce::Component *folds = nullptr, *nose = nullptr;           // in one place too: the register of a chant, or how much of a held note goes through the nose
    juce::Component *menOrWomen = nullptr;                       // (a voice asked for by name is a man's or a woman's already)
    std::array<juce::Component*, 2> heldOnly {};    // what a chant has of its own: the consonant and its strength
    std::array<juce::Component*, 6> people {};      // what only people have: breath, a loose group, vibratos, voices and registers, and how many of them the computer can bear
    int shown = strings, lastStrings = -1, lastChoir = -1;
    bool singersBefore = false;                     // the voices of this sound have been switched off by hand

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InstrumentPanel)
};

} // namespace jousimies
