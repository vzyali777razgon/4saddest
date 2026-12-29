#pragma once
// Шрифты, цвета модулей и общие элементы отрисовки.
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#include "BinaryData.h"
#include "Render3D.h"

namespace sad::ui
{
inline juce::String tr8 (const char* s) { return juce::String::fromUTF8 (s); }

// Авторские шрифты Sad Display и Sad Text (см. tools/make_fonts.py)
struct Typefaces
{
    juce::Typeface::Ptr display = juce::Typeface::createSystemTypefaceFor (BinaryData::SadDisplay_ttf, (size_t) BinaryData::SadDisplay_ttfSize);
    juce::Typeface::Ptr text    = juce::Typeface::createSystemTypefaceFor (BinaryData::SadText_ttf,    (size_t) BinaryData::SadText_ttfSize);
};
inline juce::Font displayFont (float h)
{
    juce::SharedResourcePointer<Typefaces> t;
    return juce::Font (juce::FontOptions (t->display).withHeight (h));
}
inline juce::Font textFont (float h)
{
    juce::SharedResourcePointer<Typefaces> t;
    return juce::Font (juce::FontOptions (t->text).withHeight (h));
}

inline juce::Colour col (uint32_t rgb, float alpha = 1.0f) { return juce::Colour (0xff000000u | rgb).withAlpha (alpha); }

inline juce::Image toImage (const r3d::Image& src)
{
    juce::Image img (juce::Image::ARGB, src.w, src.h, true);
    juce::Image::BitmapData data (img, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < src.h; ++y)
        for (int x = 0; x < src.w; ++x)
        {
            const uint32_t p = src.px[(size_t) (y * src.w + x)];
            reinterpret_cast<juce::PixelARGB*> (data.getPixelPointer (x, y))
                ->setARGB ((juce::uint8) (p >> 24), (juce::uint8) (p >> 16), (juce::uint8) (p >> 8), (juce::uint8) p);
        }
    return img;
}

//==============================================================================
struct Skin
{
    const char* id;
    const char* title;
    const char* sub;
    int width;
    r3d::Material material;
    uint32_t body, accent, face, side, ink, screen;
    r3d::KnobStyle knob;
    float plate;          // непрозрачность подложки под ручками (для пёстрых корпусов)
    const char* hint;
};

inline const Skin& skinFor (const juce::String& id)
{
    using M = r3d::Material;
    static const Skin skins[] =
    {
        { "noise", "NOISE", "шумодав", 280, M::Studs, 0x3b3b42, 0x9fe8ff, 0xf2f4f8, 0x15161a, 0xf0f1f4, 0x071216,
          { 0x17171a, 0xbfc4cd, 0x10b7e0, 32, 0, 0.60f }, 0.72f, "SadNoise: убирает шум и комнату в паузах между словами" },
        { "tune", "SADTUNE", "автотюн", 620, M::Carbon, 0x1c1a20, 0xf0bd55, 0xf7d07c, 0x6b4a10, 0xf4dfb2, 0x0d0a06,
          { 0x161518, 0xe3b455, 0xfff6e0, 28, 0, 0.62f }, 0.0f, "SadTune: автотюн. Ключ, лад, скорость. Speed 0 даёт эффект робота" },
        { "pitch", "PITCH", "высота и форманты", 300, M::Wood, 0x8c4a22, 0xffc58a, 0xffe2bd, 0x4a220c, 0xffe8cf, 0x140904,
          { 0x2a1409, 0xc8783a, 0xfff0dd, 20, 0, 0.60f }, 0.28f, "SadPitch: сдвиг высоты и форманты отдельно друг от друга" },
        { "eq", "EQ", "эквалайзер", 460, M::Hammered, 0xccab72, 0xe66a1f, 0x5a3618, 0xf6dfae, 0x3d2712, 0x1c130b,
          { 0x3b2616, 0xf0dfb8, 0x7a3a10, 22, 2, 0.62f }, 0.35f, "SadEQ: три полосы. Точки на графике можно тянуть мышкой" },
        { "cheq", "CHANNEL EQ", "канальный эквалайзер", 500, M::Powder, 0x647260, 0xbfe68a, 0xf0f5e6, 0x2c3628, 0xeef3e4, 0x0b1209,
          { 0x20241f, 0x9a9f94, 0xffffff, 26, 2, 0.64f }, 0.0f, "SadChEQ: HPF и четыре полосы, как на большом пульте" },
        { "comp", "COMP", "компрессор", 420, M::Brushed, 0xaeb2b9, 0xe0700a, 0x23262d, 0xe8ebf0, 0x1b1d22, 0x14161a,
          { 0x2a2c31, 0xd9dce2, 0xe8730a, 36, 0, 0.64f }, 0.0f, "SadComp: выравнивает громкость вокала. Clean, FET или Opto" },
        { "sat", "SATURATE", "сатурация", 340, M::Lava, 0x2a1710, 0xff6a1a, 0xffc08a, 0x6a2206, 0xf6dccb, 0x120704,
          { 0x1d1a1a, 0x35302f, 0xff7a20, 18, 2, 0.62f }, 0.62f, "SadSat: плотность и тепло. Tape, Tube, Solid или Rage" },
        { "air", "AIR", "верхние гармоники", 340, M::Brushed, 0x18303e, 0x55c9ef, 0xd9f7ff, 0x0b566f, 0xe4f8ff, 0x06151d,
          { 0x142a35, 0x9bdff2, 0x53c9f0, 18, 1, 0.62f }, 0.18f, "SadAir: добавляет верхние гармоники, а не просто поднимает верх EQ" },
        { "deess", "DE-ESS", "де-эссер", 300, M::Mesh, 0xc6cad0, 0x2f7df0, 0x22262f, 0xf4f6fa, 0x171a21, 0x071021,
          { 0x2b2f37, 0x4f9bff, 0xffffff, 24, 1, 0.60f }, 0.82f, "SadDeEss: приглушает резкие «с» и «ш»" },
        { "doubler", "DOUBLER", "дубль голоса", 340, M::Leather, 0xe98079, 0xfff1e4, 0xfff6ee, 0x9a3a38, 0x3f1210, 0x2a0c0c,
          { 0xf2e4d8, 0xfff8f0, 0xd8453f, 30, 1, 0.64f }, 0.35f, "SadDoubler: шире и плотнее без перезаписи" },
        { "delay", "DELAY", "эхо", 420, M::Enamel, 0xe9d9ae, 0xb9651f, 0x6a4518, 0xfff0c8, 0x463014, 0x1a1208,
          { 0x5a4020, 0xd0a860, 0xfff6e0, 40, 0, 0.62f }, 0.0f, "SadDelay: эхо в темп трека, Ping-Pong и приглушение под голос" },
        { "reverb", "REVERB", "пространство", 460, M::Clouds, 0xb59cee, 0x6a34dd, 0xffffff, 0x5e3bb0, 0x2a1457, 0x140a2e,
          { 0x3b2670, 0x8e5cf0, 0xffffff, 0, 1, 0.66f }, 0.45f, "SadReverb: Room, Plate, Chamber, Hall" },
        { "stereo", "STEREO", "ширина", 340, M::Gloss, 0x139ac6, 0xffb23a, 0xffffff, 0x7a3000, 0xffffff, 0x041c28,
          { 0x0b3f66, 0x1f86e8, 0xffc04a, 0, 1, 0.66f }, 0.0f, "SadStereo: ширина, низ по центру, Spread делает стерео из моно" },
        { "flanger", "FLANGER", "реактивный свип", 300, M::Ribbed, 0xf0bc12, 0x7a2f00, 0x3a2600, 0xfff0a0, 0x2e1f00, 0x1d1500,
          { 0x3a2a00, 0xe8860a, 0xffffff, 16, 1, 0.62f }, 0.78f, "SadFlanger: металлический свип" },
        { "chorus", "CHORUS", "хор", 300, M::Spots, 0xe9e4d9, 0x2a2826, 0x1f1e1c, 0xffffff, 0x1f1e1c, 0x12110f,
          { 0x2a2826, 0x4a4744, 0xffffff, 14, 2, 0.60f }, 0.9f, "SadChorus: утолщает голос расстроенными копиями" },
        { "phaser", "PHASER", "плывущие вырезы", 320, M::Gloss, 0x9d94c8, 0x3c2a9e, 0xffffff, 0x3b317a, 0x1d1650, 0x0f0b2a,
          { 0x2c2466, 0x7a6fd8, 0xffffff, 12, 1, 0.64f }, 0.30f, "SadPhaser: плывущие вырезы по спектру" },
        { "flangus", "FLANGUS", "ансамбль", 300, M::Leather, 0xb31f36, 0xffc7cf, 0xffeef0, 0x5c0a1a, 0xffe7ea, 0x1c0408,
          { 0x1c060a, 0xd9364f, 0xffffff, 18, 1, 0.62f }, 0.0f, "SadFlangus: между хорусом и флэнджером" },
        { "limiter", "LIMITER", "потолок", 300, M::Enamel, 0xdcd6c0, 0x1f9a66, 0x2e2e2a, 0xfaf7ea, 0x26261f, 0x0e140f,
          { 0x23231f, 0xe9e4d2, 0x1f9a66, 44, 0, 0.64f }, 0.0f, "SadLimiter: громко, но не выше потолка" },
    };
    for (const auto& s : skins)
        if (id == s.id)
            return s;
    return skins[0];
}

//==============================================================================
inline juce::Path textPath (const juce::String& s, const juce::Font& f, juce::Rectangle<float> area,
                            juce::Justification j = juce::Justification::centred)
{
    juce::GlyphArrangement ga;
    ga.addFittedText (f, s, area.getX(), area.getY(), area.getWidth(), area.getHeight(), j, 1, 0.6f);
    juce::Path p;
    ga.createPath (p);
    return p;
}

// Объёмные буквы: тень, торец, лицевая грань с градиентом
inline void drawExtruded (juce::Graphics& g, const juce::String& s, float height, juce::Rectangle<float> area,
                          juce::Colour face, juce::Colour side, int depth,
                          juce::Justification j = juce::Justification::centred)
{
    const auto p = textPath (s, displayFont (height), area, j);
    g.setColour (juce::Colours::black.withAlpha (0.38f));
    g.fillPath (p, juce::AffineTransform::translation ((float) depth * 0.7f, (float) depth * 1.7f));
    g.setColour (side);
    for (int i = depth; i >= 1; --i)
        g.fillPath (p, juce::AffineTransform::translation ((float) i * 0.35f, (float) i));
    g.strokePath (p, juce::PathStrokeType (juce::jmax (1.4f, height * 0.07f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setGradientFill (juce::ColourGradient (face.brighter (0.35f), 0.0f, area.getY(), face.darker (0.12f), 0.0f, area.getBottom(), false));
    g.fillPath (p);
}

// Утопленный стеклянный экран
inline void drawScreen (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour tint, float corner = 12.0f)
{
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.75f), 0.0f, r.getY() - 4.0f,
                                             juce::Colours::white.withAlpha (0.35f), 0.0f, r.getBottom() + 4.0f, false));
    g.fillRoundedRectangle (r.expanded (4.0f), corner + 4.0f);
    g.setColour (juce::Colour (0xff050506));
    g.fillRoundedRectangle (r.expanded (1.5f), corner + 1.5f);
    g.setGradientFill (juce::ColourGradient (tint.brighter (0.12f), r.getCentreX(), r.getCentreY(),
                                             tint.darker (0.6f), r.getX(), r.getY(), true));
    g.fillRoundedRectangle (r, corner);
}

inline void drawGlass (juce::Graphics& g, juce::Rectangle<float> r, float corner = 12.0f)
{
    juce::Path glare;
    glare.startNewSubPath (r.getX() + corner, r.getY() + 1.0f);
    glare.lineTo (r.getRight() - corner, r.getY() + 1.0f);
    glare.quadraticTo (r.getRight() - 1.0f, r.getY() + 1.0f, r.getRight() - 1.0f, r.getY() + corner);
    glare.lineTo (r.getRight() - 1.0f, r.getY() + r.getHeight() * 0.22f);
    glare.quadraticTo (r.getCentreX(), r.getY() + r.getHeight() * 0.36f, r.getX() + 1.0f, r.getY() + r.getHeight() * 0.48f);
    glare.lineTo (r.getX() + 1.0f, r.getY() + corner);
    glare.quadraticTo (r.getX() + 1.0f, r.getY() + 1.0f, r.getX() + corner, r.getY() + 1.0f);
    glare.closeSubPath();
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.11f), 0.0f, r.getY(),
                                             juce::Colours::white.withAlpha (0.015f), 0.0f, r.getCentreY(), false));
    g.fillPath (glare);
}

inline void drawLed (juce::Graphics& g, juce::Point<float> c, float rad, bool on, juce::Colour colour)
{
    const auto r = juce::Rectangle<float> (rad * 2, rad * 2).withCentre (c);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (r.expanded (3.0f).translated (0.0f, 1.0f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe8eaee), c.x - rad, c.y - rad, juce::Colour (0xff50535a), c.x + rad, c.y + rad, false));
    g.fillEllipse (r.expanded (2.0f));
    if (on)
    {
        g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.6f), c.x, c.y, colour.withAlpha (0.0f), c.x + rad * 2.6f, c.y, true));
        g.fillEllipse (r.expanded (rad * 1.6f));
    }
    const auto lit = on ? colour : juce::Colour (0xff3a3c40);
    g.setGradientFill (juce::ColourGradient (lit.brighter (on ? 1.4f : 0.3f), c.x - rad * 0.3f, c.y - rad * 0.35f,
                                             lit.darker (0.6f), c.x + rad, c.y + rad, true));
    g.fillEllipse (r);
    g.setColour (juce::Colours::white.withAlpha (on ? 0.9f : 0.35f));
    g.fillEllipse (c.x - rad * 0.55f, c.y - rad * 0.65f, rad * 0.6f, rad * 0.42f);
}

//==============================================================================
class SadLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SadLookAndFeel()
    {
        setDefaultSansSerifTypeface (faces->text);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1c1a22));
        setColour (juce::PopupMenu::textColourId, juce::Colour (0xffeeeaf6));
        setColour (juce::PopupMenu::headerTextColourId, juce::Colour (0xffb9a4ff));
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff7c52e8));
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    }
    juce::Font getPopupMenuFont() override { return textFont (17.0f); }

private:
    juce::SharedResourcePointer<Typefaces> faces;
};
} // namespace sad::ui
