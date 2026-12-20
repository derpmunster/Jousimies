/*
  ==============================================================================
    Jousimies - FxPage.h

    The FX page: seven effects (ported from TapparSAW) in an order you set.

      - The tiles along the top show the signal path, left to right.
        Click a tile to switch that effect on or off; drag it sideways to
        change the order. The panels below stay where they are.
      - Distortion shows its curve, the EQ shows its curve over a live
        spectrum (drag the points; mouse wheel on a bell sets its width),
        the compressor shows each band's level and gain change, with solo.
  ==============================================================================
*/
#pragma once

#include "PluginProcessor.h"
#include "Widgets.h"

namespace jousimies
{

class FxPage : public juce::Component, private juce::Timer
{
public:
    explicit FxPage (JousimiesProcessor&);
    ~FxPage() override;

    void resized() override;
    void visibilityChanged() override;

    /** The order strip, the panels and the displays (also used by the editor's tooltips). */
    class OrderStrip;
    class DistCurve;
    class EqDisplay;
    class CompMeters;

private:
    void timerCallback() override;
    Panel& makePanel (const juce::String& title);
    void applyCompStyle (int index);
    int  currentCompStyle() const;
    void showEqPoint();
    void updateEqButtons();

    JousimiesProcessor& processor;
    APVTS& state;

    std::unique_ptr<OrderStrip> strip;
    std::vector<std::unique_ptr<Panel>> panels;
    Panel *distPanel = nullptr, *phPanel = nullptr, *chPanel = nullptr, *dlPanel = nullptr,
          *rvPanel = nullptr, *eqPanel = nullptr, *compPanel = nullptr;
    std::map<Panel*, std::vector<juce::Component*>> items;   // knobs / boxes per panel, in layout order
    std::map<Panel*, Toggle*> onSwitch;
    DistCurve* distCurve = nullptr;
    EqDisplay* eqDisplay = nullptr;
    CompMeters* compMeters = nullptr;
    juce::ComboBox* compStyleBox = nullptr;
    juce::Label eqPointName, eqHint;                       // under the EQ picture: the selected point ...
    std::vector<std::unique_ptr<Knob>> eqPointKnobs;       // ... its knobs (frequency, gain, width) ...
    juce::TextButton eqAdd { "+ ADD BELL" }, eqRemove { "REMOVE BELL" };   // ... and adding / removing bells
    std::array<std::vector<juce::Component*>, 3> bandKnobs;
    std::vector<juce::Component*> compGlobal;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FxPage)
};

} // namespace jousimies
