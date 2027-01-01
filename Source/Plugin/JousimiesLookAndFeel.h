/*
  ==============================================================================
    Jousimies - JousimiesLookAndFeel.h

    The sheet of rules the window is drawn by. Every colour, letter size, line
    and distance is named here by the job it does, and nothing in the window sets
    one of its own.

    There are three looks, and one of them is on in every window (Looks):

      Scene   a violin maker's workshop in a northern winter night: a rendered room for
              each page, and behind the pad the northern lights, which follow it and the
              sound. The one it comes with
      Dark    a printed front panel, flat navy with white print (the look up to 1.1)
      Light   the same on paper

    Dark and Light are for clarity: every word has a contrast of 7 to 1 with what is
    behind it, a word that is switched off 4.5 to 1, and a line that means something
    3 to 1 (tools/bench/contrast.py checks it). What is on or picked is never told by
    its colour alone: a lamp is filled when it is on and hollow when it is off, and what
    is picked has a bar beside it or under it.

    What the colours are for:

      panel   the ground everything stands on
      well    under graphs, lists and choices
      raised  what is shown or picked, or pointed at
      print   everything that is printed: words, scales, curves
      gold    only what is on, or sounding at this moment
      red     only what calls for care: too loud, delete, panic

    One more set of colours is not the panel's own: the sixteen note colours of
    FL Studio's piano roll (Colours::note). They appear only as the small swatches
    of the legend that says how the strings play each colour, so that it can be
    read against the piano roll at a glance.

    The colours of Dark are inspired by those of the Liiga team Jukurit. Only the
    colours: no team artwork is used anywhere.

    Letters: Barlow Semi Condensed (SIL Open Font License 1.1, Resources/Fonts/
    OFL-Barlow.txt), embedded so the window looks the same on every computer, in
    four sizes and three weights, with figures of equal width. The name is set in
    Uncial Antiqua in every look; in the Scene the name of the preset is too, and the
    titles are in Almendra (both SIL Open Font License 1.1).
  ==============================================================================
*/
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

namespace jousimies
{

/** How the window looks. The numbers are not stored, the names are. */
enum class Look { scene = 0, dark, light };
inline constexpr const char* kLookNames[] = { "Scene", "Dark", "Light" };

/** Every colour of a look, by the job it does. */
struct Palette
{
    juce::Colour panel, well, stripe, raised,                   // the ground, under graphs and lists, every other row, what is picked
                 print, soft,                                   // names and curves; values and second words
                 line, grid, area, bar,                         // hairlines, in a graph, under a curve, bars that can be dragged
                 gold, red, careful,                            // on, or sounding now; careful, and what is behind the words of it
                 disc, pointer,                                 // the face of a knob (and a black key), and what points on it
                 ivory, onIvory;                                // the white keys, and what is printed on them
};
inline constexpr juce::uint32 kPalettes[][17] = {
    // panel      well        stripe      raised      print       soft        line        grid        area        bar         gold        red         careful     disc        pointer     ivory       onIvory
    { 0xff0f2340, 0xb0060d18, 0x66060d18, 0xff7c4318, 0xfff6eedd, 0xffc9d3e2, 0xff8397b5, 0xff1d3150, 0xa0315f86, 0xff3a5f8c, 0xffffc042, 0xffe0484a, 0xffa81f24, 0xff131114, 0xfff3e7cb, 0xfff1e6cd, 0xff1c1512 },
    { 0xff003471, 0xff002453, 0xff002d63, 0xff1c5298, 0xffffffff, 0xffc3d2e8, 0xff5b85b7, 0xff0f3f78, 0xff0b3f80, 0xff4f87cf, 0xffffd400, 0xffff6a62, 0xffa3121a, 0xff001d44, 0xffffffff, 0xffffffff, 0xff003471 },
    { 0xffe8edf4, 0xfff9fbfd, 0xffdde5ef, 0xffb6cbe8, 0xff071f42, 0xff2a4266, 0xff5f7da3, 0xffc6d3e3, 0xffbfd3ec, 0xff5d84ba, 0xffb86400, 0xffc4141b, 0xffffc4bd, 0xff0c2b57, 0xffffffff, 0xfff9fbfd, 0xff071f42 } };
/** What is left of the strength of a thing that is not heard at the moment. */
inline constexpr float kDimming[] = { 0.79f, 0.80f, 0.86f };

inline Palette paletteOf (Look look)
{
    const auto& c = kPalettes[(int) look]; const auto at = [&c] (int i) { return juce::Colour (c[i]); };
    return { at (0), at (1), at (2), at (3), at (4), at (5), at (6), at (7), at (8), at (9), at (10), at (11), at (12), at (13), at (14), at (15), at (16) };
}

/** Which look is on: one for the whole computer, kept beside the user's presets, and in no preset or project. Every window
    listens and builds itself anew when it changes. */
class Looks : public juce::ChangeBroadcaster
{
public:
    Looks()                                                    { const auto kept = file().loadFileAsString().trim(); for (int i = 0; i < 3; ++i) if (kept == kLookNames[i]) use ((Look) i); }
    static Look now() noexcept                                 { return look; }
    void set (Look wanted)
    {
        if (wanted == look) return;
        use (wanted);
        if (file().getParentDirectory().createDirectory()) file().replaceWithText (kLookNames[(int) wanted]);
        sendChangeMessage();
    }
    static const Palette& colours() noexcept                   { return palette; }

private:
    static void use (Look l)                                   { look = l; palette = paletteOf (l); }
    static juce::File file()                                   { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Jousimies/Look.txt"); }
    inline static Look look = Look::scene;
    inline static Palette palette = paletteOf (Look::scene);   // (message thread only, as all drawing is)
};
inline bool scenic() noexcept                                  { return Looks::now() == Look::scene; }
inline float dimming() noexcept                                { return kDimming[(int) Looks::now()]; }

/** The colours of the look that is on. */
namespace Colours
{
    #define JOUSIMIES_COLOUR(name) inline const juce::Colour& name = Looks::colours().name;
    JOUSIMIES_COLOUR (panel)  JOUSIMIES_COLOUR (well)    JOUSIMIES_COLOUR (stripe) JOUSIMIES_COLOUR (raised)  JOUSIMIES_COLOUR (print)   JOUSIMIES_COLOUR (soft)
    JOUSIMIES_COLOUR (line)   JOUSIMIES_COLOUR (grid)    JOUSIMIES_COLOUR (area)   JOUSIMIES_COLOUR (bar)     JOUSIMIES_COLOUR (gold)    JOUSIMIES_COLOUR (red)
    JOUSIMIES_COLOUR (careful) JOUSIMIES_COLOUR (disc)   JOUSIMIES_COLOUR (pointer) JOUSIMIES_COLOUR (ivory)  JOUSIMIES_COLOUR (onIvory)
    #undef JOUSIMIES_COLOUR

    inline const juce::Colour paper { 0xffbfa98a }, penned { 0xff0c1630 };   // the sheet a phrase is written on in the Scene, and its ink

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

//==============================================================================
/** The rooms of the Scene, one for each page, shared while any window is open. The knobs are in the picture, at the places the
    pages give them (tools/art/shop.py), but for those of the instrument panel, which has other ones on every tab, and those of
    Vowels, where the words of a chant are at times: their faces are drawn by the knobs themselves. Only what the screen needs is kept: the pictures are twice as large as the design. */
class Rooms
{
public:
    enum Which { synth = 0, fx, bowshots, presets, count };

    /** Draws one, so that its left upper corner is that of the design. Drawing it is copying, but for the first time at a size. */
    void draw (juce::Graphics& g, int which)
    {
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        const auto index = (size_t) juce::jlimit (0, (int) count - 1, which);
        fit (rooms[index], 1840.0f, 880.0f, scale, [&] { return unpacked ((int) index); });
        copy (g, rooms[index], {}, scale);
    }

    /** The face of the knob whose middle is there on the design, if it is one of the instrument panel or of Vowels. (The others are in the picture of their room.) */
    void drawKnob (juce::Graphics& g, juce::Point<int> middle, juce::Point<float> to)
    {
        const bool vowels = middle.y == 564 && middle.x >= 240;
        if (middle.x > 400 || ! (vowels || middle.y == 304 || middle.y == 408)) return;
        const juce::Point<int> corner (40, vowels ? 516 - 192 : 260);             // where the left upper corner of the picture would be on the page
        if (knobs.isNull()) knobs = juce::ImageFileFormat::loadFrom (BinaryData::knobs_png, (size_t) BinaryData::knobs_pngSize);
        const juce::Graphics::ScopedSaveState keep (g);
        const auto cell = juce::Rectangle<float> (72.0f, 96.0f).withCentre (to);
        g.reduceClipRegion (cell.getSmallestIntegerContainer());
        g.setOpacity (1.0f);
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        g.drawImageTransformed (knobs, juce::AffineTransform::scale (0.5f).translated (to - (middle - corner).toFloat()));
    }

    /** Copies a picture that is as large as the screen needs it to a place of the design. */
    static void copy (juce::Graphics& g, const juce::Image& image, juce::Point<float> at, float scale)
    {
        g.setOpacity (1.0f);
        g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);       // (its pixels are those of the screen: they are copied, to the nearest one, and not mixed)
        g.drawImageTransformed (image, juce::AffineTransform::scale (1.0f / scale).translated (at));
    }
    template <typename Source> static bool fit (juce::Image& image, float width, float height, float scale, Source&& source)
    {
        const int w = juce::roundToInt (width * scale), h = juce::roundToInt (height * scale);
        if (image.getWidth() == w && image.getHeight() == h) return false;
        image = source().rescaled (w, h, juce::Graphics::highResamplingQuality);
        return true;
    }

private:
    const juce::Image& unpacked (int which)                     // (the last one stays, for a window that is being pulled larger)
    {
        if (which == last && ! picture.isNull()) return picture;
        const std::pair<const char*, int> files[count] = { { BinaryData::synth_jpg, BinaryData::synth_jpgSize },       { BinaryData::fx_jpg, BinaryData::fx_jpgSize },
                                                           { BinaryData::bowshots_jpg, BinaryData::bowshots_jpgSize }, { BinaryData::presets_jpg, BinaryData::presets_jpgSize } };
        last = which;
        return picture = juce::ImageFileFormat::loadFrom (files[which].first, (size_t) files[which].second);
    }
    std::array<juce::Image, count> rooms;
    juce::Image picture, knobs;
    int last = -1;
};

enum class Size   { small = 0, body, title, name };     // 15, 17, 22 and 40 units
enum class Weight { regular = 0, medium, semibold };

/** The embedded typefaces and the twelve fonts made of them, loaded once and shared while any window is open. */
struct Typefaces
{
    static juce::Typeface::Ptr load (const char* data, int size) { return juce::Typeface::createSystemTypefaceFor (data, (size_t) size); }

    std::array<juce::Typeface::Ptr, 3> faces { load (BinaryData::BarlowSemiCondensedRegular_ttf,  BinaryData::BarlowSemiCondensedRegular_ttfSize),
                                               load (BinaryData::BarlowSemiCondensedMedium_ttf,   BinaryData::BarlowSemiCondensedMedium_ttfSize),
                                               load (BinaryData::BarlowSemiCondensedSemiBold_ttf, BinaryData::BarlowSemiCondensedSemiBold_ttfSize) };
    juce::Typeface::Ptr title { load (BinaryData::AlmendraBold_ttf, BinaryData::AlmendraBold_ttfSize) }, name { load (BinaryData::UncialAntiquaRegular_ttf, BinaryData::UncialAntiquaRegular_ttfSize) };
    std::vector<juce::Font> plain, scene;      // size by size, three weights each

    Typefaces()
    {
        const auto make = [] (const juce::Typeface::Ptr& face, float em) { return juce::Font (juce::FontOptions (face).withPointHeight (em).withFeatureEnabled (juce::FontFeatureTag ("tnum"))); };   // (figures of equal width)
        for (const float em : { 15.0f, 17.0f, 22.0f, 40.0f })
            for (auto& f : faces)
            {
                plain.push_back (make (f, em));
                scene.push_back (em > 30.0f ? make (name, 36.0f) : em > 20.0f ? make (title, 23.0f) : make (f, em));
            }
    }
};

inline juce::Font letters (Size size, Weight weight = Weight::regular)
{
    juce::SharedResourcePointer<Typefaces> t;
    return (scenic() ? t->scene : t->plain)[(size_t) size * 3 + (size_t) weight];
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

/** The ground of what lies over everything else, a menu or a page of words: in the Scene the wells let the room through, this does not. */
inline juce::Colour sheet() { return Colours::well.withAlpha (1.0f); }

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
    if (scenic()) return;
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
        if (scenic()) { g.setGradientFill (juce::ColourGradient (Colours::gold.withAlpha (0.6f), at, Colours::gold.withAlpha (0.0f), at.translated (radius * 1.75f, 0.0f), true)); g.fillEllipse (r.expanded (radius * 1.2f)); }
        g.setColour (Colours::gold); g.fillEllipse (r);
        if (Looks::now() == Look::light) { g.setColour (Colours::print); g.drawEllipse (r.reduced (0.9f), 1.8f); }
        return;
    }
    g.setColour (pointedAt ? Colours::print : Colours::soft);
    g.drawEllipse (r.reduced (0.9f), 1.8f);
}

/** The Sagittarius sign ("jousimies" is Finnish for the archer): an arrow pointing up and right, with a bar across the shaft. */
inline juce::Path sagittarius (juce::Rectangle<float> r)
{
    const auto at = [r] (float u, float v) { return juce::Point<float> (r.getX() + u * r.getWidth(), r.getY() + v * r.getHeight()); };
    juce::Path p;
    p.startNewSubPath (at (0.08f, 0.92f)); p.lineTo (at (0.90f, 0.10f));                                   // shaft
    p.startNewSubPath (at (0.44f, 0.08f)); p.lineTo (at (0.92f, 0.08f)); p.lineTo (at (0.92f, 0.56f));   // head
    p.startNewSubPath (at (0.20f, 0.48f)); p.lineTo (at (0.52f, 0.80f));                                   // the bar across
    juce::Path outline;
    juce::PathStrokeType (r.getWidth() * 0.142f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt).createStrokedPath (outline, p);
    return outline;
}

/** The name in the uncial letters that Jousimies and Vaskikas share, and the archer's sign after it, standing on its baseline: 212 units wide. In the Scene it is inlaid in bone. */
inline void drawName (juce::Graphics& g, juce::Point<float> baselineLeft)
{
    static const juce::Path name = []
    {
        juce::SharedResourcePointer<Typefaces> t;
        juce::GlyphArrangement a; a.addLineOfText (juce::Font (juce::FontOptions (t->name).withPointHeight (37.0f)), "Jousimies", 0.0f, 0.0f);
        juce::Path p; a.createPath (p);
        p.addPath (sagittarius ({ 196.0f, -23.5f, 15.0f, 15.0f }));           // the archer's sign, a little raised, as a maker's mark
        return p;
    }();
    const auto to = juce::AffineTransform::translation (baselineLeft.x + 2.0f, baselineLeft.y - 6.0f);
    if (! scenic()) { g.setColour (Colours::print); g.fillPath (name, to); return; }
    g.setColour (juce::Colours::black.withAlpha (0.55f));                    g.fillPath (name, to.translated (-0.7f, -1.1f));
    g.setColour (juce::Colour (0xffd9a766).withAlpha (0.35f));               g.fillPath (name, to.translated (0.6f, 1.0f));
    juce::ColourGradient bone (juce::Colour (0xfffbf3df), 0.0f, baselineLeft.y - 36.0f, juce::Colour (0xffcdbb96), 0.0f, baselineLeft.y, false);
    bone.addColour (0.55, juce::Colour (0xffeadfc4));
    g.setGradientFill (bone);                                                 g.fillPath (name, to);
}

//==============================================================================
/** JUCE's own parts (menus, lists, text fields, tool tips, dialogs, the standalone's window) drawn by the same rules. */
class JousimiesLookAndFeel : public juce::LookAndFeel_V4
{
public:
    JousimiesLookAndFeel()                                             { takeColours(); }

    /** Takes the colours of the look that is on. */
    void takeColours()
    {
        setColourScheme ({ Colours::panel, Colours::well, Colours::well, Colours::line, Colours::print, Colours::raised, Colours::print, Colours::raised, Colours::print });
        const auto none = juce::Colours::transparentBlack;
        const std::pair<int, juce::Colour> colours[] = {
            { juce::ResizableWindow::backgroundColourId, Colours::panel },         { juce::Label::textColourId, Colours::print },
            { juce::ComboBox::backgroundColourId, Colours::well },                 { juce::ComboBox::outlineColourId, none },
            { juce::ComboBox::focusedOutlineColourId, none },                      { juce::ComboBox::textColourId, Colours::print },
            { juce::ComboBox::arrowColourId, Colours::soft },                      { juce::PopupMenu::backgroundColourId, sheet() },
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
        g.fillAll (sheet());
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
        g.setColour (sheet());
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
        g.fillAll (sheet());
        print (g, window.getName(), (float) w * 0.5f, (float) h * 0.5f + 5.0f, letters (Size::small, Weight::medium), window.isActiveWindow() ? Colours::print : Colours::soft, Align::centre);
    }
    void fillResizableWindowBackground (juce::Graphics& g, int, int, const juce::BorderSize<int>&, juce::ResizableWindow&) override { g.fillAll (sheet()); }
    void drawResizableFrame (juce::Graphics&, int, int, const juce::BorderSize<int>&) override {}

    juce::Button* createDocumentWindowButton (int type) override
    {
        struct WindowButton : juce::Button
        {
            WindowButton (const juce::String& name, int t) : juce::Button (name), type (t) {}
            void paintButton (juce::Graphics& g, bool over, bool down) override
            {
                const bool closes = type == juce::DocumentWindow::closeButton;
                g.fillAll (! (over || down) ? sheet() : closes ? Colours::careful : Colours::raised);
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
        return new WindowButton (type == juce::DocumentWindow::closeButton ? "Close" : type == juce::DocumentWindow::minimiseButton ? "Minimize" : "Maximize", type);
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
