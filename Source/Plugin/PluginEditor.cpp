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
#include "KeyboardView.h"

namespace jousimies
{

//==============================================================================
namespace
{
    /** The name on the panel. A click tells about the plugin. */
    struct NameButton : juce::Button
    {
        NameButton() : juce::Button ("About Jousimies")      { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paintButton (juce::Graphics& g, bool, bool) override { drawName (g, { 0.0f, (float) getHeight() - 3.0f }); }
    };

    /** The list of looks. */
    struct LookButton : juce::Button
    {
        LookButton() : juce::Button ("Look") {}
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            if (over || down) g.fillAll (Colours::raised);
            print (g, "Look", 10.0f, (float) getHeight() * 0.5f + 6.0f, letters (Size::body), Colours::print);
            chevron (g, { (float) getWidth() - 14.0f, (float) getHeight() * 0.5f + 1.0f }, 5.0f, Towards::down, Colours::print);
        }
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

/** The preset that is loaded, the largest words in the window. A click opens the Browser. */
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
        auto font = letters (Size::name, Weight::semibold);
        const float room = (float) getWidth() - 16.0f;
        // A long name is written smaller, down to two thirds; what is longer still is cut.
        if (const float width = widthOf (name, font); width > room) font = font.withHeight (font.getHeight() * juce::jmax (0.66f, 0.99f * room / width));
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

/** The MIDI controllers of the standalone app: which are plugged in, a lamp that lights when one is played, and a menu to
    switch each on and off. While a control waits for its controller, it says so. */
class JousimiesEditor::Controllers : public juce::Button
{
public:
    explicit Controllers (JousimiesProcessor& p) : juce::Button ("Controllers"), processor (p)
    {
        setTooltip ("The MIDI controllers that are plugged in. To move a control with a knob of yours, right-click the control and choose Link to controller");
        onClick = [this] { if (auto* map = processor.getControllerMap(); map != nullptr && map->getWaiting().isNotEmpty()) map->stopWaiting(); else showMenu(); };
        tick();
    }

    void tick()
    {
        const auto count = processor.getMidiCount();
        if (count != lastCount) { lastCount = count; litFor = 5; } else if (litFor > 0) --litFor;
        juce::String now;
        bool waits = false;
        if (auto* map = processor.getControllerMap(); map != nullptr && map->getWaiting().isNotEmpty()) { now = "Move a knob to link it"; waits = true; }
        else
        {
            juce::StringArray open;
            if (processor.getControllerPorts) for (const auto& port : processor.getControllerPorts()) if (port.open) open.add (port.name);
            now = open.isEmpty() ? juce::String ("No controller") : open.size() == 1 ? open[0] : juce::String (open.size()) + " controllers";
        }
        if (now != text || (litFor > 0) != lit) { text = now; lit = litFor > 0; calls = waits; repaint(); }
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto font = letters (Size::small, calls ? Weight::semibold : Weight::regular);
        const float room = (float) getWidth() - 26.0f, middle = (float) getHeight() * 0.5f;
        if (over || down) { g.setColour (Colours::raised); g.fillRect (0.0f, 0.0f, 28.0f + juce::jmin (room, widthOf (text, font)) + 4.0f, (float) getHeight()); }
        lamp (g, { 11.0f, middle }, lit, over, 5.0f);
        print (g, text, 24.0f, middle + 5.0f, font, over || calls ? Colours::print : Colours::soft, Align::left, room);
    }

private:
    void showMenu()
    {
        juce::PopupMenu menu;
        const auto safe = juce::Component::SafePointer<Controllers> (this);
        const auto ports = processor.getControllerPorts ? processor.getControllerPorts() : std::vector<JousimiesProcessor::ControllerPort>();
        menu.addSectionHeader ("Listen to");
        if (ports.empty()) menu.addItem ("Plug in a controller and it is found", false, false, nullptr);
        for (const auto& port : ports)
            menu.addItem (port.wanted && ! port.open ? port.name + " (in use by another program)" : port.name, true, port.open,
                          [safe, id = port.id, on = port.open] { if (safe != nullptr) safe->processor.setControllerPort (id, ! on); });

        if (auto* map = processor.getControllerMap())
        {
            menu.addSectionHeader ("Linked controls");
            const auto& links = map->getLinks();
            if (links.empty()) menu.addItem ("Right-click a control to link it", false, false, nullptr);
            for (const auto& link : links)
                if (auto* p = processor.getState().getParameter (link.paramID))
                {
                    juce::PopupMenu one;
                    one.addItem ("Remove the link", [safe, id = link.paramID] { if (safe != nullptr) safe->processor.getControllerMap()->unlink (id); });
                    menu.addSubMenu (p->getName (60) + ": " + map->sourceOf (link.paramID).toLowerCase(), one);
                }
            if (links.size() > 1) menu.addItem ("Remove all links", [safe] { if (safe != nullptr) safe->processor.getControllerMap()->unlinkAll(); });
        }
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
    }

    JousimiesProcessor& processor;
    juce::String text;
    uint32_t lastCount = 0;
    int litFor = 0;
    bool lit = false, calls = false;        // calls: a control waits for its controller
};

/** What this is, how its controls work, what one may do with it, and whose work is in it. It lies over the page until
    the next click. */
class JousimiesEditor::About : public juce::Component
{
public:
    explicit About (std::function<void()> close) : onClose (std::move (close))
    {
        setWantsKeyboardFocus (true);
        const juce::String site (JousimiesProcessor::kWebsite);
        if (site.isEmpty()) return;
        website = std::make_unique<Link> (site);
        website->setTopLeftPosition ((int) kFirst, 234);
        website->onClick = [site] { juce::URL ("https://" + site).launchInDefaultBrowser(); };
        addAndMakeVisible (*website);
    }
    void mouseDown (const juce::MouseEvent&) override       { onClose(); }
    bool keyPressed (const juce::KeyPress& key) override    { if (key != juce::KeyPress::escapeKey) return false; onClose(); return true; }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (sheet());
        g.setColour (Colours::panel);
        g.fillPath (sagittarius ({ 100.0f, 120.0f, 560.0f, 560.0f }));

        const auto title = letters (Size::title, Weight::semibold), body = letters (Size::body), strong = letters (Size::body, Weight::semibold);
        const auto line = [] (float y, int i) { return y + 34.0f + 28.0f * (float) i; };
        using Row = std::pair<const char*, const char*>;
        const auto table = [&] (float x, float y, float tab, std::initializer_list<Row> rows)
        {
            int i = 0;
            for (const auto& row : rows)
            {
                print (g, row.first,  x,       line (y, i),   strong, Colours::print);
                print (g, row.second, x + tab, line (y, i++), body,   Colours::soft);
            }
        };

        print (g, juce::String ("Jousimies ") + JousimiesProcessor::kVersionString, kFirst, 160.0f, letters (Size::name, Weight::semibold), Colours::print);
        print (g, "Freeware. Free for everyone.", kFirst, 196.0f, title, Colours::print);
        print (g, "It needs no key, no account and no internet, and it never calls home.", kFirst, 224.0f, body, Colours::soft);

        const float upper = 306.0f, lower = 550.0f;
        print (g, "How the controls work", kFirst, upper, title, Colours::print);
        table (kFirst, upper, 160.0f, {
            { "Drag up or down", "changes a value" },             { "Drag with Shift", "changes it eight times finer" },   { "Double-click", "sets it back to its default" },
            { "Click a number", "types a new one" },              { "Mouse wheel", "moves it a little" },                  { "Right-click", "opens the menu of your host" } });

        print (g, "What you may do with it", kSecond, upper, title, Colours::print);
        table (kSecond, upper, 70.0f, {
            { "Use it", "for any music, also music you sell" },   { "Share it", "with anyone, as it is" },                 { "Never", "sell it, alone or with something else" } });
        print (g, "The whole license is in LICENSE.txt.", kSecond, line (upper, 3), body, Colours::soft);

        print (g, "Whose work is in it", kFirst, lower, title, Colours::print);
        table (kFirst, lower, 160.0f, {
            { "JUCE 8", "Raw Material Software" },                { "VST3 SDK", "Steinberg" },
            { "FL Studio SDK", "Image-Line" },                    { "Barlow", "The Barlow Project Authors" },
            { "Uncial Antiqua", "Astigmatic" },                   { "Almendra", "Ana Sanfelippo" } });

        print (g, "More about it", kSecond, lower, title, Colours::print);
        print (g, "The user's guide is a PDF in the same download.", kSecond, line (lower, 0), body, Colours::soft);
        print (g, "Jousimies is Finnish for the archer, Sagittarius.", kSecond, line (lower, 1), body, Colours::soft);
    }

private:
    static constexpr float kFirst = 760.0f, kSecond = 1320.0f;   // the two columns

    /** An address that opens in the browser: underlined, and the line gets bright when it is pointed at. */
    class Link : public juce::Button
    {
    public:
        explicit Link (const juce::String& address) : juce::Button (address)
        {
            setButtonText (address);
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            setSize ((int) std::ceil (widthOf (address, font())), 28);
        }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            print (g, getButtonText(), 0.0f, 18.0f, font(), Colours::print);
            g.setColour (over || down ? Colours::print : Colours::line);
            g.fillRect (0, 23, getWidth(), 1);
        }

    private:
        static juce::Font font()    { return letters (Size::body, Weight::semibold); }
    };

    std::function<void()> onClose;
    std::unique_ptr<Link> website;
};

//==============================================================================
void JousimiesEditor::Canvas::paint (juce::Graphics& g)
{
    if (! scenic())
    {
        g.fillAll (Colours::panel);
        g.setColour (Colours::print);
        g.fillRect (0, Grid::header - 1, kDesignWidth, 2);
        return;
    }
    rooms->draw (g, page);
    if (getHeight() <= kDesignHeight) return;
    g.setGradientFill ({ juce::Colour (0xff0a0706), 0.0f, (float) kDesignHeight, juce::Colour (0xff1d120b), 0.0f, (float) getHeight(), false });     // the keyboard stands on dark wood
    g.fillRect (0, kDesignHeight, kDesignWidth, getHeight() - kDesignHeight);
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

    build();
    setResizable (true, true);
    setSize (kDesignWidth * 9 / 10, kDesignHeight * 9 / 10);
    showKeyboard (processor.isKeyboardShown());

    timerCallback();
    startTimerHz (30);
    looks->addChangeListener (this);
}

void JousimiesEditor::build()
{
    // (in this order: what points at a page goes before it)
    presetTitle = nullptr; meter = nullptr; keysLabel = nullptr; keyboardLamp = nullptr; controllers = nullptr; lookButton = nullptr; presetsPage = nullptr; tabs.fill (nullptr);
    about.reset(); keyboard.reset(); header.reset();
    for (auto& page : pages) page.reset();

    auto browser = std::make_unique<PresetsPage> (processor);
    presetsPage = browser.get();
    pages[synth]    = std::make_unique<SynthPage> (processor);
    pages[fx]       = std::make_unique<FxPage> (processor);
    pages[bowshots] = std::make_unique<BowshotsPage> (processor);
    pages[presets]  = std::move (browser);
    for (auto& page : pages) { page->setBounds (kWindow); canvas.addChildComponent (*page); }

    keyboard = std::make_unique<KeyboardView> (processor);
    keyboard->setBounds (0, kDesignHeight, kDesignWidth, KeyboardView::height);
    canvas.addChildComponent (*keyboard);
    if (pcKeyboard) keyboard->setLetters (12 * (pcOctave + 1));

    header = std::make_unique<Page>();
    canvas.addAndMakeVisible (*header);
    header->setBounds (kWindow.withHeight (Grid::header));
    buildHeader();
    about = std::make_unique<About> ([this] { showAbout (false); });
    about->setBounds (kWindow.withTrimmedTop (Grid::header + 1));
    canvas.addChildComponent (*about);
    showPage (processor.getWindowPage());
}

void JousimiesEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    releasePcKeys();
    lnf->takeColours();
    const bool withKeyboard = keyboard->isVisible();
    build();
    keyboard->setVisible (withKeyboard);
    keyboardLamp->setToggleState (withKeyboard, juce::dontSendNotification);
    sendLookAndFeelChange();
    timerCallback();
    repaint();
}

void JousimiesEditor::showLooks()
{
    juce::PopupMenu menu;
    static const char* const about[] = { "Scene: a workshop in a winter night", "Dark: plain and clear", "Light: plain and clear" };
    for (int i = 0; i < 3; ++i) menu.addItem (about[i], true, (int) Looks::now() == i, [i] { juce::SharedResourcePointer<Looks>()->set ((Look) i); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (lookButton));
}

void JousimiesEditor::buildHeader()
{
    auto& name = header->add<NameButton> ({ 40, 12, 212, 44 });
    name.setTooltip ("About Jousimies, and how its controls work");
    name.onClick = [this] { showAbout (! about->isVisible()); };

    keyboardLamp = &header->add<Lamp> ({ 276, pcKeyboard ? 12 : 22, 10, 28 }, "Keyboard");
    keyboardLamp->setSize (keyboardLamp->bestWidth(), 28);
    keyboardLamp->setTooltip ("Shows a keyboard under the pages, to play with the mouse: the lower on a key, the harder. Keys that sound are gold");
    keyboardLamp->onClick = [this] { showKeyboard (keyboardLamp->getToggleState()); };
    lookButton = &header->add<LookButton> ({ 384, pcKeyboard ? 12 : 22, 76, 28 });
    lookButton->setTooltip ("How the window looks: the workshop, or plain and clear, dark or light. It goes for every window and is no part of a preset");
    lookButton->onClick = [this] { showLooks(); };
    if (pcKeyboard) controllers = &header->add<Controllers> ({ 274, 40, 190, 24 }, processor);

    auto& before = header->add<StepButton> ({ 472, 16, 36, 40 }, "Previous preset", Towards::left);
    auto& after  = header->add<StepButton> ({ 508, 16, 36, 40 }, "Next preset", Towards::right);
    before.setTooltip ("The preset before this one, in the list of the Browser");
    after.setTooltip ("The next preset, in the list of the Browser");
    before.onClick = [this] { presetsPage->step (-1); };
    after.onClick  = [this] { presetsPage->step (+1); };
    presetTitle = &header->add<PresetTitle> ({ 544, 4, 520, 66 });
    presetTitle->setTooltip ("The preset that is loaded. A click opens the Browser");
    presetTitle->onClick = [this] { showPage (presets); };

    auto& save = header->add<WordButton> ({ 1068, 18, 62, 36 }, "Save", WordButton::Kind::plain);
    save.setTooltip ("Saves the sound as a preset of your own");
    save.onClick = [this] { showPage (presets); presetsPage->startSaving(); };

    const std::pair<const char*, const char*> words[] = {
        { "Synth",    "The sound: instrument, tone, envelopes and what moves them" },
        { "FX",       "Distortion, phaser, chorus, delay, reverb, equalizer and compressor, in any order" },
        { "Bowshots", "Phrases in the key you hold, in time with the song" },
        { "Browser",  "Every preset: find one, hear it, load it, and save your own" } };
    int x = 1172;
    for (const int i : { (int) presets, (int) synth, (int) fx, (int) bowshots })          // (the Browser stands first, where the work begins)
    {
        auto& tab = header->add<WordButton> ({ x, 18, 10, 36 }, words[i].first, WordButton::Kind::page, Size::title);
        tab.setSize (tab.bestWidth(), 36);
        tab.setTooltip (words[i].second);
        tab.setRadioGroupId (0x7AB5);
        tab.onClick = [this, i] { if (tabs[(size_t) i]->getToggleState()) showPage (i); };
        x += tab.getWidth() + 4;
        tabs[(size_t) i] = &tab;
    }

    meter = &header->add<OutputMeter> ({ 1560, 8, 160, 60 });
    auto& panic = header->add<WordButton> ({ 1750, 18, 62, 36 }, "Panic", WordButton::Kind::careful);
    panic.setTooltip ("Stops all sound at once");
    panic.onClick = [this] { processor.requestPanic(); };

    if (pcKeyboard)
    {
        keysLabel = &header->add<juce::Label> ({ 1690, 46, 110, 20 });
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
        keyboard->setLetters (12 * (pcOctave + 1));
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
            processor.pressKey (note, 0.8f);
        }
        else
        {
            processor.releaseKey (pcNote[i]);
            pcNote[i] = -1;
        }
    }
    return used;
}

void JousimiesEditor::releasePcKeys()
{
    for (auto& n : pcNote)
        if (n >= 0) { processor.releaseKey (n); n = -1; }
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
    looks->removeChangeListener (this);
    releasePcKeys();
    keyboard.reset();
    setLookAndFeel (nullptr);
    if (--openWindows == 0)   // the last window closes
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

//==============================================================================
void JousimiesEditor::showPage (int page)
{
    showAbout (false);
    canvas.page = page;
    processor.setWindowPage (page);
    if (scenic()) canvas.repaint();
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

int JousimiesEditor::designHeight() const noexcept      { return kDesignHeight + (keyboard->isVisible() ? KeyboardView::height : 0); }

/** The keyboard makes the window higher, which a small screen may have no room for. */
float JousimiesEditor::scaleThatFits (float wanted) const
{
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    const auto* display = isShowing() ? displays.getDisplayForRect (getScreenBounds()) : displays.getPrimaryDisplay();
    if (display == nullptr) return wanted;
    constexpr int frame = 80;                                   // what a host has round it
    return juce::jlimit (0.5f, wanted, (float) (display->userArea.getHeight() - frame) / (float) designHeight());
}

void JousimiesEditor::showKeyboard (bool shouldBeShown)
{
    const float wide = (float) getWidth() / (float) kDesignWidth, tall = (float) getHeight() / (float) designHeight();
    const float scale = std::abs (wide - tall) < 0.003f ? wide : juce::jmin (wide, tall);       // (the height is rounded: the width says it better)
    keyboard->setVisible (shouldBeShown);
    keyboardLamp->setToggleState (shouldBeShown, juce::dontSendNotification);
    processor.setKeyboardShown (shouldBeShown);

    const int high = designHeight();
    auto* limits = getConstrainer();
    if (limits != nullptr) limits->setFixedAspectRatio (0.0);
    setResizeLimits (kDesignWidth / 2, high / 2, kDesignWidth * 2, high * 2);
    if (limits != nullptr) limits->setFixedAspectRatio ((double) kDesignWidth / (double) high);

    float next = scale;
    if (shouldBeShown)
    {
        next = scaleThatFits (scale);
        scaleBefore = scale;
        scaleSince = next;
    }
    else if (std::abs (scale - scaleSince) < 0.005f) next = scaleBefore;        // (nobody has changed the size since)
    setSize (juce::roundToInt (next * (float) kDesignWidth), juce::roundToInt (next * (float) high));
    resized();                                                  // (a host may keep the window as it is)

    if (! pcKeyboard || ! isShowing()) return;                  // the app's own window: not below the edge of the screen
    if (auto* window = getTopLevelComponent())
        if (const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (window->getScreenBounds()))
            window->setTopLeftPosition (window->getX(), juce::jmax (display->userArea.getY(), juce::jmin (window->getY(), display->userArea.getBottom() - window->getHeight())));
}

void JousimiesEditor::paint (juce::Graphics& g) { g.fillAll (Colours::panel); }

void JousimiesEditor::resized()
{
    const float scale = juce::jmin ((float) getWidth() / (float) kDesignWidth, (float) getHeight() / (float) designHeight());
    canvas.setBounds (0, 0, kDesignWidth, designHeight());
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
    if (processor.isKeyboardShown() != keyboard->isVisible()) showKeyboard (processor.isKeyboardShown());      // (another project has been loaded into this one)
    if (keyboard->isVisible()) keyboard->tick();
    if (controllers != nullptr) controllers->tick();
}

} // namespace jousimies
