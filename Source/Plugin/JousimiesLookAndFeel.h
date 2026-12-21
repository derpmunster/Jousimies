/*
  ==============================================================================
    Jousimies - JousimiesLookAndFeel.h

    Colours inspired by the Liiga team Jukurit: deep navy, gold, red and white,
    worn like a hockey jersey - a navy body, gold for everything that moves,
    red for warnings and the "on" moments, white text, and a red-gold stripe
    under the header. Only the colours: no team artwork is used anywhere.

    The Sagittarius sign (Jousimies is Finnish for Sagittarius, the archer) is
    drawn as a path: the badge in the logo and a large decal in the XY pad.

    Fonts: Lato for everything you read and set (the typeface of Vital and
    Surge XT), and Michroma, a revival of the Microgramma of 1970s and 80s
    synthesizer panels, for the name and the page tabs. Both under the SIL Open
    Font License 1.1 (Resources/Fonts/OFL-*.txt), embedded so the window looks
    the same on every computer.
  ==============================================================================
*/
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

namespace jousimies
{

namespace Colours
{
    // Base: navy, from the darkest (window) to the team's own navy (#003471) for highlights.
    inline const juce::Colour background  { 0xff061226 };
    inline const juce::Colour panel       { 0xff0b1d3a };
    inline const juce::Colour panelEdge   { 0xff1d3a66 };
    inline const juce::Colour navy        { 0xff003471 };
    inline const juce::Colour header      { 0xff08214a };
    // Accents
    inline const juce::Colour gold        { 0xffffd400 };   // values, titles, selected things
    inline const juce::Colour red         { 0xffed1d24 };   // negative amounts, warnings, the stripe
    inline const juce::Colour text        { 0xfff2f5fa };   // white
    inline const juce::Colour dimText     { 0xff8ea2c2 };   // steel blue
    inline const juce::Colour knobTop     { 0xff1c3a68 };
    inline const juce::Colour knobBottom  { 0xff081830 };
}

/** The embedded typefaces, loaded once and shared while any window is open. */
struct Typefaces
{
    static juce::Typeface::Ptr make (const char* data, int size) { return juce::Typeface::createSystemTypefaceFor (data, (size_t) size); }

    juce::Typeface::Ptr regular = make (BinaryData::LatoRegular_ttf,     BinaryData::LatoRegular_ttfSize);
    juce::Typeface::Ptr bold    = make (BinaryData::LatoBold_ttf,        BinaryData::LatoBold_ttfSize);
    juce::Typeface::Ptr black   = make (BinaryData::LatoBlack_ttf,       BinaryData::LatoBlack_ttfSize);
    juce::Typeface::Ptr display = make (BinaryData::MichromaRegular_ttf, BinaryData::MichromaRegular_ttfSize);
};

namespace Fonts
{
    inline juce::Font make (const juce::Typeface::Ptr& t, float height)
    {
        return t != nullptr ? juce::Font (juce::FontOptions (t).withHeight (height)) : juce::Font (juce::FontOptions (height));
    }
    /** Body text: values, menus, buttons. */
    inline juce::Font text (float height, bool bold = false)
    {
        juce::SharedResourcePointer<Typefaces> f;
        return make (bold ? f->bold : f->regular, height);
    }
    /** Captions and titles: bold capitals, slightly spaced. */
    inline juce::Font caption (float height, bool bold = false)
    {
        juce::SharedResourcePointer<Typefaces> f;
        return make (bold ? f->black : f->bold, height * 0.98f).withExtraKerningFactor (0.06f);
    }
    /** The name and the page tabs: wide, squared capitals, as on a synthesizer's front panel. */
    inline juce::Font display (float height)
    {
        juce::SharedResourcePointer<Typefaces> f;
        return make (f->display, height);
    }
}

/** The Sagittarius sign: an arrow pointing up and right, with a bar across the shaft.
    Returns an open path to stroke (round caps). */
inline juce::Path sagittariusGlyph (juce::Rectangle<float> r)
{
    const auto at = [r] (float u, float v) { return juce::Point<float> (r.getX() + u * r.getWidth(), r.getY() + v * r.getHeight()); };
    juce::Path p;
    p.startNewSubPath (at (0.08f, 0.92f)); p.lineTo (at (0.92f, 0.08f));   // shaft
    p.startNewSubPath (at (0.46f, 0.08f)); p.lineTo (at (0.92f, 0.08f)); p.lineTo (at (0.92f, 0.54f));   // arrowhead
    p.startNewSubPath (at (0.20f, 0.48f)); p.lineTo (at (0.52f, 0.80f));   // the bar across
    return p;
}

inline void drawSagittarius (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float thickness)
{
    g.setColour (c);
    g.strokePath (sagittariusGlyph (r), juce::PathStrokeType (thickness, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
}

class JousimiesLookAndFeel : public juce::LookAndFeel_V4
{
public:
    JousimiesLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, Colours::background);
        setColour (juce::Slider::textBoxTextColourId, Colours::text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Label::textColourId, Colours::text);
        setColour (juce::ComboBox::backgroundColourId, Colours::panel);
        setColour (juce::ComboBox::outlineColourId, Colours::panelEdge);
        setColour (juce::ComboBox::textColourId, Colours::text);
        setColour (juce::ComboBox::arrowColourId, Colours::gold);
        setColour (juce::PopupMenu::backgroundColourId, Colours::panel);
        setColour (juce::PopupMenu::textColourId, Colours::text);
        setColour (juce::PopupMenu::headerTextColourId, Colours::gold);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, Colours::gold.withAlpha (0.22f));
        setColour (juce::PopupMenu::highlightedTextColourId, Colours::text);
        setColour (juce::TextButton::buttonColourId, Colours::panel);
        setColour (juce::TextButton::buttonOnColourId, Colours::gold);
        setColour (juce::TextButton::textColourOffId, Colours::text);
        setColour (juce::TextButton::textColourOnId, Colours::background);
        setColour (juce::ToggleButton::textColourId, Colours::text);
        setColour (juce::ToggleButton::tickColourId, Colours::gold);
        setColour (juce::ToggleButton::tickDisabledColourId, Colours::dimText);
        setColour (juce::AlertWindow::backgroundColourId, Colours::panel);
        setColour (juce::AlertWindow::textColourId, Colours::text);
        setColour (juce::AlertWindow::outlineColourId, Colours::panelEdge);
        setColour (juce::TextEditor::backgroundColourId, Colours::background);
        setColour (juce::TextEditor::textColourId, Colours::text);
        setColour (juce::TextEditor::outlineColourId, Colours::panelEdge);
        setColour (juce::TextEditor::focusedOutlineColourId, Colours::gold);
        setColour (juce::TooltipWindow::backgroundColourId, Colours::header);
        setColour (juce::TooltipWindow::textColourId, Colours::text);
        setColour (juce::TooltipWindow::outlineColourId, Colours::gold.withAlpha (0.6f));
        setColour (juce::ScrollBar::thumbColourId, Colours::panelEdge.brighter (0.3f));
    }

    /** Every default font in the window (menus, tool tips, dialogs) uses Lato. */
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font& f) override
    {
        if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
            if (auto t = f.isBold() ? faces->bold : faces->regular)
                return t;
        return LookAndFeel_V4::getTypefaceForFont (f);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                           float startAngle, float endAngle, juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (4.0f);
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float arcRadius = radius - 2.0f;
        const float lineW = juce::jmax (2.5f, radius * 0.1f);
        const float angle = startAngle + pos * (endAngle - startAngle);
        const bool enabled = slider.isEnabled();

        // Track
        juce::Path track;
        track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
        g.setColour (Colours::panelEdge);
        g.strokePath (track, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

        // Value arc
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, angle, true);
        g.setColour (enabled ? Colours::gold : Colours::dimText);
        g.strokePath (value, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

        // Knob body: a navy puck with a thin rim
        const float bodyR = radius * 0.68f;
        juce::ColourGradient grad (Colours::knobTop, centre.x, centre.y - bodyR,
                                   Colours::knobBottom, centre.x, centre.y + bodyR, false);
        g.setGradientFill (grad);
        g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);
        g.setColour (Colours::panelEdge.brighter (0.35f));
        g.drawEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.0f);

        // Pointer
        juce::Path pointer;
        const float pw = juce::jmax (2.0f, radius * 0.07f);
        pointer.addRoundedRectangle (-pw * 0.5f, -bodyR * 0.94f, pw, bodyR * 0.52f, pw * 0.5f);
        g.setColour (Colours::text);
        g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
    }

    /** Linear bars: bipolar ranges fill from zero (mod matrix amounts); negative amounts are red. */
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
        const bool negative = slider.getValue() < 0.0;
        const auto fill = juce::Rectangle<float> (a, r.getY() + 2.0f, juce::jmax (1.0f, b - a), r.getHeight() - 4.0f);
        g.setColour (negative ? Colours::red : Colours::gold);
        g.fillRect (fill);

        // The read-out: white over the dark part, navy over the gold part, so it reads everywhere.
        const auto text = slider.getTextFromValue (slider.getValue());
        g.setFont (Fonts::text (12.0f, true));
        g.setColour (Colours::text);
        g.drawText (text, r.toNearestInt(), juce::Justification::centred);
        if (! negative)
        {
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (fill.toNearestInt());
            g.setColour (Colours::background);
            g.drawText (text, r.toNearestInt(), juce::Justification::centred);
        }
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& base, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool on = b.getToggleState();
        juce::Colour fill = on ? Colours::gold : base;   // base: the button's own colour (navy panel, or red for Panic)
        if (down)      fill = on ? Colours::gold.darker (0.15f) : base.brighter (0.25f);
        else if (over) fill = on ? Colours::gold.brighter (0.1f) : base.brighter (0.12f);
        g.setColour (fill);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (on ? Colours::gold : (over ? Colours::gold.withAlpha (0.55f) : Colours::panelEdge.brighter (0.15f)));
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        auto r = b.getLocalBounds().toFloat();
        const float box = juce::jmin (16.0f, r.getHeight() - 4.0f);
        const auto tick = juce::Rectangle<float> (r.getX() + 2.0f, r.getCentreY() - box * 0.5f, box, box);
        g.setColour (Colours::background);
        g.fillRoundedRectangle (tick, 3.0f);
        g.setColour (b.getToggleState() ? Colours::gold : (over ? Colours::gold.withAlpha (0.6f) : Colours::panelEdge.brighter (0.3f)));
        g.drawRoundedRectangle (tick, 3.0f, 1.2f);
        if (b.getToggleState())
        {
            g.setColour (Colours::gold);
            g.fillRoundedRectangle (tick.reduced (3.5f), 1.5f);
        }
        g.setColour (b.isEnabled() ? Colours::text : Colours::dimText);
        g.setFont (Fonts::caption (13.0f, true));
        g.drawText (b.getButtonText(), r.withTrimmedLeft (box + 8.0f).toNearestInt(), juce::Justification::centredLeft);
    }

    juce::Font getLabelFont (juce::Label&) override                    { return Fonts::text (14.0f); }
    juce::Font getComboBoxFont (juce::ComboBox&) override              { return Fonts::text (15.0f); }
    juce::Font getPopupMenuFont() override                             { return Fonts::text (16.0f); }
    juce::Font getTextButtonFont (juce::TextButton& b, int) override
    {
        return b.getProperties().contains ("display") ? Fonts::display (11.5f).withExtraKerningFactor (0.06f) : Fonts::caption (14.0f, true);
    }
    juce::Font getAlertWindowMessageFont() override                    { return Fonts::text (15.0f); }
    juce::Font getAlertWindowTitleFont() override                      { return Fonts::caption (18.0f, true); }

    juce::Rectangle<int> getTooltipBounds (const juce::String& tip, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override
    {
        juce::AttributedString s;
        s.append (tip, Fonts::text (14.0f), Colours::text);
        juce::TextLayout layout;
        layout.createLayoutWithBalancedLineLengths (s, 380.0f);
        const int w = (int) std::ceil (layout.getWidth()) + 24, h = (int) std::ceil (layout.getHeight()) + 14;
        return juce::Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
                                     screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6) : screenPos.y + 6, w, h)
                   .constrainedWithin (parentArea);
    }

    void drawTooltip (juce::Graphics& g, const juce::String& tip, int width, int height) override
    {
        const auto r = juce::Rectangle<int> (width, height).toFloat();
        g.setColour (Colours::header);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (Colours::gold.withAlpha (0.6f));
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
        juce::AttributedString s;
        s.append (tip, Fonts::text (14.0f), Colours::text);
        juce::TextLayout layout;
        layout.createLayout (s, (float) width - 20.0f);
        layout.draw (g, r.reduced (10.0f, 7.0f));
    }

    juce::Label* createSliderTextBox (juce::Slider& slider) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (slider);
        l->setFont (Fonts::text (13.0f));
        l->setColour (juce::Label::textColourId, Colours::dimText);
        l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
        l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        return l;
    }

private:
    juce::SharedResourcePointer<Typefaces> faces;
};

} // namespace jousimies
