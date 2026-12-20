/*
  ==============================================================================
    Jousimies - JousimiesLookAndFeel.h

    Dark, warm, analog-inspired theme. Finnish minimalism: few colours, lots of
    space, thin lines. Amber value arcs on dark walnut knobs.
  ==============================================================================
*/
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace jousimies
{

namespace Colours
{
    inline const juce::Colour background  { 0xff16120f };
    inline const juce::Colour panel       { 0xff211b17 };
    inline const juce::Colour panelEdge   { 0xff3a2f27 };
    inline const juce::Colour amber       { 0xffe0a458 };
    inline const juce::Colour copper      { 0xffc46b3b };
    inline const juce::Colour cream       { 0xffefe3cf };
    inline const juce::Colour dimText     { 0xff9c8b78 };
    inline const juce::Colour knobTop     { 0xff3d322b };
    inline const juce::Colour knobBottom  { 0xff1b1612 };
}

class JousimiesLookAndFeel : public juce::LookAndFeel_V4
{
public:
    JousimiesLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, Colours::background);
        setColour (juce::Slider::textBoxTextColourId, Colours::cream);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Label::textColourId, Colours::cream);
        setColour (juce::ComboBox::backgroundColourId, Colours::panel);
        setColour (juce::ComboBox::outlineColourId, Colours::panelEdge);
        setColour (juce::ComboBox::textColourId, Colours::cream);
        setColour (juce::ComboBox::arrowColourId, Colours::amber);
        setColour (juce::PopupMenu::backgroundColourId, Colours::panel);
        setColour (juce::PopupMenu::textColourId, Colours::cream);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, Colours::amber.withAlpha (0.25f));
        setColour (juce::PopupMenu::highlightedTextColourId, Colours::cream);
        setColour (juce::TextButton::buttonColourId, Colours::panel);
        setColour (juce::TextButton::buttonOnColourId, Colours::amber.withAlpha (0.35f));
        setColour (juce::TextButton::textColourOffId, Colours::cream);
        setColour (juce::TextButton::textColourOnId, Colours::cream);
        setColour (juce::ToggleButton::textColourId, Colours::cream);
        setColour (juce::ToggleButton::tickColourId, Colours::amber);
        setColour (juce::ToggleButton::tickDisabledColourId, Colours::dimText);
        setColour (juce::AlertWindow::backgroundColourId, Colours::panel);
        setColour (juce::AlertWindow::textColourId, Colours::cream);
        setColour (juce::TextEditor::backgroundColourId, Colours::background);
        setColour (juce::TextEditor::textColourId, Colours::cream);
        setColour (juce::TextEditor::outlineColourId, Colours::panelEdge);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                           float startAngle, float endAngle, juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (4.0f);
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float arcRadius = radius - 2.0f;
        const float lineW = juce::jmax (2.0f, radius * 0.08f);
        const float angle = startAngle + pos * (endAngle - startAngle);
        const bool enabled = slider.isEnabled();

        // Track
        juce::Path track;
        track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
        g.setColour (Colours::panelEdge);
        g.strokePath (track, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Value arc
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, angle, true);
        g.setColour (enabled ? Colours::amber : Colours::dimText);
        g.strokePath (value, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Knob body
        const float bodyR = radius * 0.70f;
        juce::ColourGradient grad (Colours::knobTop, centre.x, centre.y - bodyR,
                                   Colours::knobBottom, centre.x, centre.y + bodyR, false);
        g.setGradientFill (grad);
        g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);
        g.setColour (Colours::panelEdge.brighter (0.2f));
        g.drawEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.0f);

        // Pointer
        juce::Path pointer;
        const float pw = juce::jmax (1.5f, radius * 0.06f);
        pointer.addRoundedRectangle (-pw * 0.5f, -bodyR * 0.92f, pw, bodyR * 0.5f, pw * 0.5f);
        g.setColour (Colours::cream);
        g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
    }

    /** Linear bars: bipolar ranges fill from zero (mod matrix amounts). */
    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                           float minPos, float maxPos, juce::Slider::SliderStyle style, juce::Slider& slider) override
    {
        if (style != juce::Slider::LinearBar)
        {
            LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minPos, maxPos, style, slider);
            return;
        }

        auto r = juce::Rectangle<int> (x, y, width, height).toFloat();
        g.setColour (Colours::background);
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (Colours::panelEdge);
        g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);

        const double lo = slider.getMinimum(), hi = slider.getMaximum();
        const float zeroX = (lo < 0.0 && hi > 0.0) ? (float) slider.getPositionOfValue (0.0) : (float) x;
        const float a = juce::jmin (zeroX, sliderPos), b = juce::jmax (zeroX, sliderPos);
        g.setColour ((slider.getValue() < 0.0 ? Colours::copper : Colours::amber).withAlpha (0.85f));
        g.fillRect (juce::Rectangle<float> (a, r.getY() + 2.0f, juce::jmax (1.0f, b - a), r.getHeight() - 4.0f));

        g.setColour (Colours::cream.withAlpha (0.85f));
        g.setFont (juce::Font (juce::FontOptions (11.0f)));
        g.drawText (slider.getTextFromValue (slider.getValue()), r.toNearestInt(), juce::Justification::centred);
    }

    juce::Font getLabelFont (juce::Label&) override          { return juce::Font (juce::FontOptions (13.0f)); }
    juce::Font getComboBoxFont (juce::ComboBox&) override    { return juce::Font (juce::FontOptions (15.0f)); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::Font (juce::FontOptions (13.0f, juce::Font::bold)); }

    juce::Label* createSliderTextBox (juce::Slider& slider) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (slider);
        l->setFont (juce::Font (juce::FontOptions (12.0f)));
        l->setColour (juce::Label::textColourId, Colours::dimText);
        l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
        l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        return l;
    }
};

} // namespace jousimies
