/*
  ==============================================================================
    Jousimies - PresetsPage.cpp
  ==============================================================================
*/
#include "PresetsPage.h"

namespace jousimies
{

namespace
{
    void styleEditor (juce::TextEditor& e, const juce::String& hint)
    {
        e.setFont (Fonts::text (17.0f));
        e.setTextToShowWhenEmpty (hint, Colours::dimText);
        e.setColour (juce::TextEditor::backgroundColourId, Colours::background);
        e.setColour (juce::TextEditor::outlineColourId, Colours::panelEdge);
        e.setColour (juce::TextEditor::focusedOutlineColourId, Colours::gold);
        e.setColour (juce::TextEditor::textColourId, Colours::text);
    }

    juce::Path starPath (juce::Rectangle<float> r)
    {
        juce::Path p;
        p.addStar (r.getCentre(), 5, r.getWidth() * 0.22f, r.getWidth() * 0.5f, 0.0f);
        return p;
    }

    juce::String tagLine (const PresetManager::Preset& p)
    {
        juce::StringArray parts;
        for (auto* s : { &p.category, &p.genre, &p.character })
            if (s->isNotEmpty()) parts.add (*s);
        return parts.joinIntoString ("  /  ").toUpperCase();
    }
}

//==============================================================================
// One list of tags (categories, genres ...) with the number of presets in each. The first row
// shows all; clicking a row shows only that tag, clicking it again shows all.
class PresetsPage::TagList : public juce::Component, private juce::ListBoxModel
{
public:
    static constexpr int kRow = 24;
    /** The height that shows "All" and this many tags without scrolling. */
    static constexpr int heightFor (int numTags) { return 21 + (1 + numTags) * kRow + 2; }

    explicit TagList (const juce::String& titleText) : title (titleText)
    {
        box.setModel (this);
        box.setRowHeight (kRow);
        box.setColour (juce::ListBox::backgroundColourId, Colours::background);
        box.setColour (juce::ListBox::outlineColourId, Colours::panelEdge);
        box.setOutlineThickness (1);
        addAndMakeVisible (box);
    }

    void setItems (const juce::StringArray& names, const std::vector<int>& numbers, int total)
    {
        items = names;
        counts = numbers;
        all = total;
        if (! items.contains (chosen)) chosen.clear();
        box.updateContent();
        box.repaint();
    }

    const juce::String& getChosen() const noexcept { return chosen; }
    void clear() { chosen.clear(); box.repaint(); }

    void paint (juce::Graphics& g) override
    {
        g.setColour (Colours::gold);
        g.setFont (captionFont (12.5f, true));
        g.drawText (title.toUpperCase(), 2, 0, getWidth() - 4, 18, juce::Justification::centredLeft);
    }

    void resized() override { box.setBounds (getLocalBounds().withTrimmedTop (21)); }

    std::function<void()> onChange;

private:
    int getNumRows() override { return items.size() + 1; }

    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool) override
    {
        if (row < 0 || row > items.size()) return;
        const bool isAll = row == 0;
        const bool on = isAll ? chosen.isEmpty() : items[row - 1] == chosen;
        if (on)
        {
            g.setColour (Colours::navy);
            g.fillRect (0, 0, w, h);
            g.setColour (Colours::gold);
            g.fillRect (0, 0, 3, h);
        }
        g.setColour (on ? Colours::text : Colours::text.withAlpha (0.8f));
        g.setFont (captionFont (16.0f, on));
        g.drawText (isAll ? juce::String ("All") : items[row - 1], 10, 0, w - 60, h, juce::Justification::centredLeft);
        g.setColour (on ? Colours::gold : Colours::dimText);
        g.setFont (Fonts::text (15.0f));
        g.drawText (juce::String (isAll ? all : counts[(size_t) (row - 1)]), w - 52, 0, 44, h, juce::Justification::centredRight);
    }

    void listBoxItemClicked (int row, const juce::MouseEvent&) override
    {
        if (row < 0 || row > items.size()) return;
        const auto wanted = row == 0 ? juce::String() : items[row - 1];
        chosen = wanted == chosen ? juce::String() : wanted;
        box.repaint();
        if (onChange) onChange();
    }

    juce::String title, chosen;
    juce::StringArray items;
    std::vector<int> counts;
    int all = 0;
    juce::ListBox box;
};

//==============================================================================
// The presets that pass the filters. Clicking a row loads the preset; clicking its star marks it.
class PresetsPage::PresetList : public juce::Component, private juce::ListBoxModel
{
public:
    explicit PresetList (PresetManager& m) : presets (m)
    {
        box.setModel (this);
        box.setRowHeight (58);
        box.setColour (juce::ListBox::backgroundColourId, Colours::background);
        box.setColour (juce::ListBox::outlineColourId, Colours::panelEdge);
        box.setOutlineThickness (1);
        box.setWantsKeyboardFocus (true);
        addAndMakeVisible (box);
    }

    struct Filter
    {
        juce::String category, genre, character, pack, search;
        bool favourites = false;
    };

    void setFilter (const Filter& f)
    {
        juce::StringArray words;
        words.addTokens (f.search.toLowerCase(), " ,", "");
        words.removeEmptyStrings();
        shown.clear();
        const auto& all = presets.getPresets();
        for (int i = 0; i < all.size(); ++i)
        {
            const auto& p = all.getReference (i);
            if ((f.category.isNotEmpty() && p.category != f.category) || (f.genre.isNotEmpty() && p.genre != f.genre)
                || (f.character.isNotEmpty() && p.character != f.character) || (f.pack.isNotEmpty() && p.pack != f.pack)
                || (f.favourites && ! presets.isFavourite (p)))
                continue;
            if (! words.isEmpty())
            {
                const auto text = (p.name + " " + p.category + " " + p.genre + " " + p.character + " " + p.pack + " " + p.description).toLowerCase();
                bool every = true;
                for (auto& w : words) every = every && text.contains (w);
                if (! every) continue;
            }
            shown.push_back (i);
        }
        box.updateContent();
        lastSeen = -2;
        refresh();
        if (rowOf (presets.getCurrentIndex()) < 0) box.setVerticalPosition (0.0);   // the loaded preset is not in this list: start at its top
        box.repaint();
    }

    int numShown() const { return (int) shown.size(); }

    void step (int delta)
    {
        if (shown.empty()) return;
        const int n = (int) shown.size();
        int row = rowOf (presets.getCurrentIndex());
        if (delta == 0)    row = juce::Random::getSystemRandom().nextInt (n);
        else if (row < 0)  row = delta > 0 ? 0 : n - 1;
        else               row = (row + delta + n) % n;
        presets.loadPreset (shown[(size_t) row]);
        refresh();
    }

    /** Follows the preset that is loaded, also when it was chosen elsewhere (the header, the host). */
    void refresh()
    {
        const int current = presets.getCurrentIndex();
        if (current == lastSeen) return;
        lastSeen = current;
        const int row = rowOf (current);
        if (row >= 0)
        {
            box.selectRow (row, false, true);
            box.scrollToEnsureRowIsOnscreen (row);
        }
        else box.deselectAllRows();
        box.repaint();
    }

    void repaintRows() { box.repaint(); }
    void resized() override { box.setBounds (getLocalBounds()); }

    std::function<void()> onFavouriteChanged;

private:
    int getNumRows() override { return (int) shown.size(); }

    int rowOf (int index) const
    {
        const auto it = std::find (shown.begin(), shown.end(), index);
        return it != shown.end() ? (int) (it - shown.begin()) : -1;
    }

    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool) override
    {
        const auto& all = presets.getPresets();
        if (row < 0 || row >= (int) shown.size() || shown[(size_t) row] >= all.size()) return;
        const int index = shown[(size_t) row];
        const auto& p = all.getReference (index);
        const bool current = index == presets.getCurrentIndex();
        if (current)
        {
            g.setColour (Colours::navy);
            g.fillRect (0, 0, w, h);
            g.setColour (Colours::gold);
            g.fillRect (0, 0, 3, h);
        }
        else if (row % 2 == 1)
        {
            g.setColour (Colours::panel.withAlpha (0.45f));
            g.fillRect (0, 0, w, h);
        }

        const auto star = starPath (juce::Rectangle<float> (10.0f, (float) h * 0.5f - 9.0f, 18.0f, 18.0f));
        if (presets.isFavourite (p)) { g.setColour (Colours::gold); g.fillPath (star); }
        else                         { g.setColour (Colours::dimText.withAlpha (0.45f)); g.strokePath (star, juce::PathStrokeType (1.0f)); }

        // Two lines to a row: the name with its tags, and under them the description in full width.
        const int left = 42, tagsW = juce::jmin (380, (w - left) / 2), lineOne = 30;
        g.setColour (current ? Colours::text : Colours::text.withAlpha (0.9f));
        g.setFont (captionFont (20.0f, true));
        g.drawText (p.name, left, 4, w - left - tagsW - 16, lineOne, juce::Justification::centredLeft);
        g.setColour (current ? Colours::gold : Colours::dimText);
        g.setFont (captionFont (14.0f));
        g.drawText (tagLine (p), w - tagsW - 10, 4, tagsW, lineOne, juce::Justification::centredRight);
        g.setColour (current ? Colours::text.withAlpha (0.85f) : Colours::text.withAlpha (0.6f));
        g.setFont (Fonts::text (17.5f));
        g.drawText (p.description, left, lineOne + 2, w - left - 10, h - lineOne - 7, juce::Justification::centredLeft);
    }

    void listBoxItemClicked (int row, const juce::MouseEvent& e) override
    {
        if (row < 0 || row >= (int) shown.size()) return;
        if (e.x < 36)
        {
            const auto& p = presets.getPresets().getReference (shown[(size_t) row]);
            presets.setFavourite (p, ! presets.isFavourite (p));
            box.repaint();
            if (onFavouriteChanged) onFavouriteChanged();
            return;
        }
        choose (row);
    }

    void selectedRowsChanged (int row) override
    {
        // A click on a star selects the row too, but must not load the preset.
        if (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown() && box.getMouseXYRelative().x < 36 && box.isMouseOver (true))
        {
            lastSeen = -2;
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<PresetList> (this)] { if (safe != nullptr) safe->refresh(); });
            return;
        }
        choose (row);
    }

    void choose (int row)
    {
        if (row < 0 || row >= (int) shown.size() || shown[(size_t) row] == presets.getCurrentIndex()) return;
        presets.loadPreset (shown[(size_t) row]);
        lastSeen = shown[(size_t) row];
        box.repaint();
    }

    PresetManager& presets;
    juce::ListBox box;
    std::vector<int> shown;
    int lastSeen = -2;
};

//==============================================================================
// The preset that is loaded: its name, what it is filed under and its description.
class PresetsPage::InfoView : public juce::Component
{
public:
    void set (const juce::String& n, const juce::String& t, const juce::String& w, const juce::String& d, bool fav)
    {
        name = n; tagText = t; where = w; description = d; favourite = fav;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (34);
        if (favourite)
        {
            g.setColour (Colours::gold);
            g.fillPath (starPath (top.removeFromRight (24).toFloat().withSizeKeepingCentre (18.0f, 18.0f)));
        }
        g.setColour (Colours::text);
        g.setFont (Fonts::display (22.0f));
        g.drawFittedText (name.toUpperCase(), top, juce::Justification::centredLeft, 1, 0.7f);
        r.removeFromTop (4);
        g.setColour (Colours::gold);
        g.setFont (captionFont (13.5f, true));
        g.drawText (tagText, r.removeFromTop (20), juce::Justification::centredLeft);
        g.setColour (Colours::dimText);
        g.setFont (captionFont (12.5f));
        g.drawText (where, r.removeFromTop (19), juce::Justification::centredLeft);
        r.removeFromTop (8);
        g.setColour (Colours::text.withAlpha (0.9f));
        g.setFont (Fonts::text (17.5f));
        g.drawFittedText (description, r, juce::Justification::topLeft, 6, 0.85f);
    }

private:
    juce::String name, tagText, where, description;
    bool favourite = false;
};

//==============================================================================
PresetsPage::PresetsPage (JousimiesProcessor& p) : processor (p), presets (p.getPresetManager())
{
    setInterceptsMouseClicks (false, true);

    // ---- Filters ---------------------------------------------------------------------------
    filterPanel = &makePanel ("Show");
    favouritesOnly.setClickingTogglesState (true);
    favouritesOnly.setTooltip ("Only the presets you gave a star");
    favouritesOnly.onClick = [this] { refilter(); };
    clearFilters.setTooltip ("Every preset: clears the lists below, the search and Favourites only");
    clearFilters.onClick = [this]
    {
        for (auto& t : tags) t->clear();
        favouritesOnly.setToggleState (false, juce::dontSendNotification);
        search.clear();
        refilter();
    };
    filterPanel->addAndMakeVisible (favouritesOnly);
    filterPanel->addAndMakeVisible (clearFilters);
    const char* titles[] = { "Category", "Genre", "Character", "Pack" };
    for (size_t i = 0; i < tags.size(); ++i)
    {
        tags[i] = std::make_unique<TagList> (titles[i]);
        tags[i]->onChange = [this] { refilter(); };
        filterPanel->addAndMakeVisible (*tags[i]);
    }

    // ---- The list ----------------------------------------------------------------------------
    listPanel = &makePanel ("Presets");
    styleEditor (search, "Search: a name, a word from the description, a category ...");
    search.setSelectAllWhenFocused (true);
    search.onTextChange = [this] { refilter(); };
    search.onEscapeKey = [this] { search.clear(); search.giveAwayKeyboardFocus(); };
    listPanel->addAndMakeVisible (search);
    shownCount.setFont (captionFont (13.0f));
    shownCount.setColour (juce::Label::textColourId, Colours::dimText);
    shownCount.setJustificationType (juce::Justification::centredRight);
    listPanel->addAndMakeVisible (shownCount);
    list = std::make_unique<PresetList> (presets);
    list->onFavouriteChanged = [this] { lastIndex = -2; if (favouritesOnly.getToggleState()) refilter(); };
    listPanel->addAndMakeVisible (*list);
    for (auto* b : { &previousButton, &nextButton, &randomButton })
        listPanel->addAndMakeVisible (*b);
    previousButton.onClick = [this] { step (-1); };
    nextButton.onClick     = [this] { step (+1); };
    randomButton.onClick   = [this] { step (0); };
    randomButton.setTooltip ("Any one of the presets in the list");

    // ---- The loaded preset --------------------------------------------------------------------
    infoPanel = &makePanel ("Loaded");
    info = std::make_unique<InfoView>();
    infoPanel->addAndMakeVisible (*info);
    infoPanel->addAndMakeVisible (favouriteButton);
    infoPanel->addAndMakeVisible (deleteButton);
    favouriteButton.setTooltip ("Gives the loaded preset a star, or takes it away");
    favouriteButton.onClick = [this]
    {
        const int i = presets.getCurrentIndex();
        if (! juce::isPositiveAndBelow (i, presets.getPresets().size())) { say ("Save the sound as a preset first, then it can have a star.", true); return; }
        const auto& pr = presets.getPresets().getReference (i);
        presets.setFavourite (pr, ! presets.isFavourite (pr));
        lastIndex = -2;
        list->repaintRows();
        if (favouritesOnly.getToggleState()) refilter();
    };
    deleteButton.setTooltip ("Moves one of your own presets to the recycle bin. Factory and pack presets cannot be deleted here");
    deleteButton.onClick = [this] { deleteCurrent(); };

    // ---- Saving -------------------------------------------------------------------------------
    savePanel = &makePanel ("Save the sound as");
    const char* labels[] = { "NAME", "CATEGORY", "GENRE", "CHARACTER", "DESCRIPTION" };
    for (size_t i = 0; i < saveLabels.size(); ++i)
    {
        saveLabels[i].setText (labels[i], juce::dontSendNotification);
        saveLabels[i].setFont (captionFont (13.5f));
        saveLabels[i].setColour (juce::Label::textColourId, Colours::dimText);
        savePanel->addAndMakeVisible (saveLabels[i]);
    }
    styleEditor (nameBox, "The name of your preset");
    nameBox.onReturnKey = [this] { save(); };
    styleEditor (descriptionBox, "A line about the sound and how to play it (optional)");
    descriptionBox.setMultiLine (true, true);
    descriptionBox.setReturnKeyStartsNewLine (false);
    savePanel->addAndMakeVisible (nameBox);
    savePanel->addAndMakeVisible (descriptionBox);
    for (auto* b : { &categoryBox, &genreBox, &characterBox })
    {
        b->setColour (juce::ComboBox::backgroundColourId, Colours::background);
        b->setEditableText (true);
        b->setTooltip ("Pick one from the menu, or type a new one of your own");
        savePanel->addAndMakeVisible (*b);
    }
    saveButton.setTooltip ("Saves the sound as it is now into your own presets (Documents / Jousimies / Presets). A preset of yours with the same name is replaced");
    saveButton.setColour (juce::TextButton::buttonColourId, Colours::navy);
    saveButton.onClick = [this] { save(); };
    saveFileButton.setTooltip ("Saves the sound as a .preset file anywhere, to keep or to give to someone");
    saveFileButton.onClick = [this] { saveToFile(); };
    savePanel->addAndMakeVisible (saveButton);
    savePanel->addAndMakeVisible (saveFileButton);

    // ---- Files and packs ------------------------------------------------------------------------
    filePanel = &makePanel ("Files and packs");
    for (auto* b : { &loadFileButton, &importButton, &exportButton, &folderButton })
        filePanel->addAndMakeVisible (*b);
    loadFileButton.setTooltip ("Loads a .preset file from anywhere, without adding it to your presets");
    importButton.setTooltip ("Adds an expansion pack (a .jbank file) to Documents / Jousimies / Packs. Its presets show up here under the pack's name");
    exportButton.setTooltip ("Writes all your own presets into one pack file (.jbank) that others can add");
    folderButton.setTooltip ("Opens Documents / Jousimies, where your presets, packs and favourites are kept");
    loadFileButton.onClick = [this] { loadFromFile(); };
    importButton.onClick   = [this] { importPack(); };
    exportButton.onClick   = [this] { exportPack(); };
    folderButton.onClick   = [this]
    {
        auto folder = PresetManager::getUserFolder();
        PresetManager::getUserPresetFolder().createDirectory();
        PresetManager::getPackFolder().createDirectory();
        folder.revealToUser();
    };
    status.setFont (Fonts::text (16.0f));
    status.setJustificationType (juce::Justification::topLeft);
    status.setMinimumHorizontalScale (1.0f);
    filePanel->addAndMakeVisible (status);

    rebuild();
}

PresetsPage::~PresetsPage() = default;

Panel& PresetsPage::makePanel (const juce::String& title)
{
    panels.push_back (std::make_unique<Panel> (title));
    addAndMakeVisible (*panels.back());
    return *panels.back();
}

void PresetsPage::say (const juce::String& message, bool problem)
{
    status.setColour (juce::Label::textColourId, problem ? Colours::red.brighter (0.5f) : Colours::gold);
    status.setText (message, juce::dontSendNotification);
}

void PresetsPage::rebuild()
{
    const auto& all = presets.getPresets();
    const juce::StringArray names[] = { presets.getCategories(), presets.getGenres(), presets.getCharacters(), presets.getPacks() };
    for (size_t t = 0; t < tags.size(); ++t)
    {
        std::vector<int> counts ((size_t) names[t].size(), 0);
        for (const auto& p : all)
        {
            const auto& v = t == 0 ? p.category : t == 1 ? p.genre : t == 2 ? p.character : p.pack;
            const int at = names[t].indexOf (v);
            if (at >= 0) ++counts[(size_t) at];
        }
        tags[t]->setItems (names[t], counts, all.size());
    }

    juce::ComboBox* boxes[] = { &categoryBox, &genreBox, &characterBox };
    for (int b = 0; b < 3; ++b)
    {
        const auto typed = boxes[b]->getText();
        boxes[b]->clear (juce::dontSendNotification);
        boxes[b]->addItemList (names[b], 1);
        boxes[b]->setText (typed, juce::dontSendNotification);
    }

    refilter();
    lastIndex = -2;
    showCurrent();
}

void PresetsPage::refilter()
{
    PresetList::Filter f;
    f.category   = tags[0]->getChosen();
    f.genre      = tags[1]->getChosen();
    f.character  = tags[2]->getChosen();
    f.pack       = tags[3]->getChosen();
    f.search     = search.getText();
    f.favourites = favouritesOnly.getToggleState();
    list->setFilter (f);

    const int total = presets.getPresets().size();
    shownCount.setText (list->numShown() == total ? juce::String (total) + " presets" : juce::String (list->numShown()) + " of " + juce::String (total),
                        juce::dontSendNotification);
}

void PresetsPage::showCurrent()
{
    const int index = presets.getCurrentIndex();
    const auto name = presets.getCurrentName();
    if (index == lastIndex && name == lastName) return;
    const bool newPreset = index != boxIndex || name != boxName;
    lastIndex = boxIndex = index;
    lastName = boxName = name;

    const auto& all = presets.getPresets();
    if (juce::isPositiveAndBelow (index, all.size()))
    {
        const auto& p = all.getReference (index);
        info->set (p.name, tagLine (p), p.isFactory ? (p.pack == "Factory" ? juce::String ("FACTORY PRESET") : "FROM THE PACK " + p.pack.toUpperCase()) : juce::String ("ONE OF YOUR PRESETS"),
                   p.description, presets.isFavourite (p));
        deleteButton.setEnabled (! p.isFactory);
        favouriteButton.setButtonText (presets.isFavourite (p) ? "REMOVE THE STAR" : "FAVOURITE");
    }
    else
    {
        info->set (name, {}, "NOT ONE OF THE PRESETS IN THE LIST", {}, false);
        deleteButton.setEnabled (false);
        favouriteButton.setButtonText ("FAVOURITE");
    }
    deleteButton.setButtonText ("DELETE");
    deleteArmed = 0;

    if (newPreset && ! nameBox.hasKeyboardFocus (true) && ! descriptionBox.hasKeyboardFocus (true))
    {
        const auto i = presets.getCurrentInfo();
        nameBox.setText (i.name, false);
        categoryBox.setText (i.category, juce::dontSendNotification);
        genreBox.setText (i.genre, juce::dontSendNotification);
        characterBox.setText (i.character, juce::dontSendNotification);
        descriptionBox.setText (i.description, false);
    }
    list->refresh();
}

void PresetsPage::step (int delta)
{
    list->step (delta);
    showCurrent();
}

void PresetsPage::startSaving()
{
    nameBox.grabKeyboardFocus();
    nameBox.selectAll();
}

PresetManager::Info PresetsPage::infoFromBoxes() const
{
    return { nameBox.getText().trim(), categoryBox.getText().trim(), genreBox.getText().trim(), characterBox.getText().trim(),
             descriptionBox.getText().replaceCharacters ("\r\n", "  ").trim() };
}

void PresetsPage::save()
{
    const auto i = infoFromBoxes();
    if (i.name.isEmpty()) { say ("Give the preset a name first.", true); return; }
    if (presets.saveUserPreset (i))
    {
        nameBox.giveAwayKeyboardFocus();
        rebuild();
        say ("Saved \"" + i.name + "\" in your presets.");
    }
    else say ("Could not save \"" + i.name + "\". Is the Documents folder writable?", true);
}

void PresetsPage::saveToFile()
{
    const auto i = infoFromBoxes();
    if (i.name.isEmpty()) { say ("Give the preset a name first.", true); return; }
    chooser = std::make_unique<juce::FileChooser> ("Save the sound as a preset file",
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (juce::File::createLegalFileName (i.name) + ".preset"),
                                                   "*.preset");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, i] (const juce::FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (f == juce::File()) return;
                              if (presets.savePresetFile (f, i)) say ("Saved " + f.withFileExtension ("preset").getFullPathName());
                              else                               say ("Could not write " + f.getFullPathName(), true);
                          });
}

void PresetsPage::loadFromFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Load a preset file", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.preset");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (f == juce::File()) return;
                              if (presets.loadPresetFile (f))
                              {
                                  // What the file says it is filed under goes into the save boxes, ready to keep it.
                                  if (const auto xml = juce::parseXML (f))
                                  {
                                      nameBox.setText (xml->getStringAttribute ("name", f.getFileNameWithoutExtension()), false);
                                      categoryBox.setText (xml->getStringAttribute ("category"), juce::dontSendNotification);
                                      genreBox.setText (xml->getStringAttribute ("genre"), juce::dontSendNotification);
                                      characterBox.setText (xml->getStringAttribute ("character"), juce::dontSendNotification);
                                      descriptionBox.setText (xml->getStringAttribute ("description"), false);
                                  }
                                  lastIndex = boxIndex = presets.getCurrentIndex();
                                  lastName = boxName = presets.getCurrentName();
                                  info->set (lastName, {}, "LOADED FROM A FILE - SAVE KEEPS IT IN YOUR PRESETS", descriptionBox.getText(), false);
                                  deleteButton.setEnabled (false);
                                  list->refresh();
                                  say ("Loaded " + f.getFileName() + ".");
                              }
                              else say (f.getFileName() + " is not a Jousimies preset.", true);
                          });
}

void PresetsPage::deleteCurrent()
{
    const int index = presets.getCurrentIndex();
    const auto& all = presets.getPresets();
    if (! juce::isPositiveAndBelow (index, all.size()) || all.getReference (index).isFactory) return;
    if (deleteArmed <= 0)
    {
        deleteArmed = 40;                      // four seconds
        deleteButton.setButtonText ("CLICK AGAIN TO DELETE");
        return;
    }
    const auto name = all.getReference (index).name;
    if (presets.deleteUserPreset (index)) { rebuild(); say ("Moved \"" + name + "\" to the recycle bin. The sound itself is still loaded."); }
    else                                  { rebuild(); say ("Could not delete \"" + name + "\".", true); }
}

void PresetsPage::importPack()
{
    chooser = std::make_unique<juce::FileChooser> ("Add an expansion pack", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.jbank");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (f == juce::File()) return;
                              const int count = presets.importPack (f);
                              if (count > 0) { rebuild(); say ("Added the pack " + f.getFileNameWithoutExtension() + ": " + juce::String (count) + " presets."); }
                              else           say (f.getFileName() + " is not a Jousimies pack, or it could not be copied.", true);
                          });
}

void PresetsPage::exportPack()
{
    int own = 0;
    for (const auto& p : presets.getPresets()) own += p.isFactory ? 0 : 1;
    if (own == 0) { say ("You have no presets of your own yet. Save some first, then they can go into a pack.", true); return; }

    chooser = std::make_unique<juce::FileChooser> ("Save your presets as a pack",
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("My Jousimies Pack.jbank"), "*.jbank");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, own] (const juce::FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (f == juce::File()) return;
                              if (presets.exportUserPack (f, f.getFileNameWithoutExtension()))
                                  say ("Wrote " + juce::String (own) + " presets to " + f.withFileExtension ("jbank").getFullPathName());
                              else
                                  say ("Could not write " + f.getFullPathName(), true);
                          });
}

void PresetsPage::visibilityChanged()
{
    if (isVisible())
    {
        presets.refresh();          // files may have been added to the folders by hand
        rebuild();
        startTimerHz (10);
    }
    else stopTimer();
}

void PresetsPage::timerCallback()
{
    showCurrent();
    list->refresh();
    if (deleteArmed > 0 && --deleteArmed == 0)
        deleteButton.setButtonText ("DELETE");
}

void PresetsPage::resized()
{
    const int margin = 20, gap = 10, W = getWidth(), top = 92, bottom = 880 - 16;

    // ---- Left: what to show ---------------------------------------------------------------
    const int filterW = 300;
    filterPanel->setBounds (margin, top, filterW, bottom - top);
    {
        auto c = filterPanel->content();
        auto row = c.removeFromTop (28);
        favouritesOnly.setBounds (row.removeFromLeft ((row.getWidth() - 6) * 3 / 5));
        row.removeFromLeft (6);
        clearFilters.setBounds (row);
        c.removeFromTop (8);
        const int heights[] = { TagList::heightFor (10), TagList::heightFor (5), TagList::heightFor (4), 0 };   // the factory's categories, genres, characters; packs take the rest
        for (size_t i = 0; i < tags.size(); ++i)
        {
            tags[i]->setBounds (i + 1 < tags.size() ? c.removeFromTop (heights[i]) : c);
            c.removeFromTop (8);
        }
    }

    // ---- Right: the loaded preset, saving, files ----------------------------------------------
    const int rightW = 520, rightX = W - margin - rightW;
    infoPanel->setBounds (rightX, top, rightW, 230);
    {
        auto c = infoPanel->content();
        auto buttons = c.removeFromBottom (30);
        favouriteButton.setBounds (buttons.removeFromLeft (200));
        deleteButton.setBounds (buttons.removeFromRight (220));
        c.removeFromBottom (8);
        info->setBounds (c.reduced (4, 2));
    }
    savePanel->setBounds (rightX, top + 230 + gap, rightW, 292);
    {
        auto c = savePanel->content().withTrimmedTop (2);
        const int labelW = 124;
        auto line = [&] (juce::Label& l, juce::Component& box, int h)
        {
            auto r = c.removeFromTop (h);
            l.setBounds (r.removeFromLeft (labelW).withHeight (30));
            box.setBounds (r);
            c.removeFromTop (6);
        };
        line (saveLabels[0], nameBox, 30);
        line (saveLabels[1], categoryBox, 30);
        line (saveLabels[2], genreBox, 30);
        line (saveLabels[3], characterBox, 30);
        auto buttons = c.removeFromBottom (30);
        buttons.removeFromLeft (labelW);
        saveButton.setBounds (buttons.removeFromLeft (150));
        buttons.removeFromLeft (6);
        saveFileButton.setBounds (buttons);
        c.removeFromBottom (8);
        line (saveLabels[4], descriptionBox, c.getHeight());
    }
    const int fileY = top + 230 + gap + 292 + gap;
    filePanel->setBounds (rightX, fileY, rightW, bottom - fileY);
    {
        auto c = filePanel->content().withTrimmedTop (2);
        auto row = c.removeFromTop (30);
        const int half = (row.getWidth() - 6) / 2;
        loadFileButton.setBounds (row.removeFromLeft (half));
        row.removeFromLeft (6);
        folderButton.setBounds (row);
        c.removeFromTop (6);
        row = c.removeFromTop (30);
        importButton.setBounds (row.removeFromLeft (half));
        row.removeFromLeft (6);
        exportButton.setBounds (row);
        c.removeFromTop (8);
        status.setBounds (c);
    }

    // ---- Middle: the list -----------------------------------------------------------------------
    const int listX = margin + filterW + gap;
    listPanel->setBounds (listX, top, rightX - gap - listX, bottom - top);
    {
        auto c = listPanel->content();
        auto row = c.removeFromTop (32);
        shownCount.setBounds (row.removeFromRight (150));
        search.setBounds (row);
        c.removeFromTop (8);
        auto buttons = c.removeFromBottom (30);
        const int bw = (buttons.getWidth() - 12) / 3;
        previousButton.setBounds (buttons.removeFromLeft (bw));
        buttons.removeFromLeft (6);
        nextButton.setBounds (buttons.removeFromLeft (bw));
        buttons.removeFromLeft (6);
        randomButton.setBounds (buttons);
        c.removeFromBottom (8);
        list->setBounds (c);
    }
}

} // namespace jousimies
