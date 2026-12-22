/*
  ==============================================================================
    Jousimies - FxPage.h

    The FX page: seven effects (ported from TapparSAW) in an order you set.

      - The fields along the top are the way of the sound, left to right. A click
        switches an effect on or off, dragging one sideways changes the order. The
        sections below stay where they are.
      - Distortion shows its curve, the EQ its curve over a live spectrum (drag the
        points; the mouse wheel on a bell sets its width), and the compressor is a
        table of its three bands, with their levels, what it does to them, and solo.
  ==============================================================================
*/
#pragma once

#include "PluginProcessor.h"
#include "Widgets.h"

namespace jousimies
{

class FxPage : public Page, private juce::Timer
{
public:
    explicit FxPage (JousimiesProcessor&);
    ~FxPage() override;
    void visibilityChanged() override;

    class OrderStrip;
    class DistCurve;
    class EqDisplay;
    class CompMeters;

private:
    void timerCallback() override;
    Page& effect (int which, int x, int y, int width, const juce::String& tip);      // its line, its lamp, and a page for its controls
    void setCompStyle (int index);
    int  currentCompStyle() const;
    void showEqPoint();

    JousimiesProcessor& processor;
    APVTS& state;
    std::array<Page*, dsp::fx::kNumFx> effects {};             // greyed while their lamps are off
    OrderStrip* strip = nullptr;
    DistCurve* distCurve = nullptr;
    EqDisplay* eqDisplay = nullptr;
    CompMeters* compMeters = nullptr;
    juce::ComboBox* compStyle = nullptr;
    std::vector<Page*> eqPoints;                               // the numbers of every point; those of the chosen one are shown
    WordButton *eqAdd = nullptr, *eqRemove = nullptr;
    Knob *echoFree = nullptr, *echoTone = nullptr, *echoCutoff = nullptr, *echoResonance = nullptr;
    std::array<Lamp*, 3> solo {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FxPage)
};

} // namespace jousimies
