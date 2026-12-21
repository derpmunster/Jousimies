/*
  ==============================================================================
    Jousimies - PluginEditor.h

    Everything is laid out on a fixed 1840 x 880 design canvas that is scaled
    as a whole, so the window is freely resizable and stays crisp on HiDPI /
    Retina screens (all drawing is vector). The left 1440 is the synth as it
    was; the column on the right holds what is edited by drawing: the envelopes
    and the Strings panel.
  ==============================================================================
*/
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "JousimiesLookAndFeel.h"
#include "PluginProcessor.h"
#include "Widgets.h"
#include "FxPage.h"
#include "BowshotsPage.h"
#include "PresetsPage.h"
#include "EnvelopeEditor.h"

namespace jousimies
{

/** XY pad: X = Ensemble <-> Granular, Y = Strings <-> Choir. */
class XYPad : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit XYPad (APVTS& state);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    void timerCallback() override { repaint(); }
    void setFromMouse (juce::Point<float>);
    juce::Rectangle<float> padArea() const { return getLocalBounds().toFloat().reduced (20.0f, 18.0f); }

    juce::RangedAudioParameter* px;
    juce::RangedAudioParameter* py;
    juce::RangedAudioParameter* choirOn;
    juce::RangedAudioParameter* choirEngine;
    juce::RangedAudioParameter* stringEngine;
};

/** 16-step trance-gate editor: drag bars to set step levels. */
class GateGrid : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit GateGrid (APVTS& state);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void setPlayingStep (int s) { if (s != playingStep) { playingStep = s; repaint(); } }

private:
    void edit (juce::Point<float>);

    std::array<juce::RangedAudioParameter*, dsp::kGateMaxSteps> steps {};
    juce::RangedAudioParameter* numSteps = nullptr;
    juce::RangedAudioParameter* gateOn = nullptr;
    int playingStep = -1;
    std::array<bool, dsp::kGateMaxSteps> inGesture {};
};

/** One row of the mod matrix: source, destination, bipolar amount. */
class ModSlotRow : public juce::Component
{
public:
    ModSlotRow (APVTS& state, int index);
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    int index;
    ParamCombo src, dst;
    ParamSlider amount;
    std::unique_ptr<APVTS::ComboBoxAttachment> srcAtt, dstAtt;
    std::unique_ptr<APVTS::SliderAttachment> amtAtt;
};

//==============================================================================
class JousimiesEditor : public juce::AudioProcessorEditor, private juce::Timer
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
    static constexpr int kMainWidth    = 1440;   // the part left of the drawing column

private:
    class Canvas : public juce::Component
    {
    public:
        explicit Canvas (JousimiesEditor& o) : owner (o) {}
        void paint (juce::Graphics& g) override { owner.paintCanvas (g); }
        void resized() override                 { owner.layoutCanvas(); }
    private:
        JousimiesEditor& owner;
    };

    Panel& makePanel (const juce::String& title);
    void paintCanvas (juce::Graphics&);
    void layoutCanvas();
    void timerCallback() override;
    void stepPreset (int delta);

    JousimiesProcessor& processor;
    APVTS& state;
    juce::SharedResourcePointer<JousimiesLookAndFeel> lnf;   // one for all open windows; also the default, so menus and tool tips match
    Canvas canvas { *this };

    // Pages: SYNTH (everything below the header), FX, BOWSHOTS, PRESETS. Each covers the whole canvas.
    juce::Component synthPage;
    std::unique_ptr<FxPage> fxPage;
    std::unique_ptr<BowshotsPage> bowPage;
    std::unique_ptr<PresetsPage> presetsPage;
    juce::TextButton tabSynth { "SYNTH" }, tabFx { "FX" }, tabBow { "BOWSHOTS" }, tabPresets { "PRESETS" };
    void showPage (int page);

    // Header
    juce::TextButton presetButton;      // the loaded preset's name; opens the PRESETS page
    juce::TextButton prevButton { "<" }, nextButton { ">" }, saveButton { "SAVE" }, panicButton { "PANIC" };
    ParamToggle mpeToggle { "MPE" };
    std::unique_ptr<APVTS::ButtonAttachment> mpeAttachment;
    juce::Label voiceLabel;

    std::vector<std::unique_ptr<Knob>> heroKnobs;
    std::vector<std::unique_ptr<Panel>> panels;

    // Widgets that need custom placement, in layout order per panel.
    std::map<Panel*, std::vector<juce::Component*>> rows;
    Panel *xyPanel = nullptr, *choirPanel = nullptr, *granPanel = nullptr, *matrixPanel = nullptr, *gatePanel = nullptr,
          *bowPanel = nullptr, *lfoPanel[2] = { nullptr, nullptr }, *envPanel = nullptr, *stringsPanel = nullptr;
    EnvelopeEditor* envEditor = nullptr;
    StringsPanel* stringsView = nullptr;
    XYPad* xyPad = nullptr;
    GateGrid* gateGrid = nullptr;
    juce::ComboBox* gatePatternBox = nullptr;
    std::vector<Panel*> rowB, rowC;
    void applyGatePattern (int index);   // index == kNumGatePatterns -> random

    // Computer keyboard (standalone only): which note each key holds now (-1 = up).
    struct PcKey { int keyCode; int semitone; };
    static const std::array<PcKey, 32> kPcKeys;
    std::array<int, 32> pcNote;
    int  pcOctave = 3;            // the octave of the Z row: C3 = MIDI note 48
    bool pcKeyboard = false;
    void releasePcKeys();

    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (JousimiesEditor)
};

} // namespace jousimies
