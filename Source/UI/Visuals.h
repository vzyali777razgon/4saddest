#pragma once
// Живые экраны модулей. tick() вызывается ~30 раз в секунду, только для видимых педалей.
#include <complex>
#include "Controls.h"
#include "../Modules/ToneModules.h"
#include "../Modules/SpaceModules.h"

namespace sad::ui
{
struct Visual : public juce::Component
{
    Visual (const Skin& s) : skin (s) { setInterceptsMouseClicks (false, false); }   // клик уходит педали
    virtual void tick() { repaint(); }
    juce::Colour accent() const { return col (skin.accent == 0x2a2826 || skin.accent == 0x3c2a9e || skin.accent == 0x7a2f00 ? skin.knob.pointer : skin.accent); }
    juce::Rectangle<float> screen (juce::Graphics& g) const
    {
        const auto r = getLocalBounds().toFloat().reduced (4.0f);
        drawScreen (g, r, col (skin.screen));
        return r;
    }
    const Skin& skin;
};

inline juce::String noteName (int n)
{
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return n < 0 ? juce::String ("-") : juce::String (names[n % 12]) + juce::String (n / 12 - 1);
}
inline void smallText (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, juce::Colour c,
                       juce::Justification j = juce::Justification::centred, float h = 14.0f)
{
    g.setColour (c);
    g.setFont (textFont (h));
    g.drawText (s, r, j);
}

//==============================================================================
// SadTune: бегущий график высоты голоса и результата коррекции
class PitchGraph : public Visual
{
public:
    PitchGraph (const Skin& s, SadTune& t) : Visual (s), tune (t) {}

    void paint (juce::Graphics& g) override
    {
        const auto r = screen (g);
        const int head = tune.histPos.load();
        float last = 0.0f;
        for (int i = 1; i < 40 && last <= 0.0f; ++i)
            last = tune.histOut[(size_t) ((head - i + SadTune::kHistory) % SadTune::kHistory)].load();
        if (last > 0.0f) centre += (last - centre) * (std::abs (last - centre) > 9.0f ? 1.0f : 0.08f);

        const float range = 5.0f;
        auto yOf = [&] (float midi) { return r.getCentreY() - (midi - centre) / range * (r.getHeight() * 0.5f - 6.0f); };
        const int mask = tune.noteMask();
        const auto plot = r.withTrimmedLeft (34.0f).withTrimmedRight (112.0f);
        for (int n = (int) std::floor (centre - range); n <= (int) std::ceil (centre + range); ++n)
        {
            const float y = yOf ((float) n);
            if (y < r.getY() + 6.0f || y > r.getBottom() - 6.0f) continue;
            const bool on = ((mask >> (((n % 12) + 12) % 12)) & 1) != 0;
            g.setColour (on ? accent().withAlpha (0.20f) : juce::Colours::white.withAlpha (0.045f));
            g.fillRect (juce::Rectangle<float> (plot.getX(), y - 0.5f, plot.getWidth(), 1.0f));
            if (on) smallText (g, noteName (n), { r.getX() + 4.0f, y - 7.0f, 30.0f, 14.0f }, accent().withAlpha (0.8f), juce::Justification::centred, 12.0f);
        }

        const int count = 300;
        juce::Path in, out;
        bool inOpen = false, outOpen = false;
        float prevIn = 0, prevOut = 0;
        for (int i = 0; i < count; ++i)
        {
            const int idx = (head - count + i + SadTune::kHistory) % SadTune::kHistory;
            const float a = tune.histIn[(size_t) idx].load(), b = tune.histOut[(size_t) idx].load();
            const float x = plot.getX() + plot.getWidth() * (float) i / (float) (count - 1);
            auto add = [&] (juce::Path& p, bool& open, float& prev, float v)
            {
                if (v <= 0.0f) { open = false; return; }
                const float y = juce::jlimit (r.getY() + 4.0f, r.getBottom() - 4.0f, yOf (v));
                if (open && std::abs (v - prev) < 3.0f) p.lineTo (x, y); else p.startNewSubPath (x, y);
                open = true; prev = v;
            };
            add (in, inOpen, prevIn, a);
            add (out, outOpen, prevOut, b);
        }
        const juce::PathStrokeType thin (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour (accent().withAlpha (0.28f));
        g.strokePath (out, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (accent().brighter (0.3f));
        g.strokePath (out, juce::PathStrokeType (2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colour (0xff7fd0ff).withAlpha (0.85f));     // голос до коррекции поверх результата
        g.strokePath (in, thin);
        smallText (g, tr8 ("голос"), { r.getX() + 40.0f, r.getBottom() - 16.0f, 40.0f, 13.0f }, juce::Colour (0xff7fd0ff), juce::Justification::centredLeft, 12.0f);
        smallText (g, tr8 ("результат"), { r.getX() + 86.0f, r.getBottom() - 16.0f, 70.0f, 13.0f }, accent().brighter (0.3f), juce::Justification::centredLeft, 12.0f);

        // крупная нота и стрелка отклонения
        const auto side = juce::Rectangle<float> (r.getRight() - 108.0f, r.getY() + 8.0f, 100.0f, r.getHeight() - 16.0f);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (side, 10.0f);
        const float midi = tune.ui[0].load();
        const int target = (int) tune.ui[1].load();
        if (midi <= 0.0f || target < 0)
        {
            drawExtruded (g, "--", 46.0f, side.withTrimmedBottom (40.0f), accent().withAlpha (0.5f), col (skin.side), 3);
            smallText (g, tr8 ("ждём голос"), side.withTrimmedTop (side.getHeight() - 40.0f), juce::Colours::white.withAlpha (0.45f));
        }
        else
        {
            drawExtruded (g, noteName (target), 50.0f, side.withTrimmedBottom (58.0f), accent(), col (skin.side), 4);
            const float cents = juce::jlimit (-50.0f, 50.0f, (midi - (float) target) * 100.0f);
            const auto meter = juce::Rectangle<float> (side.getX() + 10.0f, side.getBottom() - 46.0f, side.getWidth() - 20.0f, 14.0f);
            for (int i = -5; i <= 5; ++i)
            {
                g.setColour (juce::Colours::white.withAlpha (i == 0 ? 0.85f : 0.28f));
                g.fillRect (juce::Rectangle<float> (meter.getCentreX() + i * meter.getWidth() * 0.095f - 0.5f, meter.getY() + (i == 0 ? 0.0f : 4.0f), 1.4f, i == 0 ? 14.0f : 6.0f));
            }
            const float nx = meter.getCentreX() + cents / 50.0f * meter.getWidth() * 0.48f;
            g.setColour (std::abs (cents) < 12.0f ? juce::Colour (0xff57f08a) : juce::Colour (0xffff8a4a));
            g.fillRoundedRectangle (nx - 2.5f, meter.getY() - 2.0f, 5.0f, 18.0f, 2.5f);
            smallText (g, (cents >= 0 ? "+" : "") + juce::String (juce::roundToInt (cents)) + " ct",
                       { side.getX(), side.getBottom() - 26.0f, side.getWidth(), 18.0f }, juce::Colours::white.withAlpha (0.8f));
        }
        drawGlass (g, r);
    }

private:
    SadTune& tune;
    float centre = 60.0f;
};

//==============================================================================
// SadPitch: круговая шкала сдвига
class PitchDial : public Visual
{
public:
    PitchDial (const Skin& s, SadPitch& p, Apvts& a) : Visual (s), pitch (p),
        semi (a.getRawParameterValue ("pitch_semi")), fine (a.getRawParameterValue ("pitch_fine")),
        formant (a.getRawParameterValue ("pitch_formant")) {}

    void paint (juce::Graphics& g) override
    {
        const auto r = screen (g);
        const float st = semi->load() + fine->load() * 0.01f;
        const auto c = juce::Point<float> (r.getCentreX(), r.getBottom() - 20.0f);
        const float rad = r.getHeight() - 36.0f;
        for (int i = -12; i <= 12; ++i)
        {
            const float a = (float) i / 12.0f * juce::MathConstants<float>::halfPi;
            const bool lit = (st >= 0 && i >= 0 && i <= st + 0.01f) || (st < 0 && i <= 0 && i >= st - 0.01f);
            const float len = i % 12 == 0 || i % 6 == 0 ? 13.0f : 8.0f;
            g.setColour (lit ? accent() : juce::Colours::white.withAlpha (0.2f));
            g.drawLine (c.x + std::sin (a) * rad, c.y - std::cos (a) * rad,
                        c.x + std::sin (a) * (rad - len), c.y - std::cos (a) * (rad - len), lit ? 3.0f : 1.5f);
        }
        const juce::String number = std::abs (st - std::round (st)) < 0.005f ? juce::String (juce::roundToInt (st)) : juce::String (st, 2);
        const juce::String big = (st > 0.001f ? "+" : "") + number;
        drawExtruded (g, big, 46.0f, { r.getX(), c.y - 46.0f, r.getWidth(), 48.0f }, accent(), col (skin.side), 4);
        const float in = pitch.ui[0].load(), out = pitch.ui[2].load();
        if (in > 0)
            smallText (g, noteName (juce::roundToInt (in)) + juce::String (tr8 ("  →  ")) + noteName (juce::roundToInt (out)),
                       { r.getX(), r.getBottom() - 19.0f, r.getWidth(), 16.0f }, juce::Colours::white.withAlpha (0.75f));
        else
            smallText (g, tr8 ("форманты ") + juce::String (formant->load(), 1) + " st",
                       { r.getX(), r.getBottom() - 19.0f, r.getWidth(), 16.0f }, juce::Colours::white.withAlpha (0.5f));
        drawGlass (g, r);
    }

private:
    SadPitch& pitch;
    Param semi, fine, formant;
};

//==============================================================================
// Спектр + кривая эквалайзера + точки, которые можно тянуть
class EqGraph : public Visual
{
public:
    struct Node { const char* freqId; const char* gainId; const char* qId; float fixedFreq; juce::uint32 colour; };

    EqGraph (const Skin& s, Module& m, Apvts& a, std::vector<Node> n) : Visual (s), mod (m), state (a), nodes (std::move (n))
    {
        setHelpText (tr8 ("Тяни точки: влево-вправо это частота, вверх-вниз это усиление. Колесо меняет Q, двойной клик сбрасывает"));
        level.fill (-100.0f);
        setInterceptsMouseClicks (true, false);
    }

    void tick() override { analyse(); repaint(); }

    void paint (juce::Graphics& g) override
    {
        const auto r = screen (g);
        for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            g.setColour (juce::Colours::white.withAlpha (f == 100.0f || f == 1000.0f || f == 10000.0f ? 0.11f : 0.05f));
            g.fillRect (juce::Rectangle<float> (xOf (f, r), r.getY() + 3.0f, 1.0f, r.getHeight() - 6.0f));
            if (f == 100.0f || f == 1000.0f || f == 10000.0f)
                smallText (g, f < 1000 ? "100" : (f < 10000 ? "1k" : "10k"), { xOf (f, r) + 3.0f, r.getBottom() - 16.0f, 30.0f, 12.0f },
                           juce::Colours::white.withAlpha (0.35f), juce::Justification::centredLeft, 11.0f);
        }
        for (float db : { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f })
        {
            g.setColour (juce::Colours::white.withAlpha (db == 0.0f ? 0.18f : 0.05f));
            g.fillRect (juce::Rectangle<float> (r.getX() + 3.0f, yOf (db, r), r.getWidth() - 6.0f, 1.0f));
        }

        juce::Path spec;
        spec.startNewSubPath (r.getX() + 2.0f, r.getBottom() - 2.0f);
        for (int i = 0; i < kBars; ++i)
        {
            const float t = (float) i / (float) (kBars - 1);
            const float y = juce::jmap (juce::jlimit (-80.0f, 0.0f, level[(size_t) i]), -80.0f, 0.0f, r.getBottom() - 2.0f, r.getY() + 14.0f);
            spec.lineTo (r.getX() + 2.0f + t * (r.getWidth() - 4.0f), y);
        }
        spec.lineTo (r.getRight() - 2.0f, r.getBottom() - 2.0f);
        spec.closeSubPath();
        g.setGradientFill (juce::ColourGradient (accent().withAlpha (0.34f), 0.0f, r.getY(), accent().withAlpha (0.05f), 0.0f, r.getBottom(), false));
        g.fillPath (spec);

        const auto bands = currentBands();
        constexpr float sr = 48000.0f;
        std::array<dsp::SvfCoeffs, dsp::Eq::kMaxBands> co {};
        for (size_t k = 0; k < bands.size(); ++k)
            if (bands[k].on) co[k] = dsp::SvfCoeffs::make (bands[k].type, sr, bands[k].freq, bands[k].q, bands[k].gain);

        juce::Path curve, fill;
        for (float x = r.getX() + 2.0f; x <= r.getRight() - 2.0f; x += 2.0f)
        {
            const float f = 20.0f * std::pow (1000.0f, (x - r.getX()) / r.getWidth());
            float mag = 1.0f;
            for (size_t k = 0; k < bands.size(); ++k) if (bands[k].on) mag *= co[k].magnitude (f, sr);
            const float y = yOf (juce::jlimit (-18.0f, 18.0f, dsp::gainToDb (mag)), r);
            if (curve.isEmpty()) { curve.startNewSubPath (x, y); fill.startNewSubPath (x, yOf (0.0f, r)); }
            else curve.lineTo (x, y);
            fill.lineTo (x, y);
        }
        fill.lineTo (r.getRight() - 2.0f, yOf (0.0f, r));
        fill.closeSubPath();
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillPath (fill);
        g.setColour (accent().withAlpha (0.35f));
        g.strokePath (curve, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colours::white);
        g.strokePath (curve, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        for (size_t i = 0; i < nodes.size(); ++i)
        {
            const auto p = nodePos (nodes[i], r);
            const auto c = col (nodes[i].colour);
            g.setColour (c.withAlpha (0.3f));
            g.fillEllipse (juce::Rectangle<float> (24.0f, 24.0f).withCentre (p));
            drawLed (g, p, (int) i == drag ? 8.0f : 6.0f, true, c);
        }
        drawGlass (g, r);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto r = getLocalBounds().toFloat().reduced (4.0f);
        drag = nearestNode (e.position, r);
        if (drag < 0) return;
        const auto& n = nodes[(size_t) drag];
        if (auto* um = state.undoManager) um->beginNewTransaction();
        if (n.freqId != nullptr) paramOf (state, n.freqId).beginChangeGesture();
        if (n.gainId != nullptr) paramOf (state, n.gainId).beginChangeGesture();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (drag < 0) return;
        const auto r = getLocalBounds().toFloat().reduced (4.0f);
        const auto& n = nodes[(size_t) drag];
        if (n.freqId != nullptr)
        {
            auto& p = paramOf (state, n.freqId);
            const float f = 20.0f * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, (e.position.x - r.getX()) / r.getWidth()));
            const auto& range = p.getNormalisableRange();
            p.setValueNotifyingHost (p.convertTo0to1 (juce::jlimit (range.start, range.end, f)));
        }
        if (n.gainId != nullptr)
        {
            auto& p = paramOf (state, n.gainId);
            const float db = juce::jlimit (-15.0f, 15.0f, (r.getCentreY() - e.position.y) / (r.getHeight() * 0.5f - 8.0f) * 18.0f);
            p.setValueNotifyingHost (p.convertTo0to1 (db));
        }
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (drag < 0) return;
        const auto& n = nodes[(size_t) drag];
        if (n.freqId != nullptr) paramOf (state, n.freqId).endChangeGesture();
        if (n.gainId != nullptr) paramOf (state, n.gainId).endChangeGesture();
        drag = -1;
        repaint();
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int i = nearestNode (e.position, getLocalBounds().toFloat().reduced (4.0f));
        if (i >= 0 && nodes[(size_t) i].gainId != nullptr) setParam (paramOf (state, nodes[(size_t) i].gainId), 0.0f);
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const int i = nearestNode (e.position, getLocalBounds().toFloat().reduced (4.0f));
        if (i >= 0 && nodes[(size_t) i].qId != nullptr)
        {
            auto& p = paramOf (state, nodes[(size_t) i].qId);
            setParam (p, p.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, p.getValue() + w.deltaY * 0.15f)));
        }
        else Component::mouseWheelMove (e, w);
    }

private:
    static constexpr int kBars = 120, kFft = 2048;

    std::array<dsp::Eq::Band, dsp::Eq::kMaxBands> currentBands() const
    {
        if (auto* eq = dynamic_cast<SadEQ*> (&mod)) return eq->bands();
        if (auto* ch = dynamic_cast<SadChEQ*> (&mod)) return ch->bands();
        return {};
    }
    static float xOf (float f, juce::Rectangle<float> r) { return r.getX() + r.getWidth() * std::log10 (juce::jmax (20.0f, f) / 20.0f) / 3.0f; }
    static float yOf (float db, juce::Rectangle<float> r) { return r.getCentreY() - db / 18.0f * (r.getHeight() * 0.5f - 8.0f); }

    juce::Point<float> nodePos (const Node& n, juce::Rectangle<float> r) const
    {
        const float f = n.freqId != nullptr ? state.getRawParameterValue (n.freqId)->load() : n.fixedFreq;
        const float db = n.gainId != nullptr ? state.getRawParameterValue (n.gainId)->load() : 0.0f;
        return { xOf (f, r), yOf (db, r) };
    }
    int nearestNode (juce::Point<float> p, juce::Rectangle<float> r) const
    {
        int best = -1;
        float bd = 26.0f;
        for (size_t i = 0; i < nodes.size(); ++i)
            if (const float d = nodePos (nodes[i], r).getDistanceFrom (p); d < bd) { bd = d; best = (int) i; }
        return best;
    }

    void analyse()
    {
        std::array<std::complex<float>, kFft> x;
        const int head = mod.scope.pos.load (std::memory_order_acquire);
        for (int i = 0; i < kFft; ++i)
        {
            const size_t idx = (size_t) ((head - kFft + i + Scope::kSize) % Scope::kSize);
            const float w = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (kFft - 1));
            x[(size_t) i] = { (mod.scope.l[idx].load() + mod.scope.r[idx].load()) * 0.5f * w, 0.0f };
        }
        for (int i = 1, j = 0; i < kFft; ++i)
        {
            int bit = kFft >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap (x[(size_t) i], x[(size_t) j]);
        }
        for (int len = 2; len <= kFft; len <<= 1)
        {
            const float a = -juce::MathConstants<float>::twoPi / (float) len;
            const std::complex<float> wl (std::cos (a), std::sin (a));
            for (int i = 0; i < kFft; i += len)
            {
                std::complex<float> w (1.0f, 0.0f);
                for (int j = 0; j < len / 2; ++j)
                {
                    const auto u = x[(size_t) (i + j)], v = x[(size_t) (i + j + len / 2)] * w;
                    x[(size_t) (i + j)] = u + v;
                    x[(size_t) (i + j + len / 2)] = u - v;
                    w *= wl;
                }
            }
        }
        for (int b = 0; b < kBars; ++b)
        {
            const float f0 = 20.0f * std::pow (1000.0f, (float) b / kBars), f1 = 20.0f * std::pow (1000.0f, (float) (b + 1) / kBars);
            const int k0 = juce::jlimit (1, kFft / 2 - 1, (int) (f0 * kFft / 48000.0f));
            const int k1 = juce::jlimit (k0 + 1, kFft / 2, (int) (f1 * kFft / 48000.0f) + 1);
            float m = 0.0f;
            for (int k = k0; k < k1; ++k) m = juce::jmax (m, std::abs (x[(size_t) k]));
            const float db = dsp::gainToDb (m * 4.0f / kFft);
            auto& l = level[(size_t) b];
            l = db > l ? l + (db - l) * 0.6f : l + (db - l) * 0.18f;
        }
    }

    Module& mod;
    Apvts& state;
    std::vector<Node> nodes;
    std::array<float, kBars> level {};
    int drag = -1;
};

//==============================================================================
// Стрелочный индикатор подавления
class VuMeter : public Visual
{
public:
    VuMeter (const Skin& s, Module& m) : Visual (s), mod (m) {}
    void tick() override
    {
        const float target = juce::jlimit (0.0f, 20.0f, mod.ui[0].load());
        velocity = velocity * 0.55f + (target - value) * 0.28f;
        value += velocity;
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (4.0f);
        drawScreen (g, r, juce::Colour (0xfff2e3bd), 10.0f);
        const auto face = r.reduced (3.0f);
        const juce::Point<float> c (face.getCentreX(), face.getBottom() + face.getHeight() * 0.12f);
        const float rad = face.getHeight() * 0.86f;
        auto angleOf = [] (float gr) { return 0.78f - juce::jlimit (0.0f, 1.0f, gr / 20.0f) * 1.56f; };
        const juce::Colour ink (0xff2a1c10), red (0xffc02a18);
        for (int i = 0; i <= 20; ++i)
        {
            const float a = angleOf ((float) i), len = i % 5 == 0 ? 12.0f : 6.0f;
            g.setColour (i >= 12 ? red : ink);
            g.drawLine (c.x + std::sin (a) * rad, c.y - std::cos (a) * rad,
                        c.x + std::sin (a) * (rad - len), c.y - std::cos (a) * (rad - len), i % 5 == 0 ? 2.0f : 1.0f);
            if (i % 5 == 0)
                smallText (g, juce::String (i), { c.x + std::sin (a) * (rad + 12.0f) - 14.0f, c.y - std::cos (a) * (rad + 12.0f) - 7.0f, 28.0f, 14.0f }, i >= 12 ? red : ink);
        }
        g.setColour (ink.withAlpha (0.8f));
        g.setFont (displayFont (20.0f));
        g.drawText ("GR  dB", face.withTrimmedTop (face.getHeight() * 0.52f).withHeight (22.0f), juce::Justification::centred);

        const float a = angleOf (value);
        juce::Path needle;
        needle.addTriangle (-2.4f, 0.0f, 2.4f, 0.0f, 0.0f, -(rad + 4.0f));
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.fillPath (needle, juce::AffineTransform::rotation (a).translated (c.x + 4.0f, c.y + 3.0f));
        {
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (face.toNearestInt());
            g.setColour (juce::Colour (0xff17110c));
            g.fillPath (needle, juce::AffineTransform::rotation (a).translated (c.x, c.y));
            g.setColour (juce::Colour (0xff222226));
            g.fillEllipse (juce::Rectangle<float> (46.0f, 46.0f).withCentre ({ c.x, face.getBottom() + 8.0f }));
        }
        drawGlass (g, r, 10.0f);
    }
private:
    Module& mod;
    float value = 0.0f, velocity = 0.0f;
};

// Кривая передачи компрессора с точкой текущего уровня
class CompCurve : public Visual
{
public:
    CompCurve (const Skin& s, Module& m, Apvts& a) : Visual (s), mod (m),
        thr (a.getRawParameterValue ("comp_thresh")), ratio (a.getRawParameterValue ("comp_ratio")), mode (a.getRawParameterValue ("comp_mode")) {}
    void paint (juce::Graphics& g) override
    {
        const auto r = screen (g);
        const auto a = r.reduced (8.0f);
        auto pt = [&] (float in, float out) { return juce::Point<float> (juce::jmap (in, -60.0f, 0.0f, a.getX(), a.getRight()),
                                                                        juce::jmap (juce::jlimit (-60.0f, 0.0f, out), -60.0f, 0.0f, a.getBottom(), a.getY())); };
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawLine (pt (-60, -60).x, pt (-60, -60).y, pt (0, 0).x, pt (0, 0).y, 1.0f);
        const float knee = dsp::Compressor::kneeFor ((int) mode->load());
        juce::Path p;
        for (int db = -60; db <= 0; ++db)
        {
            const auto q = pt ((float) db, (float) db - dsp::Compressor::curve ((float) db, thr->load(), ratio->load(), knee));
            if (db == -60) p.startNewSubPath (q); else p.lineTo (q);
        }
        g.setColour (accent());
        g.strokePath (p, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const float in = juce::jlimit (-60.0f, 0.0f, mod.ui[1].load());
        if (in > -59.0f) drawLed (g, pt (in, in - dsp::Compressor::curve (in, thr->load(), ratio->load(), knee)), 4.0f, true, juce::Colour (0xffffe0a0));
        drawGlass (g, r);
    }
private:
    Module& mod;
    Param thr, ratio, mode;
};

//==============================================================================
// Радиолампа, раскаляющаяся от сатурации
class TubeGlow : public Visual
{
public:
    TubeGlow (const Skin& s, Module& m) : Visual (s), mod (m) {}
    void tick() override { heat += (mod.ui[0].load() - heat) * 0.2f; t += 0.11f; repaint(); }
    void paint (juce::Graphics& g) override
    {
        const auto r = screen (g);
        const float h = juce::jlimit (0.0f, 1.0f, heat * 1.6f);
        const float flick = 0.94f + 0.06f * std::sin (t * 7.3f) * std::sin (t * 3.1f);
        const float cx = r.getCentreX(), top = r.getY() + 12.0f, bottom = r.getBottom() - 26.0f;
        const juce::Colour hot (0xffff6a14);

        g.setGradientFill (juce::ColourGradient (hot.withAlpha ((0.12f + 0.55f * h) * flick), cx, (top + bottom) * 0.5f,
                                                 hot.withAlpha (0.0f), cx + 120.0f, (top + bottom) * 0.5f, true));
        g.fillRect (r);
        for (int side = -1; side <= 1; side += 2)      // две маленькие лампы по бокам и главная
        {
            drawTube (g, cx + side * 82.0f, top + 34.0f, 44.0f, bottom, h * 0.8f * flick);
        }
        drawTube (g, cx, top, 76.0f, bottom, h * flick);
        g.setColour (juce::Colour (0xff2a2a2e));
        g.fillRoundedRectangle (cx - 122.0f, bottom - 2.0f, 244.0f, 14.0f, 4.0f);
        smallText (g, tr8 ("нагрев ") + juce::String (juce::roundToInt (h * 100.0f)) + "%",
                   { r.getX(), r.getBottom() - 13.0f, r.getWidth(), 12.0f }, juce::Colours::white.withAlpha (0.45f), juce::Justification::centred, 11.0f);
        drawGlass (g, r);
    }
private:
    static void drawTube (juce::Graphics& g, float cx, float top, float w, float bottom, float h)
    {
        juce::Path glass;
        glass.startNewSubPath (cx - w * 0.5f, bottom);
        glass.lineTo (cx - w * 0.5f, top + w * 0.5f);
        glass.cubicTo (cx - w * 0.5f, top - w * 0.12f, cx + w * 0.5f, top - w * 0.12f, cx + w * 0.5f, top + w * 0.5f);
        glass.lineTo (cx + w * 0.5f, bottom);
        glass.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0x22ffffff), cx - w * 0.5f, 0.0f, juce::Colour (0x08ffffff), cx, 0.0f, false));
        g.fillPath (glass);
        const float plateTop = top + w * 0.42f, plateH = bottom - plateTop - 14.0f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6a6a72), cx - w * 0.28f, 0.0f, juce::Colour (0xff26262a), cx + w * 0.28f, 0.0f, false));
        g.fillRoundedRectangle (cx - w * 0.28f, plateTop, w * 0.56f, plateH, 4.0f);
        const auto ember = juce::Colour (0xff5a1a08).interpolatedWith (juce::Colour (0xffffc24a), h);
        for (int i = 0; i < 4; ++i)     // нить накала и прорези анода
        {
            const float y = plateTop + plateH * (0.22f + 0.19f * i);
            g.setColour (ember.withAlpha (0.3f + 0.5f * h));
            g.fillRoundedRectangle (cx - w * 0.2f, y - 2.5f, w * 0.4f, 6.0f, 3.0f);
            g.setColour (ember.brighter (h));
            g.fillRoundedRectangle (cx - w * 0.17f, y - 0.8f, w * 0.34f, 2.2f, 1.0f);
        }
        g.setColour (juce::Colours::white.withAlpha (0.32f));
        g.strokePath (glass, juce::PathStrokeType (1.4f));
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.fillRoundedRectangle (cx - w * 0.38f, top + w * 0.35f, w * 0.09f, (bottom - top) * 0.55f, w * 0.045f);
    }
    Module& mod;
    float heat = 0.0f, t = 0.0f;
};

//==============================================================================
// Бегущая история уровня и подавления (шумодав, де-эссер, лимитер)
class History : public Visual
{
public:
    enum class Kind { Gate, DeEss, Limiter };
    History (const Skin& s, Module& m, Apvts& a, Kind k) : Visual (s), mod (m), kind (k)
    {
        if (kind == Kind::Gate) line = a.getRawParameterValue ("noise_thresh");
        if (kind == Kind::Limiter) line = a.getRawParameterValue ("lim_ceiling");
        level.fill (0.0f); cut.fill (0.0f);
    }
    void tick() override
    {
        float l = 0.0f;
        if (kind == Kind::Gate)    l = juce::jlimit (0.0f, 1.0f, (mod.ui[0].load() + 90.0f) / 90.0f);
        if (kind == Kind::DeEss)   l = juce::jlimit (0.0f, 1.0f, mod.ui[1].load());
        if (kind == Kind::Limiter) l = juce::jlimit (0.0f, 1.0f, (dsp::gainToDb (mod.ui[1].load()) + 36.0f) / 36.0f);
        level[(size_t) pos] = l;
        cut[(size_t) pos] = mod.ui[kind == Kind::Gate ? 1 : 0].load();
        pos = (pos + 1) % kN;
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const auto r = screen (g);
        const auto a = r.reduced (6.0f, 8.0f);
        const float maxCut = kind == Kind::Gate ? 40.0f : 18.0f;
        const float w = a.getWidth() / kN;
        for (int i = 0; i < kN; ++i)
        {
            const int k = (pos + i) % kN;
            const float x = a.getX() + w * i;
            const float h = level[(size_t) k] * a.getHeight();
            g.setColour (accent().withAlpha (0.55f));
            g.fillRect (juce::Rectangle<float> (x, a.getBottom() - h, w - 1.0f, h));
            const float c = juce::jlimit (0.0f, 1.0f, cut[(size_t) k] / maxCut) * a.getHeight() * 0.8f;
            g.setColour (juce::Colour (0xffff5a6a).withAlpha (0.85f));
            g.fillRect (juce::Rectangle<float> (x, a.getY(), w - 1.0f, c));
        }
        if (line != nullptr)
        {
            const float v = line->load();
            const float frac = kind == Kind::Gate ? (v + 90.0f) / 90.0f : (v + 36.0f) / 36.0f;
            const float y = a.getBottom() - juce::jlimit (0.0f, 1.0f, frac) * a.getHeight();
            g.setColour (juce::Colours::white.withAlpha (0.8f));
            for (float x = a.getX(); x < a.getRight(); x += 10.0f) g.fillRect (juce::Rectangle<float> (x, y, 6.0f, 1.5f));
        }
        const float now = cut[(size_t) ((pos + kN - 1) % kN)];
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (r.getRight() - 92.0f, r.getY() + 8.0f, 84.0f, 24.0f, 6.0f);
        g.setColour (juce::Colours::white);
        g.setFont (displayFont (16.0f));
        g.drawText (juce::String (now > 0.05f ? "-" : "") + juce::String (std::abs (now), 1) + " dB", juce::Rectangle<float> (r.getRight() - 92.0f, r.getY() + 8.0f, 84.0f, 24.0f), juce::Justification::centred);
        drawGlass (g, r);
    }
private:
    static constexpr int kN = 80;
    Module& mod;
    Kind kind;
    Param line = nullptr;
    std::array<float, kN> level {}, cut {};
    int pos = 0;
};

//==============================================================================
inline void drawSphere (juce::Graphics& g, juce::Point<float> c, float rad, juce::Colour colour, float alpha = 1.0f)
{
    g.setColour (juce::Colours::black.withAlpha (0.4f * alpha));
    g.fillEllipse (c.x - rad, c.y + rad * 0.75f, rad * 2.0f, rad * 0.6f);
    g.setGradientFill (juce::ColourGradient (colour.brighter (1.2f).withAlpha (alpha), c.x - rad * 0.4f, c.y - rad * 0.45f,
                                             colour.darker (0.75f).withAlpha (alpha), c.x + rad * 0.9f, c.y + rad * 0.9f, true));
    g.fillEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f);
}

// Даблер: где стоят дубли относительно слушателя
class VoiceField : public Visual
{
public:
    VoiceField (const Skin& s, Module& m, Apvts& a) : Visual (s), mod (m), voices (a.getRawParameterValue ("doubler_voices")) {}
    void paint (juce::Graphics& g) override
    {
        const auto r = screen (g);
        const juce::Point<float> me (r.getCentreX(), r.getBottom() - 18.0f);
        for (int i = 1; i <= 4; ++i)
        {
            juce::Path arc;
            arc.addCentredArc (me.x, me.y, i * 36.0f, i * 36.0f, 0.0f, -1.35f, 1.35f, true);
            g.setColour (juce::Colours::white.withAlpha (0.10f));
            g.strokePath (arc, juce::PathStrokeType (1.0f));
        }
        const juce::Point<float> lead (me.x, me.y - 62.0f);
        const int n = voices->load() > 0.5f ? 4 : 2;
        for (int v = 0; v < n; ++v)
        {
            const float ms = mod.ui[(size_t) v].load(), pan = mod.ui[(size_t) (4 + v)].load();
            const juce::Point<float> p (me.x + pan * r.getWidth() * 0.40f,
                                        me.y - 62.0f - juce::jlimit (0.0f, 70.0f, ms * 1.3f));
            g.setColour (accent().withAlpha (0.25f));
            g.drawLine (me.x, me.y, p.x, p.y, 1.2f);
            drawSphere (g, p, 13.0f, accent(), 0.95f);
        }
        drawSphere (g, lead, 19.0f, juce::Colour (0xffff6f61));
        drawSphere (g, me, 8.0f, juce::Colour (0xff9aa0ac));
        drawGlass (g, r);
    }
private:
    Module& mod;
    Param voices;
};

// Стерео-гониометр с корреляцией
class Goniometer : public Visual
{
public:
    Goniometer (const Skin& s, Module& m) : Visual (s), mod (m) {}
    void paint (juce::Graphics& g) override
    {
        const auto r = screen (g);
        const juce::Point<float> c (r.getCentreX(), r.getCentreY() - 8.0f);
        const float rad = juce::jmin (r.getWidth(), r.getHeight()) * 0.40f;
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2, 1.0f);
        g.drawLine (c.x - rad * 0.7f, c.y - rad * 0.7f, c.x + rad * 0.7f, c.y + rad * 0.7f, 1.0f);
        g.drawLine (c.x + rad * 0.7f, c.y - rad * 0.7f, c.x - rad * 0.7f, c.y + rad * 0.7f, 1.0f);
        smallText (g, "L", { c.x - rad - 8.0f, c.y - rad - 2.0f, 16.0f, 14.0f }, juce::Colours::white.withAlpha (0.45f));
        smallText (g, "R", { c.x + rad - 8.0f, c.y - rad - 2.0f, 16.0f, 14.0f }, juce::Colours::white.withAlpha (0.45f));
        const int head = mod.scope.pos.load();
        float lr = 0, ll = 0, rr = 0, peak = 0.05f;
        for (int i = 0; i < 700; ++i)
        {
            const size_t k = (size_t) ((head - 700 + i + Scope::kSize) % Scope::kSize);
            const float a = mod.scope.l[k].load(), b = mod.scope.r[k].load();
            lr += a * b; ll += a * a; rr += b * b;
            peak = juce::jmax (peak, std::abs (a), std::abs (b));
        }
        g.setColour (accent().withAlpha (0.8f));
        for (int i = 0; i < 700; i += 2)
        {
            const size_t k = (size_t) ((head - 700 + i + Scope::kSize) % Scope::kSize);
            const float a = mod.scope.l[k].load() / peak, b = mod.scope.r[k].load() / peak;
            const float x = c.x + (b - a) * 0.5f * rad, y = c.y - (a + b) * 0.5f * rad;
            g.fillRect (juce::Rectangle<float> (x - 1.0f, y - 1.0f, 2.0f, 2.0f));
        }
        const float corr = ll + rr > 1.0e-6f ? lr / std::sqrt (ll * rr + 1.0e-12f) : 1.0f;
        const auto bar = juce::Rectangle<float> (r.getX() + 20.0f, r.getBottom() - 14.0f, r.getWidth() - 40.0f, 6.0f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.fillRoundedRectangle (bar, 3.0f);
        const float x = bar.getCentreX() + juce::jlimit (-1.0f, 1.0f, corr) * bar.getWidth() * 0.5f;
        g.setColour (corr < 0 ? juce::Colour (0xffff5a5a) : juce::Colour (0xff5af09a));
        g.fillRoundedRectangle (x - 4.0f, bar.getY() - 2.0f, 8.0f, 10.0f, 3.0f);
        drawGlass (g, r);
    }
private:
    Module& mod;
};

// Две вращающиеся катушки и отзвуки
class TapeReels : public Visual
{
public:
    TapeReels (const Skin& s, Module& m, Apvts& a) : Visual (s), mod (m),
        fb (a.getRawParameterValue ("delay_fb")), mode (a.getRawParameterValue ("delay_mode")) {}
    void tick() override
    {
        const float ms = juce::jmax (30.0f, mod.ui[0].load());
        angle += juce::jlimit (0.02f, 0.28f, 45.0f / ms);
        wet += (mod.ui[1].load() - wet) * 0.3f;
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const auto r = screen (g);
        const float rad = 44.0f;
        const juce::Point<float> a (r.getX() + 62.0f, r.getY() + 58.0f), b (r.getRight() - 62.0f, r.getY() + 58.0f);
        g.setColour (juce::Colour (0xff5a3a20));
        g.drawLine (a.x, a.y - rad * 0.86f, b.x, b.y - rad * 0.86f, 2.0f);
        g.drawLine (a.x, a.y + rad, r.getCentreX(), a.y + rad + 8.0f, 2.0f);
        g.drawLine (r.getCentreX(), a.y + rad + 8.0f, b.x, b.y + rad, 2.0f);
        drawReel (g, a, rad, angle);
        drawReel (g, b, rad, angle * 1.04f + 0.8f);
        g.setColour (juce::Colours::white);
        const float ms = mod.ui[0].load();
        drawExtruded (g, juce::String (juce::roundToInt (ms)) + " ms", 30.0f, { r.getCentreX() - 70.0f, r.getY() + 30.0f, 140.0f, 34.0f }, accent(), col (skin.side).darker (0.6f), 3);
        smallText (g, mode->load() > 0.5f ? "ping-pong" : "stereo", { r.getCentreX() - 60.0f, r.getY() + 66.0f, 120.0f, 16.0f }, juce::Colours::white.withAlpha (0.55f));

        const float feedback = fb->load() * 0.01f;
        float level = 1.0f;
        const float base = r.getBottom() - 10.0f;
        for (int i = 0; i < 16 && level > 0.04f; ++i)
        {
            const float x = r.getX() + 16.0f + i * (r.getWidth() - 32.0f) / 16.0f;
            const float h = level * 46.0f;
            const bool right = mode->load() > 0.5f && (i & 1);
            g.setColour ((right ? juce::Colour (0xff6fd8ff) : accent()).withAlpha (0.35f + 0.65f * level * juce::jlimit (0.3f, 1.0f, 0.3f + wet * 4.0f)));
            g.fillRoundedRectangle (x, base - h, 8.0f, h, 3.0f);
            level *= feedback;
        }
        drawGlass (g, r);
    }
private:
    static void drawReel (juce::Graphics& g, juce::Point<float> c, float rad, float a)
    {
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillEllipse (c.x - rad + 3.0f, c.y - rad + 5.0f, rad * 2, rad * 2);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe8eaf0), c.x - rad, c.y - rad, juce::Colour (0xff62656e), c.x + rad, c.y + rad, false));
        g.fillEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2);
        g.setColour (juce::Colour (0xff3a2414));
        g.fillEllipse (c.x - rad * 0.82f, c.y - rad * 0.82f, rad * 1.64f, rad * 1.64f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd8dae2), c.x - rad * 0.6f, c.y - rad * 0.6f, juce::Colour (0xff70737c), c.x + rad * 0.6f, c.y + rad * 0.6f, false));
        g.fillEllipse (c.x - rad * 0.6f, c.y - rad * 0.6f, rad * 1.2f, rad * 1.2f);
        for (int i = 0; i < 3; ++i)
        {
            const float an = a + i * juce::MathConstants<float>::twoPi / 3.0f;
            g.setColour (juce::Colour (0xff15120f));
            g.fillEllipse (c.x + std::cos (an) * rad * 0.34f - 9.0f, c.y + std::sin (an) * rad * 0.34f - 9.0f, 18.0f, 18.0f);
        }
        g.setColour (juce::Colour (0xff2a2c32));
        g.fillEllipse (c.x - 6.0f, c.y - 6.0f, 12.0f, 12.0f);
    }
    Module& mod;
    Param fb, mode;
    float angle = 0.0f, wet = 0.0f;
};

// Комната реверберации в изометрии: растёт с Size, частицы живут пока звучит хвост
class Room3D : public Visual
{
public:
    Room3D (const Skin& s, Module& m, Apvts& a) : Visual (s), mod (m),
        size (a.getRawParameterValue ("reverb_size")), type (a.getRawParameterValue ("reverb_type")) {}
    void tick() override
    {
        energy = juce::jmax (energy * 0.94f, juce::jlimit (0.0f, 1.0f, mod.ui[0].load() * 6.0f));
        shown += (size->load() * 0.01f - shown) * 0.2f;
        t += 0.033f;
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const auto r = screen (g);
        const int ty = (int) type->load();
        const float k = 0.45f + 0.55f * shown + (ty == 3 ? 0.12f : 0.0f);
        const float yaw = 0.62f + 0.12f * std::sin (t * 0.35f);
        const float cx = r.getCentreX(), cy = r.getCentreY() + 3.0f;
        auto pr = [&] (float x, float y, float z)   // комната: x,z = -1..1, y = 0..1
        {
            const float xr = x * std::cos (yaw) - z * std::sin (yaw), zr = x * std::sin (yaw) + z * std::cos (yaw);
            const float persp = 1.0f / (1.0f - zr * 0.16f);
            return juce::Point<float> (cx + xr * 120.0f * k * persp, cy + (zr * 36.0f - (y - 0.4f) * 86.0f) * k * persp);
        };
        auto edge = [&] (juce::Point<float> a, juce::Point<float> b, float alpha)
        {
            g.setColour (accent().brighter (0.9f).withAlpha (alpha));
            g.drawLine (a.x, a.y, b.x, b.y, 1.5f);
        };
        juce::Path floor;
        floor.startNewSubPath (pr (-1, 0, -1)); floor.lineTo (pr (1, 0, -1)); floor.lineTo (pr (1, 0, 1)); floor.lineTo (pr (-1, 0, 1)); floor.closeSubPath();
        g.setColour (accent().withAlpha (0.22f));
        g.fillPath (floor);
        for (float u = -1.0f; u <= 1.01f; u += 0.4f) { edge (pr (u, 0, -1), pr (u, 0, 1), 0.18f); edge (pr (-1, 0, u), pr (1, 0, u), 0.18f); }
        const float xs[4] = { -1, 1, 1, -1 }, zs[4] = { -1, -1, 1, 1 };
        for (int i = 0; i < 4; ++i)
        {
            edge (pr (xs[i], 0, zs[i]), pr (xs[(i + 1) % 4], 0, zs[(i + 1) % 4]), 0.6f);
            edge (pr (xs[i], 1, zs[i]), pr (xs[(i + 1) % 4], 1, zs[(i + 1) % 4]), 0.35f);
            edge (pr (xs[i], 0, zs[i]), pr (xs[i], 1, zs[i]), 0.35f);
        }
        drawSphere (g, pr (0, 0.28f, 0), 9.0f, juce::Colour (0xffffb04a));
        for (int i = 0; i < 26; ++i)
        {
            const float a = i * 2.399f, sp = 0.35f + 0.5f * r3d::hashf (i, 3);
            auto bounce = [] (float v) { v = std::fmod (std::abs (v), 4.0f); return v < 2.0f ? v - 1.0f : 3.0f - v; };
            const auto p = pr (bounce (std::cos (a) * t * sp + i), 0.5f + 0.45f * bounce (t * sp * 0.7f + i * 0.37f), bounce (std::sin (a) * t * sp + i * 1.7f));
            const float al = 0.10f + 0.90f * energy;
            g.setColour (accent().brighter (1.4f).withAlpha (al * 0.25f));
            g.fillEllipse (p.x - 6, p.y - 6, 12, 12);
            g.setColour (juce::Colours::white.withAlpha (al));
            g.fillEllipse (p.x - 2, p.y - 2, 4, 4);
        }
        static const char* names[4] = { "ROOM", "PLATE", "CHAMBER", "HALL" };
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.setFont (displayFont (17.0f));
        g.drawText (names[juce::jlimit (0, 3, ty)], r.reduced (12.0f, 8.0f), juce::Justification::topLeft);
        g.drawText (juce::String (mod.ui[1].load(), 1) + " s", r.reduced (12.0f, 8.0f), juce::Justification::topRight);
        drawGlass (g, r);
    }
private:
    Module& mod;
    Param size, type;
    float energy = 0.0f, shown = 0.5f, t = 0.0f;
};

// Флэнджер и фейзер: живая АЧХ. Хорус и флэнгус: вращающееся 3D-кольцо голосов.
class ModScope : public Visual
{
public:
    ModScope (const Skin& s, Module& m, Apvts& a) : Visual (s), mod (m), state (a) {}
    void tick() override { t += 0.04f; repaint(); }
    void paint (juce::Graphics& g) override
    {
        const auto r = screen (g);
        const auto id = mod.getId();
        const float phase = mod.ui[0].load() * juce::MathConstants<float>::twoPi;
        auto value = [&] (const char* suffix) { return state.getRawParameterValue (id + suffix)->load(); };
        if (id == "flanger" || id == "phaser")
        {
            const float mix = value ("_mix") * 0.01f, fb = value ("_fb") * 0.01f, depth = value ("_depth") * 0.01f;
            for (int pass = 2; pass >= 0; --pass)     // след прошлых положений для глубины
            {
                const float ph = phase - pass * 0.45f;
                juce::Path p;
                for (int i = 0; i <= 160; ++i)
                {
                    const float f = 40.0f * std::pow (400.0f, i / 160.0f);
                    std::complex<float> h;
                    if (id == "flanger")
                    {
                        const float ms = 2.6f + 2.0f * depth * std::sin (ph);
                        const auto z = std::polar (1.0f, -juce::MathConstants<float>::twoPi * f * ms * 0.001f);
                        h = 1.0f - 0.45f * mix + mix * z / (1.0f - fb * z);
                    }
                    else
                    {
                        const float fc = juce::jlimit (30.0f, 20000.0f, value ("_freq") * std::pow (2.0f, 2.2f * depth * std::sin (ph)));
                        const float tn = std::tan (juce::MathConstants<float>::pi * fc / 48000.0f), a = (tn - 1) / (tn + 1);
                        const auto z = std::polar (1.0f, -juce::MathConstants<float>::twoPi * f / 48000.0f);
                        const auto one = (a + z) / (1.0f + a * z);
                        const auto ap = one * one * one * one * one * one;
                        const auto x = 1.0f / (1.0f - fb * ap * z);
                        h = 1.0f + mix * (0.5f * (1.0f + ap * x) - 1.0f) * 1.6f;
                    }
                    const float db = juce::jlimit (-24.0f, 18.0f, dsp::gainToDb (std::abs (h)));
                    const juce::Point<float> q (r.getX() + 6.0f + (r.getWidth() - 12.0f) * i / 160.0f - pass * 3.0f,
                                                juce::jmap (db, -24.0f, 18.0f, r.getBottom() - 8.0f, r.getY() + 8.0f) - pass * 6.0f);
                    if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
                }
                g.setColour (accent().brighter (0.5f).withAlpha (pass == 0 ? 1.0f : 0.35f / pass));
                g.strokePath (p, juce::PathStrokeType (pass == 0 ? 2.4f : 1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
        }
        else
        {
            const float depth = value ("_depth") * 0.01f;
            const int voices = id == "chorus" ? 3 : 2;
            const juce::Point<float> c (r.getCentreX(), r.getCentreY() + 4.0f);
            const float spin = t * value ("_rate") * 0.9f;
            for (int i = 0; i < 96; ++i)
            {
                const float a = i * juce::MathConstants<float>::twoPi / 96.0f;
                const float wob = 1.0f + 0.16f * depth * std::sin (a * voices + phase);
                const float z = std::sin (a + spin);
                const juce::Point<float> p (c.x + std::cos (a + spin) * r.getWidth() * 0.34f * wob, c.y + z * r.getHeight() * 0.20f * wob);
                g.setColour (accent().brighter (0.6f).withAlpha (0.25f + 0.4f * (z + 1.0f) * 0.5f));
                const float s = 2.0f + 2.0f * (z + 1.0f) * 0.5f;
                g.fillEllipse (p.x - s * 0.5f, p.y - s * 0.5f, s, s);
            }
            std::array<std::pair<float, juce::Point<float>>, 4> balls;
            for (int v = 0; v <= voices; ++v)
            {
                const float a = spin + v * juce::MathConstants<float>::twoPi / (voices + 1);
                const float lift = 22.0f * depth * std::sin (phase + v * 2.1f);
                balls[(size_t) v] = { std::sin (a), { c.x + std::cos (a) * r.getWidth() * 0.34f, c.y + std::sin (a) * r.getHeight() * 0.20f - lift } };
            }
            std::sort (balls.begin(), balls.begin() + voices + 1, [] (auto& x, auto& y) { return x.first < y.first; });
            for (int v = 0; v <= voices; ++v)
                drawSphere (g, balls[(size_t) v].second, 10.0f + 4.0f * balls[(size_t) v].first, accent().brighter (0.4f));
        }
        drawGlass (g, r);
    }
private:
    Module& mod;
    Apvts& state;
    float t = 0.0f;
};
} // namespace sad::ui
