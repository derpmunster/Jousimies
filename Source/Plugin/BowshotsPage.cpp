/*
  ==============================================================================
    Jousimies - BowshotsPage.cpp
  ==============================================================================
*/
#include "BowshotsPage.h"
#include "../DSP/BowshotsMidi.h"

namespace jousimies
{

namespace
{
    int rootFor (JousimiesProcessor& p, const dsp::BowSettings& s) { return s.key >= 0 ? s.key : p.getBowshotsRootPc(); }
}

//==============================================================================
// The phrase browser's list: every phrase that passes the filters and the search. Clicking a row
// (or the arrow keys) sets the Phrase parameter, so a phrase can be tried while one is playing.
class BowshotsPage::PhraseList : public juce::Component, private juce::ListBoxModel
{
public:
    explicit PhraseList (APVTS& s) : state (s)
    {
        box.setModel (this);
        box.setRowHeight (27);
        box.setColour (juce::ListBox::backgroundColourId, Colours::background);
        box.setColour (juce::ListBox::outlineColourId, Colours::panelEdge);
        box.setOutlineThickness (1);
        box.setWantsKeyboardFocus (true);
        addAndMakeVisible (box);
        setFilter (-1, -1, -1, {});
    }

    void setFilter (int genre, int mood, int role, const juce::String& search)
    {
        juce::StringArray words;
        words.addTokens (search.toLowerCase(), " ,", "");
        words.removeEmptyStrings();
        shown.clear();
        for (int i = 0; i < dsp::kNumBowPhrases; ++i)
        {
            const auto& info = dsp::kBowPhrases[i];
            if ((genre >= 0 && info.genre != genre) || (mood >= 0 && info.mood != mood) || (role >= 0 && info.role != role))
                continue;
            if (! words.isEmpty())
            {
                const auto text = (juce::String (info.name) + " " + info.chords + " " + dsp::kBowGenreNames[info.genre] + " " + dsp::kBowMoodNames[info.mood] + " "
                                   + dsp::kBowRoleNames[info.role] + " " + dsp::kBowScaleNames[info.scale] + " " + juce::String ((int) info.bars) + " bars").toLowerCase();
                bool all = true;
                for (auto& w : words) all = all && text.contains (w);
                if (! all) continue;
            }
            shown.push_back (i);
        }
        box.updateContent();
        lastSeen = -1;
        refresh();
        box.repaint();
    }

    int numShown() const { return (int) shown.size(); }

    /** The next (+1) or previous (-1) phrase of the list, round and round; 0 = any one of them. */
    void step (int delta)
    {
        if (shown.empty()) return;
        const int n = (int) shown.size();
        int row = rowOf (currentPhrase());
        if (delta == 0)    row = juce::Random::getSystemRandom().nextInt (n);
        else if (row < 0)  row = delta > 0 ? 0 : n - 1;
        else               row = (row + delta + n) % n;
        setParameterValue (state, ParamIDs::bowPhrase, (float) shown[(size_t) row]);
        refresh();
    }

    /** Follows the parameter: a phrase chosen elsewhere (the SYNTH page, the host) is shown here too. */
    void refresh()
    {
        const int current = currentPhrase();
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

    void resized() override { box.setBounds (getLocalBounds()); }

private:
    int getNumRows() override { return (int) shown.size(); }

    int rowOf (int phrase) const
    {
        const auto it = std::find (shown.begin(), shown.end(), phrase);
        return it != shown.end() ? (int) (it - shown.begin()) : -1;
    }

    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool) override
    {
        if (row < 0 || row >= (int) shown.size()) return;
        const int index = shown[(size_t) row];
        const bool current = index == currentPhrase();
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
        const auto& info = dsp::kBowPhrases[index];
        const int tagsW = 196, nameW = juce::jmin (210, w - tagsW - 20);
        g.setColour (current ? Colours::text : Colours::text.withAlpha (0.85f));
        g.setFont (captionFont (13.0f, current));
        g.drawText (info.name, 10, 0, nameW, h, juce::Justification::centredLeft);
        g.setColour (current ? Colours::gold : Colours::dimText);
        g.setFont (Fonts::text (11.0f));
        g.drawText (info.chords, 14 + nameW, 0, w - tagsW - nameW - 22, h, juce::Justification::centredLeft);
        g.setColour (current ? Colours::text.withAlpha (0.9f) : Colours::dimText);
        g.setFont (captionFont (9.5f));
        g.drawText ((juce::String (dsp::kBowGenreNames[info.genre]) + "  /  " + dsp::kBowMoodNames[info.mood] + "  /  " + dsp::kBowRoleNames[info.role]).toUpperCase(),
                    w - tagsW - 6, 0, tagsW, h, juce::Justification::centredRight);
    }

    void listBoxItemClicked (int row, const juce::MouseEvent&) override { choose (row); }
    void selectedRowsChanged (int row) override                         { choose (row); }

    void choose (int row)
    {
        if (row < 0 || row >= (int) shown.size() || shown[(size_t) row] == currentPhrase()) return;
        setParameterValue (state, ParamIDs::bowPhrase, (float) shown[(size_t) row]);
        lastSeen = shown[(size_t) row];
        box.repaint();
    }

    int currentPhrase() const { auto* v = state.getRawParameterValue (ParamIDs::bowPhrase); return v != nullptr ? juce::roundToInt (v->load()) : 0; }

    APVTS& state;
    juce::ListBox box;
    std::vector<int> shown;
    int lastSeen = -1;
};

//==============================================================================
// The pass that plays now, as a piano roll with a playhead.
class BowshotsPage::PhraseRoll : public juce::Component
{
public:
    explicit PhraseRoll (JousimiesProcessor& p) : proc (p) {}

    void update()
    {
        dsp::EngineParameters ep;
        proc.readParameters (ep);
        const auto& s = ep.bowshots;
        const int pass = std::max (0, proc.getBowshotsPass());
        notes = dsp::bowPassNotes (s, rootFor (proc, s), proc.getBowshotsChordMinor(), pass);
        beats = dsp::bowPassBeats (s);
        position = proc.getBowshotsPosition();
        passShown = proc.getBowshotsPass();
        flair = s.flair != 0;
        phrase = juce::jlimit (0, dsp::kNumBowPhrases - 1, (int) s.phrase);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (Colours::background);
        g.fillRoundedRectangle (r, 5.0f);

        int lo = 127, hi = 0;
        for (auto& n : notes) { lo = std::min (lo, n.note); hi = std::max (hi, n.note); }
        if (notes.empty()) { lo = 48; hi = 72; }
        lo -= 2; hi += 2;
        const float rowH = r.getHeight() / (float) (hi - lo + 1);
        auto xOf = [&] (double beat) { return r.getX() + (float) (beat / std::max (1.0, beats)) * r.getWidth(); };

        // C rows and bar / beat lines
        for (int k = lo; k <= hi; ++k)
            if (k % 12 == 0)
            {
                const float y = r.getBottom() - (float) (k - lo + 1) * rowH;
                g.setColour (Colours::panelEdge.withAlpha (0.5f));
                g.fillRect (r.getX(), y, r.getWidth(), rowH);
                g.setColour (Colours::dimText.withAlpha (0.8f));
                g.setFont (captionFont (9.0f));
                g.drawText ("C" + juce::String (k / 12 - 1), (int) r.getX() + 4, (int) y, 30, (int) std::max (10.0f, rowH), juce::Justification::centredLeft);
            }
        for (int b = 1; b < (int) std::ceil (beats); ++b)
        {
            g.setColour (Colours::panelEdge.withAlpha (b % 4 == 0 ? 1.0f : 0.35f));
            g.drawVerticalLine ((int) xOf (b), r.getY(), r.getBottom());
        }

        for (auto& n : notes)
        {
            const float x0 = xOf (n.at), x1 = std::max (x0 + 3.0f, xOf (n.at + n.len));
            const float y = r.getBottom() - (float) (n.note - lo + 1) * rowH;
            const bool sounding = position >= (float) n.at && position < (float) (n.at + n.len);
            g.setColour ((sounding ? Colours::text : Colours::gold).withAlpha (0.45f + 0.55f * n.vel));
            g.fillRoundedRectangle (x0, y + 1.0f, x1 - x0 - 1.0f, std::max (2.0f, rowH - 2.0f), 2.0f);
        }

        if (position >= 0.0f)
        {
            g.setColour (Colours::red);
            g.drawLine (xOf (position), r.getY(), xOf (position), r.getBottom(), 2.0f);
        }

        g.setColour (Colours::dimText);
        g.setFont (captionFont (10.0f));
        const auto& written = dsp::kBowPhrases[phrase];
        juce::String info = juce::String (beats / 4.0, 0) + " bars";
        if (passShown >= 0) info << "   -   pass " << (passShown + 1);
        if (flair) info << "   -   Flair varies every pass";
        g.drawText (info, getLocalBounds().reduced (8, 4), juce::Justification::topRight);
        g.setColour (Colours::text.withAlpha (0.9f));
        g.setFont (captionFont (12.0f, true));
        juce::String what = written.name;
        if (written.chords[0] != 0) what << "      " << written.chords;
        g.drawText (what, getLocalBounds().reduced (40, 4).withTrimmedRight (300), juce::Justification::topLeft);

        g.setColour (Colours::panelEdge);
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    }

private:
    JousimiesProcessor& proc;
    std::vector<dsp::BowMidiEvent> notes;
    double beats = 16.0;
    float position = -1.0f;
    int passShown = -1, phrase = 0;
    bool flair = false;
};

//==============================================================================
// Drag this tile into the host (FL Studio playlist / piano roll, a DAW track) to drop the phrase as MIDI.
class BowshotsPage::MidiDragTile : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit MidiDragTile (JousimiesProcessor& p) : proc (p)
    {
        setTooltip ("Drag the phrase into your DAW as a MIDI clip, as it plays now (key, scale, swing, speed; with Flair four passes)");
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (Colours::knobTop);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (Colours::gold.withAlpha (0.8f));
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
        g.setColour (Colours::text);
        g.setFont (captionFont (12.0f, true));
        g.drawText ("DRAG MIDI", getLocalBounds(), juce::Justification::centred);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging || e.getDistanceFromDragStart() < 6) return;
        juce::String name;
        const auto bytes = BowshotsPage::currentPhraseAsMidi (proc, name);
        auto file = juce::File::getSpecialLocation (juce::File::tempDirectory)
                        .getChildFile ("Jousimies Bowshots")
                        .getChildFile (juce::File::createLegalFileName (name) + ".mid");
        file.getParentDirectory().createDirectory();
        if (! file.replaceWithData (bytes.data(), bytes.size())) return;
        dragging = true;
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this, [this] { dragging = false; });
    }

    void mouseUp (const juce::MouseEvent&) override { dragging = false; }

private:
    JousimiesProcessor& proc;
    bool dragging = false;
};

//==============================================================================
// Compact horizontal bar for the Flair grid (shows the parameter's own text).
class BowshotsPage::BarSlider : public juce::Component
{
public:
    BarSlider (APVTS& s, const juce::String& id)
    {
        slider.setSliderStyle (juce::Slider::LinearBar);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        addAndMakeVisible (slider);
        attachment = std::make_unique<APVTS::SliderAttachment> (s, id, slider);
        if (auto* p = s.getParameter (id))
        {
            slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
            slider.setTooltip (p->getName (64) + " (double-click to reset, right-click for the menu)");
            slider.setMenuParameter (p);
        }
    }
    void resized() override { slider.setBounds (getLocalBounds().reduced (3, 4)); }

private:
    ParamSlider slider;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

//==============================================================================
BowshotsPage::BowshotsPage (JousimiesProcessor& p) : processor (p), state (p.getState())
{
    setInterceptsMouseClicks (false, true);
    using namespace ParamIDs;

    // ---- Phrase list -------------------------------------------------------------------
    listPanel = &makePanel ("Phrases");
    for (auto* b : { &genreFilter, &moodFilter, &roleFilter })
    {
        styleCombo (*b);
        listPanel->addAndMakeVisible (*b);
    }
    genreFilter.addItem ("All genres", 1);
    for (int i = 0; i < dsp::kBowGenres; ++i) genreFilter.addItem (dsp::kBowGenreNames[i], i + 2);
    moodFilter.addItem ("All moods", 1);
    for (int i = 0; i < dsp::kBowMoods; ++i) moodFilter.addItem (dsp::kBowMoodNames[i], i + 2);
    roleFilter.addItem ("All roles", 1);
    for (int i = 0; i < dsp::kBowRoles; ++i) roleFilter.addItem (dsp::kBowRoleNames[i], i + 2);
    genreFilter.setSelectedId (1, juce::dontSendNotification);
    moodFilter.setSelectedId (1, juce::dontSendNotification);
    roleFilter.setSelectedId (1, juce::dontSendNotification);
    genreFilter.setTooltip ("The style a phrase was written in");
    moodFilter.setTooltip ("Beautiful, dark, transcendent, groovy or melancholic");
    roleFilter.setTooltip ("Swell: long chords that bloom. Progression: chords with a rhythm. Sequence: chords taken apart, note by note. Line: one note at a time, a melody or a bass");

    search.setFont (Fonts::text (13.0f));
    search.setTextToShowWhenEmpty ("Search: a name, a chord (bVI), minor, 8 bars ...", Colours::dimText);
    search.setColour (juce::TextEditor::backgroundColourId, Colours::background);
    search.setColour (juce::TextEditor::outlineColourId, Colours::panelEdge);
    search.setColour (juce::TextEditor::focusedOutlineColourId, Colours::gold);
    search.setColour (juce::TextEditor::textColourId, Colours::text);
    search.setSelectAllWhenFocused (true);
    listPanel->addAndMakeVisible (search);
    shownCount.setFont (captionFont (10.5f));
    shownCount.setColour (juce::Label::textColourId, Colours::dimText);
    shownCount.setJustificationType (juce::Justification::centredRight);
    listPanel->addAndMakeVisible (shownCount);

    list = std::make_unique<PhraseList> (state);
    listPanel->addAndMakeVisible (*list);
    auto refilter = [this]
    {
        list->setFilter (genreFilter.getSelectedId() - 2, moodFilter.getSelectedId() - 2, roleFilter.getSelectedId() - 2, search.getText());
        shownCount.setText (list->numShown() == dsp::kNumBowPhrases ? juce::String (dsp::kNumBowPhrases) + " phrases"
                                                                    : juce::String (list->numShown()) + " of " + juce::String (dsp::kNumBowPhrases),
                            juce::dontSendNotification);
    };
    genreFilter.onChange = refilter;
    moodFilter.onChange = refilter;
    roleFilter.onChange = refilter;
    search.onTextChange = refilter;
    search.onEscapeKey = [this] { search.clear(); search.giveAwayKeyboardFocus(); };
    refilter();

    for (auto* b : { &previousButton, &nextButton, &randomButton })
        listPanel->addAndMakeVisible (*b);
    previousButton.setTooltip ("The phrase before this one in the list (the arrow keys work in the list too)");
    nextButton.setTooltip ("The next phrase in the list");
    randomButton.setTooltip ("Any phrase of the list: a quick way to find something new");
    previousButton.onClick = [this] { list->step (-1); };
    nextButton.onClick     = [this] { list->step (1); };
    randomButton.onClick   = [this] { list->step (0); };

    // ---- Play ----------------------------------------------------------------------------
    playPanel = &makePanel ("Bowshots");
    auto& onToggle   = playPanel->add<Toggle> (state, bowOn, "BOWSHOTS ON");
    auto& holdToggle = playPanel->add<Toggle> (state, bowLatch, "HOLD");
    onToggle.setTooltip ("On: a key you hold plays the phrase in that key's chord, and letting go stops it. Off: keys play the synth as usual");
    holdToggle.setTooltip ("Hold: the phrase keeps playing after you let go, until the next chord or Stop");
    playItems.push_back (&onToggle);
    playItems.push_back (&holdToggle);
    for (auto* b : { &playButton, &pauseButton, &stopButton, &saveButton })
        playPanel->addAndMakeVisible (*b);
    // Play / Pause / Stop try a phrase out without a key, whether Bowshots is on or off.
    playButton.setTooltip ("Try the phrase out without holding a key, whether Bowshots is on or off. It plays in the last chord you played, the chosen key or A, until Stop");
    pauseButton.setTooltip ("Stop the sound and keep the place: Play goes on from there. A key you press plays again at once");
    stopButton.setTooltip ("Stop the phrase and go back to its start. It also lets go of a chord kept by Hold");
    saveButton.setTooltip ("Save the phrase as a MIDI file, as it plays now: key, scale, swing, speed, and with Flair four passes of it");
    playButton.onClick  = [this] { processor.requestBowshotsDeck (dsp::BowshotsPlayer::kDeckPlay); };
    pauseButton.onClick = [this] { processor.requestBowshotsDeck (dsp::BowshotsPlayer::kDeckPause); };
    stopButton.onClick  = [this] { processor.requestBowshotsDeck (dsp::BowshotsPlayer::kDeckStop); };
    saveButton.onClick  = [this] { saveMidi(); };
    dragTile = std::make_unique<MidiDragTile> (processor);
    playPanel->addAndMakeVisible (*dragTile);
    if (processor.sendToPianoRoll)   // only where the host takes notes (FL Studio's native plugin)
    {
        pianoRollButton.setTooltip ("Put the phrase into this channel's piano roll, at the start of the pattern, as it plays now (four passes with Flair)");
        pianoRollButton.onClick = [this]
        {
            juce::String name;
            const auto notes = currentPhraseNotes (processor, name);
            if (processor.sendToPianoRoll)
                processor.sendToPianoRoll (notes);
        };
        playPanel->addAndMakeVisible (pianoRollButton);
    }
    status.setColour (juce::Label::textColourId, Colours::dimText);
    status.setJustificationType (juce::Justification::centredRight);
    playPanel->addAndMakeVisible (status);

    // ---- Piano roll ----------------------------------------------------------------------
    rollPanel = &makePanel ("Now playing");
    roll = std::make_unique<PhraseRoll> (processor);
    rollPanel->addAndMakeVisible (*roll);

    // ---- Key and feel --------------------------------------------------------------------
    feelPanel = &makePanel ("Key and feel");
    feelBoxes.push_back (&feelPanel->add<ChoiceBox> (state, bowKey, "Key"));
    feelBoxes.push_back (&feelPanel->add<ChoiceBox> (state, bowScale, "Scale"));
    feelBoxes.push_back (&feelPanel->add<ChoiceBox> (state, bowRate, "Speed"));
    feelBoxes.push_back (&feelPanel->add<Toggle> (state, bowLoose, "LOOSE"));
    for (auto& [id, name] : { std::pair<const char*, const char*> { bowOctave, "Octave" }, { bowSwing, "Swing" },
                              { bowSwell, "Swell" }, { bowLegato, "Length" } })
        feelKnobs.push_back (&feelPanel->add<Knob> (state, id, name, false));

    // ---- Flair ---------------------------------------------------------------------------
    flairPanel = &makePanel ("Flair  -  changes each pass a little, the same way every time");
    flairTop.push_back (&flairPanel->add<Toggle> (state, bowFlair, "FLAIR ON"));
    flairTop.push_back (&flairPanel->add<BarSlider> (state, bowSeed));
    flairPanel->addAndMakeVisible (seedButton);
    seedButton.setTooltip ("A new seed: Flair makes its changes in new ways. The same seed always plays the same, so a song sounds the same each time");
    seedButton.onClick = [this] { setParameterValue (state, ParamIDs::bowSeed, (float) juce::Random::getSystemRandom().nextInt ({ 1, 10000 })); };

    static const char* const heads[4] = { "EVERY", "LENGTH", "WHERE", "AMOUNT" };
    for (int c = 0; c < 4; ++c)
    {
        flairHeads[(size_t) c].setText (heads[c], juce::dontSendNotification);
        flairHeads[(size_t) c].setFont (captionFont (10.0f, true));
        flairHeads[(size_t) c].setJustificationType (juce::Justification::centred);
        flairHeads[(size_t) c].setColour (juce::Label::textColourId, Colours::dimText);
        flairPanel->addAndMakeVisible (flairHeads[(size_t) c]);
    }
    for (int i = 0; i < 4; ++i)
    {
        auto& name = flairNames[(size_t) i];
        name.setText (dsp::kFlairParts[i], juce::dontSendNotification);
        name.setFont (captionFont (13.0f, true));
        name.setColour (juce::Label::textColourId, Colours::text);
        flairPanel->addAndMakeVisible (name);
        flairRows[(size_t) i].push_back (&flairPanel->add<BarSlider> (state, bowFlairEvery (i)));
        flairRows[(size_t) i].push_back (&flairPanel->add<BarSlider> (state, bowFlairLen (i)));
        flairRows[(size_t) i].push_back (&flairPanel->add<ChoiceBox> (state, bowFlairPos (i), ""));
        flairRows[(size_t) i].push_back (&flairPanel->add<BarSlider> (state, bowFlairAmt (i)));
    }
    flairNames[0].setTooltip ("Fills: a run into what comes next, or chords struck again");
    flairNames[1].setTooltip ("Variations: the same idea said another way - neighbour notes, turns, inversions, added sevenths and ninths");
    flairNames[2].setTooltip ("Re-bows: accents, and long notes bowed again");
    flairNames[3].setTooltip ("Breaths: room to breathe, sometimes a held note instead");
}

BowshotsPage::~BowshotsPage() = default;

Panel& BowshotsPage::makePanel (const juce::String& title)
{
    panels.push_back (std::make_unique<Panel> (title));
    addAndMakeVisible (*panels.back());
    return *panels.back();
}

std::vector<dsp::BowMidiEvent> BowshotsPage::currentPhraseNotes (JousimiesProcessor& proc, juce::String& nameOut)
{
    dsp::EngineParameters ep;
    proc.readParameters (ep);
    const auto& s = ep.bowshots;
    const auto& info = dsp::kBowPhrases[juce::jlimit (0, dsp::kNumBowPhrases - 1, (int) s.phrase)];
    const int root = rootFor (proc, s);
    static const char* const pcs[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    nameOut = juce::String (info.name) + " - " + pcs[(root % 12 + 12) % 12];
    return dsp::bowNotes (s, root, proc.getBowshotsChordMinor(), s.flair ? 4 : 1);
}

std::vector<uint8_t> BowshotsPage::currentPhraseAsMidi (JousimiesProcessor& proc, juce::String& nameOut)
{
    const auto events = currentPhraseNotes (proc, nameOut);
    return dsp::bowMidiFile (events, proc.getHostBpm(), nameOut.toStdString());
}

void BowshotsPage::saveMidi()
{
    juce::String name;
    const auto bytes = currentPhraseAsMidi (processor, name);
    const auto start = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (juce::File::createLegalFileName (name) + ".mid");
    chooser = std::make_unique<juce::FileChooser> ("Save the Bowshots phrase as MIDI", start, "*.mid");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                          [bytes] (const juce::FileChooser& fc)
                          {
                              auto f = fc.getResult();
                              if (f == juce::File()) return;
                              f.withFileExtension ("mid").replaceWithData (bytes.data(), bytes.size());
                          });
}

void BowshotsPage::visibilityChanged()
{
    if (isVisible()) startTimerHz (20); else stopTimer();
}

void BowshotsPage::timerCallback()
{
    roll->update();
    list->refresh();

    const int deck = processor.getBowshotsDeck();
    playButton.setToggleState (deck == dsp::BowshotsPlayer::kDeckPlay, juce::dontSendNotification);
    pauseButton.setToggleState (deck == dsp::BowshotsPlayer::kDeckPause, juce::dontSendNotification);

    const float pos = processor.getBowshotsPosition();
    static const char* const pcs[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int minor = processor.getBowshotsChordMinor();
    juce::String chord;
    chord << "ROOT " << pcs[(processor.getBowshotsRootPc() % 12 + 12) % 12] << (minor == 1 ? " (minor chord)" : minor == 0 ? " (major chord)" : "");
    const auto where = [pos] { return juce::String ("   BAR ") + juce::String ((int) (pos / 4.0f) + 1) + "   BEAT " + juce::String ((int) std::fmod (pos, 4.0f) + 1); };
    const bool on = state.getRawParameterValue (ParamIDs::bowOn)->load() >= 0.5f;
    juce::String text;
    if (deck == dsp::BowshotsPlayer::kDeckPause)
        text << "PAUSED" << (pos >= 0.0f ? where() : juce::String()) << "   " << chord << "   Play goes on from here";
    else if (deck == dsp::BowshotsPlayer::kDeckPlay && pos >= 0.0f)
        text << "TRYING OUT   " << chord << where() << "   Stop ends it";
    else if (on && pos >= 0.0f)
        text << "PLAYING   " << chord << where();
    else if (on)
        text << "ON   Hold a key and the phrase plays in that key's chord. Play tries it out without a key";
    else
        text << "OFF   Keys play the synth as usual. Play tries the phrase out (" << chord << ")";
    status.setText (text, juce::dontSendNotification);
}

void BowshotsPage::resized()
{
    const int margin = 20, gap = 10, W = getWidth(), top = 92, bottom = 880 - 16;

    // ---- Left: the phrase browser ---------------------------------------------------------
    const int listW = 590;
    listPanel->setBounds (margin, top, listW, bottom - top);
    {
        auto c = listPanel->content();
        auto row = c.removeFromTop (28);
        shownCount.setBounds (row.removeFromRight (110));
        search.setBounds (row);
        c.removeFromTop (6);
        auto filters = c.removeFromTop (28);
        const int fw = (filters.getWidth() - 12) / 3;
        genreFilter.setBounds (filters.removeFromLeft (fw));
        filters.removeFromLeft (6);
        moodFilter.setBounds (filters.removeFromLeft (fw));
        filters.removeFromLeft (6);
        roleFilter.setBounds (filters);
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

    const int x = margin + listW + gap, w = W - margin - x;

    // ---- Play strip ----------------------------------------------------------------------
    playPanel->setBounds (x, top, w, 96);
    {
        auto c = playPanel->content().withTrimmedTop (2);
        auto row = c.removeFromTop (32);
        const bool withRoll = pianoRollButton.isVisible();
        playItems[0]->setBounds (row.removeFromLeft (withRoll ? 140 : 150));
        playItems[1]->setBounds (row.removeFromLeft (withRoll ? 80 : 90));
        row.removeFromLeft (withRoll ? 6 : 10);
        for (auto* b : { &playButton, &pauseButton, &stopButton })
        {
            b->setBounds (row.removeFromLeft (withRoll ? 72 : 80).reduced (2, 0));
        }
        row.removeFromLeft (withRoll ? 10 : 16);
        saveButton.setBounds (row.removeFromLeft (withRoll ? 130 : 150).reduced (2, 0));
        row.removeFromLeft (withRoll ? 6 : 8);
        dragTile->setBounds (row.removeFromLeft (withRoll ? 104 : 120).reduced (2, 0));
        if (withRoll)
        {
            row.removeFromLeft (6);
            pianoRollButton.setBounds (row.removeFromLeft (128).reduced (2, 0));
        }
        c.removeFromTop (6);
        status.setBounds (c.removeFromTop (24));
    }

    // ---- Piano roll ----------------------------------------------------------------------
    const int rollY = top + 96 + gap, rollH = 392;
    rollPanel->setBounds (x, rollY, w, rollH);
    roll->setBounds (rollPanel->content());

    // ---- Key and feel + Flair -----------------------------------------------------------
    const int y3 = rollY + rollH + gap, h3 = bottom - y3;
    const int feelW = 470;
    feelPanel->setBounds (x, y3, feelW, h3);
    {
        auto c = feelPanel->content().withTrimmedTop (4);
        auto boxes = c.removeFromTop (44);
        const int bw = boxes.getWidth() / 4;
        for (auto* b : feelBoxes)
        {
            auto cell = boxes.removeFromLeft (bw).reduced (3, 0);
            if (dynamic_cast<Toggle*> (b) != nullptr) cell = cell.withTrimmedTop (16).withHeight (24);
            b->setBounds (cell);
        }
        c.removeFromTop (16);
        auto knobsRow = c.removeFromTop (110);
        const int kw = knobsRow.getWidth() / (int) feelKnobs.size();
        for (auto* k : feelKnobs)
            k->setBounds (knobsRow.removeFromLeft (kw));
    }

    flairPanel->setBounds (x + feelW + gap, y3, w - feelW - gap, h3);
    {
        auto c = flairPanel->content().withTrimmedTop (4);
        auto topRow = c.removeFromTop (28);
        flairTop[0]->setBounds (topRow.removeFromLeft (120));
        topRow.removeFromLeft (10);
        flairTop[1]->setBounds (topRow.removeFromLeft (180));
        topRow.removeFromLeft (6);
        seedButton.setBounds (topRow.removeFromLeft (100).reduced (0, 2));

        c.removeFromTop (6);
        const int nameW = 110;
        auto headRow = c.removeFromTop (18);
        headRow.removeFromLeft (nameW);
        const int cw = headRow.getWidth() / 4;
        for (auto& h : flairHeads)
            h.setBounds (headRow.removeFromLeft (cw));

        const int rh = std::min (40, c.getHeight() / 4);
        for (size_t i = 0; i < 4; ++i)
        {
            auto row = c.removeFromTop (rh);
            flairNames[i].setBounds (row.removeFromLeft (nameW));
            for (auto* item : flairRows[i])
                item->setBounds (row.removeFromLeft (cw).reduced (2, 4));
        }
    }
}

} // namespace jousimies
