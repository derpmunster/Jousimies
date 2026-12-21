/*
  ==============================================================================
    Jousimies - PluginEditor.cpp
  ==============================================================================
*/
#include "PluginEditor.h"

namespace jousimies
{

//==============================================================================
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

    if (menu.getNumItems() > 0) menu.addSeparator();
    menu.addItem ("Reset " + parameter.getName (64) + " to default", [&parameter]
    {
        parameter.beginChangeGesture();
        parameter.setValueNotifyingHost (parameter.getDefaultValue());
        parameter.endChangeGesture();
    });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&control).withMousePosition());
}

//==============================================================================
Knob::Knob (APVTS& state, const juce::String& paramID, const juce::String& captionText, bool isLarge)
    : caption (captionText), large (isLarge)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 96, 16);   // click the read-out to type a value
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxTextColourId, Colours::dimText);
    addAndMakeVisible (slider);

    attachment = std::make_unique<APVTS::SliderAttachment> (state, paramID, slider);

    if (auto* p = state.getParameter (paramID))
    {
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        slider.setTooltip (p->getName (64) + " (double-click to reset, click the number to type, right-click for the menu)");
        slider.setMenuParameter (p);
    }
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (large ? 22 : 16);
    slider.setBounds (r);
}

void Knob::paint (juce::Graphics& g)
{
    g.setColour (Colours::text.withAlpha (large ? 0.95f : 0.8f));
    g.setFont (captionFont (large ? 14.0f : 11.0f, large));
    g.drawText (caption.toUpperCase(), getLocalBounds().removeFromTop (large ? 22 : 16), juce::Justification::centred);
}

//==============================================================================
NumberField::NumberField (APVTS& state, const juce::String& paramID, const juce::String& captionText)
    : param (*state.getParameter (paramID)), attachment (param, [this] (float) { repaint(); }, nullptr), caption (captionText)
{
    attachment.sendInitialUpdate();
    setTooltip (param.getName (64) + " (drag up or down, Shift for fine steps, double-click to type, Ctrl-click to reset)");
}

void NumberField::paint (juce::Graphics& g)
{
    g.setColour (Colours::text.withAlpha (0.8f));
    g.setFont (captionFont (11.0f));
    g.drawText (caption.toUpperCase(), getLocalBounds().removeFromTop (15), juce::Justification::centred);

    const auto r = box().toFloat().reduced (0.5f);
    g.setColour (Colours::background);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (dragging || isMouseOver() ? Colours::gold.withAlpha (0.7f) : Colours::panelEdge);
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
    // a thin bar along the bottom shows where the value sits in its range
    const float norm = param.getValue();
    g.setColour (Colours::gold.withAlpha (0.85f));
    g.fillRect (r.getX() + 2.0f, r.getBottom() - 3.0f, (r.getWidth() - 4.0f) * norm, 2.0f);
    if (editor == nullptr)
    {
        g.setColour (Colours::text);
        g.setFont (Fonts::text (13.0f, true));
        g.drawText (param.getCurrentValueAsText(), box().reduced (3, 0), juce::Justification::centred);
    }
}

void NumberField::mouseDown (const juce::MouseEvent& e)
{
    menuClick = e.mods.isPopupMenu();
    if (menuClick) { showParameterMenu (*this, param); return; }
    if (e.mods.isCommandDown())
    {
        attachment.setValueAsCompleteGesture (param.convertFrom0to1 (param.getDefaultValue()));
        menuClick = true;   // nothing more to do with this click
        return;
    }
    startValue = param.getValue();
    dragging = true;
    attachment.beginGesture();
    repaint();
}

void NumberField::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    const float travel = (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY());
    const float norm = juce::jlimit (0.0f, 1.0f, startValue + travel / (e.mods.isShiftDown() ? 1600.0f : 240.0f));
    attachment.setValueAsPartOfGesture (param.convertFrom0to1 (norm));
}

void NumberField::mouseUp (const juce::MouseEvent&)
{
    if (dragging) attachment.endGesture();
    dragging = menuClick = false;
    repaint();
}

void NumberField::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const float step = (e.mods.isShiftDown() ? 0.002f : 0.01f) * (wheel.deltaY >= 0.0f ? 1.0f : -1.0f);
    if (std::abs (wheel.deltaY) > 0.0f)
        attachment.setValueAsCompleteGesture (param.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, param.getValue() + step)));
}

void NumberField::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || editor != nullptr) return;
    if (dragging) { attachment.endGesture(); dragging = false; }
    editor = std::make_unique<juce::TextEditor>();
    editor->setFont (Fonts::text (13.0f, true));
    editor->setJustification (juce::Justification::centred);
    editor->setText (param.getCurrentValueAsText(), false);
    editor->setBounds (box());
    addAndMakeVisible (*editor);
    editor->selectAll();
    editor->grabKeyboardFocus();
    editor->onReturnKey = [this] { closeEditor (true); };
    editor->onEscapeKey = [this] { closeEditor (false); };
    editor->onFocusLost = [this] { closeEditor (true); };
    repaint();
}

void NumberField::closeEditor (bool keep)
{
    if (editor == nullptr) return;
    auto closing = std::move (editor);          // the callbacks below can come back here
    removeChildComponent (closing.get());
    if (keep && closing->getText().trim().isNotEmpty())
        attachment.setValueAsCompleteGesture (param.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, param.getValueForText (closing->getText()))));
    juce::MessageManager::callAsync ([old = std::shared_ptr<juce::TextEditor> (std::move (closing))] {});   // not inside its own callback
    repaint();
}

//==============================================================================
ChoiceBox::ChoiceBox (APVTS& state, const juce::String& paramID, const juce::String& captionText) : caption (captionText)
{
    styleCombo (box);
    addAndMakeVisible (box);
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramID)))
        box.addItemList (p->choices, 1);
    attachment = std::make_unique<APVTS::ComboBoxAttachment> (state, paramID, box);
    box.setMenuParameter (state.getParameter (paramID));
}

void ChoiceBox::resized()
{
    auto r = getLocalBounds();
    if (caption.isNotEmpty()) r.removeFromTop (15);
    box.setBounds (r);
}

void ChoiceBox::paint (juce::Graphics& g)
{
    if (caption.isEmpty()) return;
    g.setColour (Colours::text.withAlpha (0.8f));
    g.setFont (captionFont (11.0f));
    g.drawText (caption.toUpperCase(), getLocalBounds().removeFromTop (15), juce::Justification::centredLeft);
}

//==============================================================================
PhrasePicker::PhrasePicker (APVTS& s)
    : state (s), param (*s.getParameter (ParamIDs::bowPhrase)),
      attachment (param, [this] (float v) { current = juce::jlimit (0, dsp::kNumBowPhrases - 1, juce::roundToInt (v)); repaint(); })
{
    attachment.sendInitialUpdate();
    setTooltip ("The Bowshots phrase. Click the name for the whole library by genre and role, the arrows for the one before and after. "
                "The BOWSHOTS page has the browser with search");
}

void PhrasePicker::paint (juce::Graphics& g)
{
    g.setColour (Colours::text.withAlpha (0.8f));
    g.setFont (captionFont (11.0f));
    g.drawText ("PHRASE", getLocalBounds().removeFromTop (15), juce::Justification::centredLeft);

    auto r = box().toFloat().reduced (0.5f);
    g.setColour (Colours::background);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (Colours::panelEdge);
    g.drawRoundedRectangle (r, 3.0f, 1.0f);

    auto b = box();
    auto left = b.removeFromLeft (20).toFloat(), right = b.removeFromRight (20).toFloat();
    juce::Path arrows;
    arrows.addTriangle (left.getCentreX() + 3.0f, left.getCentreY() - 5.0f, left.getCentreX() + 3.0f, left.getCentreY() + 5.0f, left.getCentreX() - 3.5f, left.getCentreY());
    arrows.addTriangle (right.getCentreX() - 3.0f, right.getCentreY() - 5.0f, right.getCentreX() - 3.0f, right.getCentreY() + 5.0f, right.getCentreX() + 3.5f, right.getCentreY());
    g.setColour (Colours::gold);
    g.fillPath (arrows);

    const auto& info = dsp::kBowPhrases[current];
    g.setColour (Colours::text);
    g.setFont (Fonts::text (12.5f));
    g.drawText (info.name, b, juce::Justification::centred);
}

void PhrasePicker::step (int delta)
{
    setParameterValue (state, ParamIDs::bowPhrase, (float) ((current + delta + dsp::kNumBowPhrases) % dsp::kNumBowPhrases));
}

void PhrasePicker::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())                 { showParameterMenu (*this, param); return; }
    if (! box().contains (e.getPosition()))   return;
    if (e.x < 20)                             step (-1);
    else if (e.x >= getWidth() - 20)          step (1);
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
                byRole.addItem (i + 1, juce::String (info.name) + "    " + dsp::kBowMoodNames[info.mood], true, i == current);
                roleTicked = roleTicked || i == current;
            }
            byGenre.addSubMenu (dsp::kBowRoleNames[role], byRole, true, nullptr, roleTicked);
            genreTicked = genreTicked || roleTicked;
        }
        menu.addSubMenu (dsp::kBowGenreNames[genre], byGenre, true, nullptr, genreTicked);
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (box())),
                        [safe = juce::Component::SafePointer<PhrasePicker> (this)] (int id)
                        {
                            if (id > 0 && safe != nullptr)
                                setParameterValue (safe->state, ParamIDs::bowPhrase, (float) (id - 1));
                        });
}

//==============================================================================
Toggle::Toggle (APVTS& state, const juce::String& paramID, const juce::String& captionText)
{
    button.setButtonText (captionText);
    addAndMakeVisible (button);
    attachment = std::make_unique<APVTS::ButtonAttachment> (state, paramID, button);
    button.setMenuParameter (state.getParameter (paramID));
}

//==============================================================================
void Panel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (Colours::panel);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (Colours::panelEdge);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);

    // Title in gold with a short red-and-gold tick in front, like a jersey stripe.
    auto head = getLocalBounds().removeFromTop (22).reduced (10, 0).toFloat();
    g.setColour (Colours::red);
    g.fillRect (head.getX(), head.getCentreY() - 5.0f, 3.0f, 10.0f);
    g.setColour (Colours::gold);
    g.fillRect (head.getX() + 4.0f, head.getCentreY() - 5.0f, 3.0f, 10.0f);
    g.setFont (Fonts::caption (12.0f, true).withExtraKerningFactor (0.12f));
    g.drawText (title.toUpperCase(), head.withTrimmedLeft (12.0f).toNearestInt(), juce::Justification::centredLeft);
}

//==============================================================================
XYPad::XYPad (APVTS& s)
    : px (s.getParameter (ParamIDs::xyX)), py (s.getParameter (ParamIDs::xyY)), choirOn (s.getParameter (ParamIDs::choirOn))
{
    setTooltip ("X: Ensemble <-> Granular   Y: Strings <-> Choir (turn Choir on)   Double-click to centre");
    startTimerHz (30);
}

void XYPad::paint (juce::Graphics& g)
{
    const auto pad = padArea();
    g.setColour (Colours::background);
    g.fillRoundedRectangle (pad, 6.0f);

    // Faint "strings" grid, and the Sagittarius sign as a large decal behind it.
    g.setColour (Colours::panelEdge.withAlpha (0.7f));
    for (int i = 1; i < 8; ++i)
    {
        const float yy = pad.getY() + pad.getHeight() * (float) i / 8.0f;
        g.drawLine (pad.getX() + 6.0f, yy, pad.getRight() - 6.0f, yy, 0.6f);
    }
    {
        const float side = juce::jmin (pad.getWidth(), pad.getHeight()) * 0.62f;
        const auto decal = juce::Rectangle<float> (side, side).withCentre (pad.getCentre());
        drawSagittarius (g, decal, Colours::gold.withAlpha (0.07f), side * 0.075f);
        g.setColour (Colours::red.withAlpha (0.10f));
        g.drawEllipse (decal.expanded (side * 0.18f), 2.0f);
    }
    g.setColour (Colours::panelEdge);
    g.drawRoundedRectangle (pad, 6.0f, 1.0f);

    const float vx = px->getValue();
    const float vy = py->getValue();
    const bool choir = choirOn->getValue() > 0.5f;
    const juce::Point<float> dot (pad.getX() + vx * pad.getWidth(), pad.getBottom() - vy * pad.getHeight());

    g.setColour (Colours::gold.withAlpha (0.25f));
    g.drawLine (dot.x, pad.getY(), dot.x, pad.getBottom(), 1.0f);
    g.drawLine (pad.getX(), dot.y, pad.getRight(), dot.y, 1.0f);

    for (int i = 3; i >= 1; --i)
    {
        g.setColour (Colours::gold.withAlpha (0.12f * (float) (4 - i)));
        g.fillEllipse (juce::Rectangle<float> (14.0f * (float) i, 14.0f * (float) i).withCentre (dot));
    }
    g.setColour (Colours::gold);
    g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (dot));

    g.setFont (captionFont (10.5f, true));
    g.setColour (Colours::dimText);
    g.drawText (choir ? "CHOIR" : "CHOIR (TURN ON)", getLocalBounds().removeFromTop (18), juce::Justification::centred);
    g.drawText ("STRINGS", getLocalBounds().removeFromBottom (18), juce::Justification::centred);

    // Side labels, rotated to run along the pad edges.
    auto drawSide = [&] (const juce::String& text, float cx, float angle)
    {
        juce::Graphics::ScopedSaveState s (g);
        g.addTransform (juce::AffineTransform::rotation (angle, cx, pad.getCentreY()));
        g.drawText (text, juce::Rectangle<float> (200.0f, 16.0f).withCentre ({ cx, pad.getCentreY() }), juce::Justification::centred);
    };
    drawSide ("ENSEMBLE", pad.getX() - 10.0f, -juce::MathConstants<float>::halfPi);
    drawSide ("GRANULAR", pad.getRight() + 10.0f, juce::MathConstants<float>::halfPi);
}

void XYPad::mouseDown (const juce::MouseEvent& e)
{
    px->beginChangeGesture();
    py->beginChangeGesture();
    setFromMouse (e.position);
}

void XYPad::mouseDrag (const juce::MouseEvent& e) { setFromMouse (e.position); }

void XYPad::mouseUp (const juce::MouseEvent&)
{
    px->endChangeGesture();
    py->endChangeGesture();
}

void XYPad::mouseDoubleClick (const juce::MouseEvent&)
{
    for (auto* p : { px, py })
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (0.5f);
        p->endChangeGesture();
    }
}

void XYPad::setFromMouse (juce::Point<float> pos)
{
    const auto pad = padArea();
    px->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (pos.x - pad.getX()) / pad.getWidth()));
    py->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (pad.getBottom() - pos.y) / pad.getHeight()));
    repaint();
}

//==============================================================================
GateGrid::GateGrid (APVTS& s)
{
    for (int i = 0; i < dsp::kGateMaxSteps; ++i)
        steps[(size_t) i] = s.getParameter (ParamIDs::gateStep (i));
    numSteps = s.getParameter (ParamIDs::gateSteps);
    gateOn = s.getParameter (ParamIDs::gateOn);
    setTooltip ("Drag up/down to set each step's level");
}

void GateGrid::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Colours::background);
    g.fillRoundedRectangle (r, 4.0f);

    const int active = (int) std::lround (numSteps->convertFrom0to1 (numSteps->getValue()));
    const bool on = gateOn->getValue() > 0.5f;
    const float w = r.getWidth() / (float) dsp::kGateMaxSteps;

    for (int i = 0; i < dsp::kGateMaxSteps; ++i)
    {
        auto cell = juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()).reduced (2.0f, 3.0f);
        const float level = steps[(size_t) i]->getValue();
        const bool inRange = i < active;

        g.setColour (Colours::panelEdge.withAlpha (inRange ? 0.7f : 0.25f));
        g.fillRoundedRectangle (cell, 2.0f);

        auto bar = cell.withTrimmedTop (cell.getHeight() * (1.0f - level));
        juce::Colour c = (i % 4 == 0) ? Colours::red : Colours::gold;
        if (! inRange || ! on) c = Colours::dimText.withAlpha (i % 4 == 0 ? 0.55f : 0.4f);
        if (i == playingStep && on) c = Colours::text;
        g.setColour (c);
        g.fillRoundedRectangle (bar, 2.0f);
    }
}

void GateGrid::edit (juce::Point<float> pos)
{
    const float w = (float) getWidth() / (float) dsp::kGateMaxSteps;
    const int i = juce::jlimit (0, dsp::kGateMaxSteps - 1, (int) (pos.x / w));
    const float level = juce::jlimit (0.0f, 1.0f, 1.0f - pos.y / (float) getHeight());
    if (! inGesture[(size_t) i]) { steps[(size_t) i]->beginChangeGesture(); inGesture[(size_t) i] = true; }
    steps[(size_t) i]->setValueNotifyingHost (level);
    repaint();
}

void GateGrid::mouseDown (const juce::MouseEvent& e) { edit (e.position); }
void GateGrid::mouseDrag (const juce::MouseEvent& e) { edit (e.position); }
void GateGrid::mouseUp (const juce::MouseEvent&)
{
    for (int i = 0; i < dsp::kGateMaxSteps; ++i)
        if (inGesture[(size_t) i]) { steps[(size_t) i]->endChangeGesture(); inGesture[(size_t) i] = false; }
}

//==============================================================================
ModSlotRow::ModSlotRow (APVTS& s, int i) : index (i)
{
    for (auto* b : { &src, &dst })
    {
        styleCombo (*b);
        addAndMakeVisible (*b);
    }
    for (auto* n : dsp::kModSourceNames) src.addItem (n, src.getNumItems() + 1);
    for (auto* n : dsp::kModDestNames)   dst.addItem (n, dst.getNumItems() + 1);

    amount.setSliderStyle (juce::Slider::LinearBar);
    amount.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    amount.setColour (juce::Slider::trackColourId, Colours::gold.withAlpha (0.7f));
    amount.setColour (juce::Slider::backgroundColourId, Colours::background);
    amount.setDoubleClickReturnValue (true, 0.0);
    amount.setTooltip ("Modulation amount (double-click for 0)");
    addAndMakeVisible (amount);

    srcAtt = std::make_unique<APVTS::ComboBoxAttachment> (s, ParamIDs::modSrc (i), src);
    dstAtt = std::make_unique<APVTS::ComboBoxAttachment> (s, ParamIDs::modDst (i), dst);
    amtAtt = std::make_unique<APVTS::SliderAttachment>   (s, ParamIDs::modAmt (i), amount);
    src.setMenuParameter (s.getParameter (ParamIDs::modSrc (i)));
    dst.setMenuParameter (s.getParameter (ParamIDs::modDst (i)));
    amount.setMenuParameter (s.getParameter (ParamIDs::modAmt (i)));
}

void ModSlotRow::resized()
{
    auto r = getLocalBounds().reduced (0, 1);
    r.removeFromLeft (16);
    const int w = (r.getWidth() - 8) * 36 / 100;
    src.setBounds (r.removeFromLeft (w));
    r.removeFromLeft (4);
    dst.setBounds (r.removeFromLeft (w));
    r.removeFromLeft (4);
    amount.setBounds (r.reduced (0, 2));
}

void ModSlotRow::paint (juce::Graphics& g)
{
    g.setColour (Colours::dimText);
    g.setFont (captionFont (10.5f));
    g.drawText (juce::String (index + 1), getLocalBounds().removeFromLeft (14), juce::Justification::centred);
}

//==============================================================================
static int openWindows = 0;   // message thread only: every window shares one look-and-feel

JousimiesEditor::JousimiesEditor (JousimiesProcessor& p)
    : AudioProcessorEditor (p), processor (p), state (p.getState())
{
    if (openWindows++ == 0)   // the first open window: menus, tool tips and dialogs use the same look
        juce::LookAndFeel::setDefaultLookAndFeel (&lnf.get());
    setLookAndFeel (&lnf.get());
    addAndMakeVisible (canvas);
    using namespace ParamIDs;

    canvas.addAndMakeVisible (synthPage);
    synthPage.setInterceptsMouseClicks (false, true);

    pcNote.fill (-1);
    pcKeyboard = processor.isStandalone();
    if (pcKeyboard) setWantsKeyboardFocus (true);
    fxPage  = std::make_unique<FxPage> (processor);
    bowPage = std::make_unique<BowshotsPage> (processor);
    canvas.addChildComponent (*fxPage);
    canvas.addChildComponent (*bowPage);

    // ---- Hero knobs (the eight moves from the brief) ------------------------------
    const std::pair<const char*, const char*> heroes[] = {
        { ampAttack, "Attack" }, { ampRelease, "Release" }, { cutoff, "Cutoff" }, { ensMix, "Ensemble" },
        { granMix, "Granular" }, { drift, "Drift" }, { vowelMorph, "Vowel Morph" }, { saturation, "Saturation" }
    };
    for (auto& [id, name] : heroes)
    {
        heroKnobs.push_back (std::make_unique<Knob> (state, id, name, true));
        synthPage.addAndMakeVisible (*heroKnobs.back());
    }

    auto knobs = [this] (Panel& panel, std::initializer_list<std::pair<juce::String, const char*>> items)
    {
        for (auto& [id, name] : items)
            rows[&panel].push_back (&panel.add<Knob> (state, id, name, false));
    };

    // ---- Row A: XY pad, choir, granular --------------------------------------------
    xyPanel = &makePanel ("XY Pad");
    xyPad = &xyPanel->add<XYPad> (state);

    choirPanel = &makePanel ("Choir  (Engine C - formant)");
    rows[choirPanel].push_back (&choirPanel->add<Toggle> (state, choirOn, "CHOIR ON"));
    rows[choirPanel].push_back (&choirPanel->add<ChoiceBox> (state, vowelA, "Vowel A"));
    rows[choirPanel].push_back (&choirPanel->add<ChoiceBox> (state, vowelB, "Vowel B"));
    {
        auto& envBox = choirPanel->add<ChoiceBox> (state, vowelEnvSrc, "Vowel envelope");
        envBox.setTooltip ("An envelope opens the vowel from A towards B on every note: the filter envelope, the volume envelope or the mod envelope. Env Amt sets how far (left of the middle: from B back towards A)");
        rows[choirPanel].push_back (&envBox);
    }
    knobs (*choirPanel, { { vowelEnvAmt, "Env Amt" }, { vowelLfoRate, "Vowel LFO" }, { vowelLfoDepth, "LFO Depth" }, { choirVibrato, "Vibrato" },
                          { choirAir, "Air" }, { choirTone, "Tone" } });

    granPanel = &makePanel ("Granular  (Engine C - pad send)");
    knobs (*granPanel, { { grainSize, "Grain" }, { granPitch, "Pitch" }, { granDensity, "Density" }, { granSpread, "Drift" } });

    // ---- Row B: string engine + expression + master --------------------------------
    auto& osc = makePanel ("Oscillators");
    knobs (osc, { { detune, "Detune" }, { subLevel, "Sub" }, { sawLevel, "Saws" }, { velSens, "Velocity" } });
    auto& flt = makePanel ("Filter");
    knobs (flt, { { resonance, "Reso" }, { keyTrack, "Key Trk" }, { filterEnvAmt, "Env Amt" } });
    auto& ens = makePanel ("Ensemble");
    knobs (ens, { { ensRate, "Rate" }, { ensDepth, "Depth" } });
    auto& expr = makePanel ("Per-Note Expression");
    knobs (expr, { { bendRange, "Bend" }, { atCutoff, "AT>Cut" }, { atVibrato, "AT>Vib" }, { timbreCutoff, "Slide>Cut" }, { vibratoRate, "Vib Rate" } });
    auto& master = makePanel ("Master");
    knobs (master, { { spread, "Spread" }, { outputGain, "Output" } });
    rowB = { &osc, &flt, &ens, &expr, &master };

    // ---- The drawing column: envelopes and the Strings panel ------------------------
    envPanel = &makePanel ("Envelopes");
    envEditor = &envPanel->add<EnvelopeEditor> (processor);
    stringsPanel = &makePanel ("Strings  -  the instrument");
    stringsView = &stringsPanel->add<StringsPanel> (processor);

    // ---- Row C: modulation, gate, Bowshots -----------------------------------------
    for (int i = 0; i < 2; ++i)
    {
        lfoPanel[i] = &makePanel ("LFO " + juce::String (i + 1));
        auto& pnl = *lfoPanel[i];
        rows[&pnl].push_back (&pnl.add<ChoiceBox> (state, lfoShape (i), "Shape"));
        rows[&pnl].push_back (&pnl.add<Toggle> (state, lfoSync (i), "SYNC"));
        rows[&pnl].push_back (&pnl.add<ChoiceBox> (state, lfoDiv (i), "Sync Rate"));
        rows[&pnl].push_back (&pnl.add<Knob> (state, lfoRate (i), "Rate", false));
    }

    matrixPanel = &makePanel ("Mod Matrix  -  source / destination / amount");
    for (int i = 0; i < dsp::kNumModSlots; ++i)
        rows[matrixPanel].push_back (&matrixPanel->add<ModSlotRow> (state, i));

    gatePanel = &makePanel ("Trance Gate");
    rows[gatePanel].push_back (&gatePanel->add<Toggle> (state, gateOn, "GATE ON"));
    rows[gatePanel].push_back (&gatePanel->add<ChoiceBox> (state, gateDiv, ""));
    gatePatternBox = &gatePanel->add<juce::ComboBox>();
    styleCombo (*gatePatternBox);
    for (int i = 0; i < dsp::kNumGatePatterns; ++i)
        gatePatternBox->addItem (dsp::kGatePatterns[i].name, i + 1);
    gatePatternBox->addSeparator();
    gatePatternBox->addItem ("Randomise", dsp::kNumGatePatterns + 1);
    gatePatternBox->setTextWhenNothingSelected ("Pattern...");
    gatePatternBox->setTooltip ("Load a gate pattern into the steps (then edit it freely)");
    gatePatternBox->onChange = [this]
    {
        const int id = gatePatternBox->getSelectedId();
        if (id > 0) applyGatePattern (id - 1);
        gatePatternBox->setSelectedId (0, juce::dontSendNotification);
    };
    gateGrid = &gatePanel->add<GateGrid> (state);
    knobs (*gatePanel, { { gateSteps, "Steps" }, { gateLength, "Length" }, { gateSwing, "Swing" },
                         { gateDepth, "Depth" }, { gateAttack, "Attack" }, { gateRelease, "Release" } });

    bowPanel = &makePanel ("Bowshots");
    auto& bowOnToggle   = bowPanel->add<Toggle> (state, bowOn, "ON");
    auto& bowHoldToggle = bowPanel->add<Toggle> (state, bowLatch, "HOLD");
    rows[bowPanel].push_back (&bowOnToggle);
    rows[bowPanel].push_back (&bowHoldToggle);
    rows[bowPanel].push_back (&bowPanel->add<PhrasePicker> (state));
    rows[bowPanel].push_back (&bowPanel->add<ChoiceBox> (state, bowRate, "Speed"));
    knobs (*bowPanel, { { bowSwell, "Swell" }, { bowLegato, "Length" }, { bowOctave, "Octave" } });
    // On: a key you hold plays the phrase. Play / Pause / Stop for trying a phrase out are on the BOWSHOTS page.
    bowOnToggle.setTooltip ("On: a key you hold plays the phrase in that key's chord, and letting go stops it. Off: keys play the synth as usual");
    bowHoldToggle.setTooltip ("Hold: the phrase keeps playing after you let go, until the next chord or Stop on the BOWSHOTS page");

    rowC = { lfoPanel[0], lfoPanel[1], matrixPanel, gatePanel, bowPanel };

    // ---- Header -------------------------------------------------------------------
    canvas.addAndMakeVisible (presetBox);
    presetBox.setJustificationType (juce::Justification::centred);
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0 && idx != processor.getPresetManager().getCurrentIndex())
            processor.getPresetManager().loadPreset (idx);
    };

    for (auto* b : { &prevButton, &nextButton, &saveButton, &panicButton })
        canvas.addAndMakeVisible (*b);

    prevButton.onClick  = [this] { stepPreset (-1); };
    nextButton.onClick  = [this] { stepPreset (+1); };
    saveButton.onClick  = [this] { savePresetDialog(); };
    panicButton.onClick = [this] { processor.requestPanic(); };
    panicButton.setColour (juce::TextButton::buttonColourId, Colours::red.darker (0.45f));
    panicButton.setTooltip ("Stop all sound immediately");

    canvas.addAndMakeVisible (mpeToggle);
    mpeToggle.setTooltip ("MPE: per-note pitch bend (+/-48 st), pressure and slide on channels 2-16");
    mpeAttachment = std::make_unique<APVTS::ButtonAttachment> (state, mpeEnabled, mpeToggle);
    mpeToggle.setMenuParameter (state.getParameter (mpeEnabled));

    canvas.addAndMakeVisible (voiceLabel);
    voiceLabel.setJustificationType (juce::Justification::centredRight);
    voiceLabel.setColour (juce::Label::textColourId, Colours::dimText);

    refreshPresetList();

    // ---- Page tabs ----------------------------------------------------------------
    for (auto* t : { &tabSynth, &tabFx, &tabBow })
    {
        canvas.addAndMakeVisible (*t);
        t->setClickingTogglesState (true);
        t->setRadioGroupId (0x7AB5);
        t->getProperties().set ("display", true);   // the panel typeface (see the look-and-feel)
    }
    tabSynth.setTooltip ("Strings, choir, granular, modulation, trance gate");
    tabFx.setTooltip ("Distortion, phaser, chorus, delay, reverb, EQ and compressor, in any order");
    tabBow.setTooltip ("Bowshots: swells, progressions and harmonic sequences in the key you hold, in time with the song. Switch it on and hold a key, or try a phrase out with Play here");
    tabSynth.onClick = [this] { showPage (0); };
    tabFx.onClick    = [this] { showPage (1); };
    tabBow.onClick   = [this] { showPage (2); };
    showPage (0);

    // ---- Resizing -----------------------------------------------------------------
    setResizable (true, true);
    setResizeLimits (kDesignWidth / 2, kDesignHeight / 2, kDesignWidth * 2, kDesignHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) kDesignWidth / (double) kDesignHeight);
    setSize (kDesignWidth * 4 / 5, kDesignHeight * 4 / 5);

    startTimerHz (15);
}

//==============================================================================
// The computer keyboard (standalone app).
// (No ; and / as in FL Studio: on a Finnish or German keyboard they are Shift + another note key.)
const std::array<JousimiesEditor::PcKey, 32> JousimiesEditor::kPcKeys = { {
    { 'Z', 0 }, { 'S', 1 }, { 'X', 2 }, { 'D', 3 }, { 'C', 4 }, { 'V', 5 }, { 'G', 6 }, { 'B', 7 }, { 'H', 8 }, { 'N', 9 }, { 'J', 10 }, { 'M', 11 },
    { ',', 12 }, { 'L', 13 }, { '.', 14 },
    { 'Q', 12 }, { '2', 13 }, { 'W', 14 }, { '3', 15 }, { 'E', 16 }, { 'R', 17 }, { '5', 18 }, { 'T', 19 }, { '6', 20 }, { 'Y', 21 }, { '7', 22 }, { 'U', 23 },
    { 'I', 24 }, { '9', 25 }, { 'O', 26 }, { '0', 27 }, { 'P', 28 }
} };

bool JousimiesEditor::keyPressed (const juce::KeyPress& key)
{
    if (! pcKeyboard) return false;
    if (key == juce::KeyPress::pageUpKey || key == juce::KeyPress::pageDownKey)
    {
        releasePcKeys();
        pcOctave = juce::jlimit (0, 7, pcOctave + (key == juce::KeyPress::pageUpKey ? 1 : -1));
        return true;
    }
    const auto mods = key.getModifiers();
    if (mods.isCommandDown() || mods.isCtrlDown() || mods.isAltDown()) return false;
    for (auto& k : kPcKeys)
        if (key.getKeyCode() == k.keyCode || key.getKeyCode() == juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) k.keyCode))
            return true;   // a note key: keyStateChanged plays it, and nothing else should act on it
    return false;
}

bool JousimiesEditor::keyStateChanged (bool)
{
    if (! pcKeyboard) return false;
    const auto mods = juce::ModifierKeys::getCurrentModifiers();
    const bool blocked = mods.isCommandDown() || mods.isCtrlDown() || mods.isAltDown();
    bool used = false;
    auto& keys = processor.getKeyboardState();
    for (size_t i = 0; i < kPcKeys.size(); ++i)
    {
        const bool down = ! blocked && juce::KeyPress::isKeyCurrentlyDown (kPcKeys[i].keyCode);
        if (down == (pcNote[i] >= 0)) continue;
        used = true;
        if (down)
        {
            const int note = 12 * (pcOctave + 1) + kPcKeys[i].semitone;
            if (note > 127) continue;
            pcNote[i] = note;
            keys.noteOn (1, note, 0.8f);
        }
        else
        {
            keys.noteOff (1, pcNote[i], 0.5f);
            pcNote[i] = -1;
        }
    }
    return used;
}

void JousimiesEditor::releasePcKeys()
{
    for (auto& n : pcNote)
        if (n >= 0) { processor.getKeyboardState().noteOff (1, n, 0.5f); n = -1; }
}

void JousimiesEditor::focusOfChildComponentChanged (FocusChangeType)
{
    if (pcKeyboard && ! hasKeyboardFocus (true)) releasePcKeys();   // no note hangs when the window loses the keyboard
}

void JousimiesEditor::visibilityChanged()
{
    if (pcKeyboard && isShowing()) grabKeyboardFocus();
}

JousimiesEditor::~JousimiesEditor()
{
    releasePcKeys();
    setLookAndFeel (nullptr);
    if (--openWindows == 0)   // the last window closes
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

Panel& JousimiesEditor::makePanel (const juce::String& title)
{
    panels.push_back (std::make_unique<Panel> (title));
    synthPage.addAndMakeVisible (*panels.back());
    return *panels.back();
}

void JousimiesEditor::showPage (int page)
{
    synthPage.setVisible (page == 0);
    fxPage->setVisible (page == 1);
    bowPage->setVisible (page == 2);
    tabSynth.setToggleState (page == 0, juce::dontSendNotification);
    tabFx.setToggleState (page == 1, juce::dontSendNotification);
    tabBow.setToggleState (page == 2, juce::dontSendNotification);
}

void JousimiesEditor::paint (juce::Graphics& g)
{
    g.fillAll (Colours::background);
}

void JousimiesEditor::resized()
{
    const float scale = juce::jmin ((float) getWidth() / (float) kDesignWidth, (float) getHeight() / (float) kDesignHeight);
    canvas.setBounds (0, 0, kDesignWidth, kDesignHeight);
    canvas.setTransform (juce::AffineTransform::scale (scale));
}

//==============================================================================
void JousimiesEditor::paintCanvas (juce::Graphics& g)
{
    g.fillAll (Colours::background);

    // ---- Header band: team navy, with a red and a gold stripe under it ----------------
    const float W = (float) kDesignWidth;
    g.setGradientFill (juce::ColourGradient (Colours::header, 0.0f, 0.0f, Colours::background, 0.0f, 74.0f, false));
    g.fillRect (0.0f, 0.0f, W, 74.0f);
    g.setColour (Colours::red);
    g.fillRect (0.0f, 74.0f, W, 3.0f);
    g.setColour (Colours::gold);
    g.fillRect (0.0f, 78.0f, W, 2.0f);

    // ---- Logo: the Sagittarius badge ("jousimies" = the archer, Sagittarius) ---------
    const auto badge = juce::Rectangle<float> (20.0f, 9.0f, 58.0f, 58.0f);
    g.setColour (Colours::navy);
    g.fillEllipse (badge);
    g.setColour (Colours::gold);
    g.drawEllipse (badge.reduced (1.5f), 3.0f);
    g.setColour (Colours::red);
    g.drawEllipse (badge.reduced (5.5f), 1.5f);
    drawSagittarius (g, badge.reduced (17.0f), Colours::text, 4.0f);

    g.setColour (Colours::text);
    g.setFont (Fonts::display (30.0f).withExtraKerningFactor (0.1f));
    g.drawText ("JOUSIMIES", juce::Rectangle<int> (92, 8, 420, 40), juce::Justification::centredLeft);
    g.setColour (Colours::gold);
    g.setFont (Fonts::caption (12.0f, true).withExtraKerningFactor (0.14f));
    g.drawText ("STRINGS  /  PADS  /  CHOIR", juce::Rectangle<int> (94, 48, 200, 16), juce::Justification::centredLeft);

    g.setColour (Colours::dimText);
    g.setFont (Fonts::caption (12.0f).withExtraKerningFactor (0.1f));
    g.drawText (juce::String ("FREEWARE  -  V") + JousimiesProcessor::kVersionString, juce::Rectangle<int> (296, 48, 180, 16), juce::Justification::centredLeft);
}

void JousimiesEditor::layoutCanvas()
{
    const int full = kDesignWidth, W = kMainWidth, margin = 20, gap = 10;

    // ---- Header -------------------------------------------------------------------
    prevButton .setBounds (full - 700, 20, 28, 30);
    presetBox  .setBounds (full - 670, 20, 400, 30);
    nextButton .setBounds (full - 268, 20, 28, 30);
    saveButton .setBounds (full - 232, 20, 66, 30);
    panicButton.setBounds (full - 156, 20, 136, 30);
    mpeToggle  .setBounds (full - 700, 52, 80, 22);
    voiceLabel .setBounds (full - 610, 52, 590, 22);
    tabSynth   .setBounds (600, 20, 110, 30);
    tabFx      .setBounds (714, 20, 80, 30);
    tabBow     .setBounds (798, 20, 150, 30);

    synthPage.setBounds (0, 0, full, kDesignHeight);
    fxPage->setBounds (0, 0, full, kDesignHeight);
    bowPage->setBounds (0, 0, full, kDesignHeight);

    // ---- The drawing column -------------------------------------------------------
    {
        const int x = W - margin + gap, w = full - margin - x, top = 92, envH = 374;
        envPanel->setBounds (x, top, w, envH);
        envEditor->setBounds (envPanel->content().withTrimmedTop (2));
        stringsPanel->setBounds (x, top + envH + gap, w, kDesignHeight - 16 - (top + envH + gap));
        stringsView->setBounds (stringsPanel->content().withTrimmedTop (2));
    }

    auto rowOfWidgets = [] (std::vector<juce::Component*>& items, size_t from, size_t to, juce::Rectangle<int> r)
    {
        if (to <= from) return;
        const int w = r.getWidth() / (int) (to - from);
        for (size_t i = from; i < to; ++i)
            items[i]->setBounds (r.removeFromLeft (w));
    };

    // ---- Row A --------------------------------------------------------------------
    const int rowAY = 92;
    xyPanel->setBounds (margin, rowAY, 330, 330);
    xyPad->setBounds (xyPanel->content());

    {
        auto r = juce::Rectangle<int> (margin + 330 + gap, rowAY, W - margin * 2 - 330 - gap, 170);
        const int w = r.getWidth() / (int) heroKnobs.size();
        for (auto& k : heroKnobs)
            k->setBounds (r.removeFromLeft (w).reduced (10, 0));
    }

    const int stripY = rowAY + 180, stripH = 150, stripX = margin + 330 + gap;
    const int choirW = 680;
    choirPanel->setBounds (stripX, stripY, choirW, stripH);
    {
        auto c = choirPanel->content();
        auto col = c.removeFromLeft (126);
        auto& items = rows[choirPanel];
        items[0]->setBounds (choirPanel->getWidth() - 112, 2, 106, 20);   // CHOIR ON: in the title bar, like the effects
        items[1]->setBounds (col.removeFromTop (38));
        col.removeFromTop (3);
        items[2]->setBounds (col.removeFromTop (38));
        col.removeFromTop (3);
        items[3]->setBounds (col.removeFromTop (38));
        c.removeFromLeft (8);
        rowOfWidgets (items, 4, items.size(), c);
    }
    granPanel->setBounds (stripX + choirW + gap, stripY, W - margin - (stripX + choirW + gap), stripH);
    rowOfWidgets (rows[granPanel], 0, rows[granPanel].size(), granPanel->content());

    // ---- Row B --------------------------------------------------------------------
    {
        const int y = rowAY + 330 + gap, h = 150;
        int total = 0;
        for (auto* pnl : rowB) total += (int) rows[pnl].size();
        const int width = W - margin * 2 - gap * ((int) rowB.size() - 1);
        int x = margin;
        for (auto* pnl : rowB)
        {
            const int w = width * (int) rows[pnl].size() / total;
            pnl->setBounds (x, y, w, h);
            rowOfWidgets (rows[pnl], 0, rows[pnl].size(), pnl->content());
            x += w + gap;
        }
    }

    // ---- Row C --------------------------------------------------------------------
    {
        const int y = rowAY + 330 + gap + 150 + gap, h = kDesignHeight - y - 16;
        const int widths[] = { 150, 150, 420, 400, 0 };
        int x = margin;
        for (size_t i = 0; i < rowC.size(); ++i)
        {
            const int w = widths[i] > 0 ? widths[i] : (W - margin - x);
            rowC[i]->setBounds (x, y, w, h);
            x += w + gap;
        }

        for (auto* lp : lfoPanel)
        {
            auto c = lp->content();
            auto& it = rows[lp];
            it[0]->setBounds (c.removeFromTop (40));
            c.removeFromTop (6);
            it[1]->setBounds (c.removeFromTop (22));
            c.removeFromTop (4);
            it[2]->setBounds (c.removeFromTop (40));
            c.removeFromTop (4);
            it[3]->setBounds (c);
        }

        {
            auto c = matrixPanel->content().withTrimmedTop (4);
            const int rh = c.getHeight() / dsp::kNumModSlots;
            for (auto* row : rows[matrixPanel])
                row->setBounds (c.removeFromTop (rh));
        }

        {
            auto c = gatePanel->content();
            auto& it = rows[gatePanel];
            auto top = c.removeFromTop (26);
            it[0]->setBounds (top.removeFromLeft (96));
            it[1]->setBounds (top.removeFromRight (84));
            top.removeFromRight (6);
            gatePatternBox->setBounds (top);
            c.removeFromTop (6);
            gateGrid->setBounds (c.removeFromTop (100));
            c.removeFromTop (6);
            rowOfWidgets (it, 2, it.size(), c);
        }

        {
            auto c = bowPanel->content();
            auto& it = rows[bowPanel];
            auto top = c.removeFromTop (24);
            it[0]->setBounds (top.removeFromLeft (top.getWidth() / 2));
            it[1]->setBounds (top);
            c.removeFromTop (8);
            it[2]->setBounds (c.removeFromTop (42));
            c.removeFromTop (8);
            it[3]->setBounds (c.removeFromTop (42));
            c.removeFromTop (8);
            rowOfWidgets (it, 4, it.size(), c);
        }
    }
}

//==============================================================================
void JousimiesEditor::timerCallback()
{
    juce::String status = "VOICES " + juce::String (processor.getNumActiveVoices()) + " / " + juce::String (dsp::JousimiesEngine::kNumVoices);
    const float bow = processor.getBowshotsPosition();
    if (bow >= 0.0f) status = "BOWSHOTS BAR " + juce::String ((int) (bow / 4.0f) + 1) + "   " + status;
    if (pcKeyboard) status = "PC KEYS  Z-M AND Q-P  FROM C" + juce::String (pcOctave) + "  (PAGE UP / DOWN)      " + status;
    voiceLabel.setText (status, juce::dontSendNotification);

    gateGrid->setPlayingStep (processor.getNumActiveVoices() > 0 ? processor.getGateStep() : -1);

    const int current = processor.getPresetManager().getCurrentIndex();
    if (presetBox.getSelectedId() != current + 1)
        presetBox.setSelectedId (current + 1, juce::dontSendNotification);
}

void JousimiesEditor::applyGatePattern (int index)
{
    juce::Random rng;
    for (int i = 0; i < dsp::kGateMaxSteps; ++i)
    {
        auto* p = state.getParameter (ParamIDs::gateStep (i));
        float level;
        if (index < dsp::kNumGatePatterns)
            level = dsp::kGatePatterns[index].levels[i];
        else   // random, but musical: downbeats always on, levels in quarter steps
            level = (i % 4 == 0) ? 1.0f : (rng.nextFloat() < 0.55f ? (float) (1 + rng.nextInt (4)) * 0.25f : 0.0f);

        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (level));
        p->endChangeGesture();
    }
    gateGrid->repaint();
}

void JousimiesEditor::refreshPresetList()
{
    auto& pm = processor.getPresetManager();
    presetBox.clear (juce::dontSendNotification);

    juce::String lastCategory;
    const auto& presets = pm.getPresets();
    for (int i = 0; i < presets.size(); ++i)
    {
        if (presets[i].category != lastCategory)
        {
            presetBox.addSectionHeading (presets[i].category);
            lastCategory = presets[i].category;
        }
        presetBox.addItem (presets[i].name, i + 1);
    }

    presetBox.setTextWhenNothingSelected ("Init");
    presetBox.setSelectedId (pm.getCurrentIndex() + 1, juce::dontSendNotification);
}

void JousimiesEditor::stepPreset (int delta)
{
    auto& pm = processor.getPresetManager();
    const int n = pm.getPresets().size();
    if (n == 0) return;
    const int next = ((pm.getCurrentIndex() + delta) % n + n) % n;
    pm.loadPreset (next);
    presetBox.setSelectedId (next + 1, juce::dontSendNotification);
}

void JousimiesEditor::savePresetDialog()
{
    saveDialog = std::make_unique<juce::AlertWindow> ("Save Preset", "Name your preset:", juce::MessageBoxIconType::NoIcon, this);
    saveDialog->addTextEditor ("name", processor.getPresetManager().getCurrentName());
    saveDialog->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    saveDialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    saveDialog->setLookAndFeel (&lnf.get());

    saveDialog->enterModalState (true, juce::ModalCallbackFunction::create ([this] (int result)
    {
        if (result == 1 && saveDialog != nullptr)
        {
            const auto name = saveDialog->getTextEditorContents ("name");
            if (processor.getPresetManager().saveUserPreset (name))
                refreshPresetList();
        }
        saveDialog.reset();
    }), false);
}

} // namespace jousimies
