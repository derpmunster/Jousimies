/*
  ==============================================================================
    Jousimies - ChantView.cpp
  ==============================================================================
*/
#include "ChantView.h"

namespace jousimies
{

namespace
{
    enum MenuItem { nothing = 1, firstChant = 2, firstVerse = 1000, firstSet = 2000 };

    juce::String nameOf (int chant)             { return juce::String::fromUTF8 (dsp::kChants[chant - 1].name); }

    /** Puts ready-made words into the places, from the first one on. The places after them are left empty. */
    void setWords (JousimiesProcessor& p, int item)
    {
        const auto* words = item >= firstSet ? dsp::kReadySets[item - firstSet].words : dsp::kReadyVerses[item - firstVerse].words;
        for (int i = 0; i < dsp::ChantVerse::kMost; ++i) setParameterValue (p.getState(), ParamIDs::voiceChantAt (i), (float) dsp::chantIn (words, i));
        p.hearWord (0);
    }

    void addReady (juce::PopupMenu& menu, const dsp::ReadyVerse& ready, int id)
    {
        juce::StringArray words;
        words.addTokens (juce::String::fromUTF8 (ready.words), false);
        juce::PopupMenu::Item item (ready.name);
        item.setID (id);
        item.shortcutKeyDescription = words.joinIntoString (" ", 0, 8) + (words.size() > 8 ? " ..." : "");        // (the words stand at the right of its name)
        menu.addItem (std::move (item));
    }

    /** The sets of sixteen words, then the verses of eight, Latin and Elvish. */
    void addSets (juce::PopupMenu& menu)
    {
        for (int i = 0; i < dsp::kNumReadySets; ++i) addReady (menu, dsp::kReadySets[i], firstSet + i);
        menu.addSeparator();
        for (const bool elvish : { false, true })
        {
            juce::PopupMenu list;
            for (int v = elvish ? dsp::kElvishVerses : 0; v < (elvish ? dsp::kNumReadyVerses : dsp::kElvishVerses); ++v) addReady (list, dsp::kReadyVerses[v], firstVerse + v);
            menu.addSubMenu (elvish ? "Elvish verses" : "Latin verses", list);
        }
    }

    /** The chants, kind by kind. At the right of each stands the Latin word it is taken from, or what it means in Elvish. */
    void addChants (juce::PopupMenu& menu, int current)
    {
        constexpr int kinds = (int) std::size (dsp::kChantKinds);
        for (int k = 0; k < kinds; ++k)
        {
            juce::PopupMenu list;
            const int from = dsp::kChantKinds[k].from, to = k + 1 < kinds ? dsp::kChantKinds[k + 1].from : dsp::kNumChants;
            for (int i = from; i < to; ++i)
            {
                juce::PopupMenu::Item item (nameOf (i + 1));
                item.setID (firstChant + i).setTicked (i + 1 == current);
                item.shortcutKeyDescription = dsp::kChants[i].word;
                list.addItem (std::move (item));
            }
            menu.addSubMenu (dsp::kChantKinds[k].name, list, true, nullptr, current > from && current <= to);
        }
    }
}

//==============================================================================
ChantPlace::ChantPlace (JousimiesProcessor& p, int at)
    : processor (p), state (p.getState()), place (at), param (*state.getParameter (ParamIDs::voiceChantAt (at))),
      attachment (param, [this] (float v) { current = juce::jlimit (0, dsp::kNumChants, juce::roundToInt (v)); describe(); repaint(); })
{
    attachment.sendInitialUpdate();
    setTitle ("Word " + juce::String (place + 1));
}

void ChantPlace::setSung (int syllables, bool isCalled)
{
    if (syllables == sung && isCalled == called) return;
    sung = syllables;
    called = isCalled;
    repaint();
}

void ChantPlace::setChosenBy (dsp::WordsBy how)
{
    if (how == by) return;
    by = how;
    describe();
    repaint();
}

/** What is printed beside the word, and what the tool tip says. */
void ChantPlace::describe()
{
    const auto key = processor.getNoteName (dsp::ChantVerse::kLowKeys + place), one = juce::String (place + 1);
    number = by == dsp::WordsBy::lowKeys ? (key.startsWithChar ('C') && ! key.containsChar ('#') ? key : key.trimCharactersAtEnd ("0123456789")) : one;
    const auto who = by == dsp::WordsBy::lowKeys ? "The key " + key
                   : by == dsp::WordsBy::colour  ? (processor.hasNoteColours() ? "Notes in colour " : "Notes on MIDI channel ") + one : juce::String();
    if (current > 0)
        setTooltip ((who.isEmpty() ? "Word " + one + " of the verse" : by == dsp::WordsBy::lowKeys ? who + " calls for this word" : who + " sing this word")
                    + ". Click it to choose another, or the " + (by == dsp::WordsBy::lowKeys ? "key" : "number") + " to hear it");
    else
        setTooltip (who.isEmpty() ? juce::String ("Click to add a word to the verse")
                                  : who + (by == dsp::WordsBy::lowKeys ? " calls for the first word" : " sing the first word") + " until you choose one here");
}

void ChantPlace::printWord (juce::Graphics& g, float x, float baseline, const juce::Font& font, Align align) const
{
    const auto name = nameOf (current);
    const int split = dsp::kChants[current - 1].split;
    const auto first = split > 0 ? name.substring (0, split) : name, second = name.substring (first.length());
    if (align == Align::centre) x -= 0.5f * (widthOf (first, font) + widthOf (second, font));
    print (g, first, x, baseline, font, (sung & 1) != 0 ? Colours::gold : Colours::print);
    print (g, second, x + widthOf (first, font), baseline, font, (sung & 2) != 0 ? Colours::gold : Colours::print);
}

void ChantPlace::paint (juce::Graphics& g)
{
    g.fillAll (called ? Colours::raised : Colours::well);
    if (isMouseOver())                                                  // (the part a click would use)
    {
        const bool overNumber = getMouseXYRelative().x < numberRoom;
        g.setColour (Colours::raised);
        g.fillRect (overNumber ? getLocalBounds().withWidth (numberRoom) : getLocalBounds().withTrimmedLeft (numberRoom));
    }
    const float baseline = (float) getHeight() * 0.5f + 6.0f;
    print (g, number, 8.0f, baseline, letters (Size::small), sung != 0 ? Colours::gold : Colours::soft);
    if (current > 0) printWord (g, (float) numberRoom + 2.0f, baseline, letters (Size::body, Weight::medium), Align::left);
    else             hairline (g, (float) numberRoom + 2.0f, (float) numberRoom + 26.0f, baseline);              // (a blank to fill in)
}

void ChantPlace::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())    showParameterMenu (*this, param);
    else if (e.x < numberRoom)   processor.hearWord (place);
    else                         showMenu (getLocalBounds());
}

void ChantPlace::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (std::abs (wheel.deltaY) > 0.0f) step (wheel.deltaY > 0.0f ? -1 : 1);
}

void ChantPlace::step (int delta)
{
    setParameterValue (state, ParamIDs::voiceChantAt (place), (float) ((current + delta + dsp::kNumChants + 1) % (dsp::kNumChants + 1)));
    startTimer (180);                                                   // (it is heard as soon as the wheel stands still)
}

void ChantPlace::showMenu (juce::Rectangle<int> under)
{
    juce::PopupMenu menu;
    menu.addItem (nothing, place == 0 ? "No chant" : "Nothing here", true, current == 0);
    menu.addSeparator();
    addChants (menu, current);
    if (place == 0)
    {
        juce::PopupMenu sets;
        addSets (sets);
        menu.addSeparator();
        menu.addSubMenu ("Sets of words", sets);
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (under)),
                        [safe = juce::Component::SafePointer<ChantPlace> (this)] (int id)
                        {
                            if (safe == nullptr || id <= 0) return;
                            if (id >= firstVerse) return setWords (safe->processor, id);
                            setParameterValue (safe->state, ParamIDs::voiceChantAt (safe->place), (float) (id - 1));
                            if (id > nothing) safe->processor.hearWord (safe->place);
                        });
}

std::unique_ptr<juce::AccessibilityHandler> ChantPlace::createAccessibilityHandler()
{
    struct Value : public juce::AccessibilityTextValueInterface
    {
        explicit Value (ChantPlace& p) : place (p) {}
        bool isReadOnly() const override                             { return true; }
        juce::String getCurrentValueAsString() const override        { return place.param.getCurrentValueAsText(); }
        void setValueAsString (const juce::String&) override         {}
        ChantPlace& place;
    };
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::comboBox,
        juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press,    [this] { showMenu (getLocalBounds()); })
                                    .addAction (juce::AccessibilityActionType::showMenu, [this] { showMenu (getLocalBounds()); }),
        juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
}

//==============================================================================
ChantPicker::ChantPicker (JousimiesProcessor& p) : ChantPlace (p, 0)
{
    setTooltip ("A short word, Latin or Elvish, in place of the vowels. It is the first of the sixteen words below");
}

void ChantPicker::paint (juce::Graphics& g)
{
    print (g, "Chant", 0.0f, 13.0f, letters (Size::small), Colours::soft);
    const auto r = field();
    g.setColour (Colours::well);
    g.fillRect (r);
    if (isMouseOver() && getMouseXYRelative().y >= r.getY())           // the part a click would use
    {
        const int x = getMouseXYRelative().x;
        g.setColour (Colours::raised);
        g.fillRect (x < arrow ? r.withWidth (arrow) : x >= r.getRight() - arrow ? r.withLeft (r.getRight() - arrow) : r.reduced (arrow, 0));
    }
    const auto middle = r.toFloat().getCentre();
    chevron (g, { (float) arrow * 0.5f, middle.y }, 6.0f, Towards::left, Colours::print, 2.0f);
    chevron (g, { (float) r.getRight() - (float) arrow * 0.5f, middle.y }, 6.0f, Towards::right, Colours::print, 2.0f);
    if (current == 0) print (g, "No chant", middle.x, middle.y + 7.7f, letters (Size::title), Colours::soft, Align::centre);
    else              printWord (g, middle.x, middle.y + 14.0f, letters (Size::name, Weight::semibold), Align::centre);
}

void ChantPicker::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())             return showParameterMenu (*this, param);
    if (e.y < field().getY())             return;
    if (e.x < arrow)                      return step (-1);
    if (e.x >= getWidth() - arrow)        return step (1);
    showMenu (field());
}

//==============================================================================
WordsView::WordsView (JousimiesProcessor& p) : processor (p)
{
    constexpr int left = 40, top = 528, width = 97, height = 23, gap = 4, line = 3;
    for (int i = 0; i < dsp::ChantVerse::kMost; ++i)
        places[(size_t) i] = &add<ChantPlace> ({ left + (i % 4) * (width + gap), top + (i / 4) * (height + line), width, height }, p, i);

    choice (p.getState(), 104, 499, 148, ParamIDs::voiceWordsBy, {},
            p.hasNoteColours() ? "Which word a note sings: the next one, the one of its colour in the piano roll, or the one a low key calls for"
                               : "Which word a note sings: the next one, the one of its MIDI channel (MPE rests then), or the one a low key calls for",
            { "In turn", p.hasNoteColours() ? "By note colour" : "By MIDI channel", "By low keys" });

    auto& sets = add<juce::ComboBox> ({ 256, 499, 66, Grid::field });
    juce::PopupMenu menu;
    addSets (menu);
    *sets.getRootMenu() = menu;
    sets.setText ("Sets", juce::dontSendNotification);
    sets.setTooltip ("Fills the places with words that belong together");
    sets.onChange = [&p, &sets]
    {
        const int id = sets.getSelectedId();
        if (id >= firstVerse) setWords (p, id);
        sets.setText ("Sets", juce::dontSendNotification);
    };

    // Four bars for four voices, for these words: into the piano roll of FL Studio, or as a MIDI file to drag into the song.
    const juce::Rectangle<int> last { 326, 499, 114, Grid::field };
    if (p.sendToPianoRoll)
    {
        auto& button = add<WordButton> (last, "To piano roll");
        button.setTooltip ("Writes four bars for four voices into the open pattern, with these words. A start to change as you like");
        button.onClick = [&p] { if (p.sendToPianoRoll) p.sendToPianoRoll (p.getChantScore()); };
        return;
    }
    auto& drag = add<MidiDragButton> (last, [&p]
    {
        const auto word = nameOf (juce::jmax (1, juce::roundToInt (p.getState().getRawParameterValue (ParamIDs::voiceChant)->load())));
        MidiDragButton::Music music { word + " for four voices", {} };
        music.bytes = dsp::bowMidiFile (p.getChantScore(), p.getHostBpm(), music.name.toStdString());
        return music;
    });
    drag.setTooltip ("Drag this into your song: four bars for four voices, with these words. A start to change as you like");
}

void WordsView::tick()
{
    const int by = juce::roundToInt (processor.getState().getRawParameterValue (ParamIDs::voiceWordsBy)->load());
    for (int i = 0; i < dsp::ChantVerse::kMost; ++i)
    {
        places[(size_t) i]->setChosenBy ((dsp::WordsBy) by);
        places[(size_t) i]->setSung (processor.getSungNow (i), by == (int) dsp::WordsBy::lowKeys && i == processor.getWordCalled());
    }
}

} // namespace jousimies
