/*
  ==============================================================================
    Jousimies - PluginEditor.h

    Single-page UI. Everything is laid out on a fixed 1440 x 880 design canvas
    that is scaled as a whole, so the UI is freely resizable and stays crisp on
    HiDPI / Retina screens (all drawing is vector).
  ==============================================================================
*/
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "JousimiesLookAndFeel.h"
#include "PluginProcessor.h"
#include "Widgets.h"
#include "FxPage.h"
#include "BowshotsPage.h"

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
    juce::ComboBox src, dst;
    juce::Slider amount;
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

    static constexpr int kDesignWidth  = 1440;
    static constexpr int kDesignHeight = 880;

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
    void refreshPresetList();
    void stepPreset (int delta);
    void savePresetDialog();

    JousimiesProcessor& processor;
    APVTS& state;
    juce::SharedResourcePointer<JousimiesLookAndFeel> lnf;   // one for all open windows; also the default, so menus and tool tips match
    Canvas canvas { *this };

    // Pages: SYNTH (everything below the header), FX, BOWSHOTS. Each covers the whole canvas.
    juce::Component synthPage;
    std::unique_ptr<FxPage> fxPage;
    std::unique_ptr<BowshotsPage> bowPage;
    juce::TextButton tabSynth { "SYNTH" }, tabFx { "FX" }, tabBow { "BOWSHOTS" };
    void showPage (int page);

    // Header
    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, saveButton { "SAVE" }, panicButton { "PANIC" };
    juce::ToggleButton mpeToggle { "MPE" };
    std::unique_ptr<APVTS::ButtonAttachment> mpeAttachment;
    juce::Label voiceLabel;

    std::vector<std::unique_ptr<Knob>> heroKnobs;
    std::vector<std::unique_ptr<Panel>> panels;

    // Widgets that need custom placement, in layout order per panel.
    std::map<Panel*, std::vector<juce::Component*>> rows;
    Panel *xyPanel = nullptr, *choirPanel = nullptr, *granPanel = nullptr, *matrixPanel = nullptr, *gatePanel = nullptr,
          *bowPanel = nullptr, *lfoPanel[2] = { nullptr, nullptr };
    XYPad* xyPad = nullptr;
    GateGrid* gateGrid = nullptr;
    juce::ComboBox* gatePatternBox = nullptr;
    juce::TextButton bowPlay { "PLAY" }, bowPause { "PAUSE" }, bowStop { "STOP" };   // in the Bowshots panel
    std::vector<Panel*> rowB, rowC;
    void applyGatePattern (int index);   // index == kNumGatePatterns -> random

    std::unique_ptr<juce::AlertWindow> saveDialog;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (JousimiesEditor)
};

} // namespace jousimies
