/*
  ==============================================================================
    Jousimies - tools/bench/window.cpp

    Uses the plugin's window without anybody at the screen, and takes pictures of
    it. The engine runs beside it in real time.

      python3 tools/bench/build_window.py build/window       (needs a finished build of the plugin on Linux)
      build/window <commands ...>                            (needs an X server: Xvfb with a screen of 2000 x 1100 will do)
      JOUSIMIES_IN_FL=1 build/window <commands ...>          (as it looks in FL Studio's own plugin: note colours, To piano roll)
      JOUSIMIES_APP=1 build/window <commands ...>            (as in the standalone app, with a controller that is plugged in)

    Commands, one after the other. Places are those of the 1840 x 880 design:
      preset <name>                     a factory preset
      look <Scene|Dark|Light>           how the window looks (kept, as when a user picks it)
      set <id> <value>                  a parameter, in its own unit
      glide <id> <value> <ms>           the same, moved there while the next commands run
      sound <file.wav>                  keeps what is played from here on, and says at what time of the day it began (to go with a film of the screen)
      on <note> <velocity>, off <note>  a key of the MIDI keyboard
      cc <controller> <0 to 127>        a knob of a MIDI controller
      channel <1 to 16>                 on which channel the next ones are: the word they sing, where the words go by colour
      size <width>                      the window, in pixels (1840 unless this is given)
      move <x> <y>                      the mouse, buttons as they are
      press, release                    its left button
      click|double|right <x> <y>        moved there first
      wheel <notches>                   up is above zero
      shift <0|1>                       the Shift key
      tip                               the tool tip of what the mouse is on
      type <text>, key <name>           the computer keyboard ("return", "escape", "page up" ...)
      wait <ms>
      opened                            how long the window took to open and to be drawn for the first time
      load <ms>                         what drawing costs over that time, in per cent of a core
      shot <file.png> <scale> [x y w h] a picture of the window or of a part of it, with open menus and tool tips
  ==============================================================================
*/
#include "Plugin/PluginProcessor.h"
#include "Plugin/PluginEditor.h"
#include <ctime>
#include <juce_audio_formats/juce_audio_formats.h>
#include <dlfcn.h>

using namespace juce;

static double threadSeconds()
{
    timespec t {};
    clock_gettime (CLOCK_THREAD_CPUTIME_ID, &t);
    return (double) t.tv_sec + 1.0e-9 * (double) t.tv_nsec;
}

struct Runner final : Timer
{
    explicit Runner (StringArray a) : args (std::move (a))
    {
        if (proc.isStandalone())
            proc.getControllerPorts = [] { return std::vector<jousimies::JousimiesProcessor::ControllerPort> { { "1", "Launchkey 49 MK3", true, true }, { "2", "nanoKONTROL2", true, false } }; };
        proc.setPlayConfigDetails (0, 2, 48000.0, 480);
        proc.prepareToPlay (48000.0, 480);
        if (SystemStats::getEnvironmentVariable ("JOUSIMIES_IN_FL", {}).isNotEmpty())
            proc.sendToPianoRoll = [] (const std::vector<jousimies::dsp::BowMidiEvent>&) { return true; };
        const double began = Time::getMillisecondCounterHiRes();
        editor.reset (proc.createEditor());
        editor->setBounds (0, 0, 1840, 880);
        editor->setVisible (true);
        if (args.contains ("opened"))
        {
            (void) editor->createComponentSnapshot (editor->getLocalBounds());
            opened = Time::getMillisecondCounterHiRes() - began;
        }
        editor->addToDesktop (0);
        Desktop::setMousePosition ({ 1990, 1090 });            // out of the way
        startTimer (10);
    }

    void timerCallback() override
    {
        const double now = Time::getMillisecondCounterHiRes();
        if (last < 0) last = now;
        for (size_t i = 0; i < glides.size();)
        {
            const auto g = glides[i]; const float u = (float) jlimit (0.0, 1.0, (now - g.start) / g.length);
            g.p->setValueNotifyingHost (g.from + (g.to - g.from) * u * u * (3.0f - 2.0f * u));
            if (u >= 1.0f) glides.erase (glides.begin() + (long) i); else ++i;
        }
        const double before = threadSeconds();
        last = jmax (last, now - 200.0);                       // too slow a build for real time: leave some of the sound out
        while (last < now) { render(); last += 10.0; }
        engineSeconds += threadSeconds() - before;
        if (now < until) return;
        if (loadStart >= 0.0)
        {
            std::printf ("drawing: %.1f %% of a core\n", 100.0 * (threadSeconds() - loadStart - engineSeconds + engineStart) / (loadMs * 0.001));
            loadStart = -1.0;
        }
        if (! pending.empty()) { const auto next = pending.front(); pending.erase (pending.begin()); next(); until = now + 30.0; return; }
        if (at >= args.size()) { stopTimer(); editor.reset(); MessageManager::getInstance()->stopDispatchLoop(); return; }
        command (args[at++], now);
    }

    void command (const String& c, double now)
    {
        const auto next = [this] { return args[at++]; };
        const auto number = [&] { return next().getFloatValue(); };
        if (c == "set")
        {
            const auto id = next(); const float v = number();
            if (auto* p = proc.getState().getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); else std::printf ("no parameter %s\n", id.toRawUTF8());
        }
        else if (c == "glide")
        {
            const auto id = next(); const float v = number(), ms = number();
            if (auto* p = proc.getState().getParameter (id)) glides.push_back ({ p, p->getValue(), p->convertTo0to1 (v), now, (double) ms }); else std::printf ("no parameter %s\n", id.toRawUTF8());
        }
        else if (c == "opened") std::printf ("opened and drawn once in %.0f ms\n", opened);
        else if (c == "sound")
        {
            wav.reset (WavAudioFormat().createWriterFor (new FileOutputStream (File (next())), 48000.0, 2, 16, {}, 0));
            std::printf ("sound from %.3f\n", (double) Time::currentTimeMillis() * 0.001); std::fflush (stdout);
        }
        else if (c == "look")    { const auto n = next(); for (int i = 0; i < 3; ++i) if (n == jousimies::kLookNames[i]) juce::SharedResourcePointer<jousimies::Looks>()->set ((jousimies::Look) i); }
        else if (c == "preset")  { const auto n = next(); if (! loadPreset (n)) std::printf ("no preset %s\n", n.toRawUTF8()); }
        else if (c == "size")    { const int w = next().getIntValue(); editor->setSize (w, w * editor->getHeight() / editor->getWidth()); }
        else if (c == "move")    { const float x = number(), y = number(); moveTo (x, y); }
        else if (c == "press")   button (ModifierKeys::leftButtonModifier);
        else if (c == "release") button (0);
        else if (c == "click" || c == "double" || c == "right")
        {
            const float x = number(), y = number();
            const int which = c == "right" ? ModifierKeys::rightButtonModifier : ModifierKeys::leftButtonModifier;
            moveTo (x, y);
            for (int i = 0; i < (c == "double" ? 2 : 1); ++i) { pending.push_back ([=, this] { button (which); }); pending.push_back ([=, this] { button (0); }); }
        }
        else if (c == "wheel")   { const float n = number(); if (auto* peer = peerUnderMouse()) peer->handleMouseWheel (MouseInputSource::InputSourceType::mouse, peer->globalToLocal (Desktop::getMousePosition().toFloat()), Time::currentTimeMillis(), { 0.0f, n * 0.25f, false, false, false }); }
        else if (c == "shift")   ModifierKeys::currentModifiers = next().getIntValue() != 0 ? ModifierKeys::currentModifiers.withFlags (ModifierKeys::shiftModifier) : ModifierKeys::currentModifiers.withoutFlags (ModifierKeys::shiftModifier);
        else if (c == "tip")     showTip();
        else if (c == "type")    { for (auto ch : next()) editor->getPeer()->handleKeyPress (KeyPress ((int) ch, {}, ch)); }
        else if (c == "key")     editor->getPeer()->handleKeyPress (KeyPress::createFromDescription (next()));
        else if (c == "on")      { const int n = next().getIntValue(); midi.addEvent (MidiMessage::noteOn (channel, n, number()), 0); }
        else if (c == "off")     midi.addEvent (MidiMessage::noteOff (channel, next().getIntValue()), 0);
        else if (c == "cc")      { const int n = next().getIntValue(); midi.addEvent (MidiMessage::controllerEvent (channel, n, next().getIntValue()), 0); }
        else if (c == "channel") channel = jlimit (1, 16, next().getIntValue());
        else if (c == "wait")    until = now + number();
        else if (c == "load")    { loadMs = number(); until = now + loadMs; loadStart = threadSeconds(); engineStart = engineSeconds; }
        else if (c == "shot")
        {
            const File f (next()); const float scale = number();
            Rectangle<float> area (0, 0, 1840, 1840.0f * (float) editor->getHeight() / (float) editor->getWidth());
            if (at < args.size() && args[at].containsOnly ("0123456789")) { const float x = number(), y = number(), w = number(); area = { x, y, w, number() }; }
            picture (f, area * ((float) editor->getWidth() / 1840.0f), scale);
        }
        else std::printf ("? %s\n", c.toRawUTF8());
    }

    // ---- The mouse: the X server moves it, the buttons are given to the window under it ------------------
    void moveTo (float x, float y)
    {
        const float s = (float) editor->getWidth() / 1840.0f;
        Desktop::setMousePosition (Point<float> (x * s, y * s).roundToInt());
    }
    ComponentPeer* peerUnderMouse() const
    {
        const auto p = Desktop::getMousePosition();
        for (int i = Desktop::getInstance().getNumComponents(); --i >= 0;)
            if (auto* c = Desktop::getInstance().getComponent (i))
                if (c->isVisible() && c->getScreenBounds().contains (p)) return c->getPeer();
        return nullptr;
    }
    void button (int flags)
    {
        if (flags != 0) heldBy = peerUnderMouse();
        if (heldBy == nullptr || ! ComponentPeer::isValidPeer (heldBy)) return;
        ModifierKeys::currentModifiers = ModifierKeys::currentModifiers.withoutMouseButtons().withFlags (flags);
        heldBy->handleMouseEvent (MouseInputSource::InputSourceType::mouse, heldBy->globalToLocal (Desktop::getMousePosition().toFloat()), ModifierKeys::currentModifiers,
                                  MouseInputSource::defaultPressure, MouseInputSource::defaultOrientation, Time::currentTimeMillis());
    }

    /** (By itself a tool tip waits for a program in the foreground, which needs a window manager.) */
    void showTip()
    {
        std::function<TooltipWindow* (Component&)> find = [&] (Component& c) -> TooltipWindow*
        {
            if (auto* w = dynamic_cast<TooltipWindow*> (&c)) return w;
            for (auto* child : c.getChildren()) if (auto* w = find (*child)) return w;
            return nullptr;
        };
        auto* window = tips != nullptr ? tips : tips = find (*editor);
        // (What is there now, not what the mouse last reported it was on: that can be a move behind.)
        for (auto* c = editor->getComponentAt (editor->getLocalPoint (nullptr, Desktop::getMousePosition())); c != nullptr && window != nullptr; c = c->getParentComponent())
            if (auto* client = dynamic_cast<TooltipClient*> (c))
                if (client->getTooltip().isNotEmpty()) { window->displayTip (Desktop::getMousePosition(), client->getTooltip()); return; }
        std::printf ("no tool tip\n");
    }

    // ---- Pictures ----------------------------------------------------------------------------------------
    void picture (const File& f, Rectangle<float> area, float scale)
    {
        Image image (Image::RGB, roundToInt (area.getWidth() * scale), roundToInt (area.getHeight() * scale), true);
        {
            Graphics g (image);
            for (int i = 0; i < Desktop::getInstance().getNumComponents(); ++i)
            {
                auto* c = Desktop::getInstance().getComponent (i);
                if (c == nullptr || ! c->isVisible()) continue;
                const auto place = c->getScreenBounds().toFloat();
                g.drawImage (c->createComponentSnapshot (c->getLocalBounds(), true, scale * place.getWidth() / (float) c->getWidth()), (place - area.getPosition()) * scale);
            }
        }
        f.deleteFile();
        FileOutputStream out (f);
        PNGImageFormat().writeImageToStream (image, out);
        std::printf ("%s %d x %d\n", f.getFullPathName().toRawUTF8(), image.getWidth(), image.getHeight());
    }

    bool loadPreset (const String& name)
    {
        auto& pm = proc.getPresetManager();
        const auto& all = pm.getPresets();
        for (int i = 0; i < all.size(); ++i) if (all.getReference (i).name == name) { pm.loadPreset (i); return true; }
        return false;
    }

    void render()
    {
        AudioBuffer<float> b (2, 480); b.clear(); proc.processBlock (b, midi); midi.clear();
        if (wav != nullptr) wav->writeFromAudioSampleBuffer (b, 0, 480);
    }

    struct Glide { AudioProcessorParameter* p; float from, to; double start, length; };
    std::vector<Glide> glides;
    std::unique_ptr<AudioFormatWriter> wav;

    StringArray args;
    int at = 0;
    double last = -1.0, until = 0.0, engineSeconds = 0.0, engineStart = 0.0, loadStart = -1.0, loadMs = 0.0, opened = 0.0;
    std::vector<std::function<void()>> pending;                // the rest of a click, one step at a time
    ComponentPeer* heldBy = nullptr;
    TooltipWindow* tips = nullptr;                             // (it is off the window while it shows nothing)
    MidiBuffer midi;
    int channel = 1;
    jousimies::JousimiesProcessor proc;
    std::unique_ptr<AudioProcessorEditor> editor;
};

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    // Without a window manager some requests of JUCE's fail; Xlib would end the program for that.
    if (auto* xlib = dlopen ("libX11.so.6", RTLD_NOW))
        if (auto* set = (void* (*) (void*)) dlsym (xlib, "XSetErrorHandler"))
            set ((void*) +[] (void*, void*) { return 0; });
    StringArray a;
    for (int i = 1; i < argc; ++i) a.add (String::fromUTF8 (argv[i]));
    if (SystemStats::getEnvironmentVariable ("JOUSIMIES_APP", {}).isNotEmpty()) AudioProcessor::setTypeOfNextNewPlugin (AudioProcessor::wrapperType_Standalone);
    { const auto r = std::make_unique<Runner> (a); MessageManager::getInstance()->runDispatchLoop(); }      // (not on the stack: the engine in it is large)
    return 0;
}
