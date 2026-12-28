/*
  ==============================================================================
    Jousimies - JousimiesLookAndFeel.h

    The sheet of rules the window is drawn by. Every colour, letter size, line
    and distance is named here by the job it does, and nothing in the window sets
    one of its own.

    The idea is a printed front panel, like those of the string machines of the
    1970s: one flat sheet of navy with white print on it. Nothing imitates metal,
    wood, screws or light: no gradients, shadows, glow or rounded frames.

      navy    the panel. A darker one lies under graphs, lists and choices, a
              lighter one under what is shown or picked
      white   everything that is printed: words, scales, pointers, curves
      gold    only what is on, or sounding at this moment
      red     only what calls for care: too loud, delete, panic

    One more set of colours is not the panel's own: the sixteen note colours of
    FL Studio's piano roll (Colours::note). They appear only as the small swatches
    of the legend that says how the strings play each colour, so that it can be
    read against the piano roll at a glance.

    The colours are inspired by those of the Liiga team Jukurit. Only the colours:
    no team artwork is used anywhere.

    Letters: Barlow Semi Condensed (SIL Open Font License 1.1, Resources/Fonts/
    OFL-Barlow.txt), embedded so the window looks the same on every computer, in
    four sizes and three weights, with figures of equal width. The name is drawn
    lettering of its own: one stroke width, every open end cut at 45 degrees.
  ==============================================================================
*/
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

namespace jousimies
{

/** Trial of the three looks: JOUSIMIES_LOOK is scene, dark or light, JOUSIMIES_ART a folder with sheet.png, sky.png, title.ttf and name.ttf. */
enum class Look { scene, dark, light };
inline juce::String fromEnvironment (const char* n) { return juce::SystemStats::getEnvironmentVariable (n, {}); }
inline Look look() { static const Look l = fromEnvironment ("JOUSIMIES_LOOK") == "scene" ? Look::scene : fromEnvironment ("JOUSIMIES_LOOK") == "light" ? Look::light : Look::dark; return l; }
inline juce::File art (const char* n) { return juce::File (fromEnvironment ("JOUSIMIES_ART")).getChildFile (n); }

namespace Colours
{
    // The sheet
    inline juce::Colour panel   { 0xff003471 };   // the front panel
    inline juce::Colour well    { 0xff002453 };   // under graphs, lists and choices
    inline juce::Colour stripe  { 0xff002d63 };   // every other row of a table
    inline juce::Colour raised  { 0xff1c5298 };   // what is shown or picked, and what the mouse points at
    inline juce::Colour disc    { 0xff001d44 };   // the face of a knob
    // The print
    inline juce::Colour print   { 0xffffffff };   // names, pointers, curves
    inline juce::Colour soft    { 0xffc3d2e8 };   // values and second words
    inline juce::Colour line    { 0xff5b85b7 };   // hairlines
    inline juce::Colour grid    { 0xff0f3f78 };   // the lines of a graph
    inline juce::Colour area    { 0xff0b3f80 };   // under a curve
    inline juce::Colour bar     { 0xff2a5fa3 };   // bars that can be dragged
    // The signals
    inline juce::Colour gold    { 0xffffd400 };   // on, or sounding now
    inline juce::Colour red     { 0xffed1d24 };   // careful
    inline juce::Colour pointer { 0xffffffff };   // on the face of a knob

    inline const juce::Colour paper { 0xffa8936c }, penned { 0xff14203c };   // the sheet a phrase is written on in the scene, and its ink

    inline const bool chosen = []
    {
        const auto set = [] (std::initializer_list<std::pair<juce::Colour*, juce::uint32>> all) { for (auto& [c, v] : all) *c = juce::Colour (v); };
        if (look() == Look::scene)
            set ({ { &panel, 0xff0f2340 }, { &well, 0xb0060d18 }, { &stripe, 0x66060d18 }, { &raised, 0xff7c4318 }, { &disc, 0xff131114 }, { &print, 0xfff6eedd }, { &soft, 0xffc9d3e2 }, { &line, 0xff8397b5 },
                   { &grid, 0xff1d3150 }, { &area, 0xa0315f86 }, { &bar, 0xff3a5f8c }, { &gold, 0xffffc042 }, { &red, 0xffc2282c }, { &pointer, 0xfff3e7cb } });
        if (look() == Look::dark)                                           // (0.7.0's front panel, with bars and red a little lighter)
            set ({ { &bar, 0xff4f87cf }, { &red, 0xffff6a62 } });
        if (look() == Look::light)
            set ({ { &panel, 0xffe8edf4 }, { &well, 0xfff9fbfd }, { &stripe, 0xffdde5ef }, { &raised, 0xffb6cbe8 }, { &disc, 0xff0c2b57 }, { &print, 0xff071f42 }, { &soft, 0xff2a4266 }, { &line, 0xff5f7da3 },
                   { &grid, 0xffc6d3e3 }, { &area, 0xffbfd3ec }, { &bar, 0xff5d84ba }, { &gold, 0xffb86400 }, { &red, 0xffc4141b }, { &pointer, 0xffffffff } });
        return true;
    }();

    /** The note colours of FL Studio's piano roll, first to sixteenth, for the swatches of a legend. FL Studio hands no table
        of them to a plugin, and its user can change them (they are kept with its theme), so these are a likeness of the ones
        it comes with: sixteen pale hues, a sixteenth of the wheel apart, from its green through blue, violet, red and yellow
        back towards green. What counts is the number that is printed beside a swatch. */
    inline juce::Colour note (int index)
    {
        static constexpr juce::uint32 wheel[16] = { 0xff9adba0, 0xff9adbb9, 0xff9adbd1, 0xff9accdb, 0xff9ab4db, 0xff9a9bdb, 0xffb19adb, 0xffc99adb,
                                                    0xffdb9ad5, 0xffdb9abc, 0xffdb9aa3, 0xffdba89a, 0xffdbc19a, 0xffdbda9a, 0xffc4db9a, 0xffacdb9a };
        return juce::Colour (wheel[index & 15]);
    }
}

/** Distances, in units of the 1840 x 880 design. Everything stands on multiples of eight. */
namespace Grid
{
    inline constexpr int margin = 40, gap = 40, column = 80;
    inline constexpr int header = 72;                   // height of the header
    inline constexpr int field = 26, named = 44;        // a choice, and one with its name above it
    inline constexpr float hair = 1.5f;                 // the lines that are printed
}

enum class Size   { small = 0, body, title, name };     // 15, 17, 22 and 40 units
enum class Weight { regular = 0, medium, semibold };

/** The embedded typefaces and the twelve fonts made of them, loaded once and shared while any window is open. */
struct Typefaces
{
    static juce::Typeface::Ptr load (const char* data, int size) { return juce::Typeface::createSystemTypefaceFor (data, (size_t) size); }

    std::array<juce::Typeface::Ptr, 3> faces { load (BinaryData::BarlowSemiCondensedRegular_ttf,  BinaryData::BarlowSemiCondensedRegular_ttfSize),
                                               load (BinaryData::BarlowSemiCondensedMedium_ttf,   BinaryData::BarlowSemiCondensedMedium_ttfSize),
                                               load (BinaryData::BarlowSemiCondensedSemiBold_ttf, BinaryData::BarlowSemiCondensedSemiBold_ttfSize) };
    std::vector<juce::Font> fonts;      // size by size, three weights each

    static juce::Typeface::Ptr own (const char* n, juce::Typeface::Ptr otherwise)
    {
        juce::MemoryBlock t;
        return look() == Look::scene && art (n).loadFileAsData (t) ? juce::Typeface::createSystemTypefaceFor (t.getData(), t.getSize()) : otherwise;
    }
    juce::Typeface::Ptr nameFace { [] { juce::MemoryBlock t; return art ("name.ttf").loadFileAsData (t) ? juce::Typeface::createSystemTypefaceFor (t.getData(), t.getSize()) : juce::Typeface::Ptr(); }() };

    Typefaces()
    {
        for (const float em : { 15.0f, 17.0f, 22.0f, 40.0f })
            for (auto& f : faces)
              if (const auto face = em > 30.0f ? own ("name.ttf", f) : em > 20.0f ? own ("title.ttf", f) : f)
                fonts.emplace_back (juce::FontOptions (face).withPointHeight (em > 30.0f && look() == Look::scene ? 36.0f : em > 20.0f && em < 30.0f && look() == Look::scene ? 23.0f : em).withFeatureEnabled (juce::FontFeatureTag ("tnum")));   // (figures of equal width)
    }
};

inline juce::Font letters (Size size, Weight weight = Weight::regular)
{
    juce::SharedResourcePointer<Typefaces> t;
    return t->fonts[(size_t) size * 3 + (size_t) weight];
}

inline float widthOf (const juce::String& text, const juce::Font& font) { return juce::GlyphArrangement::getStringWidth (font, text); }

/** A value as it is printed: with a real minus sign, a real times sign, and the sides of a pan as words. */
inline juce::String printed (const juce::String& value)
{
    if (value == "C") return "Center";
    if (value.startsWith ("L ") || value.startsWith ("R ")) return (value[0] == 'L' ? "Left " : "Right ") + value.substring (2);
    auto t = value.startsWithChar ('-') ? juce::String::charToString (0x2212) + value.substring (1) : value;
    return t.endsWith (" x") ? t.dropLastCharacters (1) + juce::String::charToString (0xd7) : t;
}

/** A number of things: 1,080. */
inline juce::String counted (int n) { return n < 1000 ? juce::String (n) : juce::String (n / 1000) + "," + juce::String (n % 1000).paddedLeft ('0', 3); }

enum class Align { left, centre, right };

/** Prints one line of text. x is where it starts, has its middle or ends, on its baseline. What is wider than room ends in dots. */
inline void print (juce::Graphics& g, const juce::String& text, float x, float baseline, const juce::Font& font, juce::Colour colour,
                   Align align = Align::left, float room = 4000.0f)
{
    if (text.isEmpty()) return;
    const float left = align == Align::left ? x : align == Align::right ? x - room : x - room * 0.5f;
    g.setFont (font);
    g.setColour (colour);
    g.drawText (text, juce::Rectangle<float> (left, baseline - font.getAscent(), room, font.getHeight()),
                align == Align::left ? juce::Justification::topLeft : align == Align::right ? juce::Justification::topRight : juce::Justification::centredTop, true);
}

inline void hairline (juce::Graphics& g, float x0, float x1, float y, juce::Colour colour = Colours::line)
{
    g.setColour (colour);
    g.fillRect (x0, y - Grid::hair * 0.5f, x1 - x0, Grid::hair);
}

/** What is picked: a fill, and in the plain looks a bar too, so that it never depends on color alone. */
inline void picked (juce::Graphics& g, juce::Rectangle<int> r, bool upright = false)
{
    g.setColour (Colours::raised); g.fillRect (r);
    if (look() == Look::scene) return;
    g.setColour (Colours::print);
    g.fillRect (upright ? r.removeFromLeft (4) : r.removeFromBottom (3));
}

/** An open angle: a list that opens (pointing down), a step back (left) or on (right). */
enum class Towards { down, left, right, up };
inline void chevron (juce::Graphics& g, juce::Point<float> at, float half, Towards towards, juce::Colour colour, float thickness = 1.8f)
{
    juce::Path p;
    p.startNewSubPath (-half, -half * 0.5f);
    p.lineTo (0.0f, half * 0.5f);
    p.lineTo (half, -half * 0.5f);
    const float turn = towards == Towards::down ? 0.0f : towards == Towards::left ? 0.25f : towards == Towards::up ? 0.5f : 0.75f;
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (thickness), juce::AffineTransform::rotation (turn * juce::MathConstants<float>::twoPi).translated (at));
}

/** The lamp of a switch: filled gold when it is on, an empty ring when it is off. */
inline void lamp (juce::Graphics& g, juce::Point<float> at, bool on, bool pointedAt, float radius = 7.0f)
{
    const auto r = juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (at);
    if (on)
    {
        if (look() == Look::scene) { g.setGradientFill (juce::ColourGradient (Colours::gold.withAlpha (0.6f), at, Colours::gold.withAlpha (0.0f), at.translated (radius * 1.75f, 0.0f), true)); g.fillEllipse (r.expanded (radius * 1.2f)); }
        g.setColour (Colours::gold); g.fillEllipse (r);
        if (look() == Look::light) { g.setColour (Colours::print); g.drawEllipse (r.reduced (0.9f), 1.8f); }
        return;
    }
    g.setColour (pointedAt ? Colours::print : Colours::soft);
    g.drawEllipse (r.reduced (0.9f), 1.8f);
}

/** The Sagittarius sign ("jousimies" is Finnish for the archer): an arrow pointing up and right, with a bar across the shaft. */
inline void drawSagittarius (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour colour)
{
    const auto at = [r] (float u, float v) { return juce::Point<float> (r.getX() + u * r.getWidth(), r.getY() + v * r.getHeight()); };
    juce::Path p;
    p.startNewSubPath (at (0.08f, 0.92f)); p.lineTo (at (0.90f, 0.10f));                                   // shaft
    p.startNewSubPath (at (0.44f, 0.08f)); p.lineTo (at (0.92f, 0.08f)); p.lineTo (at (0.92f, 0.56f));   // head
    p.startNewSubPath (at (0.20f, 0.48f)); p.lineTo (at (0.52f, 0.80f));                                   // the bar across
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (r.getWidth() * 0.142f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
}

/** The name, 210 units wide and 39 high at scale 1, standing on its baseline. */
inline void drawName (juce::Graphics& g, juce::Point<float> baselineLeft, float scale, juce::Colour colour)
{
    static const juce::Path name = []
    {
        juce::Path p;
        const auto stem = [&p] (float x, float top)      { p.startNewSubPath (x, top); p.lineTo (x, 0.0f); };
        const auto arc  = [&p] (float x, float y, float r, float from, float to, bool isStart = false)      // in quarters of a turn from 12 o'clock
        {
            p.addCentredArc (x, y, r, r, 0.0f, from * juce::MathConstants<float>::halfPi, to * juce::MathConstants<float>::halfPi, isStart);
        };
        const auto letterS = [&] (float x)
        {
            arc (x + 3.95f, -18.05f, 5.05f, 0.5f, 0.0f, true);
            arc (x,         -18.05f, 5.05f, 4.0f, 2.0f);
            arc (x + 3.95f,  -7.95f, 5.05f, 0.0f, 2.0f);
            arc (x,          -7.95f, 5.05f, 2.0f, 2.5f);
        };
        p.startNewSubPath (14.4f, -36.0f);   arc (6.2f, -11.1f, 8.2f, 1.0f, 2.5f);                                                                     // J
        arc (32.8f, -14.9f, 8.2f, 3.0f, 5.0f, true);   arc (32.8f, -11.1f, 8.2f, 1.0f, 3.0f);   p.closeSubPath();                                     // o
        p.startNewSubPath (51.6f, -26.0f);   arc (59.8f, -11.1f, 8.2f, 3.0f, 1.0f);   stem (68.0f, -26.0f);                                            // u
        letterS (83.25f);
        stem (102.6f, -26.0f);                                                                                                                        // i
        stem (114.4f, -26.0f);                                                                                                                        // m
        for (const float x : { 121.6f, 136.0f }) { arc (x, -15.9f, 7.2f, 3.0f, 5.0f, true); p.lineTo (x + 7.2f, 0.0f); }
        stem (154.8f, -26.0f);                                                                                                                        // i
        p.startNewSubPath (165.4f, -12.6f);  p.lineTo (181.8f, -12.6f);   arc (173.6f, -14.9f, 8.2f, 1.0f, -1.0f);   arc (173.6f, -11.1f, 8.2f, 3.0f, 1.5f);   // e
        letterS (196.45f);

        juce::Path outline;
        juce::PathStrokeType (5.8f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt).createStrokedPath (outline, p, {}, 8.0f);
        for (const float x : { 102.6f, 154.8f }) outline.addQuadrilateral (x, -38.4f, x + 4.7f, -33.7f, x, -29.0f, x - 4.7f, -33.7f);           // the points
        outline.applyTransform (juce::AffineTransform::translation (1.65f, 0.0f));                                                            // (the J ends left of its curve)
        return outline;
    }();
    juce::SharedResourcePointer<Typefaces> t;
    if (t->nameFace != nullptr)                                             // the uncial letters both plugins share, inlaid in bone
    {
        const juce::Font f (juce::FontOptions (t->nameFace).withPointHeight (37.0f * scale));
        juce::GlyphArrangement a; a.addLineOfText (f, "Jousimies", 0.0f, 0.0f);
        juce::Path p; a.createPath (p);
        const auto to = juce::AffineTransform::translation (baselineLeft.x + 2.0f, baselineLeft.y - 6.0f * scale);
        if (look() == Look::scene)
        {
            g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillPath (p, to.translated (-0.7f, -1.1f));
            g.setColour (juce::Colour (0xffd9a766).withAlpha (0.35f)); g.fillPath (p, to.translated (0.6f, 1.0f));
            juce::ColourGradient bone (juce::Colour (0xfffbf3df), 0.0f, baselineLeft.y - 36.0f, juce::Colour (0xffcdbb96), 0.0f, baselineLeft.y, false);
            bone.addColour (0.55, juce::Colour (0xffeadfc4)); g.setGradientFill (bone); g.fillPath (p, to);
        }
        else { g.setColour (colour); g.fillPath (p, to); }
        return;
    }
    g.setColour (colour);
    g.fillPath (name, juce::AffineTransform::scale (scale).translated (baselineLeft));
}

//==============================================================================
/** JUCE's own parts (menus, lists, text fields, tool tips, dialogs, the standalone's window) drawn by the same rules. */
class JousimiesLookAndFeel : public juce::LookAndFeel_V4
{
public:
    JousimiesLookAndFeel()
        : LookAndFeel_V4 (ColourScheme (Colours::panel, Colours::well, Colours::well, Colours::line, Colours::print, Colours::raised, Colours::print, Colours::raised, Colours::print))
    {
        const auto none = juce::Colours::transparentBlack;
        const std::pair<int, juce::Colour> colours[] = {
            { juce::ResizableWindow::backgroundColourId, Colours::panel },         { juce::Label::textColourId, Colours::print },
            { juce::ComboBox::backgroundColourId, Colours::well },                 { juce::ComboBox::outlineColourId, none },
            { juce::ComboBox::focusedOutlineColourId, none },                      { juce::ComboBox::textColourId, Colours::print },
            { juce::ComboBox::arrowColourId, Colours::soft },                      { juce::PopupMenu::backgroundColourId, Colours::well },
            { juce::PopupMenu::textColourId, Colours::print },                     { juce::PopupMenu::headerTextColourId, Colours::soft },
            { juce::PopupMenu::highlightedBackgroundColourId, Colours::raised },   { juce::PopupMenu::highlightedTextColourId, Colours::print },
            { juce::TextButton::buttonColourId, Colours::well },                   { juce::TextButton::buttonOnColourId, Colours::raised },
            { juce::TextButton::textColourOffId, Colours::print },                 { juce::TextButton::textColourOnId, Colours::print },
            { juce::ToggleButton::textColourId, Colours::print },                  { juce::ToggleButton::tickColourId, Colours::gold },
            { juce::ToggleButton::tickDisabledColourId, Colours::soft },           { juce::AlertWindow::backgroundColourId, Colours::panel },
            { juce::AlertWindow::textColourId, Colours::print },                   { juce::AlertWindow::outlineColourId, Colours::line },
            { juce::TextEditor::backgroundColourId, Colours::well },               { juce::TextEditor::textColourId, Colours::print },
            { juce::TextEditor::highlightColourId, Colours::raised },              { juce::TextEditor::highlightedTextColourId, Colours::print },
            { juce::TextEditor::outlineColourId, Colours::line },                  { juce::TextEditor::focusedOutlineColourId, Colours::print },
            { juce::CaretComponent::caretColourId, Colours::print },               { juce::ListBox::backgroundColourId, Colours::well },
            { juce::ListBox::outlineColourId, none },                              { juce::ListBox::textColourId, Colours::print },
            { juce::ScrollBar::thumbColourId, Colours::line },                     { juce::ScrollBar::trackColourId, none },
            { juce::Slider::thumbColourId, Colours::print },                       { juce::Slider::trackColourId, Colours::soft },
            { juce::Slider::backgroundColourId, Colours::line },                   { juce::Slider::textBoxTextColourId, Colours::print },
            { juce::Slider::textBoxOutlineColourId, none },                        { juce::Slider::textBoxBackgroundColourId, none },
            { juce::TooltipWindow::backgroundColourId, Colours::print },           { juce::TooltipWindow::textColourId, Colours::panel } };
        for (auto& [id, colour] : colours) setColour (id, colour);
    }

    /** Every font that names no typeface of its own (menus, dialogs) gets the embedded one. */
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font& f) override
    {
        if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
            if (auto t = faces->faces[f.isBold() ? 2 : 0])
                return t;
        return LookAndFeel_V4::getTypefaceForFont (f);
    }

    std::unique_ptr<juce::DropShadower> createDropShadowerForComponent (juce::Component&) override { return nullptr; }

    //==============================================================================
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& base, bool over, bool down) override
    {
        g.setColour (over || down || b.getToggleState() ? Colours::raised : base);
        g.fillRect (b.getLocalBounds());
    }
    juce::Font getTextButtonFont (juce::TextButton&, int) override     { return letters (Size::body, Weight::medium); }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        const float middle = (float) b.getHeight() * 0.5f;
        lamp (g, { 7.0f, middle }, b.getToggleState(), over);
        const auto font = letters (Size::body, Weight::regular);
        print (g, b.getButtonText(), 22.0f, middle + 6.0f, font, b.isEnabled() ? Colours::print : Colours::soft, Align::left, (float) b.getWidth() - 22.0f);
    }

    //==============================================================================
    void drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) override
    {
        const bool lit = box.isEnabled() && (box.isMouseOver (true) || box.isPopupActive());
        g.setColour (lit ? Colours::raised : box.findColour (juce::ComboBox::backgroundColourId));
        g.fillRect (0, 0, width, height);
        const bool inTable = isBare (box);
        if (lit || ! inTable)
            chevron (g, { (float) width - (inTable ? 10.0f : 14.0f), (float) height * 0.5f }, inTable ? 4.0f : 5.0f, Towards::down, lit ? Colours::print : Colours::soft);
    }
    juce::Font getComboBoxFont (juce::ComboBox& box) override          { return letters (isBare (box) ? Size::small : Size::body); }
    void drawComboBoxTextWhenNothingSelected (juce::Graphics& g, juce::ComboBox& box, juce::Label& label) override
    {
        g.setColour (Colours::soft); g.setFont (getComboBoxFont (box));     // (JUCE prints it at half strength, too pale to read)
        g.drawText (box.getTextWhenNothingSelected(), getLabelBorderSize (label).subtractedFrom (label.getLocalBounds()), label.getJustificationType());
    }
    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBorderSize ({ 0, 8, 0, 0 });
        label.setBounds (0, 0, box.getWidth() - (isBare (box) ? 16 : 24), box.getHeight());
        label.setFont (getComboBoxFont (box));
        label.setMinimumHorizontalScale (1.0f);
    }
    void drawLabel (juce::Graphics& g, juce::Label& label) override
    {
        g.fillAll (label.findColour (juce::Label::backgroundColourId));
        if (label.isBeingEdited()) return;
        const auto area = label.getBorderSize().subtractedFrom (label.getLocalBounds());
        g.setColour (label.findColour (juce::Label::textColourId).withMultipliedAlpha (label.isEnabled() ? 1.0f : 0.5f));
        g.setFont (getLabelFont (label));
        g.drawText (label.getText(), area, label.getJustificationType(), true);       // (one size: what is too long ends in dots)
    }

    //==============================================================================
    juce::Font getPopupMenuFont() override                             { return letters (Size::body); }
    int  getPopupMenuBorderSize() override                             { return 8; }
    void drawPopupMenuBackground (juce::Graphics& g, int width, int height) override
    {
        g.fillAll (Colours::well);
        g.setColour (Colours::line);
        g.drawRect (0, 0, width, height, 1);
    }
    void drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted, bool isTicked,
                            bool hasSubMenu, const juce::String& text, const juce::String& shortcut, const juce::Drawable*, const juce::Colour*) override
    {
        const auto r = area.toFloat();
        if (isSeparator) { hairline (g, r.getX() + 8.0f, r.getRight() - 8.0f, r.getCentreY()); return; }
        if (isHighlighted && isActive) { g.setColour (Colours::raised); g.fillRect (area.reduced (1, 0)); }
        if (isTicked) lamp (g, { r.getX() + 16.0f, r.getCentreY() }, true, false, 5.0f);
        const auto colour = isActive ? Colours::print : Colours::line;
        print (g, text, r.getX() + 30.0f, r.getCentreY() + 6.0f, getPopupMenuFont(), colour, Align::left, r.getWidth() - 46.0f);
        if (hasSubMenu) chevron (g, { r.getRight() - 14.0f, r.getCentreY() }, 5.0f, Towards::right, isHighlighted ? Colours::print : Colours::soft);
        if (shortcut.isNotEmpty()) print (g, shortcut, r.getRight() - 12.0f, r.getCentreY() + 6.0f, letters (Size::small), Colours::soft, Align::right);
    }
    void drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& name) override
    {
        print (g, name, (float) area.getX() + 12.0f, (float) area.getBottom() - 8.0f, letters (Size::small), Colours::soft);
    }
    void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int, int& width, int& height) override
    {
        height = isSeparator ? 9 : 28;
        width  = isSeparator ? 60 : juce::roundToInt (widthOf (text, getPopupMenuFont())) + 58;
    }
    void drawPopupMenuUpDownArrow (juce::Graphics& g, int width, int height, bool up) override
    {
        g.setColour (Colours::well);
        g.fillRect (1, 0, width - 2, height);
        chevron (g, { (float) width * 0.5f, (float) height * 0.5f }, 5.0f, up ? Towards::up : Towards::down, Colours::print);
    }

    //==============================================================================
    void fillTextEditorBackground (juce::Graphics& g, int, int, juce::TextEditor& e) override { g.fillAll (e.findColour (juce::TextEditor::backgroundColourId)); }
    void drawTextEditorOutline (juce::Graphics& g, int width, int height, juce::TextEditor& e) override
    {
        hairline (g, 0.0f, (float) width, (float) height - 1.0f, e.hasKeyboardFocus (true) && ! e.isReadOnly() ? Colours::print : e.isMouseOver (true) ? Colours::soft : Colours::line);
    }

    int  getDefaultScrollbarWidth() override                           { return 14; }
    int  getMinimumScrollbarThumbSize (juce::ScrollBar&) override      { return 32; }
    void drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int width, int height, bool vertical, int start, int size, bool over, bool down) override
    {
        if (size <= 0) return;
        const auto thumb = vertical ? juce::Rectangle<int> (x + width / 2 - 3, y + start, 6, size) : juce::Rectangle<int> (x + start, y + height / 2 - 3, size, 6);
        g.setColour (over || down ? Colours::soft : Colours::line);
        g.fillRect (thumb);
    }

    void drawCornerResizer (juce::Graphics& g, int w, int h, bool over, bool dragging) override
    {
        g.setColour (over || dragging ? Colours::print : Colours::line);
        for (const float at : { 0.2f, 0.5f, 0.8f }) g.drawLine ((float) w * at, (float) h, (float) w, (float) h * at, 1.5f);
    }

    //==============================================================================
    /** Tool tips are paper labels: navy on white. */
    juce::Rectangle<int> getTooltipBounds (const juce::String& tip, juce::Point<int> at, juce::Rectangle<int> parentArea) override
    {
        const auto layout = tipLayout (tip);
        const int w = (int) std::ceil (layout.getWidth()) + 20, h = (int) std::ceil (layout.getHeight()) + 14;
        return juce::Rectangle<int> (at.x > parentArea.getCentreX() ? at.x - (w + 12) : at.x + 20, at.y > parentArea.getCentreY() ? at.y - (h + 8) : at.y + 16, w, h)
                   .constrainedWithin (parentArea);
    }
    void drawTooltip (juce::Graphics& g, const juce::String& tip, int width, int height) override
    {
        g.fillAll (Colours::print);
        tipLayout (tip).draw (g, juce::Rectangle<int> (width, height).toFloat().reduced (10.0f, 6.0f));
    }

    //==============================================================================
    juce::Font getLabelFont (juce::Label& label) override
    {
        return label.getFont().getTypefaceName() == juce::Font::getDefaultSansSerifFontName() ? letters (Size::body) : label.getFont();
    }
    juce::Font getAlertWindowTitleFont() override                      { return letters (Size::title, Weight::semibold); }
    juce::Font getAlertWindowMessageFont() override                    { return letters (Size::body); }
    juce::Font getAlertWindowFont() override                           { return letters (Size::body); }

    //==============================================================================
    // The window of the standalone app and of its audio settings.
    void drawDocumentWindowTitleBar (juce::DocumentWindow& window, juce::Graphics& g, int w, int h, int, int, const juce::Image*, bool) override
    {
        g.fillAll (Colours::well);
        print (g, window.getName(), (float) w * 0.5f, (float) h * 0.5f + 5.0f, letters (Size::small, Weight::medium), window.isActiveWindow() ? Colours::print : Colours::soft, Align::centre);
    }
    void fillResizableWindowBackground (juce::Graphics& g, int, int, const juce::BorderSize<int>&, juce::ResizableWindow&) override { g.fillAll (Colours::well); }
    void drawResizableFrame (juce::Graphics&, int, int, const juce::BorderSize<int>&) override {}

    juce::Button* createDocumentWindowButton (int type) override
    {
        struct WindowButton : juce::Button
        {
            WindowButton (const juce::String& name, int t) : juce::Button (name), type (t) {}
            void paintButton (juce::Graphics& g, bool over, bool down) override
            {
                const bool closes = type == juce::DocumentWindow::closeButton;
                g.fillAll (! (over || down) ? Colours::well : closes ? Colours::red : Colours::raised);
                g.setColour (Colours::print);
                const auto r = getLocalBounds().toFloat().withSizeKeepingCentre (10.0f, 10.0f);
                if (type == juce::DocumentWindow::minimiseButton) g.drawLine (r.getX(), r.getCentreY(), r.getRight(), r.getCentreY(), Grid::hair);
                else if (! closes) g.drawRect (r, Grid::hair);
                else
                {
                    g.drawLine ({ r.getTopLeft(), r.getBottomRight() }, Grid::hair);
                    g.drawLine ({ r.getBottomLeft(), r.getTopRight() }, Grid::hair);
                }
            }
            const int type;
        };
        return new WindowButton (type == juce::DocumentWindow::closeButton ? "Close" : type == juce::DocumentWindow::minimiseButton ? "Minimise" : "Maximise", type);
    }

private:
    /** A choice in the rows of a table: no field, smaller letters. */
    static bool isBare (juce::ComboBox& box)                           { return box.findColour (juce::ComboBox::backgroundColourId).isTransparent(); }

    static juce::TextLayout tipLayout (const juce::String& tip)
    {
        juce::AttributedString s;
        s.setJustification (juce::Justification::topLeft);
        s.append (tip, letters (Size::small, Weight::medium), Colours::panel);
        juce::TextLayout layout;
        layout.createLayoutWithBalancedLineLengths (s, 360.0f);
        return layout;
    }

    juce::SharedResourcePointer<Typefaces> faces;
};

} // namespace jousimies
