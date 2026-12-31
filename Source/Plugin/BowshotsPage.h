/*
  ==============================================================================
    Jousimies - BowshotsPage.h

    The Bowshots page (like TapparSAW's Axechops page):

      - left, the phrase browser: 1,200 phrases, narrowed down by genre, mood, role
        and a search, and Previous / Next / Random to try one after another
      - right, On and Hold, and Play / Pause / Stop, which try a phrase out without a
        key. Save as MIDI, and a field that drags the phrase into the host as MIDI
      - under them the pass that plays now, as a piano roll with a playhead
      - key and feel: key, scale, speed, octave, swing, swell, length, loose
      - Flair: Fills, Variations, Re-bows and Breaths on the bars you choose, from a
        seed (a new seed plays the variations a new way)
  ==============================================================================
*/
#pragma once

#include "PluginProcessor.h"
#include "Widgets.h"

namespace jousimies
{

class BowshotsPage : public Page, private juce::Timer
{
public:
    explicit BowshotsPage (JousimiesProcessor&);
    ~BowshotsPage() override;
    void visibilityChanged() override;

    class PhraseList;
    class PhraseName;
    class PhraseRoll;

    /** The phrase as a Standard MIDI File, as it plays now (Flair on: four passes). */
    static std::vector<uint8_t> currentPhraseAsMidi (JousimiesProcessor&, juce::String& nameOut);
    /** The phrase as it plays now (key, scale, swing, speed; four passes with Flair), in beats. */
    static std::vector<dsp::BowMidiEvent> currentPhraseNotes (JousimiesProcessor&, juce::String& nameOut);

private:
    void timerCallback() override;
    void refilter();
    void saveMidi();
    juce::String statusText() const;

    JousimiesProcessor& processor;
    APVTS& state;

    TextField* search = nullptr;
    std::array<juce::ComboBox*, 4> filters {};                 // genre, mood, role, automation
    PhraseList* list = nullptr;
    juce::Label *shownCount = nullptr, *status = nullptr;
    WordButton *play = nullptr, *pause = nullptr;
    PhraseName* phraseName = nullptr;
    PhraseRoll* roll = nullptr;
    Page *hold = nullptr, *flair = nullptr;                    // greyed while Bowshots, or Flair, is off
    std::array<Page*, 4> flairParts {};                        // greyed while that part never plays
    juce::Label* automation = nullptr;                         // what the phrase moves, in words
    Page* lanes = nullptr;                                     // greyed unless they are the ones that play
    std::array<Page*, dsp::kBowLanes> laneRests {};
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BowshotsPage)
};

} // namespace jousimies
