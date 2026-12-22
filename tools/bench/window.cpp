/*
  ==============================================================================
    Jousimies - tools/bench/window.cpp

    Pictures of the plugin's window without a screen to look at: the window lives
    in memory and the engine runs beside it in real time.

      python3 tools/bench/build_window.py build/window       (needs a finished build of the plugin on Linux)
      build/window <commands ...>                            (needs an X server: Xvfb will do)

    Commands, one after the other:
      set <id> <value>                  a parameter, in its own unit
      preset <name>                     a factory preset
      click <x> <y>                     the button at this place of the 1840 x 880 design
      on <note> <velocity>, off <note>  a key
      wait <ms>
      shot <file.png> <scale> [x y w h] a picture of the window, or of a part of it
  ==============================================================================
*/
#include "Plugin/PluginProcessor.h"
#include "Plugin/PluginEditor.h"

using namespace juce;

struct Runner final : Timer
{
    Runner (StringArray a) : args (std::move (a))
    {
        proc.setPlayConfigDetails (0, 2, 48000.0, 480);
        proc.prepareToPlay (48000.0, 480);
        editor.reset (proc.createEditor());
        editor->setSize (1840, 880);
        editor->setVisible (true);
        startTimer (10);
    }

    void timerCallback() override
    {
        const double now = Time::getMillisecondCounterHiRes();
        if (last < 0) last = now;
        while (last < now) { render(); last += 10.0; }
        if (waiting > 0) { waiting -= (int) (now - before); before = now; if (waiting > 0) return; }
        before = now;
        if (at >= args.size()) { stopTimer(); editor.reset(); MessageManager::getInstance()->stopDispatchLoop(); return; }
        const auto c = args[at++];
        auto next = [this] { return args[at++]; };
        if (c == "set")
        {
            const auto id = next(); const float v = next().getFloatValue();
            if (auto* p = proc.getState().getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); else std::printf ("no parameter %s\n", id.toRawUTF8());
        }
        else if (c == "preset") { const auto n = next(); if (! loadPreset (n)) std::printf ("no preset %s\n", n.toRawUTF8()); }
        else if (c == "click")
        {
            const int x = next().getIntValue(), y = next().getIntValue();
            for (auto* comp = editor->getComponentAt (x, y); comp != nullptr; comp = comp->getParentComponent())
                if (auto* b = dynamic_cast<Button*> (comp)) { b->triggerClick(); std::printf ("click: %s\n", b->getButtonText().toRawUTF8()); break; }
        }
        else if (c == "on")  { const int n = next().getIntValue(); midi.addEvent (MidiMessage::noteOn (1, n, next().getFloatValue()), 0); }
        else if (c == "off") { midi.addEvent (MidiMessage::noteOff (1, next().getIntValue()), 0); }
        else if (c == "wait") waiting = next().getIntValue();
        else if (c == "shot")
        {
            const File f (next()); const float scale = next().getFloatValue();
            Rectangle<int> area (0, 0, 1840, 880);
            if (at < args.size() && args[at].containsOnly ("0123456789")) { const int x = next().getIntValue(), y = next().getIntValue(), w = next().getIntValue(); area = { x, y, w, next().getIntValue() }; }
            auto image = editor->createComponentSnapshot (area, true, scale);
            f.deleteFile(); FileOutputStream out (f); PNGImageFormat().writeImageToStream (image, out);
            std::printf ("%s %d x %d\n", f.getFullPathName().toRawUTF8(), image.getWidth(), image.getHeight());
        }
        else std::printf ("? %s\n", c.toRawUTF8());
    }

    bool loadPreset (const String& name)
    {
        auto& pm = proc.getPresetManager();
        const auto& all = pm.getPresets();
        for (int i = 0; i < all.size(); ++i) if (all.getReference (i).name == name) { pm.loadPreset (i); return true; }
        return false;
    }

    void render() { AudioBuffer<float> b (2, 480); b.clear(); proc.processBlock (b, midi); midi.clear(); }

    StringArray args; int at = 0, waiting = 0; double last = -1, before = 0;
    MidiBuffer midi;
    jousimies::JousimiesProcessor proc;
    std::unique_ptr<AudioProcessorEditor> editor;
};

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    StringArray a; for (int i = 1; i < argc; ++i) a.add (argv[i]);
    { Runner r (a); MessageManager::getInstance()->runDispatchLoop(); }
    return 0;
}
