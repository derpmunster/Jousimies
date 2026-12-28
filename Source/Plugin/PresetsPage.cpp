/*
  ==============================================================================
    Jousimies - PresetsPage.cpp
  ==============================================================================
*/
#include "PresetsPage.h"

namespace jousimies
{

static juce::String inQuotes (const juce::String& name) { return juce::String::charToString (0x201c) + name + juce::String::charToString (0x201d); }

//==============================================================================
/** The categories, genres, characters or packs in use, with the number of presets in each. The first row shows all of
    them. A click on a row shows only that one, and another click all of them again. */
class PresetsPage::TagList : public RowList
{
public:
    TagList() : RowList (28, true) {}

    void setItems (const juce::StringArray& names, const std::vector<int>& numbers, int total)
    {
        items = names;
        items.insert (0, "All");
        counts = numbers;
        counts.insert (counts.begin(), total);
        if (! items.contains (chosen)) chosen = "All";
        std::vector<int> all ((size_t) items.size());
        std::iota (all.begin(), all.end(), 0);
        setShown (std::move (all));
    }

    /** The chosen one, or nothing when all are shown. */
    juce::String getChosen() const     { return current() > 0 ? chosen : juce::String(); }
    void clear()                       { chosen = "All"; refresh(); }

    std::function<void()> onChange;

private:
    int  current() const override      { return items.indexOf (chosen); }
    void choose (int item) override    { chosen = items[item]; if (onChange) onChange(); }
    bool clickedInside (int item, juce::Point<int>) override
    {
        if (item != current() || item == 0) return false;
        choose (0);
        return true;
    }

    void paintItem (juce::Graphics& g, int item, float width, float height, bool isCurrent, bool) override
    {
        const float y = height * 0.5f + 6.0f;
        print (g, items[item], 8.0f, y, letters (Size::body, isCurrent ? Weight::semibold : Weight::regular), Colours::print, Align::left,
               width - 24.0f - widthOf (counted (counts[(size_t) item]), letters (Size::small)));
        print (g, counted (counts[(size_t) item]), width - 8.0f, y, letters (Size::small), isCurrent ? Colours::print : Colours::soft, Align::right);
    }

    juce::String chosen { "All" };
    juce::StringArray items;
    std::vector<int> counts;
};

//==============================================================================
/** The presets that pass: name, category, genre and character, and under them the description. */
class PresetsPage::PresetList : public RowList
{
public:
    explicit PresetList (PresetManager& m) : RowList (54), presets (m) { box.setTitle ("Presets"); }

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
        std::vector<int> found;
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
            found.push_back (i);
        }
        setShown (std::move (found));
    }

    std::function<void (int)> onStar;                          // a click on the star of a preset

private:
    static constexpr int left = 44;                            // where the words start; the star stands before them

    int  current() const override                                 { return presets.getCurrentIndex(); }
    void choose (int item) override                               { presets.loadPreset (item); }
    bool clickedInside (int item, juce::Point<int> at) override   { if (at.x < left) onStar (item); return at.x < left; }

    void paintItem (juce::Graphics& g, int item, float width, float height, bool isCurrent, bool isPointedAt) override
    {
        const auto& all = presets.getPresets();
        if (item >= all.size()) return;
        const auto& p = all.getReference (item);
        if (const bool isFavourite = presets.isFavourite (p); isFavourite || isPointedAt)
        {
            juce::Path star;
            star.addStar ({ 22.0f, height * 0.5f }, 5, 4.0f, 9.5f);
            g.setColour (isFavourite ? Colours::gold : Colours::soft);
            if (isFavourite) g.fillPath (star); else g.strokePath (star, juce::PathStrokeType (1.4f));
        }
        const auto small = letters (Size::small);
        const auto second = isCurrent ? Colours::print : Colours::soft;
        const float character = width - 92.0f, genre = character - 80.0f, category = genre - 118.0f, room = (float) left;
        print (g, p.name, room, 22.0f, letters (Size::body, Weight::semibold), Colours::print, Align::left, category - room - 12.0f);
        print (g, p.category, category, 22.0f, small, second, Align::left, 112.0f);
        print (g, p.genre, genre, 22.0f, small, second, Align::left, 74.0f);
        print (g, p.character, character, 22.0f, small, second, Align::left, 88.0f);
        print (g, p.description, room, 43.0f, letters (Size::body), second, Align::left, width - room - 12.0f);
    }

    PresetManager& presets;
};

//==============================================================================
/** A few words of text, over as many lines as they need. A red lamp stands before what has gone wrong. */
class PresetsPage::Paragraph : public juce::Component
{
public:
    Paragraph() { setInterceptsMouseClicks (false, false); }

    void setText (const juce::String& t, bool isProblem = false)
    {
        if (t == text && isProblem == problem) return;
        text = t;
        problem = isProblem;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        if (problem) { g.setColour (Colours::red); g.fillEllipse (0.0f, 4.0f, 14.0f, 14.0f); }
        juce::AttributedString s;
        s.append (text, letters (Size::body), Colours::print);
        juce::TextLayout layout;
        auto area = getLocalBounds().toFloat().withTrimmedLeft (problem ? 22.0f : 0.0f);
        layout.createLayout (s, area.getWidth(), area.getHeight());
        layout.draw (g, area);
    }

private:
    juce::String text;
    bool problem = false;
};

//==============================================================================
PresetsPage::PresetsPage (JousimiesProcessor& p) : presets (p.getPresetManager())
{
    const auto button = [this] (int x, int y, int width, const juce::String& word, const juce::String& tip, std::function<void()> onClick,
                                WordButton::Kind kind = WordButton::Kind::field) -> WordButton*
    {
        auto& b = add<WordButton> ({ x, y, width, 28 }, word, kind);
        b.setTooltip (tip);
        b.onClick = std::move (onClick);
        return &b;
    };
    const auto softLabel = [this] (juce::Rectangle<int> place) -> juce::Label*      // a small word that changes, at the right edge
    {
        auto& l = add<juce::Label> (place);
        l.setFont (letters (Size::small));
        l.setColour (juce::Label::textColourId, Colours::soft);
        l.setBorderSize ({});
        l.setJustificationType (juce::Justification::centredRight);
        return &l;
    };

    // ---- What to show -------------------------------------------------------------------------
    const bool hung = scenic();                                 // (there the lower part of the wall has instruments on it: a longer list is scrolled)
    const std::tuple<const char*, juce::Rectangle<int>> parts[] = { { "Category", { 40, 124, 184, hung ? 392 : 684 } }, { "Genre", { 256, 124, 184, 168 } },
                                                                    { "Character", { 256, 352, 184, 140 } }, { "Pack", { 256, 552, 184, hung ? 84 : 256 } } };
    for (size_t i = 0; i < tags.size(); ++i)
    {
        const auto& [name, place] = parts[i];
        section (place.getX(), place.getY() - 36, place.getWidth(), name);
        tags[i] = &add<TagList> (place);
        tags[i]->onChange = [this] { refilter(); };
    }
    favouritesOnly = &add<Lamp> ({ 40, 824, 10, 28 }, "Favorites only");
    favouritesOnly->setSize (favouritesOnly->bestWidth(), 28);
    favouritesOnly->setTooltip ("Only the presets you gave a star");
    favouritesOnly->onClick = [this] { refilter(); };
    button (256, 824, 96, "Show all", "Every preset: clears the lists, the search and Favorites only", [this] { showAll(); });

    // ---- The list -------------------------------------------------------------------------------
    section (480, 88, 840, "Presets");
    shownCount = softLabel ({ 1120, 94, 200, 28 });
    search = &add<TextField> ({ 480, 128, 840, 28 }, "Search a name, a word from the description, a category", true);
    search->onTextChange = [this] { refilter(); };
    list = &add<PresetList> ({ 480, 164, 840, 648 }, presets);
    list->onShowAll = [this] { showAll(); };
    list->onStar = [this] (int item)
    {
        const auto& preset = presets.getPresets().getReference (item);
        presets.setFavourite (preset, ! presets.isFavourite (preset));
        lastIndex = -2;
        if (favouritesOnly->getToggleState()) refilter();
    };
    button (480, 824, 96, "Previous", "The preset before this one in the list. The arrow keys work in the list too", [this] { step (-1); });
    button (584, 824, 96, "Next",     "The next preset in the list",                                                [this] { step (1); });
    button (688, 824, 96, "Random",   "Any one of the presets in the list",                                         [this] { step (0); });

    // ---- The preset that is loaded ----------------------------------------------------------------
    section (1360, 88, 440, "This preset");
    description = &add<Paragraph> ({ 1360, 128, 440, 66 });
    favourite = &add<Lamp> ({ 1360, 204, 10, 28 }, "Favorite");
    favourite->setSize (favourite->bestWidth(), 28);
    favourite->setTooltip ("Gives this preset a star, or takes it away");
    favourite->onClick = [this] { toggleFavourite(); };
    origin = softLabel ({ 1480, 204, 320, 28 });
    deleteButton = button (1640, 204, 170, "Delete", "Moves this preset of yours to the recycle bin", [this] { deleteCurrent(); }, WordButton::Kind::careful);
    deleteButton->setAlign (Align::right);

    // ---- Saving -------------------------------------------------------------------------------------
    section (1360, 256, 440, "Save the sound");
    const char* const labels[] = { "Name", "Category", "Genre", "Character", "Description" };
    for (int i = 0; i < 5; ++i) word (1360, 315 + 36 * i, labels[i]);
    nameBox = &add<TextField> ({ 1456, 296, 344, 28 }, "The name of your preset");
    nameBox->onReturnKey = [this] { save(); };
    for (int i = 0; i < 3; ++i)
    {
        auto& c = add<Choice> ({ 1456, 332 + 36 * i, 344, 28 }, "", juce::StringArray());
        c.setTooltip ("Pick one from the list, or type a new one of your own");
        tagBoxes[(size_t) i] = &c.getBox();
        tagBoxes[(size_t) i]->setTitle (labels[i + 1]);
        tagBoxes[(size_t) i]->setEditableText (true);
    }
    descriptionBox = &add<TextField> ({ 1456, 440, 344, 72 }, "How it sounds and how to play it");
    descriptionBox->setMultiLine (true, true);
    descriptionBox->setReturnKeyStartsNewLine (false);
    button (1456, 524, 96, "Save", "Keeps the sound as it is now among your own presets (Documents / Jousimies / Presets). One of yours with the same name is replaced", [this] { save(); });
    button (1560, 524, 112, "Save to a file", "Writes the sound to a .preset file anywhere, to keep or to give to someone", [this] { saveToFile(); });
    messages[(size_t) About::saving] = &add<Paragraph> ({ 1360, 562, 440, 44 });

    // ---- Files and packs ------------------------------------------------------------------------------
    section (1360, 616, 440, "Files and packs");
    button (1360, 656, 212, "Load a file",     "Loads a .preset file from anywhere, without adding it to your presets", [this] { loadFromFile(); });
    button (1588, 656, 212, "Open the folder", "Opens Documents / Jousimies, where your presets, packs and favorites are kept", []
    {
        PresetManager::getUserPresetFolder().createDirectory();
        PresetManager::getPackFolder().createDirectory();
        PresetManager::getUserFolder().revealToUser();
    });
    button (1360, 692, 212, "Add a pack",           "Adds an expansion pack (a .jbank file). Its presets stand in the list under the pack's name", [this] { importPack(); });
    button (1588, 692, 212, "My presets as a pack", "Writes all your own presets into one pack file (.jbank) that others can add", [this] { exportPack(); });
    messages[(size_t) About::files] = &add<Paragraph> ({ 1360, 730, 440, 88 });

    rebuild();
}

PresetsPage::~PresetsPage() = default;

void PresetsPage::say (About about, const juce::String& message, bool isProblem)
{
    for (auto* m : messages) m->setText ({});
    messages[(size_t) about]->setText (message, isProblem);
    messageTime = 120;                                         // twelve seconds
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
    for (size_t b = 0; b < tagBoxes.size(); ++b)
    {
        const auto typed = tagBoxes[b]->getText();
        tagBoxes[b]->clear (juce::dontSendNotification);
        tagBoxes[b]->addItemList (names[b], 1);
        tagBoxes[b]->setText (typed, juce::dontSendNotification);
    }
    refilter();
    lastIndex = -2;
    showCurrent();
}

void PresetsPage::refilter()
{
    list->setFilter ({ tags[0]->getChosen(), tags[1]->getChosen(), tags[2]->getChosen(), tags[3]->getChosen(), search->getText(), favouritesOnly->getToggleState() });
    const int total = presets.getPresets().size();
    shownCount->setText (list->numShown() == total ? counted (total) : counted (list->numShown()) + " of " + counted (total), juce::dontSendNotification);
}

void PresetsPage::showAll()
{
    for (auto* t : tags) t->clear();
    favouritesOnly->setToggleState (false, juce::dontSendNotification);
    search->clear();
    refilter();
}

void PresetsPage::showCurrent()
{
    const int index = presets.getCurrentIndex();
    const auto name = presets.getCurrentName();
    if (index == lastIndex && name == lastName) return;
    const bool isNew = index != boxIndex || name != boxName;
    lastIndex = boxIndex = index;
    lastName = boxName = name;

    const auto& all = presets.getPresets();
    const bool inList = juce::isPositiveAndBelow (index, all.size());
    const auto* p = inList ? &all.getReference (index) : nullptr;
    description->setText (p != nullptr ? p->description : juce::String());
    const bool isOwn = p != nullptr && ! p->isFactory;         // only those can be deleted; the others say where they come from
    origin->setText (p == nullptr ? juce::String ("Not in the list") : p->pack == "Factory" ? juce::String ("Factory preset") : "From the pack " + p->pack, juce::dontSendNotification);
    origin->setVisible (! isOwn);
    favourite->setToggleState (p != nullptr && presets.isFavourite (*p), juce::dontSendNotification);
    favourite->setEnabled (p != nullptr);
    favourite->setAlpha (p != nullptr ? 1.0f : dimming());
    deleteButton->setVisible (isOwn);
    deleteButton->setButtonText ("Delete");
    deleteButton->setToggleState (false, juce::dontSendNotification);
    deleteArmed = 0;

    if (isNew && ! nameBox->hasKeyboardFocus (true) && ! descriptionBox->hasKeyboardFocus (true))
    {
        const auto i = presets.getCurrentInfo();
        nameBox->setText (i.name, false);
        const juce::String words[] = { i.category, i.genre, i.character };
        for (size_t b = 0; b < tagBoxes.size(); ++b) tagBoxes[b]->setText (words[b], juce::dontSendNotification);
        descriptionBox->setText (i.description, false);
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
    nameBox->grabKeyboardFocus();
    nameBox->selectAll();
}

PresetManager::Info PresetsPage::infoFromBoxes() const
{
    return { nameBox->getText().trim(), tagBoxes[0]->getText().trim(), tagBoxes[1]->getText().trim(), tagBoxes[2]->getText().trim(),
             descriptionBox->getText().replaceCharacters ("\r\n", "  ").trim() };
}

void PresetsPage::toggleFavourite()
{
    const int index = presets.getCurrentIndex();
    if (! juce::isPositiveAndBelow (index, presets.getPresets().size())) return;
    const auto& p = presets.getPresets().getReference (index);
    presets.setFavourite (p, favourite->getToggleState());
    list->repaintRows();
    if (favouritesOnly->getToggleState()) refilter();
}

void PresetsPage::save()
{
    const auto i = infoFromBoxes();
    if (i.name.isEmpty()) { say (About::saving, "Give the preset a name first.", true); return; }
    if (presets.saveUserPreset (i))
    {
        nameBox->giveAwayKeyboardFocus();
        rebuild();
        say (About::saving, "Saved " + inQuotes (i.name) + " among your presets.");
    }
    else say (About::saving, "Could not save " + inQuotes (i.name) + ". Is the Documents folder writable?", true);
}

void PresetsPage::saveToFile()
{
    const auto i = infoFromBoxes();
    if (i.name.isEmpty()) { say (About::saving, "Give the preset a name first.", true); return; }
    chooser = std::make_unique<juce::FileChooser> ("Save the sound to a preset file",
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (juce::File::createLegalFileName (i.name) + ".preset"),
                                                   "*.preset");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, i] (const juce::FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (f == juce::File()) return;
                              if (presets.savePresetFile (f, i)) say (About::saving, "Saved " + f.withFileExtension ("preset").getFullPathName());
                              else                               say (About::saving, "Could not write " + f.getFullPathName(), true);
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
                              if (! presets.loadPresetFile (f)) { say (About::files, f.getFileName() + " is not a Jousimies preset.", true); return; }
                              showCurrent();
                              if (const auto xml = juce::parseXML (f))    // what the file says it is filed under goes into the boxes, ready to keep it
                              {
                                  nameBox->setText (xml->getStringAttribute ("name", f.getFileNameWithoutExtension()), false);
                                  const char* const attributes[] = { "category", "genre", "character" };
                                  for (size_t b = 0; b < tagBoxes.size(); ++b) tagBoxes[b]->setText (xml->getStringAttribute (attributes[b]), juce::dontSendNotification);
                                  descriptionBox->setText (xml->getStringAttribute ("description"), false);
                              }
                              description->setText (descriptionBox->getText());
                              origin->setText ("From a file. Save keeps it among your presets", juce::dontSendNotification);
                              say (About::files, "Loaded " + f.getFileName() + ".");
                          });
}

/** The first click asks, the second one within four seconds deletes. */
void PresetsPage::deleteCurrent()
{
    const int index = presets.getCurrentIndex();
    const auto& all = presets.getPresets();
    if (! juce::isPositiveAndBelow (index, all.size()) || all.getReference (index).isFactory) return;
    if (deleteArmed <= 0)
    {
        deleteArmed = 40;
        deleteButton->setButtonText ("Click again to delete");
        deleteButton->setToggleState (true, juce::dontSendNotification);
        return;
    }
    const auto name = all.getReference (index).name;
    const bool gone = presets.deleteUserPreset (index);
    rebuild();
    if (gone) say (About::saving, "Moved " + inQuotes (name) + " to the recycle bin. The sound itself is still loaded.");
    else      say (About::saving, "Could not delete " + inQuotes (name) + ".", true);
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
                              if (count > 0) { rebuild(); say (About::files, "Added the pack " + f.getFileNameWithoutExtension() + ": " + juce::String (count) + " presets."); }
                              else           say (About::files, f.getFileName() + " is not a Jousimies pack, or it could not be copied.", true);
                          });
}

void PresetsPage::exportPack()
{
    int own = 0;
    for (const auto& p : presets.getPresets()) own += p.isFactory ? 0 : 1;
    if (own == 0) { say (About::files, "You have no presets of your own yet. Save some first, then they can go into a pack.", true); return; }

    chooser = std::make_unique<juce::FileChooser> ("Save your presets as a pack",
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("My Jousimies Pack.jbank"), "*.jbank");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, own] (const juce::FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (f == juce::File()) return;
                              if (presets.exportUserPack (f, f.getFileNameWithoutExtension()))
                                  say (About::files, "Wrote " + juce::String (own) + " presets to " + f.withFileExtension ("jbank").getFullPathName());
                              else
                                  say (About::files, "Could not write " + f.getFullPathName(), true);
                          });
}

void PresetsPage::visibilityChanged()
{
    if (isVisible())
    {
        presets.refresh();                                     // files may have been added to the folders by hand
        rebuild();
        startTimerHz (10);
    }
    else stopTimer();
}

void PresetsPage::timerCallback()
{
    showCurrent();
    list->refresh();
    if (messageTime > 0 && --messageTime == 0)
        for (auto* m : messages) m->setText ({});
    if (deleteArmed > 0 && --deleteArmed == 0)
    {
        deleteButton->setButtonText ("Delete");
        deleteButton->setToggleState (false, juce::dontSendNotification);
    }
}

} // namespace jousimies
