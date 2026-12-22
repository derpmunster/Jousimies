/*
  ==============================================================================
    Jousimies - PresetsPage.h

    The Presets page (like TapparSAW's browser):

      - left, what to show: one list each for category, genre, character and pack, and
        the favourites. The lists are built from the presets themselves, so a category
        or genre of your own stands next to the factory's
      - middle, the presets that pass, with a search. A click on a row loads it, one on
        its star marks a favourite. The arrow keys and the arrows in the header walk
        this list
      - right, the preset that is loaded, and saving: a name, a category, a genre and a
        character (pick one or type a new one) and a description. Presets can also be
        saved to and loaded from a file anywhere, and packs brought in or made from
        your own presets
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
    class Paragraph;

private:
    void timerCallback() override;
    void rebuild();                                            // after the presets themselves changed (saved, deleted, pack added)
    void refilter();
    void showAll();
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

    PresetManager& presets;

    std::array<TagList*, 4> tags {};                           // category, genre, character, pack
    Lamp* favouritesOnly = nullptr;
    TextField* search = nullptr;
    juce::Label *shownCount = nullptr, *origin = nullptr;
    PresetList* list = nullptr;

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
