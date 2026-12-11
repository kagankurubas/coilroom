#include "ui/Theme.h"

namespace Theme
{
namespace
{
    constexpr int textureSize = 256;

    // Deger [0, 1]: 0.5 notr, ustu beyaz (isik), alti siyah (golge). Overlay
    // karisimina yakin bir etki verir.
    juce::Colour shade (float value, float strength)
    {
        const auto amount = juce::jlimit (0.0f, 1.0f, std::abs (value - 0.5f) * 2.0f * strength);
        return (value > 0.5f ? juce::Colours::white : juce::Colours::black).withAlpha (amount);
    }

    // Tekrarlanabilir (kenarlari birlesen) deger gurultusu, cell pikselde bir nokta.
    struct ValueNoise
    {
        ValueNoise (int cellsToUse, int seed) : cells (cellsToUse)
        {
            juce::Random random (seed);
            values.resize ((size_t) (cells * cells));
            for (auto& v : values)
                v = random.nextFloat();
        }

        float at (float x, float y) const // x, y: [0, cells)
        {
            const auto x0 = (int) std::floor (x), y0 = (int) std::floor (y);
            const auto fx = x - (float) x0, fy = y - (float) y0;
            const auto sx = fx * fx * (3.0f - 2.0f * fx), sy = fy * fy * (3.0f - 2.0f * fy);
            auto v = [this] (int ix, int iy)
            {
                ix = ((ix % cells) + cells) % cells;
                iy = ((iy % cells) + cells) % cells;
                return values[(size_t) (iy * cells + ix)];
            };
            const auto top    = juce::jmap (sx, v (x0, y0),     v (x0 + 1, y0));
            const auto bottom = juce::jmap (sx, v (x0, y0 + 1), v (x0 + 1, y0 + 1));
            return juce::jmap (sy, top, bottom);
        }

        int cells;
        std::vector<float> values;
    };

    juce::Image makeTexture (Texture type)
    {
        juce::Image image (juce::Image::ARGB, textureSize, textureSize, true);
        juce::Random random (type == Texture::brush ? 4 : type == Texture::grain ? 9 : 2);

        if (type == Texture::brush)
        {
            // Dikey firca izleri: her sutunun kendi tonu, boyunca yavas degisir.
            std::vector<float> column (textureSize), phase (textureSize);
            for (int x = 0; x < textureSize; ++x)
            {
                column[(size_t) x] = random.nextFloat();
                phase[(size_t) x] = random.nextFloat() * juce::MathConstants<float>::twoPi;
            }

            for (int y = 0; y < textureSize; ++y)
                for (int x = 0; x < textureSize; ++x)
                {
                    const auto slow = 0.5f + 0.5f * std::sin ((float) y * juce::MathConstants<float>::twoPi * 2.0f / textureSize
                                                               + phase[(size_t) x]);
                    const auto v = 0.5f + (column[(size_t) x] - 0.5f) * (0.55f + 0.45f * slow);
                    image.setPixelAt (x, y, shade (v, 0.6f));
                }
        }
        else if (type == Texture::grain)
        {
            for (int y = 0; y < textureSize; ++y)
                for (int x = 0; x < textureSize; ++x)
                    image.setPixelAt (x, y, shade (random.nextFloat(), 0.8f));
        }
        else
        {
            // Deri: kucuk lekeler (iki olcekli gurultu).
            const ValueNoise coarse (64, 2), fine (128, 3);
            for (int y = 0; y < textureSize; ++y)
                for (int x = 0; x < textureSize; ++x)
                {
                    const auto v = 0.65f * coarse.at ((float) x / 4.0f, (float) y / 4.0f)
                                 + 0.35f * fine.at ((float) x / 2.0f, (float) y / 2.0f);
                    image.setPixelAt (x, y, shade (v, 1.0f));
                }
        }

        return image;
    }

    juce::Path svgPath (const char* data) { return juce::Drawable::parseSVGPath (data); }

    // Bir SVG viewBox'indaki yolu, oranini koruyarak area'nin ortasina yerlestirir.
    juce::AffineTransform fitViewBox (float viewW, float viewH, juce::Rectangle<float> area, float& scale)
    {
        scale = juce::jmin (area.getWidth() / viewW, area.getHeight() / viewH);
        return juce::AffineTransform::scale (scale)
                   .translated (area.getCentreX() - viewW * scale * 0.5f, area.getCentreY() - viewH * scale * 0.5f);
    }

    void strokeIn (juce::Graphics& g, const juce::Path& path, const juce::AffineTransform& transform,
                   float width, float scale)
    {
        g.strokePath (path, juce::PathStrokeType (width * scale, juce::PathStrokeType::curved,
                                                  juce::PathStrokeType::rounded),
                      transform);
    }
}

juce::Font serif (float height, bool bold)
{
    return juce::Font (juce::FontOptions ("Georgia", height, bold ? juce::Font::bold : juce::Font::plain));
}

juce::Font sans (float height, bool bold)
{
    return juce::Font (juce::FontOptions ("Segoe UI", height, bold ? juce::Font::bold : juce::Font::plain));
}

juce::Font label (float height, float letterSpacing)
{
    return juce::Font (juce::FontOptions ("Segoe UI", height, juce::Font::bold).withKerningFactor (letterSpacing));
}

void fillTexture (juce::Graphics& g, juce::Rectangle<float> area, Texture type, float opacity)
{
    static const juce::Image brush = makeTexture (Texture::brush);
    static const juce::Image grain = makeTexture (Texture::grain);
    static const juce::Image leather = makeTexture (Texture::leather);

    const auto& image = type == Texture::brush ? brush : type == Texture::grain ? grain : leather;
    g.setTiledImageFill (image, 0, 0, opacity);
    g.fillRect (area);
}

BlockStyle blockStyle (const juce::String& id)
{
    const juce::Colour darkInk { 0xff1a160f }, lightInk { 0xfff2ead8 };

    if (id == "gate")   return { juce::Colour (0xff4a4d51), juce::Colour (0xfff1efe9), juce::Colour (0xff8d9095), darkInk };
    if (id == "fuzz")   return { juce::Colour (0xffb0561c), juce::Colour (0xfffbeee2), juce::Colour (0xffc06a2e), lightInk };
    if (id == "drive")  return { juce::Colour (0xff7e2b24), juce::Colour (0xfff7e9e4), juce::Colour (0xff8e3a30), lightInk };
    if (id == "amp")    return { juce::Colour (0xffa8873f), juce::Colour (0xff2a1f0c), juce::Colour (0xffb5a17a), darkInk };
    if (id == "cab")    return { juce::Colour (0xff3c3f44), juce::Colour (0xffeceef1), juce::Colour (0xff5d6066), lightInk };
    if (id == "eq")     return { juce::Colour (0xff6b6e72), juce::Colour (0xfff4f4f4), juce::Colour (0xffa7aaae), darkInk };
    if (id == "mod")    return { juce::Colour (0xff1f5f6e), juce::Colour (0xffe6f6fa), juce::Colour (0xff2f7486), lightInk };
    if (id == "delay")  return { juce::Colour (0xff3f5a2e), juce::Colour (0xffeef6e6), juce::Colour (0xff587a42), lightInk };
    if (id == "reverb") return { juce::Colour (0xff563f73), juce::Colour (0xfff2ecfa), juce::Colour (0xff6f5690), lightInk };

    return { juce::Colour (0xff4a4d51), juce::Colour (0xfff1efe9), juce::Colour (0xff8d9095), darkInk };
}

juce::StringArray pedalKnobSuffixes (const juce::String& id)
{
    if (id == "gate")   return { "threshold", "release" };
    if (id == "fuzz")   return { "gain", "level" };
    if (id == "drive")  return { "gain", "level" };
    if (id == "amp")    return { "gain", "master" };
    if (id == "cab")    return { "lowcut", "highcut" };
    if (id == "eq")     return { "low_gain", "high_gain" };
    if (id == "mod")    return { "depth", "mix" };
    if (id == "delay")  return { "feedback", "mix" };
    if (id == "reverb") return { "decay", "mix" };
    return {};
}

void drawBlockIcon (juce::Graphics& g, const juce::String& id, juce::Rectangle<float> area, juce::Colour colour)
{
    g.setColour (colour);
    float s = 1.0f;

    if (id == "gate" || id == "fuzz" || id == "drive" || id == "mod")
    {
        const auto t = fitViewBox (50, 30, area, s);
        const auto* data = id == "gate"  ? "M2 24 H14 V6 H34 V24 H48"
                         : id == "fuzz"  ? "M2 15 H6 V5 H14 V25 H22 V5 H30 V25 H38 V5 H44 V15 H48"
                         : id == "drive" ? "M2 15 L8 6 L14 24 L20 6 L26 24 L32 6 L38 24 L44 6 L48 15"
                                         : "M2 15 C 8 2, 14 2, 20 15 S 32 28, 38 15 S 46 4, 48 8";
        strokeIn (g, svgPath (data), t, 2.8f, s);
    }
    else if (id == "amp")
    {
        const auto t = fitViewBox (46, 42, area, s);
        juce::Path cabinet, panel;
        cabinet.addRoundedRectangle (2.0f, 2.0f, 42.0f, 38.0f, 3.0f);
        panel.addRoundedRectangle (6.0f, 6.0f, 34.0f, 8.0f, 1.0f);
        strokeIn (g, cabinet, t, 2.4f, s);
        strokeIn (g, panel, t, 2.4f, s);
        strokeIn (g, svgPath ("M8 20 H38 M8 26 H38 M8 32 H38"), t, 1.4f, s);
    }
    else if (id == "cab")
    {
        const auto t = fitViewBox (44, 44, area, s);
        juce::Path box, speakers;
        box.addRoundedRectangle (1.0f, 1.0f, 42.0f, 42.0f, 3.0f);
        for (auto c : { juce::Point<float> (12, 12), { 32, 12 }, { 12, 32 }, { 32, 32 } })
            speakers.addEllipse (c.x - 7.0f, c.y - 7.0f, 14.0f, 14.0f);
        strokeIn (g, box, t, 2.4f, s);
        strokeIn (g, speakers, t, 2.4f, s);
    }
    else if (id == "eq")
    {
        const auto t = fitViewBox (44, 40, area, s);
        strokeIn (g, svgPath ("M8 4 V36 M22 4 V36 M36 4 V36"), t, 2.4f, s);
        juce::Path faders;
        faders.addRectangle (4.0f, 22.0f, 8.0f, 5.0f);
        faders.addRectangle (18.0f, 10.0f, 8.0f, 5.0f);
        faders.addRectangle (32.0f, 17.0f, 8.0f, 5.0f);
        g.fillPath (faders, t);
    }
    else if (id == "delay")
    {
        const auto t = fitViewBox (50, 32, area, s);
        const float alphas[] = { 1.0f, 0.65f, 0.35f };
        const float xs[] = { 14.0f, 26.0f, 37.0f };
        for (int i = 0; i < 3; ++i)
        {
            juce::Path ring;
            ring.addEllipse (xs[i] - 12.0f, 4.0f, 24.0f, 24.0f);
            g.setColour (colour.withMultipliedAlpha (alphas[i]));
            strokeIn (g, ring, t, 2.4f, s);
        }
    }
    else if (id == "reverb")
    {
        const auto t = fitViewBox (48, 34, area, s);
        const char* arcs[] = { "M18 30 A 6 6 0 0 1 30 30", "M12 30 A 12 12 0 0 1 36 30",
                               "M6 30 A 18 18 0 0 1 42 30", "M1 30 A 23 23 0 0 1 47 30" };
        const float alphas[] = { 1.0f, 0.8f, 0.6f, 0.4f };
        for (int i = 0; i < 4; ++i)
        {
            g.setColour (colour.withMultipliedAlpha (alphas[i]));
            strokeIn (g, svgPath (arcs[i]), t, 2.4f, s);
        }
    }
}

void drawLogo (juce::Graphics& g, juce::Rectangle<float> area)
{
    float s = 1.0f;
    const auto t = fitViewBox (48, 48, area, s);
    const char* arcs[] = { "M36 12 A 16 16 0 1 0 36 36", "M33.5 15 A 12.5 12.5 0 1 0 33.5 33",
                           "M31 18 A 9 9 0 1 0 31 30", "M28.5 21 A 5.5 5.5 0 1 0 28.5 27" };
    const juce::uint32 colours[] = { 0xffe0965a, 0xffc47838, 0xffa85f28, 0xff8a4a1c };

    // Golge, sonra bakir yaylar.
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < 4; ++i)
        {
            g.setColour (pass == 0 ? juce::Colours::black.withAlpha (0.8f) : juce::Colour (colours[i]));
            strokeIn (g, svgPath (arcs[i]), pass == 0 ? t.translated (0.0f, 2.0f) : t, 3.0f, s);
        }
}

void drawScrew (juce::Graphics& g, juce::Point<float> centre, float radius)
{
    const auto bounds = juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (centre);

    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.fillEllipse (bounds.translated (0.0f, 1.0f));

    juce::ColourGradient metal (juce::Colour (0xfff2f2f2), bounds.getX() + bounds.getWidth() * 0.4f,
                                bounds.getY() + bounds.getHeight() * 0.35f,
                                juce::Colour (0xff3a3a3a), bounds.getRight(), bounds.getBottom(), true);
    metal.addColour (0.6, juce::Colour (0xff8a8a8a));
    g.setGradientFill (metal);
    g.fillEllipse (bounds);
}

void drawIcon (juce::Graphics& g, Icon icon, juce::Rectangle<float> area, juce::Colour colour)
{
    g.setColour (colour);
    float s = 1.0f;

    if (icon == Icon::tuner)
    {
        const auto t = fitViewBox (14, 16, area, s);
        strokeIn (g, svgPath ("M4 1 V8 A3 3 0 0 0 10 8 V1 M7 11 V15"), t, 1.6f, s);
    }
    else if (icon == Icon::aiTone)
    {
        // Secilen AI ikonu: knob + isilti.
        const auto t = fitViewBox (24, 24, area, s);
        juce::Path knob;
        knob.addEllipse (4.0f, 6.0f, 14.0f, 14.0f);
        knob.startNewSubPath (11.0f, 13.0f);
        knob.lineTo (7.5f, 9.5f);
        strokeIn (g, knob, t, 2.0f, s);
        g.fillPath (svgPath ("M20 1.5 L20.8 3.7 L23 4.5 L20.8 5.3 L20 7.5 L19.2 5.3 L17 4.5 L19.2 3.7 Z"), t);
    }
}
}
