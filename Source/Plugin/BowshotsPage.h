/*
  ==============================================================================
    Jousimies - BowshotsPage.h

    The Bowshots page (like TapparSAW's Axechops page):
      - the phrase browser: 1,200 phrases, filtered by genre, mood and role, with a search
        box, and Previous / Next / Random for trying phrases out one after another
      - On, Hold, Play / Pause / Stop (for trying a phrase out without a key), Save as MIDI,
        and a "drag me" tile that drops the phrase into the host as MIDI
      - the pass that plays now, drawn as a piano roll with a playhead
      - key, scale, speed, octave, swing, loose, swell and length
      - Flair: Fills, Variations, Re-bows and Breaths on the bars you choose,
        from a seed (a new seed plays the variations a new way)
  ==============================================================================
*/
#pragma once

#include "PluginProcessor.h"
#include "Widgets.h"

namespace jousimies
{

class BowshotsPage : public juce::Component, private juce::Timer
{
public:
    explicit BowshotsPage (JousimiesProcessor&);
    ~BowshotsPage() override;

    void resized() override;
    void visibilityChanged() override;

    class PhraseList;
    class PhraseRoll;
    class MidiDragTile;
    class BarSlider;

    /** The phrase as a Standard MIDI File, as it plays now (Flair on: four passes). */
    static std::vector<uint8_t> currentPhraseAsMidi (JousimiesProcessor&, juce::String& nameOut);
    /** The phrase as it plays now (key, scale, swing, speed; four passes with Flair), in beats. */
    static std::vector<dsp::BowMidiEvent> currentPhraseNotes (JousimiesProcessor&, juce::String& nameOut);

private:
    void timerCallback() override;
    Panel& makePanel (const juce::String& title);
    void saveMidi();

    JousimiesProcessor& processor;
    APVTS& state;

    std::vector<std::unique_ptr<Panel>> panels;
    Panel *listPanel = nullptr, *playPanel = nullptr, *rollPanel = nullptr, *feelPanel = nullptr, *flairPanel = nullptr;

    juce::ComboBox genreFilter, moodFilter, roleFilter;
    juce::TextEditor search;
    juce::Label shownCount;
    juce::TextButton previousButton { "PREVIOUS" }, nextButton { "NEXT" }, randomButton { "RANDOM" };
    std::unique_ptr<PhraseList> list;
    juce::TextButton playButton { "PLAY" }, pauseButton { "PAUSE" }, stopButton { "STOP" }, saveButton { "SAVE AS MIDI..." },
                     seedButton { "NEW SEED" }, pianoRollButton { "TO PIANO ROLL" };
    std::unique_ptr<MidiDragTile> dragTile;
    juce::Label status;
    std::unique_ptr<PhraseRoll> roll;

    std::vector<juce::Component*> playItems, feelBoxes, feelKnobs, flairTop;
    std::array<std::vector<juce::Component*>, 4> flairRows;
    std::array<juce::Label, 4> flairNames;
    std::array<juce::Label, 4> flairHeads;

    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BowshotsPage)
};

} // namespace jousimies
