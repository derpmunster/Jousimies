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
    enum MenuItem { nothing = 1, firstChant = 2, firstVerse = 1000 };

    juce::String nameOf (int chant)             { return juce::String::fromUTF8 (dsp::kChants[chant - 1].name); }

    /** Puts a ready-made verse into the eight places. */
    void setVerse (APVTS& state, int verse)
    {
        for (int i = 0; i < dsp::ChantVerse::kMost; ++i) setParameterValue (state, ParamIDs::voiceChantAt (i), (float) dsp::chantIn (dsp::kReadyVerses[verse].words, i));
    }

    /** The ready-made verses, Latin and Elvish. The words stand at the right of their names. */
    void addVerses (juce::PopupMenu& menu)
    {
        for (const bool elvish : { false, true })
        {
            juce::PopupMenu list;
            for (int v = elvish ? dsp::kElvishVerses : 0; v < (elvish ? dsp::kNumReadyVerses : dsp::kElvishVerses); ++v)
            {
                juce::PopupMenu::Item item (dsp::kReadyVerses[v].name);
                item.setID (firstVerse + v);
                item.shortcutKeyDescription = juce::String::fromUTF8 (dsp::kReadyVerses[v].words);
                list.addItem (std::move (item));
            }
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
ChantPlace::ChantPlace (APVTS& s, int p)
    : state (s), place (p), param (*s.getParameter (ParamIDs::voiceChantAt (p))),
      attachment (param, [this] (float v) { current = juce::jlimit (0, dsp::kNumChants, juce::roundToInt (v)); repaint(); })
{
    attachment.sendInitialUpdate();
    setTitle (place == 0 ? juce::String ("Chant") : "Chant " + juce::String (place + 1));
    setTooltip ("A word of the verse. Every key, or every chord, sings the next one to its end; after four seconds of rest the verse starts again");
}

void ChantPlace::setSung (int syllable)
{
    if (syllable == sung) return;
    sung = syllable;
    repaint();
}

void ChantPlace::printWord (juce::Graphics& g, float x, float baseline, const juce::Font& font, Align align) const
{
    const auto name = nameOf (current);
    const int split = dsp::kChants[current - 1].split;
    const auto first = split > 0 ? name.substring (0, split) : name, second = name.substring (first.length());
    if (align == Align::centre) x -= 0.5f * (widthOf (first, font) + widthOf (second, font));
    print (g, first, x, baseline, font, sung == 0 ? Colours::gold : Colours::print);
    print (g, second, x + widthOf (first, font), baseline, font, sung == 1 ? Colours::gold : Colours::print);
}

void ChantPlace::paint (juce::Graphics& g)
{
    g.fillAll (isMouseOver() ? Colours::raised : Colours::well);
    const float baseline = (float) getHeight() * 0.5f + 7.7f;
    if (current > 0) printWord (g, 10.0f, baseline, letters (Size::title, Weight::medium), Align::left);
    else             hairline (g, 10.0f, 34.0f, baseline);                  // (a blank to fill in)
}

void ChantPlace::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) showParameterMenu (*this, param);
    else                      showMenu (getLocalBounds());
}

void ChantPlace::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (std::abs (wheel.deltaY) > 0.0f) step (wheel.deltaY > 0.0f ? -1 : 1);
}

void ChantPlace::step (int delta) { setParameterValue (state, ParamIDs::voiceChantAt (place), (float) ((current + delta + dsp::kNumChants + 1) % (dsp::kNumChants + 1))); }

void ChantPlace::showMenu (juce::Rectangle<int> under)
{
    juce::PopupMenu menu;
    menu.addItem (nothing, place == 0 ? "No chant" : "Nothing here", true, current == 0);
    menu.addSeparator();
    addVerses (menu);
    menu.addSeparator();
    addChants (menu, current);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (under)),
                        [safe = juce::Component::SafePointer<ChantPlace> (this)] (int id)
                        {
                            if (safe == nullptr || id <= 0) return;
                            if (id >= firstVerse) setVerse (safe->state, id - firstVerse);
                            else                  setParameterValue (safe->state, ParamIDs::voiceChantAt (safe->place), (float) (id - 1));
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
ChantPicker::ChantPicker (APVTS& s) : ChantPlace (s, 0)
{
    setTooltip ("A short chant, Latin or Elvish, in place of the vowels. Every note sings it to its end, however short the key. The verse below adds up to seven more");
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
    if (! e.mods.isPopupMenu())
    {
        if (e.y < field().getY())             return;
        if (e.x < arrow)                      return step (-1);
        if (e.x >= getWidth() - arrow)        return step (1);
        return showMenu (field());
    }
    ChantPlace::mouseDown (e);
}

//==============================================================================
VerseView::VerseView (APVTS& state)
{
    constexpr int width = 93, height = 40, gap = 4;
    for (int i = 0; i < dsp::ChantVerse::kMost; ++i)
        places[(size_t) i] = &add<ChantPlace> ({ 40 + (i % 4) * (width + gap), 532 + (i / 4) * (height + gap), width, height }, state, i);

    auto& ready = add<juce::ComboBox> ({ 320, 499, 104, Grid::field });
    juce::PopupMenu verses;
    addVerses (verses);
    *ready.getRootMenu() = verses;
    ready.setTextWhenNothingSelected ("Verses");
    ready.setTooltip ("Puts a verse into the eight places, to sing as it is or to change");
    ready.onChange = [&state, &ready]
    {
        const int id = ready.getSelectedId();
        if (id >= firstVerse) setVerse (state, id - firstVerse);
        ready.setSelectedId (0, juce::dontSendNotification);
    };
}

void VerseView::setSung (int turn, int syllable)
{
    for (int i = 0; i < dsp::ChantVerse::kMost; ++i) places[(size_t) i]->setSung (i == turn ? syllable : -1);
}

} // namespace jousimies
