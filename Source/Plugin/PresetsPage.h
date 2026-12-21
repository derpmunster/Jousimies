/*
  ==============================================================================
    Jousimies - PresetsPage.h

    The PRESETS page (like TapparSAW's browser):
      - left: what to show - favourites, and one list each for Category, Genre,
        Character and Pack. The lists are built from the presets themselves, so a
        category or genre of your own shows up next to the factory's.
      - middle: the presets that pass, with a search box. Click one to load it, the
        star marks a favourite. The arrow keys and < > in the header walk this list.
      - right: the preset that is loaded, and saving: a name, a category, a genre and
        a character (pick one or type a new one) and a description. Presets can also
        be saved to and loaded from a file anywhere, and packs brought in or made
        from your own presets.
  ==============================================================================
*/
#pragma once

#include "PluginProcessor.h"
#include "Widgets.h"

namespace jousimies
{

class PresetsPage : public juce::Component, private juce::Timer
{
public:
    explicit PresetsPage (JousimiesProcessor&);
    ~PresetsPage() override;

    void resized() override;
    void visibilityChanged() override;

    /** The next (+1) or previous (-1) preset of the list as filtered now; 0 = any one of them. */
    void step (int delta);
    /** Puts the cursor in the name box, ready for saving. */
    void startSaving();

    class TagList;
    class PresetList;
    class InfoView;

private:
    void timerCallback() override;
    Panel& makePanel (const juce::String& title);
    void rebuild();                 // after the presets themselves changed (saved, deleted, pack added)
    void refilter();
    void showCurrent();             // the loaded preset in the info box and the save boxes
    void say (const juce::String& message, bool problem = false);
    PresetManager::Info infoFromBoxes() const;

    void save();
    void saveToFile();
    void loadFromFile();
    void deleteCurrent();
    void importPack();
    void exportPack();

    JousimiesProcessor& processor;
    PresetManager& presets;

    std::vector<std::unique_ptr<Panel>> panels;
    Panel *filterPanel = nullptr, *listPanel = nullptr, *infoPanel = nullptr, *savePanel = nullptr, *filePanel = nullptr;

    juce::TextButton favouritesOnly { "FAVOURITES ONLY" }, clearFilters { "SHOW ALL" };
    std::array<std::unique_ptr<TagList>, 4> tags;     // category, genre, character, pack
    juce::TextEditor search;
    juce::Label shownCount;
    std::unique_ptr<PresetList> list;
    juce::TextButton previousButton { "PREVIOUS" }, nextButton { "NEXT" }, randomButton { "RANDOM" };

    std::unique_ptr<InfoView> info;
    juce::TextButton favouriteButton { "FAVOURITE" }, deleteButton { "DELETE" };

    juce::TextEditor nameBox, descriptionBox;
    juce::ComboBox categoryBox, genreBox, characterBox;
    std::array<juce::Label, 5> saveLabels;
    juce::TextButton saveButton { "SAVE" }, saveFileButton { "SAVE TO FILE..." };

    juce::TextButton loadFileButton { "LOAD FILE..." }, importButton { "ADD A PACK..." }, exportButton { "MY PRESETS AS A PACK..." },
                     folderButton { "OPEN FOLDER" };
    juce::Label status;

    std::unique_ptr<juce::FileChooser> chooser;
    int lastIndex = -2, boxIndex = -2;   // what the info box and the save boxes show now
    juce::String lastName, boxName;
    int deleteArmed = 0;            // timer ticks left in which a second click on DELETE deletes

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetsPage)
};

} // namespace jousimies
