/*
  ==============================================================================
    Jousimies - PluginEditor.cpp
  ==============================================================================
*/
#include "PluginEditor.h"
#include "SynthPage.h"
#include "FxPage.h"
#include "BowshotsPage.h"
#include "PresetsPage.h"

namespace jousimies
{

//==============================================================================
namespace
{
    /** The name on the panel. A click tells about the plugin. */
    struct NameButton : juce::Button
    {
        NameButton() : juce::Button ("About Jousimies")      { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paintButton (juce::Graphics& g, bool, bool) override { drawName (g, { 0.0f, (float) getHeight() - 3.0f }, 1.0f, Colours::print); }
    };

    /** To the preset before this one, or the one after it. */
    struct StepButton : juce::Button
    {
        StepButton (const juce::String& name, Towards t) : juce::Button (name), towards (t) {}
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            if (over || down) g.fillAll (Colours::raised);
            chevron (g, getLocalBounds().toFloat().getCentre(), 9.0f, towards, Colours::print, 3.0f);
        }
        const Towards towards;
    };
}

/** The preset that is loaded, the largest words in the window. A click opens the PRESETS page. */
class JousimiesEditor::PresetTitle : public juce::Button
{
public:
    PresetTitle() : juce::Button ("Preset") {}
    void set (const juce::String& newName, const juce::String& newTags)
    {
        if (newName == name && newTags == tags) return;
        name = newName;
        tags = newTags;
        setTitle ("Preset " + name);
        repaint();
    }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto font = letters (Size::name, Weight::semibold);
        const float room = (float) getWidth() - 16.0f;
        if (over || down) { g.setColour (Colours::raised); g.fillRect (0.0f, 0.0f, juce::jmin (room, juce::jmax (widthOf (name, font), widthOf (tags, letters (Size::small)))) + 16.0f, (float) getHeight()); }
        print (g, name, 8.0f, 37.0f, font, Colours::print, Align::left, room);
        print (g, tags, 9.0f, 58.0f, letters (Size::small), over ? Colours::print : Colours::soft, Align::left, room);
    }

private:
    juce::String name, tags;
};

/** The level that leaves the synth, gold while it sounds and red when the limiter has to hold it back, and how many notes
    play at the moment. */
class JousimiesEditor::OutputMeter : public juce::Component, public juce::SettableTooltipClient
{
public:
    OutputMeter() { setTooltip ("The level that leaves the synth, from -48 to 0 dB. Red: too loud, the limiter holds it back. Turn Volume down"); }

    /** peak: the highest since the last call. held: how far the limiter holds back (1 is not at all). */
    void tick (float peak, float held, int voices)
    {
        const float db = juce::Decibels::gainToDecibels (peak, -100.0f);
        level = juce::jmax (db, level - 1.0f);                 // falls 30 dB in a second
        if (db >= top || ++topAge > 45) { top = db; topAge = 0; }
        if (held < 0.7f) loudFor = 30; else if (loudFor > 0) --loudFor;
        const auto text = loudFor > 0 ? juce::String ("Too loud") : top > -60.0f ? printed (juce::String (juce::roundToInt (top))) + " dB" : juce::String();
        const auto count = juce::String (voices) + " of " + juce::String (dsp::JousimiesEngine::kNumVoices) + " voices";
        const int length = juce::roundToInt (juce::jlimit (0.0f, 1.0f, (level + 48.0f) / 48.0f) * (float) getWidth());
        if (text != topText || count != voicesText || (loudFor > 0) != loud) { topText = text; voicesText = count; loud = loudFor > 0; repaint(); }
        if (length != shown) { shown = length; repaint (0, 29, getWidth(), 6); }
    }
    void paint (juce::Graphics& g) override
    {
        const auto font = letters (Size::small);
        g.setColour (Colours::line);
        g.fillRect (0, 29, getWidth(), 6);
        g.setColour (loud ? Colours::red : Colours::gold);
        g.fillRect (0, 29, shown, 6);
        print (g, "Output", 0.0f, 20.0f, font, Colours::soft);
        print (g, topText, (float) getWidth(), 20.0f, loud ? letters (Size::small, Weight::semibold) : font, loud ? Colours::print : Colours::soft, Align::right);
        print (g, voicesText, 0.0f, 54.0f, font, Colours::soft);
    }

private:
    float level = -100.0f, top = -100.0f;
    int topAge = 0, loudFor = 0, shown = 0;
    bool loud = false;
    juce::String topText, voicesText;
};

/** What this is, how its controls work, and whose work is in it. It lies over the page until the next click. */
class JousimiesEditor::About : public juce::Component
{
public:
    explicit About (std::function<void()> close) : onClose (std::move (close)) { setWantsKeyboardFocus (true); }
    void mouseDown (const juce::MouseEvent&) override       { onClose(); }
    bool keyPressed (const juce::KeyPress& key) override    { if (key != juce::KeyPress::escapeKey) return false; onClose(); return true; }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Colours::well);
        drawSagittarius (g, { 100.0f, 120.0f, 560.0f, 560.0f }, Colours::panel);

        const auto title = letters (Size::title, Weight::semibold), body = letters (Size::body), strong = letters (Size::body, Weight::semibold);
        const float x = 760.0f, second = 1320.0f;
        print (g, juce::String ("Jousimies ") + JousimiesProcessor::kVersionString, x, 160.0f, letters (Size::name, Weight::semibold), Colours::print);
        print (g, "Freeware. Free for everyone.", x, 196.0f, title, Colours::print);
        print (g, "It needs no key, no account and no internet, and it never calls home.", x, 224.0f, body, Colours::soft);

        print (g, "How the controls work", x, 296.0f, title, Colours::print);
        const std::pair<const char*, const char*> ways[] = {
            { "Drag up or down", "changes a value" },             { "Drag with Shift", "changes it eight times finer" },   { "Double-click", "sets it back to its default" },
            { "Click a number", "types a new one" },              { "Mouse wheel", "moves it a little" },                  { "Right-click", "opens the menu of your host" } };
        for (int i = 0; i < 6; ++i)
        {
            print (g, ways[i].first, x, 330.0f + 28.0f * (float) i, strong, Colours::print);
            print (g, ways[i].second, x + 160.0f, 330.0f + 28.0f * (float) i, body, Colours::soft);
        }

        print (g, "Whose work is in it", second, 296.0f, title, Colours::print);
        const std::pair<const char*, const char*> parts[] = {
            { "JUCE 8", "Raw Material Software" },                { "Barlow", "The Barlow Project Authors" },
            { "VST3 SDK", "Steinberg" },                          { "FL Studio SDK", "Image-Line" } };
        for (int i = 0; i < 4; ++i)
        {
            print (g, parts[i].first, second, 330.0f + 28.0f * (float) i, strong, Colours::print);
            print (g, parts[i].second, second + 130.0f, 330.0f + 28.0f * (float) i, body, Colours::soft);
        }
        print (g, "The licences are in LICENSE.txt.", second, 470.0f, body, Colours::soft);
        print (g, "Jousimies is Finnish for the archer, Sagittarius.", x, 570.0f, body, Colours::soft);
    }

private:
    std::function<void()> onClose;
};

//==============================================================================
void JousimiesEditor::Canvas::paint (juce::Graphics& g)
{
    g.fillAll (Colours::panel);
    g.setColour (Colours::print);
    g.fillRect (0, Grid::header - 1, kDesignWidth, 2);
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

    pcNote.fill (-1);
    pcKeyboard = processor.isStandalone();
    if (pcKeyboard) setWantsKeyboardFocus (true);

    auto browser = std::make_unique<PresetsPage> (processor);
    presetsPage = browser.get();
    pages[synth]    = std::make_unique<SynthPage> (processor);
    pages[fx]       = std::make_unique<FxPage> (processor);
    pages[bowshots] = std::make_unique<BowshotsPage> (processor);
    pages[presets]  = std::move (browser);
    for (auto& page : pages) { page->setBounds (kWindow); canvas.addChildComponent (*page); }

    canvas.addAndMakeVisible (header);
    header.setBounds (kWindow.withHeight (Grid::header));
    buildHeader();
    about = std::make_unique<About> ([this] { showAbout (false); });
    about->setBounds (kWindow.withTrimmedTop (Grid::header + 1));
    canvas.addChildComponent (*about);
    showPage (synth);

    setResizable (true, true);
    setResizeLimits (kDesignWidth / 2, kDesignHeight / 2, kDesignWidth * 2, kDesignHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) kDesignWidth / (double) kDesignHeight);
    setSize (kDesignWidth * 9 / 10, kDesignHeight * 9 / 10);

    timerCallback();
    startTimerHz (30);
}

void JousimiesEditor::buildHeader()
{
    auto& name = header.add<NameButton> ({ 40, 12, 212, 44 });
    name.setTooltip ("About Jousimies, and how its controls work");
    name.onClick = [this] { showAbout (! about->isVisible()); };

    auto& before = header.add<StepButton> ({ 472, 16, 36, 40 }, "Previous preset", Towards::left);
    auto& after  = header.add<StepButton> ({ 508, 16, 36, 40 }, "Next preset", Towards::right);
    before.setTooltip ("The preset before this one, in the list of the Presets page");
    after.setTooltip ("The next preset, in the list of the Presets page");
    before.onClick = [this] { presetsPage->step (-1); };
    after.onClick  = [this] { presetsPage->step (+1); };
    presetTitle = &header.add<PresetTitle> ({ 544, 4, 520, 66 });
    presetTitle->setTooltip ("The preset that is loaded. A click opens the Presets page");
    presetTitle->onClick = [this] { showPage (presets); };

    auto& save = header.add<WordButton> ({ 1068, 18, 62, 36 }, "Save", WordButton::Kind::plain);
    save.setTooltip ("Saves the sound as a preset of your own");
    save.onClick = [this] { showPage (presets); presetsPage->startSaving(); };

    const std::pair<const char*, const char*> words[] = {
        { "Synth",    "The sound: instrument, tone, envelopes and what moves them" },
        { "FX",       "Distortion, phaser, chorus, delay, reverb, equaliser and compressor, in any order" },
        { "Bowshots", "Phrases in the key you hold, in time with the song" },
        { "Presets",  "Every preset by category, genre and character, your own, and packs" } };
    int x = 1172;
    for (int i = 0; i < numPages; ++i)
    {
        auto& tab = header.add<WordButton> ({ x, 18, 10, 36 }, words[i].first, WordButton::Kind::page, Size::title);
        tab.setSize (tab.bestWidth(), 36);
        tab.setTooltip (words[i].second);
        tab.setRadioGroupId (0x7AB5);
        tab.onClick = [this, i] { if (tabs[(size_t) i]->getToggleState()) showPage (i); };
        x += tab.getWidth() + 4;
        tabs[(size_t) i] = &tab;
    }

    meter = &header.add<OutputMeter> ({ 1560, 8, 160, 60 });
    auto& panic = header.add<WordButton> ({ 1750, 18, 62, 36 }, "Panic", WordButton::Kind::careful);
    panic.setTooltip ("Stops all sound at once");
    panic.onClick = [this] { processor.requestPanic(); };

    if (pcKeyboard)
    {
        keysLabel = &header.add<juce::Label> ({ 1690, 46, 110, 20 });
        keysLabel->setFont (letters (Size::small));
        keysLabel->setColour (juce::Label::textColourId, Colours::soft);
        keysLabel->setJustificationType (juce::Justification::centredRight);
        keysLabel->setBorderSize ({});
        keysLabel->setText ("Keys from C" + juce::String (pcOctave), juce::dontSendNotification);
        keysLabel->setTooltip ("The computer keyboard plays: Z to M and Q to P are the white keys, the row above them the black ones. Page Up and Page Down move it by an octave");
    }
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
        keysLabel->setText ("Keys from C" + juce::String (pcOctave), juce::dontSendNotification);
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

//==============================================================================
void JousimiesEditor::showPage (int page)
{
    showAbout (false);
    for (int i = 0; i < numPages; ++i)
    {
        pages[(size_t) i]->setVisible (i == page);
        tabs[(size_t) i]->setToggleState (i == page, juce::dontSendNotification);
    }
}

void JousimiesEditor::showAbout (bool shouldBeShown)
{
    about->setVisible (shouldBeShown);
    if (shouldBeShown) about->grabKeyboardFocus();
}

void JousimiesEditor::paint (juce::Graphics& g) { g.fillAll (Colours::panel); }

void JousimiesEditor::resized()
{
    const float scale = juce::jmin ((float) getWidth() / (float) kDesignWidth, (float) getHeight() / (float) kDesignHeight);
    canvas.setBounds (0, 0, kDesignWidth, kDesignHeight);
    canvas.setTransform (juce::AffineTransform::scale (scale));
}

void JousimiesEditor::timerCallback()
{
    const auto info = processor.getPresetManager().getCurrentInfo();
    juce::StringArray tags { info.category };
    for (auto& t : { info.genre, info.character }) tags.add (t.toLowerCase());
    tags.removeEmptyStrings();
    presetTitle->set (processor.getPresetManager().getCurrentName(), tags.joinIntoString (", "));
    meter->tick (processor.takeOutputPeak(), processor.getEngine().getModView().limiter.load (std::memory_order_relaxed), processor.getNumActiveVoices());
}

} // namespace jousimies
