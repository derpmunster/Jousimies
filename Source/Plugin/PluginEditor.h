/*
  ==============================================================================
    Jousimies - PluginEditor.h

    The window. Everything is laid out on a canvas of 1840 x 880 units that is
    scaled as a whole, so the window is freely resizable and stays crisp on every
    screen (all drawing is vector, but for the rooms of the Scene, which are twice as
    large as the design).

    The header is on every page: the name, the preset, the four pages (Synth, FX,
    Bowshots, Presets), the level that leaves the synth, and Panic. Under the pages
    there is room for a keyboard, for which the window grows.
  ==============================================================================
*/
#pragma once

#include "PluginProcessor.h"
#include "Widgets.h"

namespace jousimies
{

class PresetsPage;
class KeyboardView;

class JousimiesEditor : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener
{
public:
    explicit JousimiesEditor (JousimiesProcessor&);
    ~JousimiesEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // The standalone app plays notes from the computer keyboard, laid out like FL Studio's
    // typing keyboard: Z S X D C V G B H N J M , L . for one octave and Q 2 W 3 E R 5 T 6 Y 7 U
    // I 9 O 0 P for the next. Page Up / Page Down move both by an octave.
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool isKeyDown) override;
    void focusOfChildComponentChanged (FocusChangeType) override;
    void visibilityChanged() override;

    static constexpr int kDesignWidth  = 1840;
    static constexpr int kDesignHeight = 880;

private:
    enum PageIndex { synth = 0, fx, bowshots, presets, numPages };
    struct Canvas : juce::Component
    {
        Canvas()                                 { setComponentID (kCanvasID); setOpaque (true); }
        void paint (juce::Graphics&) override;
        juce::SharedResourcePointer<Rooms> rooms;
        int page = 0;                            // which room of the Scene
    };
    class PresetTitle;
    class OutputMeter;
    class Controllers;
    class About;

    /** Makes everything in the window, in the look that is on. */
    void build();
    void buildHeader();
    void changeListenerCallback (juce::ChangeBroadcaster*) override;      // another look has been chosen, here or in another window
    void showLooks();
    void showPage (int page);
    void showAbout (bool shouldBeShown);
    /** Makes room for the keyboard, or takes it away. The scale stays, unless the screen is too low for it. */
    void showKeyboard (bool shouldBeShown);
    int  designHeight() const noexcept;
    float scaleThatFits (float wanted) const;
    void timerCallback() override;

    JousimiesProcessor& processor;
    APVTS& state;
    juce::SharedResourcePointer<Looks> looks;               // (first: the others take their colours from it)
    juce::SharedResourcePointer<JousimiesLookAndFeel> lnf;   // one for all open windows; also the default, so menus and tool tips match
    Canvas canvas;
    std::array<std::unique_ptr<juce::Component>, numPages> pages;
    PresetsPage* presetsPage = nullptr;

    std::unique_ptr<Page> header;
    PresetTitle* presetTitle = nullptr;
    OutputMeter* meter = nullptr;
    std::array<WordButton*, numPages> tabs {};
    juce::Label* keysLabel = nullptr;            // standalone: where the computer keyboard starts
    Lamp* keyboardLamp = nullptr;
    juce::Button* lookButton = nullptr;
    Controllers* controllers = nullptr;          // standalone: the MIDI controllers
    std::unique_ptr<KeyboardView> keyboard;
    float scaleBefore = 0.0f, scaleSince = 0.0f; // where the keyboard has made the window smaller: from what, to what
    std::unique_ptr<About> about;

    // Computer keyboard (standalone only): which note each key holds now (-1 = up).
    struct PcKey { int keyCode; int semitone; };
    static const std::array<PcKey, 32> kPcKeys;
    std::array<int, 32> pcNote;
    int  pcOctave = 3;            // the octave of the Z row: C3 = MIDI note 48
    bool pcKeyboard = false;
    void releasePcKeys();

    juce::TooltipWindow tooltips { &canvas, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (JousimiesEditor)
};

} // namespace jousimies
