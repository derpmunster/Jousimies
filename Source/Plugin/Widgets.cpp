/*
  ==============================================================================
    Jousimies - Widgets.cpp
  ==============================================================================
*/
#include "Widgets.h"
#include "PluginProcessor.h"

namespace jousimies
{

//==============================================================================
void setParameterValue (APVTS& state, const juce::String& id, float realValue)
{
    if (auto* p = state.getParameter (id); p != nullptr && std::isfinite (realValue))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (realValue));
        p->endChangeGesture();
    }
}

void showParameterMenu (juce::Component& control, juce::RangedAudioParameter& parameter)
{
    juce::PopupMenu menu;
    auto* editor = control.findParentComponentOfClass<juce::AudioProcessorEditor>();
    auto* owner  = editor != nullptr ? dynamic_cast<JousimiesProcessor*> (editor->getAudioProcessor()) : nullptr;
    const int index = parameter.getParameterIndex();

    if (owner != nullptr && owner->hostParameterMenu)          // the native FL Studio plugin: FL's own entries
    {
        const auto items = owner->hostParameterMenu (index);
        for (int i = 0; i < (int) items.size(); ++i)
        {
            const auto& item = items[(size_t) i];
            if (item.separator) { menu.addSeparator(); continue; }
            menu.addItem (item.text, item.enabled, item.ticked,
                          [safe = juce::Component::SafePointer<juce::AudioProcessorEditor> (editor), index, i]
                          {
                              if (safe == nullptr) return;
                              if (auto* p = dynamic_cast<JousimiesProcessor*> (safe->getAudioProcessor()))
                                  if (p->hostParameterMenuChosen) p->hostParameterMenuChosen (index, i);
                          });
        }
    }
    else if (editor != nullptr)                                // VST3 and other hosts that offer a menu
    {
        if (auto* context = editor->getHostContext())
            if (auto hostMenu = context->getContextMenuForParameter (&parameter))
                menu = hostMenu->getEquivalentPopupMenu();
    }

    if (auto* map = owner != nullptr ? owner->getControllerMap() : nullptr)       // the standalone app: its own links to MIDI controllers
    {
        const auto safe = juce::Component::SafePointer<juce::AudioProcessorEditor> (editor);
        const auto with = [safe, id = parameter.getParameterID()] (void (ControllerMap::*what) (const juce::String&))
        {
            return [safe, id, what]
            {
                if (auto* p = safe != nullptr ? dynamic_cast<JousimiesProcessor*> (safe->getAudioProcessor()) : nullptr) (p->getControllerMap()->*what) (id);
            };
        };
        const auto source = map->sourceOf (parameter.getParameterID());
        if (source.isNotEmpty()) menu.addSectionHeader (source);
        menu.addItem (source.isEmpty() ? "Link to controller" : "Link to another controller", with (&ControllerMap::waitFor));
        if (source.isNotEmpty()) menu.addItem ("Remove the link", with (&ControllerMap::unlink));
    }

    if (menu.getNumItems() > 0) menu.addSeparator();
    menu.addItem ("Reset to default", [&parameter]
    {
        parameter.beginChangeGesture();
        parameter.setValueNotifyingHost (parameter.getDefaultValue());
        parameter.endChangeGesture();
    });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&control).withMousePosition());
}

juce::String inWords (const juce::String& name)
{
    static const std::map<juce::String, juce::String> words {
        // what modulates, and what is modulated
        { "Mod Env", "Mod envelope" },      { "Slide (Timbre)", "Slide" },  { "Mod Wheel", "Mod wheel" },        { "Key Track", "Key follow" },
        { "Filter Env", "Filter envelope" }, { "Amp Env", "Volume envelope" }, { "Vowel Morph", "Vowel morph" }, { "Gran Position", "Grain position" },
        { "Granular Mix", "Granular" },     { "Ensemble Mix", "Ensemble" }, { "XY Ens-Gran", "Pad across" },     { "XY Str-Choir", "Pad up" },
        { "Bow Pressure", "Bow pressure" }, { "Bow Position", "Bow position" },
        // the shapes of the LFOs
        { "Saw Up", "Saw up" },             { "Saw Down", "Saw down" },     { "S&H", "Sample and hold" },        { "Smooth Rnd", "Smooth random" },
        // the instruments
        { "Orchestra (by key)", "By key" } };
    if (const auto found = words.find (name); found != words.end()) return found->second;

    auto parts = juce::StringArray::fromTokens (name, " ", {});
    for (int i = 1; i < parts.size(); ++i)
        if (juce::CharacterFunctions::isUpperCase (parts[i][0]) && juce::CharacterFunctions::isLowerCase (parts[i][1]))
            parts.set (i, parts[i].toLowerCase());
    return parts.joinIntoString (" ");
}

juce::Component* canvasOf (juce::Component& control)
{
    for (auto* c = &control; c != nullptr; c = c->getParentComponent())
        if (c->getComponentID() == kCanvasID) return c;
    return control.getTopLevelComponent();
}

//==============================================================================
void ValueLabel::show (juce::Component& source, juce::Point<float> at, const juce::String& newValue, const juce::String& newWord, Align align)
{
    auto* canvas = canvasOf (source);
    value = newValue;
    word = newWord;
    const float width = std::ceil (widthOf (value, letters (Size::title, Weight::semibold)) + (word.isEmpty() ? 0.0f : 8.0f + widthOf (word, letters (Size::body)))) + 20.0f;
    const auto p = canvas->getLocalPoint (&source, at);
    const float left = align == Align::left ? p.x - 10.0f : align == Align::right ? p.x + 10.0f - width : p.x - width * 0.5f;
    if (getParentComponent() != canvas) canvas->addAndMakeVisible (this);
    toFront (false);
    setBounds (juce::Rectangle<float> (left, p.y - 16.0f, width, 32.0f).toNearestInt().constrainedWithin (canvas->getLocalBounds().reduced (4)));
    repaint();
}

void ValueLabel::paint (juce::Graphics& g)
{
    g.fillAll (Colours::print);
    const auto font = letters (Size::title, Weight::semibold);
    print (g, value, 10.0f, 23.5f, font, Colours::panel);
    print (g, word, 18.0f + widthOf (value, font), 23.5f, letters (Size::body), Colours::panel);
}

//==============================================================================
ValueControl::ValueControl (APVTS& state, const juce::String& paramID, const juce::String& printedName)
    : name (printedName), param (*state.getParameter (paramID)),
      attachment (param, [this] (float)
      {
          repaint();
          if (held) showHeldValue();
          if (isShowing())
              if (auto* handler = getAccessibilityHandler())
                  handler->notifyAccessibilityEvent (juce::AccessibilityEvent::valueChanged);
      })
{
    setTitle (name);
}

ValueControl::~ValueControl()
{
    if (held) attachment.endGesture();
}

ValueControl::Printed ValueControl::text() const
{
    auto all = param.getCurrentValueAsText();                  // "55 %", or with a word after it: "55 %  Natural"
    if (all.containsOnly ("-0123456789") && param.getLabel().isNotEmpty()) all << " " << param.getLabel();
    const int gap = all.indexOf ("  ");
    return gap < 0 ? Printed { printed (all), {} } : Printed { printed (all.substring (0, gap)), all.substring (gap + 2) };
}

int ValueControl::steps() const
{
    const auto& range = param.getNormalisableRange();
    const int n = range.interval > 0.0f ? juce::roundToInt ((range.end - range.start) / range.interval) + 1 : 0;
    return n <= 128 ? n : 0;
}

void ValueControl::mouseEnter (const juce::MouseEvent&) { repaint(); }
void ValueControl::mouseExit (const juce::MouseEvent&)  { repaint(); }
void ValueControl::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (numberArea().contains (e.getPosition()) ? juce::MouseCursor::IBeamCursor : juce::MouseCursor::NormalCursor);
}

void ValueControl::mouseDown (const juce::MouseEvent& e)
{
    pressed = false;
    if (e.mods.isPopupMenu()) { showParameterMenu (*this, param); return; }
    if (e.mods.isCommandDown()) { toDefault(); return; }
    pressed = true;
    last = e.position;
    onNumber = numberArea().contains (e.getPosition());
    if (! onNumber) takeHold();                                // on the number it may be a click, to type
}

void ValueControl::mouseDrag (const juce::MouseEvent& e)
{
    if (! pressed) return;
    if (! held)
    {
        if (e.getDistanceFromDragStart() < 3) return;
        last = e.position;
        takeHold();
    }
    const float travel = (e.position.x - last.x) - (e.position.y - last.y);
    last = e.position;
    at = juce::jlimit (0.0f, 1.0f, at + travel / (e.mods.isShiftDown() ? 2000.0f : 250.0f));
    attachment.setValueAsPartOfGesture (param.convertFrom0to1 (at));
}

void ValueControl::mouseUp (const juce::MouseEvent& e)
{
    const bool typing = pressed && ! held && onNumber && numberArea().contains (e.getPosition());
    pressed = false;
    letGo();
    if (typing) openEditor();
}

void ValueControl::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu() && ! onNumber) toDefault();
}

void ValueControl::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const float turn = (std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? -wheel.deltaX : wheel.deltaY) * (wheel.isReversed ? -1.0f : 1.0f);
    if (held || std::abs (turn) < 1.0e-6f) return;
    float move = turn * (e.mods.isShiftDown() ? 0.005f : 0.04f);
    if (const int n = steps(); n > 1)                          // from place to place, one for every notch of the wheel
    {
        wheelRest += wheel.isSmooth ? turn * 2.0f : turn > 0.0f ? 1.0f : -1.0f;
        const float whole = std::trunc (wheelRest);
        wheelRest -= whole;
        move = whole / (float) (n - 1);
    }
    if (std::abs (move) > 0.0f) setTo (param.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, param.getValue() + move)));
}

void ValueControl::takeHold()
{
    at = param.getValue();
    held = true;
    attachment.beginGesture();
    showHeldValue();
    repaint();
}

void ValueControl::letGo()
{
    if (! held) return;
    held = false;
    attachment.endGesture();
    label.hide();
    repaint();
}

void ValueControl::toDefault() { setTo (param.convertFrom0to1 (param.getDefaultValue())); }

void ValueControl::showHeldValue()
{
    const auto t = text();
    const auto r = numberArea().toFloat();
    const auto align = numberAlign();
    const float x = align == Align::left ? r.getX() : align == Align::right ? r.getRight() : r.getCentreX();
    label.show (*this, { x, r.getCentreY() + (align == Align::right ? 0.0f : align == Align::left ? 5.0f : 8.0f) }, t.number, t.word, align);   // (clear of a name over it)
}

void ValueControl::openEditor()
{
    editor = std::make_unique<juce::TextEditor>();
    const auto r = numberArea();
    const auto align = numberAlign();
    editor->setFont (letters (r.getHeight() < 21 ? Size::small : Size::body));
    editor->setJustification (align == Align::left ? juce::Justification::centredLeft : align == Align::right ? juce::Justification::centredRight : juce::Justification::centred);
    editor->setIndents (align == Align::centre ? 2 : 4, 0);
    editor->setBorder ({});
    editor->setSelectAllWhenFocused (true);
    editor->setText (param.getCurrentValueAsText().upToFirstOccurrenceOf ("  ", false, false), false);
    editor->setBounds (r);
    addAndMakeVisible (*editor);
    editor->grabKeyboardFocus();
    editor->selectAll();
    editor->onReturnKey = [this] { closeEditor (true); };
    editor->onEscapeKey = [this] { closeEditor (false); };
    editor->onFocusLost = [this] { closeEditor (true); };
    repaint();
}

void ValueControl::closeEditor (bool keep)
{
    if (editor == nullptr) return;
    auto closing = std::move (editor);                         // the callbacks below can come back here
    removeChildComponent (closing.get());
    const auto typed = closing->getText().trim().replaceCharacter ((juce::juce_wchar) 0x2212, '-');
    if (keep && typed.isNotEmpty())
        setTo (param.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, param.getValueForText (typed))));
    juce::MessageManager::callAsync ([old = std::shared_ptr<juce::TextEditor> (std::move (closing))] {});   // not inside its own callback
    repaint();
}

std::unique_ptr<juce::AccessibilityHandler> ValueControl::createAccessibilityHandler()
{
    struct Value : juce::AccessibilityValueInterface
    {
        explicit Value (ValueControl& c) : control (c), p (c.param) {}
        bool isReadOnly() const override                        { return false; }
        double getCurrentValue() const override                 { return p.convertFrom0to1 (p.getValue()); }
        juce::String getCurrentValueAsString() const override   { return p.getCurrentValueAsText(); }
        void setValue (double v) override                       { control.setTo ((float) v); }
        void setValueAsString (const juce::String& s) override  { control.setTo (p.convertFrom0to1 (p.getValueForText (s))); }
        AccessibleValueRange getRange() const override
        {
            const auto& r = p.getNormalisableRange();
            return { { r.start, r.end }, r.interval > 0.0f ? r.interval : (r.end - r.start) * 0.01f };
        }
        ValueControl& control;
        juce::RangedAudioParameter& p;
    };
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::slider, juce::AccessibilityActions(),
                                                         juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
}

//==============================================================================
namespace
{
    /** Where the parts of a knob stand, from the middle of its disc. */
    struct KnobShape
    {
        int width, height, middle;                             // its place, and how far down the middle of the disc is
        float disc, scaleIn, scaleOut, scaleShort;             // radii
        float pointerIn, pointerOut, pointerWidth;
        float ring, ringWidth;                                 // the arc of what modulation adds
        float nameBase, valueBase;                             // baselines under the middle
        Size letter;
        Weight nameWeight;
    };
    const KnobShape kKnobShapes[] = {
        { 120, 160, 58, 40.0f, 46.0f, 54.0f, 50.0f, 13.0f, 39.0f, 5.0f, 50.0f, 4.0f, 74.0f, 94.0f, Size::body,  Weight::semibold },
        {  80, 102, 33, 21.0f, 25.0f, 31.0f, 31.0f,  7.0f, 20.5f, 3.2f, 28.0f, 3.5f, 46.0f, 63.0f, Size::small, Weight::medium } };
}

Knob::Knob (APVTS& state, const juce::String& paramID, const juce::String& printedName, Rank r) : ValueControl (state, paramID, printedName), rank (r) {}

juce::Rectangle<int> Knob::around (int x, int y, Rank rank)
{
    const auto& s = kKnobShapes[(int) rank];
    return { x - s.width / 2, y - s.middle, s.width, s.height };
}

juce::Rectangle<int> Knob::numberArea() const
{
    const auto& s = kKnobShapes[(int) rank];
    const int h = rank == Rank::main ? 22 : 18;
    return juce::Rectangle<int> (s.width - 8, h).withCentre ({ s.width / 2, s.middle + (int) s.valueBase - 5 });
}

juce::Rectangle<float> Knob::ringArea() const
{
    const auto& s = kKnobShapes[(int) rank];
    return juce::Rectangle<float> (s.scaleOut * 2.0f + 2.0f, s.scaleOut * 2.0f + 2.0f).withCentre ({ (float) s.width * 0.5f, (float) s.middle });
}

/** The scale: ten parts on the main knobs. On the others the two ends and the default, or every place of a
    setting that has only a few. */
void Knob::resized()
{
    const auto& s = kKnobShapes[(int) rank];
    const juce::Point<float> middle ((float) s.width * 0.5f, (float) s.middle);
    scale.clear();
    const auto tick = [&] (float place, bool isLong)
    {
        juce::Path line, outline;
        line.startNewSubPath (middle.getPointOnCircumference (s.scaleIn, angleOf (place)));
        line.lineTo (middle.getPointOnCircumference (isLong ? s.scaleOut : s.scaleShort, angleOf (place)));
        juce::PathStrokeType (isLong ? 2.0f : 1.4f).createStrokedPath (outline, line);
        scale.addPath (outline);
    };
    const int places = steps();
    if (rank == Rank::main)                 for (int i = 0; i <= 10; ++i) tick ((float) i * 0.1f, i % 10 == 0);
    else if (places > 1 && places <= 12)    for (int i = 0; i < places; ++i) tick ((float) i / (float) (places - 1), true);
    else
    {
        tick (0.0f, true);
        tick (1.0f, true);
        if (home() > 0.02f && home() < 0.98f) tick (home(), true);
    }
}

void Knob::setNow (float realValue)
{
    const auto& range = getParameter().getNormalisableRange();
    float by = getParameter().convertTo0to1 (juce::jlimit (range.start, range.end, realValue)) - place();
    if (std::abs (by) < 0.004f) by = 0.0f;
    if (std::abs (by - added) < 0.002f && (by == 0.0f) == (added == 0.0f)) return;
    added = by;
    repaint (ringArea().getSmallestIntegerContainer());
}

void Knob::paint (juce::Graphics& g)
{
    const auto& s = kKnobShapes[(int) rank];
    const juce::Point<float> middle ((float) s.width * 0.5f, (float) s.middle);
    const bool active = isActive();

    if (auto* canvas = scenic() ? canvasOf (*this) : nullptr) rooms->drawKnob (g, canvas->getLocalPoint (this, middle).roundToInt(), middle);
    g.setColour (ink (Colours::print));
    g.fillPath (scale);
    if (std::abs (added) > 0.0f)
    {
        const float from = place(), to = juce::jlimit (0.0f, 1.0f, from + added);
        juce::Path arc;
        arc.addCentredArc (middle.x, middle.y, s.ring, s.ring, 0.0f, angleOf (juce::jmin (from, to)), angleOf (juce::jmax (from, to)), true);
        g.setColour (Colours::gold);
        g.strokePath (arc, juce::PathStrokeType (s.ringWidth));
    }
    if (! scenic())
    {
        g.setColour (ink (Colours::disc));
        g.fillEllipse (juce::Rectangle<float> (s.disc * 2.0f, s.disc * 2.0f).withCentre (middle));
        if (Looks::now() == Look::dark) { g.setColour (ink (Colours::line)); g.drawEllipse (juce::Rectangle<float> (s.disc * 2.0f, s.disc * 2.0f).withCentre (middle).reduced (0.7f), 1.4f); }
    }
    g.setColour (ink (Colours::pointer));
    g.drawLine ({ middle.getPointOnCircumference (s.pointerIn, angleOf (place())), middle.getPointOnCircumference (s.pointerOut, angleOf (place())) }, s.pointerWidth);

    if (! g.clipRegionIntersects ({ 0, s.middle + (int) s.scaleOut + 2, s.width, s.height })) return;       // only the arc has moved
    const float room = (float) s.width;
    print (g, name, middle.x, middle.y + s.nameBase, letters (s.letter, s.nameWeight), ink (Colours::print), Align::centre, room);
    if (! isTyping())
        print (g, shownText(), middle.x, middle.y + s.valueBase, letters (s.letter), ink (active ? Colours::print : Colours::soft), Align::centre, room);
}

//==============================================================================
FineSetting::FineSetting (APVTS& state, const juce::String& paramID, const juce::String& printedName, Style s) : ValueControl (state, paramID, printedName), style (s) {}

juce::Rectangle<int> FineSetting::numberArea() const
{
    const int w = getWidth();
    switch (style)
    {
        case Style::row:     return { w - juce::jmin (90, w / 2), 0, juce::jmin (90, w / 2), 22 };
        case Style::stacked: return { 0, 17, w, 22 };
        case Style::cell:    return { 0, 0, w, 22 };
        case Style::swing:   return { w - 54, (getHeight() - 20) / 2, 54, 20 };
    }
    return {};
}

void FineSetting::paint (juce::Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight();
    const bool active = isActive();
    if (active) { g.setColour (Colours::raised.withAlpha (0.55f)); g.fillRect (getLocalBounds()); }

    if (style == Style::swing)                                 // a bar from the middle: left of it less, right of it more
    {
        const float x0 = 0.0f, x1 = w - 62.0f, middle = x0 + (x1 - x0) * home(), y = h * 0.5f, x = x0 + (x1 - x0) * place();
        hairline (g, x0, x1, y, ink (Colours::line));
        g.setColour (ink (Colours::soft));
        g.fillRect (middle - 0.75f, y - 5.0f, 1.5f, 10.0f);
        g.setColour (ink (Colours::print));
        g.fillRect (juce::jmin (middle, x), y - 2.5f, std::abs (x - middle), 5.0f);
        if (! isTyping()) print (g, shownText(), w - 8.0f, y + 5.5f, letters (Size::small, Weight::medium), ink (Colours::print), Align::right);
        return;
    }

    const bool under = style == Style::stacked;
    const float valueBase = under ? 33.0f : 16.0f, line = under ? 41.0f : 24.0f;
    if (style != Style::cell) print (g, name, 0.0f, under ? 13.0f : 16.0f, letters (Size::small), ink (Colours::soft));
    if (! isTyping()) print (g, shownText(), under ? 0.0f : w, valueBase, letters (Size::body, Weight::medium), ink (Colours::print), under ? Align::left : Align::right, w);
    hairline (g, 0.0f, w, line, ink (active ? Colours::soft : Colours::line));
    g.setColour (ink (Colours::print));
    g.fillRect (place() * (w - 4.0f), line - 3.0f, 4.0f, 6.0f);
}

//==============================================================================
Choice::Choice (APVTS& state, const juce::String& paramID, const juce::String& printedName, const juce::StringArray& words) : name (printedName)
{
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramID)))
        for (int i = 0; i < p->choices.size(); ++i)
            box.addItem (i < words.size() ? words[i] : inWords (p->choices[i]), i + 1);
    box.setTitle (name.isNotEmpty() ? name : state.getParameter (paramID)->getName (64));
    addAndMakeVisible (box);
    attachment = std::make_unique<APVTS::ComboBoxAttachment> (state, paramID, box);
    box.setMenuParameter (state.getParameter (paramID));
}

Choice::Choice (const juce::String& printedName, const juce::StringArray& words) : name (printedName)
{
    box.addItemList (words, 1);
    box.setTitle (name);
    addAndMakeVisible (box);
}

void Choice::setBare()
{
    box.setColour (juce::ComboBox::backgroundColourId, juce::Colours::transparentBlack);
    box.lookAndFeelChanged();                                  // (its letters are smaller there)
}

void Choice::setFirstSoft (std::function<void()> onChange)
{
    const auto show = [this] { box.setColour (juce::ComboBox::textColourId, box.getSelectedItemIndex() == 0 ? Colours::soft : Colours::print); };
    show();
    box.onChange = [show, onChange] { show(); if (onChange) onChange(); };
}

void Choice::paint (juce::Graphics& g)
{
    print (g, name, 0.0f, 13.0f, letters (Size::small), Colours::soft, Align::left, (float) getWidth());
}

//==============================================================================
Lamp::Lamp (APVTS& state, const juce::String& paramID, const juce::String& word, Size s) : size (s)
{
    setButtonText (word);
    attachment = std::make_unique<APVTS::ButtonAttachment> (state, paramID, *this);
    setMenuParameter (state.getParameter (paramID));
}

Lamp::Lamp (const juce::String& word, Size s) : size (s) { setButtonText (word); setClickingTogglesState (true); }

static Weight lampWeight (Size s) { return s == Size::title ? Weight::semibold : Weight::regular; }

int Lamp::bestWidth() const { return 24 + (int) std::ceil (widthOf (getButtonText(), letters (size, lampWeight (size)))); }

void Lamp::paintButton (juce::Graphics& g, bool over, bool)
{
    const float y = (float) getHeight() * 0.5f;
    const auto font = letters (size, lampWeight (size));
    lamp (g, { 7.5f, y }, getToggleState(), over);
    print (g, getButtonText(), 22.0f, y + font.getHeightInPoints() * 0.35f, font, Colours::print);
}

//==============================================================================
WordButton::WordButton (const juce::String& word, Kind k, Size s) : juce::Button (word), kind (k), size (s)
{
    setButtonText (word);
    if (kind == Kind::page) setClickingTogglesState (true);
}

int WordButton::bestWidth() const { return 24 + (int) std::ceil (widthOf (getButtonText(), letters (size, Weight::semibold))); }

void WordButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const bool shown = getToggleState();
    const auto under = ! isEnabled() ? juce::Colours::transparentBlack
                       : kind == Kind::careful && (over || down || shown) ? Colours::careful
                       : shown ? Colours::raised
                       : over || down ? (kind == Kind::page ? Colours::well : Colours::raised)
                       : kind == Kind::field ? Colours::well : juce::Colours::transparentBlack;
    if (shown && isEnabled() && kind != Kind::careful) picked (g, getLocalBounds());
    else { g.setColour (under); g.fillRect (getLocalBounds()); }
    const auto font = letters (size, shown ? Weight::semibold : Weight::medium);
    const float w = (float) getWidth(), x = align == Align::left ? 10.0f : align == Align::right ? w - 10.0f : w * 0.5f;
    print (g, getButtonText(), x, (float) getHeight() * 0.5f + font.getHeightInPoints() * 0.35f, font,
           ! isEnabled() ? Colours::line : kind == Kind::page && ! shown && ! over ? Colours::soft : Colours::print, align, (float) getWidth());
}

//==============================================================================
MidiDragButton::MidiDragButton (std::function<Music()> made) : WordButton ("Drag as MIDI"), make (std::move (made))
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void MidiDragButton::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6) return;
    const auto music = make();
    if (music.bytes.empty()) return;
    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Jousimies MIDI").getChildFile (juce::File::createLegalFileName (music.name) + ".mid");
    file.getParentDirectory().createDirectory();
    if (! file.replaceWithData (music.bytes.data(), music.bytes.size())) return;
    dragging = true;
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this, [this] { dragging = false; });
}

//==============================================================================
PhrasePicker::PhrasePicker (APVTS& s)
    : state (s), param (*s.getParameter (ParamIDs::bowPhrase)),
      attachment (param, [this] (float v) { current = juce::jlimit (0, dsp::kNumBowPhrases - 1, juce::roundToInt (v)); repaint(); })
{
    attachment.sendInitialUpdate();
    setTitle ("Phrase");
}

void PhrasePicker::setPlayed (float part)
{
    if (std::abs (part - played) < 0.002f) return;
    played = part;
    repaint (0, getHeight() - 3, getWidth(), 3);
}

void PhrasePicker::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds();
    g.fillAll (Colours::well);
    if (isMouseOver())                                         // the part a click would use
    {
        const int x = getMouseXYRelative().x;
        g.setColour (Colours::raised);
        g.fillRect (x < arrow ? r.withWidth (arrow) : x >= r.getWidth() - arrow ? r.withLeft (r.getWidth() - arrow) : r.reduced (arrow, 0));
    }
    const float y = (float) r.getHeight() * 0.5f;
    chevron (g, { (float) arrow * 0.5f, y }, 6.0f, Towards::left, Colours::print, 2.0f);
    chevron (g, { (float) r.getWidth() - (float) arrow * 0.5f, y }, 6.0f, Towards::right, Colours::print, 2.0f);
    print (g, dsp::kBowPhrases[current].name, (float) r.getWidth() * 0.5f, y + 6.0f, letters (Size::body), Colours::print, Align::centre, (float) (r.getWidth() - 2 * arrow - 8));
    if (played >= 0.0f)
    {
        g.setColour (Colours::gold);
        g.fillRect (0.0f, (float) r.getHeight() - 3.0f, (float) r.getWidth() * juce::jmin (1.0f, played), 3.0f);
    }
}

void PhrasePicker::step (int delta)
{
    setParameterValue (state, ParamIDs::bowPhrase, (float) ((current + delta + dsp::kNumBowPhrases) % dsp::kNumBowPhrases));
}

void PhrasePicker::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())                 showParameterMenu (*this, param);
    else if (e.x < arrow)                     step (-1);
    else if (e.x >= getWidth() - arrow)       step (1);
    else                                      showMenu();
}

void PhrasePicker::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (std::abs (wheel.deltaY) > 0.0f) step (wheel.deltaY > 0.0f ? -1 : 1);
}

void PhrasePicker::showMenu()
{
    juce::PopupMenu menu;
    for (int genre = 0; genre < dsp::kBowGenres; ++genre)
    {
        juce::PopupMenu byGenre;
        bool genreTicked = false;
        for (int role = 0; role < dsp::kBowRoles; ++role)
        {
            juce::PopupMenu byRole;
            bool roleTicked = false;
            for (int i = 0; i < dsp::kNumBowPhrases; ++i)
            {
                const auto& info = dsp::kBowPhrases[i];
                if (info.genre != genre || info.role != role) continue;
                juce::PopupMenu::Item item (info.name);
                item.setID (i + 1).setTicked (i == current);
                item.shortcutKeyDescription = juce::String (dsp::kBowMoodNames[info.mood]);      // printed at the right
                byRole.addItem (std::move (item));
                roleTicked = roleTicked || i == current;
            }
            byGenre.addSubMenu (dsp::kBowRoleNames[role], byRole, true, nullptr, roleTicked);
            genreTicked = genreTicked || roleTicked;
        }
        menu.addSubMenu (dsp::kBowGenreNames[genre], byGenre, true, nullptr, genreTicked);
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                        [safe = juce::Component::SafePointer<PhrasePicker> (this)] (int id)
                        {
                            if (id > 0 && safe != nullptr)
                                setParameterValue (safe->state, ParamIDs::bowPhrase, (float) (id - 1));
                        });
}

//==============================================================================
TextField::TextField (const juce::String& hint, bool isSearch)
{
    setFont (letters (Size::body));
    setIndents (8, 3);
    setTextToShowWhenEmpty (hint, Colours::soft);
    setSelectAllWhenFocused (true);
    if (isSearch) onEscapeKey = [this] { clear(); giveAwayKeyboardFocus(); };
}

//==============================================================================
RowList::RowList (int rowHeight, bool standsOnPanel, int itemsAcross) : onPanel (standsOnPanel), across (itemsAcross)
{
    if (onPanel) box.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    box.setModel (this);
    box.setRowHeight (rowHeight);
    box.setWantsKeyboardFocus (true);
    box.addMouseListener (this, true);
    if (across > 1) box.addKeyListener (this);
    addAndMakeVisible (box);
    addChildComponent (showAll);
    showAll.onClick = [this] { if (onShowAll) onShowAll(); };
}

void RowList::setShown (std::vector<int> items)
{
    shown = std::move (items);
    box.updateContent();
    box.setVisible (! shown.empty());
    showAll.setVisible (shown.empty());
    lastSeen = -2;
    refresh();
    if (placeOf (current()) < 0) box.setVerticalPosition (0.0);  // the item in use is not in this list: start at its top
    box.repaint();
}

void RowList::step (int delta)
{
    if (shown.empty()) return;
    const int n = numShown(), at = placeOf (current());
    if (delta == 0)  pick (at < 0 || n < 2 ? juce::Random::getSystemRandom().nextInt (n) : (at + 1 + juce::Random::getSystemRandom().nextInt (n - 1)) % n);
    else if (at < 0) pick (delta > 0 ? 0 : n - 1);
    else             pick ((at + delta + n) % n);
    lastSeen = -2;
    refresh();
}

void RowList::refresh()
{
    const int now = current();
    if (now == lastSeen) return;
    lastSeen = now;
    const int at = placeOf (now);
    if (at >= 0) { box.selectRow (at / across, false, true); box.scrollToEnsureRowIsOnscreen (at / across); }
    else         box.deselectAllRows();
    box.repaint();
}

int RowList::placeOf (int item) const
{
    const auto it = std::find (shown.begin(), shown.end(), item);
    return it != shown.end() ? (int) (it - shown.begin()) : -1;
}

void RowList::pick (int place)
{
    if (! juce::isPositiveAndBelow (place, numShown()) || shown[(size_t) place] == current()) return;
    choose (shown[(size_t) place]);
    lastSeen = current();
    box.repaint();
}

/** A click tells where in the row it was. The arrow keys only move the selection. */
void RowList::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    const int column = juce::jlimit (0, across - 1, e.x / cellWidth()), place = row * across + column;
    if (! juce::isPositiveAndBelow (place, numShown())) return;
    if (! clickedInside (shown[(size_t) place], e.getPosition().translated (-column * cellWidth(), 0))) { pick (place); return; }
    if (const int back = placeOf (current()); back >= 0) box.selectRow (back / across, true, true); else box.deselectAllRows();
    box.repaint();
}

void RowList::selectedRowsChanged (int row)
{
    if (across == 1 && ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) pick (row);
}

/** With more than one item in a row the list box itself, which knows only rows, is not asked. */
bool RowList::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    using K = juce::KeyPress;
    const int page = juce::jmax (1, box.getNumRowsOnScreen() - 1) * across, at = placeOf (current()), last = numShown() - 1;
    int to = at;
    if      (key == K::upKey || key == K::leftKey)    to = at < 0 ? last : at - 1;
    else if (key == K::downKey || key == K::rightKey) to = at + 1;
    else if (key == K::pageUpKey)                     to = at - page;
    else if (key == K::pageDownKey)                   to = at + page;
    else if (key == K::homeKey)                       to = 0;
    else if (key == K::endKey)                        to = last;
    else return false;
    pick (juce::jlimit (0, juce::jmax (0, last), to));
    lastSeen = -2;
    refresh();
    return true;
}

juce::String RowList::getNameForRow (int row)
{
    juce::StringArray names;
    for (int i = row * across; i < juce::jmin (numShown(), (row + 1) * across); ++i) names.add (nameOf (shown[(size_t) i]));
    names.removeEmptyStrings();
    return names.isEmpty() ? juce::ListBoxModel::getNameForRow (row) : names.joinIntoString (", ");
}

void RowList::followMouse()
{
    const auto at = box.getMouseXYRelative();
    const int row = box.isMouseOver (true) ? box.getRowContainingPosition (at.x, at.y) : -1;
    const int now = row < 0 ? -1 : row * across + juce::jlimit (0, across - 1, at.x / cellWidth());
    if (now == pointed) return;
    if (pointed >= 0) box.repaintRow (pointed / across);
    if (row >= 0) box.repaintRow (row);
    pointed = now;
}

void RowList::paintListBoxItem (int row, juce::Graphics& g, int fullWidth, int height, bool)
{
    const int width = across == 1 ? fullWidth : cellWidth();
    for (int column = 0; column < across; ++column)
    {
        const int place = row * across + column;
        if (! juce::isPositiveAndBelow (place, numShown())) return;
        const juce::Graphics::ScopedSaveState cell (g);
        g.setOrigin (column * width, 0);
        const int item = shown[(size_t) place];
        const bool lit = isLit (item), isPointedAt = place == pointed;
        if (lit || isPointedAt || (row % 2 == 1 && ! onPanel))
        {
            g.setColour (lit ? Colours::raised : isPointedAt ? Colours::raised.withAlpha (0.55f) : Colours::stripe);
            g.fillRect (0, 0, width, height);
            if (lit && ! scenic()) { g.setColour (Colours::print); g.fillRect (0, 0, 4, height); }
        }
        paintItem (g, item, (float) width, (float) height, lit, isPointedAt);
    }
}

void RowList::paint (juce::Graphics& g)
{
    if (! onPanel) g.fillAll (Colours::well);
    if (shown.empty()) print (g, "Nothing matches", (float) getWidth() * 0.5f, (float) getHeight() * 0.5f - 16.0f, letters (Size::body), Colours::soft, Align::centre);
}

void RowList::resized()
{
    box.setBounds (getLocalBounds());
    showAll.setBounds (juce::Rectangle<int> (showAll.bestWidth(), Grid::field).withCentre ({ getWidth() / 2, getHeight() / 2 + 12 }));
}

//==============================================================================
void Page::paint (juce::Graphics& g)
{
    for (auto& s : sections)
    {
        if (! g.clipRegionIntersects ({ s.x, s.y - 2, s.width, 36 })) continue;
        if (! scenic()) hairline (g, (float) s.x, (float) (s.x + s.width), (float) s.y, Colours::print);
        print (g, s.name, (float) s.x, (float) s.y + 25.0f, letters (Size::title, Weight::semibold), Colours::print, Align::left, (float) s.width);
    }
    for (auto& w : words)
        if (g.clipRegionIntersects (w.area))
            print (g, w.text, w.at.x, w.at.y, w.font, dimmed ? w.colour.withMultipliedAlpha (dimming()) : w.colour, w.align);
}

void Page::nameSection (int which, const juce::String& name)
{
    auto& s = sections[(size_t) which];
    if (s.name == name) return;
    s.name = name;
    repaint (s.x, s.y, s.width, 36);
}

void Page::word (int x, int baseline, const juce::String& text, Align align, juce::Font font, juce::Colour colour)
{
    const int width = (int) std::ceil (widthOf (text, font)) + 2, height = (int) std::ceil (font.getHeight());
    const int left = align == Align::left ? x : align == Align::right ? x - width : x - width / 2;
    words.push_back ({ { (float) x, (float) baseline }, text, align, font, colour, { left, baseline - (int) font.getAscent(), width, height } });
}

void Page::setDimmed (bool shouldBeDimmed)
{
    if (dimmed == shouldBeDimmed) return;
    dimmed = shouldBeDimmed;
    for (auto& w : words) repaint (w.area);
    for (auto& c : owned) grey (*c, dimmed);
}

void grey (juce::Component& c, bool shouldBeGrey)
{
    if (auto* value = dynamic_cast<ValueControl*> (&c))  value->setDimmed (shouldBeGrey);
    else if (auto* page = dynamic_cast<Page*> (&c))      page->setDimmed (shouldBeGrey);
    else                                                  c.setAlpha (shouldBeGrey ? dimming() : 1.0f);
}

Knob& Page::knob (APVTS& state, int x, int y, const juce::String& paramID, const juce::String& name, const juce::String& tip, Knob::Rank rank)
{
    auto& k = add<Knob> (Knob::around (x, y, rank), state, paramID, name, rank);
    k.setTooltip (tip);
    return k;
}

FineSetting& Page::fine (APVTS& state, juce::Rectangle<int> place, const juce::String& paramID, const juce::String& name, const juce::String& tip, FineSetting::Style style)
{
    auto& f = add<FineSetting> (place, state, paramID, name, style);
    f.setTooltip (tip);
    return f;
}

Choice& Page::choice (APVTS& state, int x, int y, int width, const juce::String& paramID, const juce::String& name, const juce::String& tip, const juce::StringArray& words)
{
    auto& c = add<Choice> ({ x, y, width, name.isEmpty() ? Grid::field : Grid::named }, state, paramID, name, words);
    c.setTooltip (tip);
    return c;
}

Lamp& Page::lamp (APVTS& state, int x, int y, const juce::String& paramID, const juce::String& word, const juce::String& tip, Size size)
{
    auto& l = add<Lamp> ({ x, y, 10, 28 }, state, paramID, word, size);
    l.setSize (l.bestWidth(), 28);
    l.setTooltip (tip);
    return l;
}

} // namespace jousimies
