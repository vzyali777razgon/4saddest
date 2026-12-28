#pragma once
// Интерактивные элементы: 3D-ручки, переключатели, выпадающие списки, кнопки, клавиатура.
#include "Theme.h"
#include "../Modules/PitchModules.h"

namespace sad::ui
{
using Apvts = juce::AudioProcessorValueTreeState;

inline juce::RangedAudioParameter& paramOf (Apvts& s, const juce::String& id)
{
    auto* p = s.getParameter (id);
    jassert (p != nullptr);
    return *p;
}
inline void setParam (juce::RangedAudioParameter& p, float value)
{
    p.beginChangeGesture();
    p.setValueNotifyingHost (p.convertTo0to1 (value));
    p.endChangeGesture();
}

//==============================================================================
class Knob : public juce::Component
{
public:
    Knob (Apvts& s, const juce::String& id, juce::String labelText, const r3d::KnobStyle& st, int diameter,
          juce::Colour inkColour, juce::Colour accentColour, const juce::String& hint)
        : param (paramOf (s, id)), label (std::move (labelText)), style (st), d (diameter),
          ink (inkColour), accent (accentColour),
          att (param, [this] (float v) { norm = param.convertTo0to1 (v); repaint(); }, s.undoManager)
    {
        setHelpText (hint);
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        att.sendInitialUpdate();
    }

    bool compact = false;   // без подписей (шапка)
    bool live = true;       // false: ручка сейчас ни на что не влияет

    // Размещение по центру самой ручки
    void place (int cx, int cy)
    {
        const int w = juce::jmax (d + 24, 74);
        setBounds (cx - w / 2, cy - d / 2 - 8, w, d + (compact ? 16 : 46));
    }

    void setLive (bool b) { if (b != live) { live = b; setAlpha (b ? 1.0f : 0.4f); } }

    void paint (juce::Graphics& g) override
    {
        const float cx = getWidth() * 0.5f, cy = d * 0.5f + 8.0f;
        const float start = -juce::MathConstants<float>::pi * 0.75f, end = -start;
        const float angle = start + norm * (end - start);
        const auto& range = param.getNormalisableRange();
        const bool bipolar = range.start < 0.0f && range.end > 0.0f;
        const float from = bipolar ? start + param.convertTo0to1 (0.0f) * (end - start) : start;

        const float ar = d * 0.5f + 4.5f;
        juce::Path track, value;
        track.addCentredArc (cx, cy, ar, ar, 0.0f, start, end, true);
        value.addCentredArc (cx, cy, ar, ar, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        const float th = d > 80 ? 4.5f : 3.0f;
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.strokePath (track, juce::PathStrokeType (th + 2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (accent.withAlpha (0.28f));
        g.strokePath (value, juce::PathStrokeType (th + 5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (accent);
        g.strokePath (value, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float side = (float) d / 0.82f;
        if (image.isNull() || std::abs (angle - drawnAngle) > 0.004f)
        {
            image = toImage (r3d::renderKnob (juce::roundToInt (side * 2.0f), style, angle));
            drawnAngle = angle;
        }
        g.drawImage (image, juce::Rectangle<float> (cx - side * 0.5f, cy - side * 0.47f, side, side));

        if (compact) return;
        const float ty = (float) d + 16.0f;
        g.setColour (ink);
        g.setFont (displayFont (d > 80 ? 19.0f : 15.0f));
        g.drawText (label, juce::Rectangle<float> (0.0f, ty, (float) getWidth(), 16.0f), juce::Justification::centred);
        g.setColour (ink.withAlpha (0.78f));
        g.setFont (textFont (14.0f));
        g.drawText (valueText(), juce::Rectangle<float> (0.0f, ty + 15.0f, (float) getWidth(), 15.0f), juce::Justification::centred);
    }

    juce::String valueText() const
    {
        const auto unit = param.getLabel();
        return param.getText (norm, 16) + (unit.isEmpty() ? juce::String() : (unit == ":1" || unit == "%" ? unit : " " + unit));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            juce::PopupMenu m;
            m.addSectionHeader (label + "  " + valueText());
            m.addItem (1, tr8 ("Сбросить"));
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                             [safe = juce::Component::SafePointer<Knob> (this)] (int r) { if (safe != nullptr && r == 1) safe->resetValue(); });
            return;
        }
        if (e.getNumberOfClicks() > 1) return;
        att.beginGesture();
        dragging = true;
        lastY = e.position.y;
        dragNorm = norm;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        dragNorm = juce::jlimit (0.0f, 1.0f, dragNorm + (lastY - e.position.y) / (e.mods.isShiftDown() ? 1400.0f : 220.0f));
        lastY = e.position.y;
        att.setValueAsPartOfGesture (param.convertFrom0to1 (dragNorm));
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragging) att.endGesture();
        dragging = false;
    }
    void mouseDoubleClick (const juce::MouseEvent&) override { resetValue(); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const float delta = std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : -w.deltaX;
        if (delta == 0.0f) return;
        const float now = param.convertFrom0to1 (norm);
        float next = param.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, norm + delta * (e.mods.isShiftDown() ? 0.03f : 0.14f)));
        if (next == now)
        {
            const auto& r = param.getNormalisableRange();
            next = juce::jlimit (r.start, r.end, now + (delta > 0 ? r.interval : -r.interval));
        }
        att.setValueAsCompleteGesture (next);
    }
    void resetValue() { att.setValueAsCompleteGesture (param.convertFrom0to1 (param.getDefaultValue())); }

private:
    juce::RangedAudioParameter& param;
    juce::String label;
    r3d::KnobStyle style;
    int d;
    juce::Colour ink, accent;
    float norm = 0.0f, dragNorm = 0.0f, lastY = 0.0f, drawnAngle = 100.0f;
    bool dragging = false;
    juce::Image image;
    juce::ParameterAttachment att;
};

//==============================================================================
// Ряд объёмных кнопок для параметра-списка
class Segmented : public juce::Component
{
public:
    Segmented (Apvts& s, const juce::String& id, juce::Colour accentColour, const juce::String& hint)
        : param (paramOf (s, id)), accent (accentColour),
          att (param, [this] (float v) { index = juce::roundToInt (v); repaint(); }, s.undoManager)
    {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (&param)) items = c->choices;
        setHelpText (hint);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        att.sendInitialUpdate();
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const float corner = 9.0f;
        g.setColour (juce::Colours::white.withAlpha (0.28f));
        g.fillRoundedRectangle (r.translated (0.0f, 1.0f), corner);
        g.setColour (juce::Colour (0xff141318));
        g.fillRoundedRectangle (r.withTrimmedBottom (1.0f), corner);
        const float w = (r.getWidth() - 4.0f) / (float) juce::jmax (1, items.size());
        for (int i = 0; i < items.size(); ++i)
        {
            const juce::Rectangle<float> cell (r.getX() + 2.0f + w * i, r.getY() + 2.0f, w, r.getHeight() - 5.0f);
            if (i == index)
            {
                g.setColour (accent.darker (0.7f));
                g.fillRoundedRectangle (cell.translated (0.0f, 1.0f), corner - 2.0f);
                g.setGradientFill (juce::ColourGradient (accent.brighter (0.45f), 0.0f, cell.getY(), accent.darker (0.2f), 0.0f, cell.getBottom(), false));
                g.fillRoundedRectangle (cell.withTrimmedBottom (1.0f), corner - 2.0f);
            }
            g.setColour (i == index ? (accent.getPerceivedBrightness() > 0.6f ? juce::Colour (0xff17130c) : juce::Colours::white)
                                    : juce::Colour (0xff9a96a6));
            g.setFont (displayFont (juce::jmin (15.0f, r.getHeight() * 0.5f)));
            g.drawFittedText (items[i], cell.toNearestInt(), juce::Justification::centred, 1, 0.7f);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = juce::jlimit (0, items.size() - 1, (int) (e.position.x / ((float) getWidth() / (float) items.size())));
        att.setValueAsCompleteGesture ((float) i);
    }

private:
    juce::RangedAudioParameter& param;
    juce::StringArray items;
    juce::Colour accent;
    int index = 0;
    juce::ParameterAttachment att;
};

//==============================================================================
class Dropdown : public juce::Component
{
public:
    Dropdown (Apvts& s, const juce::String& id, juce::String captionText, juce::Colour accentColour, const juce::String& hint)
        : param (paramOf (s, id)), caption (std::move (captionText)), accent (accentColour),
          att (param, [this] (float v) { index = juce::roundToInt (v); repaint(); }, s.undoManager)
    {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (&param)) items = c->choices;
        setHelpText (hint);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        att.sendInitialUpdate();
    }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (juce::Colours::white.withAlpha (0.28f));
        g.fillRoundedRectangle (r.translated (0.0f, 1.0f), 9.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff111015), 0.0f, 0.0f, juce::Colour (0xff25232c), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r.withTrimmedBottom (1.0f), 9.0f);
        r.reduce (10.0f, 0.0f);
        if (caption.isNotEmpty())
        {
            g.setColour (juce::Colour (0xff8d8999));
            g.setFont (textFont (14.0f));
            g.drawText (caption, r.removeFromLeft ((float) caption.length() * 7.0f + 6.0f), juce::Justification::centredLeft);
        }
        const auto arrow = r.removeFromRight (10.0f);
        juce::Path p;
        p.addTriangle (arrow.getX(), arrow.getCentreY() - 3.0f, arrow.getRight(), arrow.getCentreY() - 3.0f,
                       arrow.getCentreX(), arrow.getCentreY() + 4.0f);
        g.setColour (accent);
        g.fillPath (p);
        g.setFont (displayFont (16.0f));
        g.drawFittedText (items[index], r.toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }
    void mouseDown (const juce::MouseEvent&) override
    {
        juce::PopupMenu m;
        for (int i = 0; i < items.size(); ++i) m.addItem (i + 1, items[i], true, i == index);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                         [safe = juce::Component::SafePointer<Dropdown> (this)] (int r)
                         { if (safe != nullptr && r > 0) safe->att.setValueAsCompleteGesture ((float) (r - 1)); });
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        if (w.deltaY != 0.0f)
            att.setValueAsCompleteGesture ((float) juce::jlimit (0, items.size() - 1, index + (w.deltaY < 0 ? 1 : -1)));
    }

private:
    juce::RangedAudioParameter& param;
    juce::StringArray items;
    juce::String caption;
    juce::Colour accent;
    int index = 0;
    juce::ParameterAttachment att;
};

//==============================================================================
// Светодиод-выключатель (и кнопка с подписью, если задан текст)
class LampToggle : public juce::Component
{
public:
    LampToggle (Apvts& s, const juce::String& id, juce::String textIn, juce::Colour lampColour, const juce::String& hint)
        : param (paramOf (s, id)), text (std::move (textIn)), lamp (lampColour),
          att (param, [this] (float v) { on = v > 0.5f; repaint(); if (onChange) onChange (on); }, s.undoManager)
    {
        setHelpText (hint);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        att.sendInitialUpdate();
    }
    std::function<void (bool)> onChange;
    bool isOn() const { return on; }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        if (text.isEmpty()) { drawLed (g, r.getCentre(), 8.0f, on, lamp); return; }
        g.setColour (juce::Colour (0xd0141318));
        g.fillRoundedRectangle (r, 9.0f);
        drawLed (g, { r.getX() + 16.0f, r.getCentreY() }, 5.0f, on, lamp);
        g.setColour (on ? juce::Colours::white : juce::Colour (0xff9a96a6));
        g.setFont (displayFont (14.0f));
        g.drawText (text, r.withTrimmedLeft (26.0f), juce::Justification::centred);
    }
    void mouseDown (const juce::MouseEvent&) override { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }

private:
    juce::RangedAudioParameter& param;
    juce::String text;
    juce::Colour lamp;
    bool on = false;
    juce::ParameterAttachment att;
};

//==============================================================================
class IconButton : public juce::Component
{
public:
    enum class Icon { Power, Undo, Redo, Prev, Next, Plus, Trash, Close };
    explicit IconButton (Icon i) : icon (i) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }

    std::function<void()> onClick;
    bool active = false, usable = true;
    juce::Colour activeColour { 0xff8b5cf6 };

    void setState (bool isUsable, bool isActive)
    {
        if (isUsable != usable || isActive != active) { usable = isUsable; active = isActive; repaint(); }
    }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (3.0f);
        const float a = usable ? 1.0f : 0.35f;
        const bool round = icon == Icon::Power || icon == Icon::Close;
        const float corner = round ? r.getWidth() * 0.5f : 10.0f;
        const float push = down ? 1.5f : 0.0f;
        g.setColour (juce::Colours::black.withAlpha (0.45f * a));
        g.fillRoundedRectangle (r.translated (0.0f, 2.5f), corner);
        juce::Colour base = active ? activeColour : juce::Colour (0xff34313d);
        if (over && usable) base = base.brighter (0.2f);
        g.setGradientFill (juce::ColourGradient (base.brighter (0.3f).withMultipliedAlpha (a), 0.0f, r.getY(),
                                                 base.darker (0.4f).withMultipliedAlpha (a), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r.translated (0.0f, push), corner);
        g.setColour (juce::Colours::white.withAlpha (0.14f * a));
        g.drawRoundedRectangle (r.translated (0.0f, push).reduced (0.8f), corner, 1.0f);

        const auto c = r.getCentre().translated (0.0f, push);
        const float s = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;
        juce::Path p;
        auto line = [&] (float x0, float y0, float x1, float y1) { p.startNewSubPath (c.x + s * x0, c.y + s * y0); p.lineTo (c.x + s * x1, c.y + s * y1); };
        switch (icon)
        {
            case Icon::Power:
                p.addCentredArc (c.x, c.y + 1.0f, s * 0.46f, s * 0.46f, 0.0f, 0.65f, juce::MathConstants<float>::twoPi - 0.65f, true);
                line (0.0f, -0.55f, 0.0f, -0.05f); break;
            case Icon::Plus:  line (-0.45f, 0, 0.45f, 0); line (0, -0.45f, 0, 0.45f); break;
            case Icon::Close: line (-0.36f, -0.36f, 0.36f, 0.36f); line (-0.36f, 0.36f, 0.36f, -0.36f); break;
            case Icon::Prev:  line (0.15f, -0.35f, -0.2f, 0); line (-0.2f, 0, 0.15f, 0.35f); break;
            case Icon::Next:  line (-0.15f, -0.35f, 0.2f, 0); line (0.2f, 0, -0.15f, 0.35f); break;
            case Icon::Undo:
            case Icon::Redo:
            {
                const float m = icon == Icon::Undo ? 1.0f : -1.0f;
                p.startNewSubPath (c.x - s * 0.36f * m, c.y - s * 0.15f);
                p.quadraticTo (c.x + s * 0.55f * m, c.y - s * 0.45f, c.x + s * 0.36f * m, c.y + s * 0.34f);
                line (-0.36f * m, -0.15f, -0.08f * m, -0.45f); line (-0.36f * m, -0.15f, -0.03f * m, 0.06f);
                break;
            }
            case Icon::Trash:
                line (-0.3f, -0.15f, -0.22f, 0.45f); line (-0.22f, 0.45f, 0.22f, 0.45f); line (0.22f, 0.45f, 0.3f, -0.15f);
                line (-0.42f, -0.25f, 0.42f, -0.25f); line (-0.12f, -0.42f, 0.12f, -0.42f); break;
        }
        g.setColour (juce::Colours::white.withAlpha (0.92f * a));
        g.strokePath (p, juce::PathStrokeType (juce::jmax (1.8f, s * 0.14f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        down = false;
        repaint();
        if (usable && getLocalBounds().toFloat().contains (e.position) && onClick) onClick();
    }

private:
    Icon icon;
    bool over = false, down = false;
};

//==============================================================================
// Клавиатура SadTune: клик включает и выключает ноту (переходит в лад Custom)
class TuneKeyboard : public juce::Component
{
public:
    TuneKeyboard (SadTune& t, Apvts& s, juce::Colour accentColour) : tune (t), state (s), accent (accentColour)
    {
        setHelpText (tr8 ("Ноты, в которые тянет автотюн. Клик по клавише включает или выключает ноту"));
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void tick()
    {
        const int m = tune.noteMask(), t = (int) tune.ui[1].load();
        if (m != mask || t != target) { mask = m; target = t; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        mask = tune.noteMask();
        const auto r = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff060507));
        g.fillRoundedRectangle (r.expanded (0.0f), 8.0f);
        const int tpc = target >= 0 ? target % 12 : -1;
        static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        for (int pass = 0; pass < 2; ++pass)
            for (int pc = 0; pc < 12; ++pc)
            {
                if (isBlack (pc) != (pass == 1)) continue;
                const auto k = keyRect (pc);
                const bool on = ((mask >> pc) & 1) != 0, hit = pc == tpc;
                juce::Colour top = pass == 0 ? juce::Colour (on ? 0xfff6f2e8 : 0xff8b8792) : juce::Colour (on ? 0xff34313a : 0xff5a5762);
                if (hit) top = accent.brighter (0.2f);
                g.setColour (juce::Colours::black.withAlpha (0.55f));
                g.fillRoundedRectangle (k.translated (1.5f, 2.5f), 5.0f);
                g.setGradientFill (juce::ColourGradient (top.darker (0.25f), 0.0f, k.getY(), top, 0.0f, k.getBottom(), false));
                g.fillRoundedRectangle (k, 5.0f);
                g.setColour (top.darker (0.45f));                    // передняя кромка клавиши
                g.fillRoundedRectangle (k.withTrimmedTop (k.getHeight() - 6.0f), 3.0f);
                if (on) drawLed (g, { k.getCentreX(), k.getBottom() - (pass == 0 ? 17.0f : 13.0f) }, 3.0f, true, accent);
                if (pass == 0)
                {
                    g.setColour (juce::Colour (0xff24202b));
                    g.setFont (displayFont (12.0f));
                    g.drawText (names[pc], k.withTrimmedBottom (24.0f).removeFromBottom (14.0f), juce::Justification::centred);
                }
            }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        int hit = -1;
        for (int pc = 0; pc < 12; ++pc) if (isBlack (pc) && keyRect (pc).contains (e.position)) hit = pc;
        if (hit < 0) for (int pc = 0; pc < 12; ++pc) if (! isBlack (pc) && keyRect (pc).contains (e.position)) hit = pc;
        if (hit < 0) return;

        if (auto* um = state.undoManager) um->beginNewTransaction();
        auto& scale = paramOf (state, "tune_scale");
        const int current = tune.noteMask();
        if (juce::roundToInt (scale.convertFrom0to1 (scale.getValue())) != kCustomScale)
        {
            for (int i = 0; i < 12; ++i) setParam (paramOf (state, "tune_n" + juce::String (i)), (float) ((current >> i) & 1));
            setParam (scale, (float) kCustomScale);
        }
        setParam (paramOf (state, "tune_n" + juce::String (hit)), ((current >> hit) & 1) != 0 ? 0.0f : 1.0f);
        repaint();
    }

private:
    static bool isBlack (int pc) { return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; }
    juce::Rectangle<float> keyRect (int pc) const
    {
        static const int whiteIndex[12] = { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 };
        const float w = ((float) getWidth() - 6.0f) / 7.0f, h = (float) getHeight() - 6.0f;
        if (isBlack (pc))
            return { 3.0f + w * (float) (whiteIndex[pc] + 1) - w * 0.29f, 3.0f, w * 0.58f, h * 0.60f };
        return { 3.0f + w * (float) whiteIndex[pc] + 1.0f, 3.0f, w - 2.0f, h };
    }

    SadTune& tune;
    Apvts& state;
    juce::Colour accent;
    int mask = 0xFFF, target = -1;
};
} // namespace sad::ui
