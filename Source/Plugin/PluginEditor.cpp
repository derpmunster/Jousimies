/*
  ==============================================================================
    Jousimies - PluginEditor.cpp
  ==============================================================================
*/
#include "PluginEditor.h"

namespace jousimies
{

//==============================================================================
Knob::Knob (APVTS& state, const juce::String& paramID, const juce::String& captionText, bool isLarge)
    : caption (captionText), large (isLarge)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, true, 80, 16);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxTextColourId, Colours::dimText);
    addAndMakeVisible (slider);

    attachment = std::make_unique<APVTS::SliderAttachment> (state, paramID, slider);

    if (auto* p = state.getParameter (paramID))
    {
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        slider.setTooltip (p->getName (64) + " (double-click to reset)");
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
ChoiceBox::ChoiceBox (APVTS& state, const juce::String& paramID, const juce::String& captionText) : caption (captionText)
{
    styleCombo (box);
    addAndMakeVisible (box);
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramID)))
        box.addItemList (p->choices, 1);
    attachment = std::make_unique<APVTS::ComboBoxAttachment> (state, paramID, box);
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
Toggle::Toggle (APVTS& state, const juce::String& paramID, const juce::String& captionText)
{
    button.setButtonText (captionText);
    addAndMakeVisible (button);
    attachment = std::make_unique<APVTS::ButtonAttachment> (state, paramID, button);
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
    knobs (*choirPanel, { { vowelLfoRate, "Vowel LFO" }, { vowelLfoDepth, "LFO Depth" }, { choirVibrato, "Vibrato" },
                          { choirAir, "Air" }, { choirTone, "Tone" } });

    granPanel = &makePanel ("Granular  (Engine C - pad send)");
    knobs (*granPanel, { { grainSize, "Grain" }, { granPitch, "Pitch" }, { granDensity, "Density" }, { granSpread, "Drift" } });

    // ---- Row B: string engine + expression + master --------------------------------
    auto& osc = makePanel ("Oscillators");
    knobs (osc, { { detune, "Detune" }, { subLevel, "Sub" }, { sawLevel, "Saws" }, { velSens, "Velocity" } });
    auto& flt = makePanel ("Filter");
    knobs (flt, { { resonance, "Reso" }, { keyTrack, "Key Trk" }, { filterEnvAmt, "Env Amt" } });
    auto& fenv = makePanel ("Filter Env");
    knobs (fenv, { { fAttack, "A" }, { fDecay, "D" }, { fSustain, "S" }, { fRelease, "R" } });
    auto& amp = makePanel ("Amp");
    knobs (amp, { { ampDecay, "Decay" }, { ampSustain, "Sustain" } });
    auto& ens = makePanel ("Ensemble");
    knobs (ens, { { ensRate, "Rate" }, { ensDepth, "Depth" } });
    auto& expr = makePanel ("Per-Note Expression");
    knobs (expr, { { bendRange, "Bend" }, { atCutoff, "AT>Cut" }, { atVibrato, "AT>Vib" }, { timbreCutoff, "Slide>Cut" }, { vibratoRate, "Vib Rate" } });
    auto& master = makePanel ("Master");
    knobs (master, { { spread, "Spread" }, { outputGain, "Output" } });
    rowB = { &osc, &flt, &fenv, &amp, &ens, &expr, &master };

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

    auto& modEnv = makePanel ("Mod Env");
    knobs (modEnv, { { modEnvA, "A" }, { modEnvD, "D" }, { modEnvS, "S" }, { modEnvR, "R" } });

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
    rows[bowPanel].push_back (&bowPanel->add<Toggle> (state, bowOn, "ON"));
    rows[bowPanel].push_back (&bowPanel->add<Toggle> (state, bowLatch, "HOLD"));
    rows[bowPanel].push_back (&bowPanel->add<ChoiceBox> (state, bowPhrase, "Phrase"));
    rows[bowPanel].push_back (&bowPanel->add<ChoiceBox> (state, bowRate, "Speed"));
    knobs (*bowPanel, { { bowSwell, "Swell" }, { bowLegato, "Length" }, { bowOctave, "Octave" } });
    // Play / Pause / Stop: Bowshots only plays after Play, never from a key alone.
    for (auto* b : { &bowPlay, &bowPause, &bowStop })
        bowPanel->addAndMakeVisible (*b);
    bowPlay.setTooltip ("Start the phrase. Bowshots only plays after you press Play: keys you hold choose the chord");
    bowPause.setTooltip ("Stop the sound and keep the place: Play goes on from there");
    bowStop.setTooltip ("Stop the phrase and go back to its start. Nothing plays until you press Play again");
    bowPlay.onClick  = [this] { setParameterValue (state, ParamIDs::bowOn, 1.0f); processor.requestBowshotsDeck (dsp::BowshotsPlayer::kDeckPlay); };
    bowPause.onClick = [this] { processor.requestBowshotsDeck (dsp::BowshotsPlayer::kDeckPause); };
    bowStop.onClick  = [this] { processor.requestBowshotsDeck (dsp::BowshotsPlayer::kDeckStop); };

    rowC = { lfoPanel[0], lfoPanel[1], &modEnv, matrixPanel, gatePanel, bowPanel };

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
    }
    tabSynth.setTooltip ("Strings, choir, granular, modulation, trance gate");
    tabFx.setTooltip ("Distortion, phaser, chorus, delay, reverb, EQ and compressor, in any order");
    tabBow.setTooltip ("Bowshots: swells, progressions and harmonic sequences in the key you hold, in time with the song. Nothing plays until you press Play");
    tabSynth.onClick = [this] { showPage (0); };
    tabFx.onClick    = [this] { showPage (1); };
    tabBow.onClick   = [this] { showPage (2); };
    showPage (0);

    // ---- Resizing -----------------------------------------------------------------
    setResizable (true, true);
    setResizeLimits (kDesignWidth / 2, kDesignHeight / 2, kDesignWidth * 2, kDesignHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) kDesignWidth / (double) kDesignHeight);
    setSize (kDesignWidth * 3 / 4, kDesignHeight * 3 / 4);

    startTimerHz (15);
}

JousimiesEditor::~JousimiesEditor()
{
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
    g.setFont (Fonts::caption (36.0f, true).withExtraKerningFactor (0.22f));
    g.drawText ("JOUSIMIES", juce::Rectangle<int> (92, 10, 300, 40), juce::Justification::centredLeft);
    g.setColour (Colours::gold);
    g.setFont (Fonts::caption (12.0f, true).withExtraKerningFactor (0.14f));
    g.drawText ("STRINGS  /  PADS  /  CHOIR", juce::Rectangle<int> (94, 48, 170, 16), juce::Justification::centredLeft);

    g.setColour (Colours::dimText);
    g.setFont (Fonts::caption (12.0f).withExtraKerningFactor (0.1f));
    g.drawText (juce::String ("FREEWARE  -  V") + JousimiesProcessor::kVersionString, juce::Rectangle<int> (268, 48, 140, 16), juce::Justification::centredLeft);
}

void JousimiesEditor::layoutCanvas()
{
    const int W = kDesignWidth, margin = 20, gap = 10;

    // ---- Header -------------------------------------------------------------------
    prevButton .setBounds (W - 600, 20, 26, 30);
    presetBox  .setBounds (W - 572, 20, 300, 30);
    nextButton .setBounds (W - 270, 20, 26, 30);
    saveButton .setBounds (W - 236, 20, 66, 30);
    panicButton.setBounds (W - 160, 20, 140, 30);
    mpeToggle  .setBounds (W - 600, 52, 80, 22);
    voiceLabel .setBounds (W - 260, 52, 240, 22);
    tabSynth   .setBounds (560, 20, 80, 30);
    tabFx      .setBounds (644, 20, 60, 30);
    tabBow     .setBounds (708, 20, 112, 30);

    synthPage.setBounds (0, 0, W, kDesignHeight);
    fxPage->setBounds (0, 0, W, kDesignHeight);
    bowPage->setBounds (0, 0, W, kDesignHeight);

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
        auto col = c.removeFromLeft (120).reduced (0, 4);
        auto& items = rows[choirPanel];
        items[0]->setBounds (col.removeFromTop (24));
        col.removeFromTop (6);
        items[1]->setBounds (col.removeFromTop (40));
        col.removeFromTop (6);
        items[2]->setBounds (col.removeFromTop (40));
        c.removeFromLeft (10);
        rowOfWidgets (items, 3, items.size(), c);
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
        const int widths[] = { 140, 140, 150, 340, 340, 0 };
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

        {   // Mod env as a 2 x 2 grid
            auto* me = rowC[2];
            auto c = me->content();
            auto& it = rows[me];
            auto top = c.removeFromTop (c.getHeight() / 2);
            it[0]->setBounds (top.removeFromLeft (top.getWidth() / 2));
            it[1]->setBounds (top);
            it[2]->setBounds (c.removeFromLeft (c.getWidth() / 2));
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
            c.removeFromTop (4);
            auto deck = c.removeFromTop (24);
            const int bw = deck.getWidth() / 3;
            bowPlay.setBounds (deck.removeFromLeft (bw).reduced (2, 0));
            bowPause.setBounds (deck.removeFromLeft (bw).reduced (2, 0));
            bowStop.setBounds (deck.reduced (2, 0));
            c.removeFromTop (4);
            it[2]->setBounds (c.removeFromTop (40));
            c.removeFromTop (4);
            it[3]->setBounds (c.removeFromTop (40));
            c.removeFromTop (4);
            rowOfWidgets (it, 4, it.size(), c);
        }
    }
}

//==============================================================================
void JousimiesEditor::timerCallback()
{
    juce::String status = "VOICES " + juce::String (processor.getNumActiveVoices()) + " / 16";
    const float bow = processor.getBowshotsPosition();
    if (bow >= 0.0f) status = "BOWSHOTS BAR " + juce::String ((int) (bow / 4.0f) + 1) + "   " + status;
    voiceLabel.setText (status, juce::dontSendNotification);

    const int deck = processor.getBowshotsDeck();
    bowPlay.setToggleState (deck == dsp::BowshotsPlayer::kDeckPlay, juce::dontSendNotification);
    bowPause.setToggleState (deck == dsp::BowshotsPlayer::kDeckPause, juce::dontSendNotification);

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
