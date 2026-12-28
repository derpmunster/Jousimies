/*
  ==============================================================================
    Jousimies - PresetsPage.h

    The Browser, laid out like TapparSAW's (its files kept their old name):

      - left, what to find: kinds of sound, styles, and what is yours (favorites, the
        last forty that were loaded, your own presets, packs). A click chooses, another
        one lets go, Ctrl adds. Every name says how many presets it would leave
      - middle, the presets that pass, from A to Z in two columns, with a search, a menu
        for the character and one for how they play. A mark tells which play by
        themselves: a gate, a filter that moves in time, or a phrase of Bowshots
        (`PresetManager::Plays`, read from the settings, never written by hand). A click
        loads a preset and, with Play on click, lets it be heard
      - right, the preset that is loaded, and saving: a name, a category, a style (the
        attribute "genre" in the files) and a character (pick one or type a new one) and
        a description. Presets can also be saved to and loaded from a file anywhere, and
        packs brought in or made from your own presets
  ==============================================================================
*/
#pragma once

#include "PluginProcessor.h"
#include "Widgets.h"

namespace jousimies
{

class PresetsPage : public Page, private juce::Timer
{
public:
    explicit PresetsPage (JousimiesProcessor&);
    ~PresetsPage() override;
    void visibilityChanged() override;

    /** The next (+1) or previous (-1) preset of the list as it is narrowed down now, or any other one of it (0). */
    void step (int delta);
    /** Puts the cursor in the name, ready for saving. */
    void startSaving();

    class TagList;
    class PresetList;
    class LetterBar;
    class Hint;
    class Paragraph;
    struct SearchKeys;

private:
    void timerCallback() override;
    void rebuild();                                            // after the presets themselves changed (saved, deleted, pack added)
    void refilter();
    void showAll();
    void moreLikeThis();
    void hear (bool whole);
    void hearNothing();
    int  keyFor (const PresetManager::Preset&) const;          // of the one that is loaded
    static bool isSlow (const PresetManager::Preset&);
    static bool isChordal (const PresetManager::Preset&);
    void showCurrent();                                        // the loaded preset, and its words in the boxes for saving
    enum class About { saving = 0, files };
    void say (About, const juce::String& message, bool isProblem = false);
    PresetManager::Info infoFromBoxes() const;

    void toggleFavourite();
    void deleteCurrent();
    void save();
    void saveToFile();
    void loadFromFile();
    void importPack();
    void exportPack();

    JousimiesProcessor& processor;
    PresetManager& presets;

    std::array<TagList*, 3> tags {};                           // kinds of sound, styles, what is yours
    juce::ComboBox *character = nullptr, *ways = nullptr;
    Lamp* playOnClick = nullptr;
    TextField* search = nullptr;
    std::unique_ptr<SearchKeys> searchKeys;
    juce::Label *shownCount = nullptr, *origin = nullptr, *kind = nullptr;
    PresetList* list = nullptr;
    LetterBar* letterBar = nullptr;
    Hint* hint = nullptr;
    WordButton* hearButton = nullptr;
    int nearTo = -1;                                           // More like this: the closest to this one first ..
    std::vector<float> distances;                              // .. by how far each is from it
    bool hearing = false;                                      // Hear it is on
    int deckLeft = 0, startedFor = 0;                          // timer ticks: until its phrase ends, and until the audio side has begun

    Paragraph* description = nullptr;
    Lamp* favourite = nullptr;
    WordButton* deleteButton = nullptr;

    TextField *nameBox = nullptr, *descriptionBox = nullptr;
    std::array<juce::ComboBox*, 3> tagBoxes {};                // category, genre, character
    std::array<Paragraph*, 2> messages {};                     // under what they are about

    std::unique_ptr<juce::FileChooser> chooser;
    int lastIndex = -2, boxIndex = -2;                         // the preset that is shown, and the one whose words are in the boxes
    juce::String lastName, boxName;
    int deleteArmed = 0, messageTime = 0;                      // timer ticks left: for the second click that deletes, for a message

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetsPage)
};

} // namespace jousimies
