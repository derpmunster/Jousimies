/*
  ==============================================================================
    Jousimies - Sky.h

    The window behind the pad, in the Scene: a winter night over a village, and the
    northern lights in it, which are worked out while the synth sounds. In silence
    nothing moves and nothing is worked out.

      from bottom to top    the strings are thin upright rays, the voices one broad
                            curtain that folds
      to the left           more curtains, one behind the other: the ensemble
      to the right          the curtain comes apart into sparks: the grains
      the level             how bright and how high they stand

    What lies behind them (the sky and its stars) and before them (the land, the fox,
    the frame of the window, the lamp and the violin) are two pictures (tools/art/pad.py).
    A curtain is a ribbon of upright strips. For every column of the screen the strips
    that cross it are written down, those that fold back first, and laid over each other
    in a small picture with one row for two units of the design; that one is spread over
    the rows of the screen, where the sky can be seen past what stands before it.
  ==============================================================================
*/
#pragma once

#include "JousimiesLookAndFeel.h"
#include "SkyFolds.h"

namespace jousimies
{

class NorthernLights
{
public:
    static constexpr float kSide = 328.0f;              // the field of the pad, in units of the design
    static constexpr int kReach = 240;                  // as far down as the lights reach: nothing moves under it

    /** x, y: where the sound is on the pad. peak: the highest level since the last call. True: there is something new to draw. */
    bool tick (float x, float y, float peak)
    {
        const float heard = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (peak, -100.0f) + 48.0f) / 42.0f);
        loud += (heard - loud) * (heard > loud ? 0.30f : 0.05f);
        if (loud < 0.004f) loud = 0.0f;
        const float was = across + 2.0f * up;
        across = near (across, x); up = near (up, y);
        time += loud > 0.0f ? (0.15f + 0.85f * loud) / 30.0f : 0.0f;
        const bool moves = loud > 0.0f || lastLoud > 0.0f || std::abs (across + 2.0f * up - was) > 0.0f || ! drawn;
        lastLoud = loud;
        return moves && ++beat % 3 == 0;                // ten pictures a second, as such a sky is drawn on film: the lights are slow
    }

    void draw (juce::Graphics& g, juce::Point<float> corner)
    {
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        prepare (scale);
        const auto now = std::make_tuple (time, across, up, loud);
        if (now != of || ! drawn) { of = now; drawn = true; paint(); }
        Rooms::copy (g, frame, corner, scale);
    }

private:
    static constexpr int kRows = kReach / 2;
    struct Strip { int column; float foot, high, strength; bool isNear; };

    static float near (float now, float wanted) noexcept     { return std::abs (wanted - now) < 0.002f ? wanted : now + (wanted - now) * 0.18f; }
    static float chance (int i, int j) noexcept              // 0 to 1, always the same for the same place
    {
        auto h = (juce::uint32) i * 374761393u + (juce::uint32) j * 668265263u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return (float) ((h ^ (h >> 16)) & 0xffff) / 65535.0f;
    }
    /** A soft line through the sines of a few phases. */
    static float wave (float s, const float* phases, int cells, float t) noexcept
    {
        const float u = s * (float) cells; const int i = juce::jlimit (0, cells + 1, (int) u);
        float f = u - (float) i; f = f * f * (3.0f - 2.0f * f);
        return std::sin (phases[i] + t) * (1.0f - f) + std::sin (phases[i + 1] + t) * f;
    }

    using Shades = std::array<juce::PixelARGB, 128>;
    /** The colours of a strip from its foot to its top. */
    static Shades shades (std::initializer_list<std::tuple<float, juce::uint32, float>> stops)
    {
        juce::ColourGradient c; c.point2 = { 1.0f, 0.0f };
        for (auto& [at, colour, alpha] : stops) c.addColour (at, juce::Colour (0xff000000u | colour).withAlpha (alpha));
        Shades out;
        for (int i = 0; i < 128; ++i) out[(size_t) i] = c.getColourAtPosition ((double) i / 127.0).getPixelARGB();
        return out;
    }

    void prepare (float scale)
    {
        const int side = juce::roundToInt (kSide * scale);
        if (side == frame.getWidth()) return;
        const auto load = [side] (const char* data, int size, juce::Image::PixelFormat format)
        {
            return juce::ImageFileFormat::loadFrom (data, (size_t) size).rescaled (side, side, juce::Graphics::highResamplingQuality).convertedToFormat (format);
        };
        sky = load (BinaryData::sky_jpg, BinaryData::sky_jpgSize, juce::Image::ARGB);
        front = load (BinaryData::front_png, BinaryData::front_pngSize, juce::Image::ARGB);
        frame = juce::Image (juce::Image::ARGB, side, side, true, juce::SoftwareImageType());
        lights = juce::Image (juce::Image::ARGB, side, kRows, true, juce::SoftwareImageType());
        // What does not move is drawn once, and for every row it is written down where the sky is seen.
        {
            juce::Graphics g (frame);
            g.drawImageAt (sky, 0, 0);
            g.drawImageAt (front, 0, 0);
        }
        seen.clear();
        const juce::Image::BitmapData before (front, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < juce::jmin (side, juce::roundToInt ((float) kReach * scale)); ++y)
            for (int x = 0; x < side; ++x)
            {
                const auto open = [&] (int at) { return reinterpret_cast<const juce::PixelARGB*> (before.getPixelPointer (at, y))->getAlpha() < 255; };
                if (! open (x)) continue;
                const int from = x;
                while (x < side && open (x)) ++x;
                seen.push_back ({ y, from, x });
            }
        drawn = false;
    }

    void curtain (int which, int seed, float base, float strength, float high, float fold, float rays, float grain)
    {
        if (strength < 0.01f) return;
        constexpr int n = 900;
        const auto& folds = kSkyFolds[which];
        const float px = (float) frame.getWidth() / kSide, own = (float) seed, t = time;
        const auto place = [&] (float s) { return -60.0f + s * (kSide + 120.0f) + fold * (std::sin (s * 11.0f + own + t) + 0.45f * std::sin (s * 23.0f + own * 2.0f + t * 1.3f)); };
        int strip = 0;
        float tone = 0.5f, lift = 0.0f, tall = 0.5f, x0 = place (0.0f);
        for (int i = 0; i < n; ++i)
        {
            if (chance (i, seed) < rays / (float) n) { strip = i; tone = chance (i, seed + 1); lift = 9.0f * (chance (i, seed + 2) - 0.5f); tall = chance (i, seed + 3); }
            const float s = (float) i / (float) n, x1 = place (s + 1.0f / (float) n), left = juce::jmin (x0, x1) * px, right = juce::jmax (x0, x1) * px;
            const bool isNear = x1 > x0;
            x0 = x1;
            const int from = juce::jmax (0, (int) std::ceil (left - 0.5f)), to = juce::jmin (frame.getWidth(), (int) std::ceil (right - 0.5f));
            if (from >= to || (grain > 0.0f && chance (i, seed + 4) < 0.55f * grain)) continue;
            const float shimmer = 1.0f + 0.30f * loud * std::sin (t * 3.1f + 6.28f * chance (strip, seed + 5));
            const float foot = base - 132.0f + 16.0f * wave (s, folds[0], 3, t) + 9.0f * wave (s, folds[1], 7, t) - fold * 0.35f * std::cos (s * 11.0f + own + t) + lift;
            const float up01 = high * (0.62f + 0.22f * wave (s, folds[2], 6, t) + 0.42f * tall);
            const float a = strength * (0.54f + 0.46f * tone) * shimmer * (isNear ? 1.0f : 0.6f) * juce::jmin (1.0f, 6.0f * s, 6.0f * (1.0f - s));
            for (int c = from; c < to; ++c) strips.push_back ({ c, foot, up01, a, isNear });
        }
    }

    void lay (juce::Image::BitmapData& to, const Strip& s) const
    {
        static const Shades nearly = shades ({ { 0.0f, 0x58ffa4, 0.0f }, { 0.05f, 0xc9ffd9, 0.9f }, { 0.10f, 0x7dffb4, 0.92f }, { 0.24f, 0x2fe598, 0.74f }, { 0.44f, 0x1fb9a4, 0.46f }, { 0.64f, 0x3a7ee0, 0.30f }, { 0.84f, 0x8a5cf2, 0.22f }, { 1.0f, 0xb06cf5, 0.0f } });
        static const Shades far    = shades ({ { 0.0f, 0x2bbf94, 0.0f }, { 0.06f, 0x4be0a8, 1.0f }, { 0.18f, 0x1f9f8e, 0.7f }, { 0.5f, 0x2468b0, 0.4f }, { 0.8f, 0x5b42c0, 0.2f }, { 1.0f, 0x5b42c0, 0.0f } });
        const auto& of01 = s.isNear ? nearly : far;
        const float foot = s.foot * 0.5f, high = s.high * 0.5f;
        const int from = juce::jmax (0, (int) std::ceil (foot - high - 0.5f)), upTo = juce::jmin (kRows, (int) std::ceil (foot - 0.5f));
        const auto strength = (juce::uint32) juce::jlimit (0, 256, juce::roundToInt (s.strength * 256.0f));
        const float step = 127.0f / high;
        float at = (foot - (float) from - 0.5f) * step;
        auto* p = to.getPixelPointer (s.column, from);
        for (int y = from; y < upTo; ++y, at -= step, p += to.lineStride)
            reinterpret_cast<juce::PixelARGB*> (p)->blend (of01[(size_t) juce::jlimit (0, 127, (int) at)], strength);
    }

    void paint()
    {
        const float grain = juce::jmax (0.0f, across - 0.5f) * 2.0f, ensemble = juce::jmax (0.0f, 0.5f - across) * 2.0f;
        const float level = 0.70f + 0.42f * loud, height = 0.90f + 0.16f * loud;
        strips.clear();
        curtain (0, 23, 246.0f - 24.0f * up, 0.55f * level * (0.5f + 0.5f * ensemble) * juce::jlimit (0.0f, 1.0f, juce::jmax (ensemble * 6.0f, (0.85f - up) * 6.0f)), 105.0f * height, 10.0f + 8.0f * up, 190.0f - 130.0f * up, grain);
        curtain (1, 41, 340.0f, 0.50f * level * ensemble, 78.0f * height, 8.0f, 150.0f, grain);
        const auto rest = strips.size();
        curtain (2, 7, 318.0f + 6.0f * up, 0.95f * level, (172.0f - 20.0f * up) * height, 14.0f + 26.0f * up, 230.0f - 175.0f * up, grain);
        lights.clear (lights.getBounds());
        {
            juce::Image::BitmapData to (lights, juce::Image::BitmapData::readWrite);
            for (const auto& [from, upTo] : { std::pair<size_t, size_t> { 0, rest }, { rest, strips.size() } })
                for (const bool isNear : { false, true })                  // what folds back lies behind
                    for (size_t i = from; i < upTo; ++i)
                        if (strips[i].isNear == isNear) lay (to, strips[i]);
        }
        const juce::Image::BitmapData behind (sky, juce::Image::BitmapData::readOnly), before (front, juce::Image::BitmapData::readOnly), between (lights, juce::Image::BitmapData::readOnly);
        juce::Image::BitmapData to (frame, juce::Image::BitmapData::readWrite);
        const float px = (float) frame.getWidth() / kSide;
        const auto rowOf = [] (const juce::Image::BitmapData& d, int y) { return reinterpret_cast<juce::PixelARGB*> (d.getLinePointer (y)); };
        for (const auto& [y, x0, x1] : seen)
        {
            const float row = juce::jlimit (0.0f, (float) kRows - 1.001f, ((float) y + 0.5f) / px * 0.5f - 0.5f);
            const int r0 = (int) row; const auto part = (juce::uint32) juce::roundToInt ((row - (float) r0) * 256.0f);
            const auto *a = rowOf (between, r0), *b = rowOf (between, r0 + 1), *under = rowOf (behind, y), *over = rowOf (before, y);
            auto* out = rowOf (to, y);
            for (int x = x0; x < x1; ++x)
            {
                auto light = a[x], c = under[x];
                light.tween (b[x], part);
                c.blend (light);
                if (grain <= 0.0f && over[x].getAlpha() > 0) c.blend (over[x]);
                out[x] = c;
            }
        }
        if (grain <= 0.0f) return;
        for (const auto& [seed, foot, top, count] : { std::tuple<int, juce::Point<float>, juce::Point<float>, int> { 60, { 164.0f, 198.0f }, { 184.0f, 18.0f }, 170 }, { 70, { 224.0f, 198.0f }, { 124.0f, 38.0f }, 170 } })
            sparks (to, px, seed, foot, top, juce::roundToInt ((float) count * grain));
        for (int y = 0; y < juce::jmin (to.height, juce::roundToInt ((float) kReach * px)); ++y)     // (a spark may have fallen on the frame, too)
        {
            auto* out = rowOf (to, y); const auto* over = rowOf (before, y);
            for (int x = 0; x < to.width; ++x) if (over[x].getAlpha() == 255) out[x] = over[x]; else if (over[x].getAlpha() > 0) out[x].blend (over[x]);
        }
    }

    /** The grains: sparks that climb and spread, the larger ones as small stars of four points. */
    void sparks (juce::Image::BitmapData& to, float px, int seed, juce::Point<float> foot, juce::Point<float> top, int count) const
    {
        for (int i = 0; i < count; ++i)
        {
            const float u = std::fmod (std::pow (chance (i, seed), 0.8f) + time * (0.05f + 0.10f * chance (i, seed + 1)), 1.0f);
            const float aside = (chance (i, seed + 2) + chance (i, seed + 3) + chance (i, seed + 4) - 1.5f) * 2.0f;             // (about normal)
            const float x = foot.x + (top.x - foot.x) * std::pow (u, 1.4f) + aside * (3.0f + 13.0f * u) * 1.6f + 5.0f * std::sin (u * 9.0f + time), y = foot.y + (top.y - foot.y) * u;
            const float ends = juce::jmin (1.0f, u * 12.0f, (1.0f - u) * 8.0f), a = (1.0f - 0.45f * u) * (0.5f + 0.5f * chance (i, seed + 5)) * ends;
            const float size = 0.7f + 0.35f / (0.12f + chance (i, seed + 6));
            if (size > 1.9f) star (to, px, x, y, juce::jmin (5.5f, 1.7f * size), a); else dot (to, px, x, y, juce::jmin (1.25f, 0.75f * size), a);
        }
    }
    template <typename Shape> static void stamp (juce::Image::BitmapData& to, float px, float x, float y, float reach, juce::Colour colour, Shape&& shape)
    {
        const auto solid = colour.getPixelARGB();
        const int x0 = juce::jmax (0, (int) ((x - reach) * px)), x1 = juce::jmin (to.width - 1, (int) ((x + reach) * px)), y0 = juce::jmax (0, (int) ((y - reach) * px)), y1 = juce::jmin (to.height - 1, (int) ((y + reach) * px));
        for (int j = y0; j <= y1; ++j)
            for (int i = x0; i <= x1; ++i)
                if (const float a = shape (((float) i + 0.5f) / px - x, ((float) j + 0.5f) / px - y); a > 0.004f)
                    reinterpret_cast<juce::PixelARGB*> (to.getPixelPointer (i, j))->blend (solid, (juce::uint32) juce::roundToInt (256.0f * juce::jmin (1.0f, a)));
    }
    static void dot (juce::Image::BitmapData& to, float px, float x, float y, float r, float a)
    {
        const float soft = 0.5f / px;
        stamp (to, px, x, y, r * 2.6f, juce::Colour (0xffc8ffe8), [=] (float dx, float dy) { const float d = std::sqrt (dx * dx + dy * dy); return a * juce::jmax (juce::jlimit (0.0f, 1.0f, (r - d) / soft * 0.5f + 0.5f), 0.28f * juce::jmax (0.0f, 1.0f - d / (r * 2.6f))); });
    }
    static void star (juce::Image::BitmapData& to, float px, float x, float y, float r, float a)
    {
        const float soft = 0.5f / px;
        stamp (to, px, x, y, r, juce::Colours::white, [=] (float dx, float dy)
        {
            dx = std::abs (dx) / 0.72f; dy = std::abs (dy);                 // (its points are thin: the sum of the roots is that of the radius)
            const float edge = r - (std::sqrt (dx) + std::sqrt (dy)) * (std::sqrt (dx) + std::sqrt (dy));
            return a * juce::jmax (juce::jlimit (0.0f, 1.0f, edge / (soft * 4.0f)), 0.22f * juce::jmax (0.0f, 1.0f - std::sqrt (dx * dx + dy * dy) / (0.8f * r)));
        });
    }

    float across = 0.5f, up = 0.5f, loud = 0.0f, lastLoud = 0.0f, time = 0.0f;
    std::tuple<float, float, float, float> of;
    int beat = 0;
    bool drawn = false;
    std::vector<Strip> strips;
    struct Span { int y, from, to; };
    std::vector<Span> seen;                             // where the sky is not covered
    juce::Image sky, front, frame, lights;
};

} // namespace jousimies
