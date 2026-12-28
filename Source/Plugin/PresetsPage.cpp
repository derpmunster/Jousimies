/*
  ==============================================================================
    Jousimies - PresetsPage.cpp
  ==============================================================================
*/
#include "PresetsPage.h"

namespace jousimies
{

static juce::String inQuotes (const juce::String& name) { return juce::String::charToString (0x201c) + name + juce::String::charToString (0x201d); }

using Plays = PresetManager::Plays;
static constexpr const char* kPlaysNames[] = { "", "Gate", "Filter pattern", "Bowshots" };

/** The mark of a preset that plays by itself while a key is held: the bars of a gate, the steps of a filter that moves in
    time, or two joined notes for a phrase (as TapparSAW marks its sequences, arpeggios and phrases). 18 units wide. */
static void playsIcon (juce::Graphics& g, float x, float middle, Plays plays, juce::Colour colour)
{
    g.setColour (colour);
    if (plays == Plays::phrase)
    {
        juce::Path p;
        p.addEllipse (x, middle + 2.5f, 6.4f, 5.0f);
        p.addEllipse (x + 11.0f, middle + 1.2f, 6.4f, 5.0f);
        p.addRectangle (x + 4.6f, middle - 6.5f, 1.8f, 11.5f);
        p.addRectangle (x + 15.6f, middle - 7.8f, 1.8f, 11.5f);
        p.addQuadrilateral (x + 4.6f, middle - 6.5f, x + 17.4f, middle - 7.8f, x + 17.4f, middle - 4.0f, x + 4.6f, middle - 2.7f);
        g.fillPath (p);
        return;
    }
    static constexpr float heights[] = { 15.0f, 7.5f, 11.5f, 5.0f };
    for (int i = 0; i < 4; ++i)
    {
        const float at = x + 4.7f * (float) i;
        if (plays == Plays::gate) g.fillRect (at, middle + 7.5f - heights[i], 3.4f, heights[i]);
        else                      g.fillRect (at, middle + 3.0f - 3.7f * (float) i, 3.4f, 4.6f);
    }
}

//==============================================================================
/** Names to narrow the presets down by, with how many each would leave. A click on one shows only that, another click lets
    go of it, and Ctrl adds one. The first row, where there is one, stands for all of them. */
class PresetsPage::TagList : public RowList
{
public:
    explicit TagList (const juce::String& wordForAll) : RowList (28, true), all (wordForAll) {}

    void setItems (const juce::StringArray& names)
    {
        items = names;
        for (int i = chosen.size(); --i >= 0;) if (! items.contains (chosen[i])) chosen.remove (i);
        if (all.isNotEmpty()) items.insert (0, all);
        counts.assign ((size_t) items.size(), 0);
        std::vector<int> rows ((size_t) items.size());
        std::iota (rows.begin(), rows.end(), 0);
        setShown (std::move (rows));
    }
    /** How many presets each name would leave, by the names without the first row, and how many all of them. */
    void setCounts (const std::vector<int>& numbers, int total)
    {
        counts = numbers;
        if (all.isNotEmpty()) counts.insert (counts.begin(), total);
        repaintRows();
    }

    const juce::StringArray& getChosen() const  { return chosen; }
    bool lets (const juce::String& name) const  { return chosen.isEmpty() || chosen.contains (name); }
    void clear()                                { chosen.clear(); repaintRows(); }
    void setOnly (const juce::String& name)     { chosen = juce::StringArray (name); repaintRows(); }

    std::function<void()> onChange;

private:
    bool isAll (int item) const                 { return item == 0 && all.isNotEmpty(); }
    int  current() const override               { return chosen.size() == 1 ? items.indexOf (chosen[0]) : chosen.isEmpty() && all.isNotEmpty() ? 0 : -1; }
    bool isLit (int item) const override        { return ! isAll (item) && chosen.contains (items[item]); }
    juce::String nameOf (int item) const override { return items[item] + ", " + counted (counts[(size_t) item]) + (isLit (item) ? ", chosen" : ""); }
    void choose (int item) override
    {
        if (isAll (item)) chosen.clear(); else chosen = juce::StringArray (items[item]);
        if (onChange) onChange();
    }
    bool clickedInside (int item, juce::Point<int>) override
    {
        const bool add = juce::ModifierKeys::currentModifiers.isCommandDown() || juce::ModifierKeys::currentModifiers.isCtrlDown();
        if (isAll (item) || (! add && ! isLit (item))) return false;
        if (isLit (item)) chosen.removeString (items[item]); else chosen.add (items[item]);
        if (onChange) onChange();
        return true;
    }

    void paintItem (juce::Graphics& g, int item, float width, float height, bool lit, bool) override
    {
        const float y = height * 0.5f + 6.0f;
        const int count = counts[(size_t) item];
        const bool strong = lit || (isAll (item) && chosen.isEmpty());
        print (g, items[item], 8.0f, y, letters (Size::body, strong ? Weight::semibold : Weight::regular), count > 0 || strong ? Colours::print : Colours::soft, Align::left,
               width - 24.0f - widthOf (counted (count), letters (Size::small)));
        print (g, counted (count), width - 8.0f, y, letters (Size::small), strong ? Colours::print : Colours::soft, Align::right);
    }

    const juce::String all;
    juce::StringArray items, chosen;
    std::vector<int> counts;
};

//==============================================================================
/** The presets that pass, two in a row from A to Z: star, name, what it is, and the mark of one that plays by itself. */
class PresetsPage::PresetList : public RowList
{
public:
    explicit PresetList (PresetManager& m) : RowList (rowHeight, false, 2), presets (m) { box.setTitle ("Presets"); }
    static constexpr int rowHeight = 24;

    void show (std::vector<int> items, bool withCategory)   { category = withCategory; setShown (std::move (items)); }

    static int letterOf (const juce::String& name)          // 0 a figure or a sign, 1 to 26 a letter
    {
        const auto c = juce::CharacterFunctions::toUpperCase (name[0]);
        return c >= 'A' && c <= 'Z' ? (int) (c - 'A') + 1 : c > 127 ? 26 : 0;
    }
    int letterAt (int place) const                          { return letterOf (presets.getPresets().getReference (shown[(size_t) place]).name); }
    void goToLetter (int letter)
    {
        int at = 0;
        while (at < numShown() - 1 && letterAt (at) < letter) ++at;
        box.getViewport()->setViewPosition (0, at / 2 * rowHeight);
    }
    /** The first and the last letter in view. */
    std::pair<int, int> lettersInView() const
    {
        if (shown.empty()) return { -1, -1 };
        const int top = juce::jlimit (0, numShown() - 1, (box.getViewport()->getViewPositionY() + rowHeight / 2) / rowHeight * 2);
        return { letterAt (top), letterAt (juce::jmin (numShown() - 1, top + 2 * (box.getHeight() / rowHeight) - 1)) };
    }

    std::function<void (int)> onStar;                          // a click on the star of a preset
    std::function<void()> onChosen;

private:
    static constexpr int left = 34;                            // where the words start; the star stands before them

    int  current() const override                                 { return presets.getCurrentIndex(); }
    void choose (int item) override                               { if (! presets.loadPreset (item)) return; presets.remember (item); if (onChosen) onChosen(); }
    bool clickedInside (int item, juce::Point<int> at) override
    {
        if (at.x < left) { onStar (item); return true; }
        if (item == current() && onChosen) onChosen();         // (another click on the same one plays it again)
        return false;
    }
    juce::String nameOf (int item) const override
    {
        const auto& p = presets.getPresets().getReference (item);
        return p.name + ", " + p.category + (p.plays != Plays::asPlayed ? juce::String (", ") + kPlaysNames[(int) p.plays] : juce::String());
    }

    void paintItem (juce::Graphics& g, int item, float width, float height, bool isCurrent, bool isPointedAt) override
    {
        const auto& all = presets.getPresets();
        if (item >= all.size()) return;
        const auto& p = all.getReference (item);
        const bool isFavourite = presets.isFavourite (p);
        juce::Path star;
        star.addStar ({ 19.0f, height * 0.5f }, 5, 3.4f, 8.0f);
        g.setColour (isFavourite ? Colours::gold : isCurrent || isPointedAt ? Colours::print : Colours::soft.withMultipliedAlpha (0.75f));
        if (isFavourite) g.fillPath (star); else g.strokePath (star, juce::PathStrokeType (1.2f));

        const auto font = letters (Size::body, isCurrent ? Weight::semibold : Weight::regular), small = letters (Size::small);
        const bool marked = p.plays != Plays::asPlayed;
        const float y = height * 0.5f + 6.0f, end = width - (marked ? 34.0f : 10.0f), name = juce::jmin (end - (float) left, widthOf (p.name, font));
        print (g, p.name, (float) left, y, font, Colours::print, Align::left, end - (float) left);
        if (marked) playsIcon (g, width - 27.0f, height * 0.5f, p.plays, Colours::print);

        // What else it is, as far as the name leaves room for it
        const auto dot = juce::String::charToString (0xb7);
        const juce::String words[] = { category ? p.category + " " + dot + " " + p.character : p.character, category ? p.category : juce::String() };
        for (const auto& w : words)
            if (w.isNotEmpty() && (float) left + name + 14.0f + widthOf (w, small) <= end)
            {
                print (g, w, end, y, small, isCurrent ? Colours::print : Colours::soft, Align::right, widthOf (w, small) + 2.0f);
                break;
            }
    }

    PresetManager& presets;
    bool category = true;
};

/** The letters beside a list from A to Z: a click, or a drag along them, goes to the first preset with that one. */
class PresetsPage::LetterBar : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit LetterBar (PresetList& l) : list (l) { setTooltip ("Goes to the presets with that letter: click one, or drag along them"); }
    void tick()                                        { if (const auto now = list.lettersInView(); now != inView) { inView = now; repaint(); } }
    void mouseDown (const juce::MouseEvent& e) override { list.goToLetter (juce::jlimit (0, 26, e.y * 27 / juce::jmax (1, getHeight()))); tick(); }
    void mouseDrag (const juce::MouseEvent& e) override { mouseDown (e); }
    void paint (juce::Graphics& g) override
    {
        const float step = (float) getHeight() / 27.0f;
        for (int i = 0; i < 27; ++i)
        {
            const bool here = i >= inView.first && i <= inView.second;
            print (g, i == 0 ? juce::String ("#") : juce::String::charToString ((juce::juce_wchar) ('A' + i - 1)), (float) getWidth() * 0.5f, step * ((float) i + 0.5f) + 5.0f,
                   letters (Size::small, here ? Weight::semibold : Weight::regular), here ? Colours::print : Colours::soft, Align::centre, (float) getWidth());
        }
    }

private:
    PresetList& list;
    std::pair<int, int> inView { -1, -1 };
};

/** One line under the list: what the preset is that the mouse is on, and otherwise what the marks mean. */
class PresetsPage::Hint : public juce::Component
{
public:
    Hint() { setInterceptsMouseClicks (false, false); }
    void show (const juce::String& t)   { if (t != text) { text = t; repaint(); } }
    void setMarks (unsigned inUse)      { marks = inUse; repaint(); }       // bit by bit, those that any preset has
    void paint (juce::Graphics& g) override
    {
        const auto small = letters (Size::small);
        if (text.isNotEmpty()) { print (g, text, 0.0f, 16.0f, small, Colours::print, Align::left, (float) getWidth()); return; }
        float x = 0.0f;
        static const char* const meaning[] = { "", "Cut by the gate", "Its filter moves in time", "Plays a phrase (Bowshots)" };
        for (int i = 1; i < (int) Plays::count; ++i)
        {
            if ((marks >> i & 1u) == 0) continue;
            playsIcon (g, x, 11.0f, (Plays) i, Colours::soft);
            print (g, meaning[i], x + 26.0f, 16.0f, small, Colours::soft);
            x += 26.0f + widthOf (meaning[i], small) + 28.0f;
        }
    }

private:
    juce::String text;
    unsigned marks = 0;
};

/** The arrow keys go through the list while the cursor is in the search. */
struct PresetsPage::SearchKeys : juce::KeyListener
{
    explicit SearchKeys (PresetsPage& p) : page (p) {}
    bool keyPressed (const juce::KeyPress& key, juce::Component*) override
    {
        if (key == juce::KeyPress::upKey)     { page.step (-1); return true; }
        if (key == juce::KeyPress::downKey)   { page.step (+1); return true; }
        if (key == juce::KeyPress::returnKey) { page.search->giveAwayKeyboardFocus(); return true; }
        return false;
    }
    PresetsPage& page;
};

static juce::File playOnClickFile() { return PresetManager::getUserFolder().getChildFile ("Play on click.txt"); }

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
PresetsPage::PresetsPage (JousimiesProcessor& p) : processor (p), presets (p.getPresetManager())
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
    // (In the Scene the lower part of the wall has instruments on it: a longer list is scrolled.)
    const bool hung = scenic();
    const std::tuple<const char*, const char*, juce::Rectangle<int>> parts[] = { { "Find", "All sounds", { 40, 124, 184, hung ? 392 : 684 } }, { "Style", "All styles", { 256, 124, 184, 224 } },
                                                                                 { "Yours", "", { 256, 404, 184, hung ? 232 : 404 } } };
    for (size_t i = 0; i < tags.size(); ++i)
    {
        const auto& [name, all, place] = parts[i];
        section (place.getX(), place.getY() - 36, place.getWidth(), name);
        tags[i] = &add<TagList> (place, all);
        tags[i]->onChange = [this] { nearTo = -1; refilter(); };
    }
    button (40, 824, 96, "Show all", "Every preset from A to Z: lets go of everything that is chosen, and clears the search", [this] { showAll(); });

    // ---- The list -------------------------------------------------------------------------------
    section (480, 88, 840, "Presets");
    shownCount = softLabel ({ 560, 94, 360, 28 });
    shownCount->setJustificationType (juce::Justification::centredLeft);
    const auto menu = [this] (int x, int width, const juce::StringArray& words, const juce::String& tip) -> juce::ComboBox*
    {
        auto& c = add<Choice> ({ x, 93, width, 28 }, "", words);
        c.setTooltip (tip);
        c.getBox().setSelectedItemIndex (0, juce::dontSendNotification);
        c.setFirstSoft ([this] { nearTo = -1; refilter(); });
        return &c.getBox();
    };
    character = menu (940, 180, { "Any character" }, "Classic, morphing, unique or experimental, and characters of your own");
    ways = menu (1132, 188, { "All ways to play", "Played only", "Gates only", "Filter patterns only", "Bowshots only" },
                 "Played: the notes sound as you hold them. The others play by themselves while you hold a key: a gate that cuts the sound, a filter that moves in time, or a phrase of Bowshots");
    search = &add<TextField> ({ 480, 129, 680, 28 }, "Search a name, a word from the description, a category", true);
    search->onTextChange = [this] { nearTo = -1; refilter(); };
    searchKeys = std::make_unique<SearchKeys> (*this);
    search->addKeyListener (searchKeys.get());
    playOnClick = &add<Lamp> ({ 1190, 129, 10, 28 }, "Play on click");
    playOnClick->setSize (playOnClick->bestWidth(), 28);
    playOnClick->setTooltip ("A preset you click plays a note at once, or its own pattern or phrase. It stays quiet while the song plays or you hold a key");
    playOnClick->setToggleState (playOnClickFile().loadFileAsString().trim() != "Off", juce::dontSendNotification);
    playOnClick->onClick = [this]
    {
        if (PresetManager::getUserFolder().createDirectory()) playOnClickFile().replaceWithText (playOnClick->getToggleState() ? "On" : "Off");
        if (! playOnClick->getToggleState()) hearNothing();
    };
    list = &add<PresetList> ({ 480, 164, 812, 26 * PresetList::rowHeight }, presets);
    list->onShowAll = [this] { showAll(); };
    list->onStar = [this] (int item)
    {
        const auto& preset = presets.getPresets().getReference (item);
        presets.setFavourite (preset, ! presets.isFavourite (preset));
        lastIndex = -2;
        refilter();
    };
    list->onChosen = [this]
    {
        if (hearing) hear (true); else if (playOnClick->getToggleState() && isShowing()) hear (false); else processor.tryKeys ({});
    };
    letterBar = &add<LetterBar> ({ 1296, 164, 24, 26 * PresetList::rowHeight }, *list);
    hint = &add<Hint> ({ 480, 793, 840, 24 });
    button (480, 824, 96, "Previous", "The preset before this one in the list. The arrow keys work in the list and in the search too", [this] { step (-1); });
    button (584, 824, 96, "Next",     "The next preset in the list",                                                [this] { step (1); });
    button (688, 824, 96, "Random",   "Any one of the presets in the list",                                         [this] { step (0); });

    // ---- The preset that is loaded ----------------------------------------------------------------
    section (1360, 88, 440, "This sound");
    origin = softLabel ({ 1480, 94, 320, 28 });
    deleteButton = button (1630, 92, 180, "Delete", "Moves this preset of yours to the recycle bin", [this] { deleteCurrent(); }, WordButton::Kind::careful);
    deleteButton->setAlign (Align::right);
    kind = softLabel ({ 1360, 126, 440, 24 });
    kind->setJustificationType (juce::Justification::centredLeft);
    description = &add<Paragraph> ({ 1360, 152, 440, 46 });
    favourite = &add<Lamp> ({ 1360, 206, 10, 28 }, "Favorite");
    favourite->setSize (favourite->bestWidth(), 28);
    favourite->setTooltip ("Gives this preset a star, or takes it away");
    favourite->onClick = [this] { toggleFavourite(); };
    hearButton = button (1500, 206, 144, "Hear it", "Plays the preset's own phrase, or a chord, until it ends or you click again. Every preset you choose meanwhile is heard the same way",
                         [this] { if (hearing) hearNothing(); else hear (true); });
    button (1656, 206, 144, "More like this", "The presets of the same category, those with the most similar settings first", [this] { moreLikeThis(); });

    // ---- Saving -------------------------------------------------------------------------------------
    section (1360, 256, 440, "Save the sound");
    const char* const labels[] = { "Name", "Category", "Style", "Character", "Description" };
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

PresetsPage::~PresetsPage()
{
    search->removeKeyListener (searchKeys.get());
    hearNothing();
}

void PresetsPage::say (About about, const juce::String& message, bool isProblem)
{
    for (auto* m : messages) m->setText ({});
    messages[(size_t) about]->setText (message, isProblem);
    messageTime = 120;                                         // twelve seconds
}

void PresetsPage::rebuild()
{
    nearTo = -1;                                               // (the places in the list may be others now)
    const juce::StringArray names[] = { presets.getCategories(), presets.getGenres(), presets.getCharacters() };
    juce::StringArray yours { "Favorites", "Recent", "My presets" };
    for (const auto& pack : presets.getPacks()) if (pack != "Factory" && pack != "User") yours.add (pack);
    tags[0]->setItems (names[0]);
    tags[1]->setItems (names[1]);
    tags[2]->setItems (yours);
    unsigned marks = 0;
    for (const auto& p : presets.getPresets()) marks |= 1u << (int) p.plays;
    hint->setMarks (marks);

    const auto was = character->getSelectedItemIndex() > 0 ? character->getText() : juce::String();
    character->clear (juce::dontSendNotification);
    character->addItem ("Any character", 1);
    character->addItemList (names[2], 2);
    character->setSelectedItemIndex (juce::jmax (0, names[2].indexOf (was) + 1), juce::dontSendNotification);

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

/** Every list says how many presets each of its names would leave, with what is chosen in the others as it is. */
void PresetsPage::refilter()
{
    const auto& all = presets.getPresets();
    const juce::StringArray categories = presets.getCategories(), styles = presets.getGenres();
    const auto& yours = tags[2]->getChosen();
    juce::StringArray places { "Favorites", "Recent", "My presets" };
    for (const auto& pack : presets.getPacks()) if (pack != "Factory" && pack != "User") places.add (pack);
    const auto isIn = [&] (const PresetManager::Preset& p, const juce::String& place)
    {
        return place == "Favorites" ? presets.isFavourite (p) : place == "Recent" ? presets.recentPlace (p) >= 0 : place == "My presets" ? ! p.isFactory : p.pack == place;
    };
    juce::StringArray typed;
    typed.addTokens (search->getText().toLowerCase(), " ,", "");
    typed.removeEmptyStrings();
    const auto wantedCharacter = character->getSelectedItemIndex() > 0 ? character->getText() : juce::String();
    const int way = ways->getSelectedItemIndex() - 1;

    std::vector<int> found, counts[3] { std::vector<int> ((size_t) categories.size()), std::vector<int> ((size_t) styles.size()), std::vector<int> ((size_t) places.size()) };
    std::vector<char> named ((size_t) all.size(), 0);
    int totals[3] {};
    for (int i = 0; i < all.size(); ++i)
    {
        const auto& p = all.getReference (i);
        if ((wantedCharacter.isNotEmpty() && p.character != wantedCharacter) || (way >= 0 && (int) p.plays != way)) continue;
        if (! typed.isEmpty())
        {
            const auto name = p.name.toLowerCase(), text = name + " " + (p.category + " " + p.genre + " " + p.character + " " + p.pack + " " + p.description + " " + kPlaysNames[(int) p.plays]).toLowerCase();
            bool every = true, inName = true;
            for (const auto& w : typed) { every = every && text.contains (w); inName = inName && name.contains (w); }
            if (! every) continue;
            named[(size_t) i] = inName;
        }
        bool mine = yours.isEmpty();
        for (const auto& place : yours) mine = mine || isIn (p, place);
        const bool passes[] = { tags[0]->lets (p.category), tags[1]->lets (p.genre), mine };
        const auto others = [&] (int but) { bool ok = true; for (int k = 0; k < 3; ++k) ok = ok && (k == but || passes[k]); return ok; };
        if (others (0)) { ++totals[0]; if (const int at = categories.indexOf (p.category); at >= 0) ++counts[0][(size_t) at]; }
        if (others (1)) { ++totals[1]; if (const int at = styles.indexOf (p.genre); at >= 0) ++counts[1][(size_t) at]; }
        if (others (2)) for (int k = 0; k < places.size(); ++k) if (isIn (p, places[k])) ++counts[2][(size_t) k];
        if (passes[0] && passes[1] && passes[2]) found.push_back (i);
    }

    const bool byAge = yours.size() == 1 && yours[0] == "Recent";
    const auto before = [&] (int a, int b)
    {
        if (nearTo >= 0) return distances[(size_t) a] < distances[(size_t) b];
        const auto &p = all.getReference (a), &q = all.getReference (b);
        if (byAge) return presets.recentPlace (p) < presets.recentPlace (q);
        if (named[(size_t) a] != named[(size_t) b]) return named[(size_t) a] > named[(size_t) b];      // (what is called so comes before what is described so)
        const int la = PresetList::letterOf (p.name), lb = PresetList::letterOf (q.name);
        return la != lb ? la < lb : p.name.compareIgnoreCase (q.name) < 0;
    };
    std::stable_sort (found.begin(), found.end(), before);
    const bool withLetters = nearTo < 0 && ! byAge && typed.isEmpty() && (int) found.size() > 2 * 26;
    letterBar->setVisible (withLetters);
    list->setSize (withLetters ? 812 : 840, list->getHeight());
    list->show (std::move (found), tags[0]->getChosen().size() != 1);
    for (int k = 0; k < 3; ++k) tags[(size_t) k]->setCounts (counts[k], totals[k]);

    const auto closest = nearTo >= 0 ? "   Closest to " + all.getReference (nearTo).name + " first" : juce::String();
    shownCount->setText (counted (list->numShown()) + closest, juce::dontSendNotification);
}

void PresetsPage::showAll()
{
    nearTo = -1;
    for (auto* t : tags) t->clear();
    character->setSelectedItemIndex (0, juce::dontSendNotification);
    ways->setSelectedItemIndex (0, juce::dontSendNotification);
    for (auto* box : { character, ways }) box->setColour (juce::ComboBox::textColourId, Colours::soft);
    search->setText ({}, false);
    refilter();
}

void PresetsPage::moreLikeThis()
{
    const int index = presets.getCurrentIndex();
    if (! juce::isPositiveAndBelow (index, presets.getPresets().size())) return;
    showAll();
    distances = presets.distancesFrom (index);
    nearTo = index;
    tags[0]->setOnly (presets.getPresets().getReference (index).category);
    refilter();
}

//==============================================================================
/** A note to know the sound by, or (whole) its phrase or a chord. What plays by itself gets a key to play from. */
void PresetsPage::hear (bool whole)
{
    const int index = presets.getCurrentIndex();
    if (deckLeft > 0) { processor.requestBowshotsDeck (0); deckLeft = 0; }
    if (! juce::isPositiveAndBelow (index, presets.getPresets().size()) || processor.isSongPlaying() || processor.isAnyKeyDown()) { hearing = false; processor.tryKeys ({}); return; }
    const auto& p = presets.getPresets().getReference (index);
    const int key = keyFor (p);
    hearing = whole;
    if (p.plays == Plays::phrase)      processor.tryKeys ({ key }, 16.0f);
    else if (whole && presets.phraseOf (p) > 0)
    {
        processor.tryKeys ({});
        processor.requestBowshotsDeck (1);
        deckLeft = juce::jmax (1, juce::roundToInt (16.0 * 600.0 / juce::jlimit (20.0, 999.0, processor.getHostBpm())));      // (sixteen beats, in ticks of the timer)
    }
    else if (whole && isChordal (p))   processor.tryKeys ({ key - 12, key - 5, key, key + 3 }, 8.0f);
    else                               processor.tryKeys ({ key }, whole || p.plays != Plays::asPlayed || isSlow (p) ? 8.0f : 4.0f);
    startedFor = 3;
}

void PresetsPage::hearNothing()
{
    if (deckLeft > 0) processor.requestBowshotsDeck (0);
    deckLeft = 0;
    hearing = false;
    processor.tryKeys ({});
}

bool PresetsPage::isSlow (const PresetManager::Preset& p)       { return p.category == "Pads" || p.category == "Choirs" || p.category == "Textures"; }
bool PresetsPage::isChordal (const PresetManager::Preset& p)    { return p.category != "Leads" && p.category != "Basses"; }

/** C5 as FL Studio counts, lower for cellos and basses. */
int PresetsPage::keyFor (const PresetManager::Preset& p) const
{
    if (p.category == "Basses") return 36;
    const auto value = [this] (const char* id) { return juce::roundToInt (processor.getState().getRawParameterValue (id)->load()); };
    if (value (ParamIDs::stringEngine) != 1) return 60;
    const int who = value (ParamIDs::acInstrument);
    return who == (int) dsp::AcousticInstrument::count - 1 ? 36 : who == (int) dsp::AcousticInstrument::count - 2 ? 48 : 60;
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

    juce::StringArray words;
    if (p != nullptr) { words = { p->category, p->genre, p->character }; if (p->plays != Plays::asPlayed) words.addIfNotAlreadyThere (kPlaysNames[(int) p->plays]); }
    words.removeEmptyStrings();
    kind->setText (words.joinIntoString (" " + juce::String::charToString (0xb7) + " "), juce::dontSendNotification);

    if (isNew && ! nameBox->hasKeyboardFocus (true) && ! descriptionBox->hasKeyboardFocus (true))
    {
        const auto i = presets.getCurrentInfo();
        nameBox->setText (i.name, false);
        const juce::String filed[] = { i.category, i.genre, i.character };
        for (size_t b = 0; b < tagBoxes.size(); ++b) tagBoxes[b]->setText (filed[b], juce::dontSendNotification);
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
    refilter();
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
    else
    {
        stopTimer();
        if (list != nullptr) hearNothing();
    }
}

void PresetsPage::timerCallback()
{
    showCurrent();
    list->refresh();
    letterBar->tick();
    const auto& all = presets.getPresets();
    const int at = list->pointedAt();
    hint->show (juce::isPositiveAndBelow (at, all.size()) ? all.getReference (at).name + ": " + all.getReference (at).description : juce::String());
    if (deckLeft > 0 && --deckLeft == 0) processor.requestBowshotsDeck (0);
    if (startedFor > 0) --startedFor;                          // (the audio side has not begun yet)
    else if (hearing && deckLeft == 0 && ! processor.isTrying()) hearing = false;
    hearButton->setToggleState (hearing, juce::dontSendNotification);
    if (messageTime > 0 && --messageTime == 0)
        for (auto* m : messages) m->setText ({});
    if (deleteArmed > 0 && --deleteArmed == 0)
    {
        deleteButton->setButtonText ("Delete");
        deleteButton->setToggleState (false, juce::dontSendNotification);
    }
}

} // namespace jousimies
