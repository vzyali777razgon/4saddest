#pragma once
// Лента педалей с кабелями, мини-карта и окно добавления модулей.
#include "Panel.h"

namespace sad::ui
{
constexpr int kBoardGap = 40, kBoardMargin = 28, kAddWidth = 172;

class Board : public juce::Component
{
public:
    explicit Board (SadAudioProcessor& p) : proc (p)
    {
        setHelpText (tr8 ("Колесо над фоном листает цепочку. Педали перетаскиваются за корпус"));
    }

    std::function<void()> onAddClicked;
    int selected = -1;

    void rebuild()
    {
        version = proc.rack.version();
        const auto order = proc.rack.order();
        std::vector<std::unique_ptr<ModulePanel>> next;
        for (int index : order)
        {
            std::unique_ptr<ModulePanel> panel;
            for (auto& old : panels)
                if (old != nullptr && old->moduleIndex == index) { panel = std::move (old); break; }
            if (panel == nullptr)
            {
                panel = std::make_unique<ModulePanel> (proc, index);
                panel->onSelect = [this] (int m) { select (m); };
                panel->onRemove = [this] (int m) { removeModule (m); };
                panel->onDrag = [this] (ModulePanel& pn, const juce::MouseEvent& e) { dragPanel (pn, e); };
                panel->onDrop = [this] (ModulePanel&) { dropPanel(); };
                addAndMakeVisible (*panel);
            }
            next.push_back (std::move (panel));
        }
        panels = std::move (next);
        dragging = nullptr;
        for (auto& pn : panels) pn->setSelected (pn->moduleIndex == selected);
        clampScroll();
        layout();
        if (focusPending >= 0) { focusModule (focusPending); focusPending = -1; }
        repaint();
    }

    bool needsRebuild() const { return version != proc.rack.version(); }

    void tick()
    {
        if (dragging != nullptr)
        {
            const int mx = getMouseXYRelative().x;
            if (mx < 90) target -= 22.0f;
            if (mx > getWidth() - 90) target += 22.0f;
            clampScroll();
        }
        if (std::abs (target - scroll) > 0.5f)
        {
            scroll += (target - scroll) * 0.35f;
            layout();
            repaint();
        }
        for (auto& p : panels)
            if (p->getRight() > 0 && p->getX() < getWidth())
                p->tick();
    }

    int contentWidth() const
    {
        int w = kBoardMargin * 2 + kAddWidth;
        for (auto& p : panels) w += p->panelWidth() + kBoardGap;
        return w;
    }
    float scrollPosition() const { return scroll; }
    void scrollTo (float x, bool instant = false)
    {
        target = x;
        clampScroll();
        if (instant) { scroll = target; layout(); repaint(); }
    }
    const std::vector<std::unique_ptr<ModulePanel>>& getPanels() const { return panels; }

    void select (int module)
    {
        selected = module;
        for (auto& p : panels) p->setSelected (p->moduleIndex == module);
    }
    void focusModule (int module)
    {
        int x = kBoardMargin;
        for (auto& p : panels)
        {
            if (p->moduleIndex == module) { select (module); scrollTo ((float) (x + p->panelWidth() / 2 - getWidth() / 2)); return; }
            x += p->panelWidth() + kBoardGap;
        }
    }

    void addModule (int module)
    {
        auto order = proc.rack.order();
        if (std::find (order.begin(), order.end(), module) == order.end())
        {
            auto at = std::find (order.begin(), order.end(), selected);
            if (at != order.end()) ++at;
            else   // по умолчанию перед лимитером: он должен оставаться последним
            {
                at = order.end();
                if (! order.empty() && proc.rack.getModule (order.back()).getId() == "limiter") --at;
            }
            order.insert (at, module);
            selected = module;
            focusPending = module;
            proc.setChain (order);
        }
        else focusModule (module);
    }
    void removeModule (int module)
    {
        auto order = proc.rack.order();
        order.erase (std::remove (order.begin(), order.end(), module), order.end());
        if (selected == module) selected = -1;
        proc.setChain (order);   // панели перестроит таймер: кнопку нельзя удалять из её же клика
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1b1823), 0.0f, 0.0f, juce::Colour (0xff0b0a0f), 0.0f, r.getBottom(), false));
        g.fillRect (r);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0x30785ad8), r.getCentreX(), r.getCentreY() - 60.0f,
                                                 juce::Colour (0x00785ad8), r.getCentreX() + 620.0f, r.getCentreY(), true));
        g.fillRect (r);
        for (float y : { 108.0f, 508.0f })     // алюминиевые рельсы педалборда
        {
            g.setColour (juce::Colours::black.withAlpha (0.5f));
            g.fillRect (juce::Rectangle<float> (0.0f, y + 8.0f, r.getWidth(), 34.0f));
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff55525f), 0.0f, y, juce::Colour (0xff201e28), 0.0f, y + 34.0f, false));
            g.fillRect (juce::Rectangle<float> (0.0f, y, r.getWidth(), 34.0f));
            g.setColour (juce::Colours::white.withAlpha (0.16f));
            g.fillRect (juce::Rectangle<float> (0.0f, y, r.getWidth(), 1.5f));
            for (float x = 24.0f - std::fmod (scroll, 48.0f); x < r.getWidth(); x += 48.0f)
            {
                g.setColour (juce::Colour (0xff0d0c11));
                g.fillRoundedRectangle (x, y + 13.0f, 22.0f, 8.0f, 4.0f);
            }
        }

        float x = (float) kBoardMargin - scroll;
        drawCable (g, { -30.0f, 470.0f }, { x + 4.0f, 440.0f }, 0);
        for (size_t i = 0; i < panels.size(); ++i)
        {
            const float right = x + (float) panels[i]->panelWidth();
            const float next = right + kBoardGap;
            drawCable (g, { right - 4.0f, 440.0f }, { next + 4.0f, 440.0f }, (int) i + 1);
            x = next;
        }
        const juce::Rectangle<float> add (x, 190.0f, (float) kAddWidth, 230.0f);
        juce::Path box;
        box.addRoundedRectangle (add.getX(), add.getY(), add.getWidth(), add.getHeight(), 22.0f);
        g.setColour (juce::Colour (addHover ? 0x488b5cf6 : 0x208b5cf6));
        g.fillPath (box);
        g.setColour (juce::Colour (addHover ? 0xffc4b0ff : 0xff7a68b0));
        g.strokePath (box, juce::PathStrokeType (2.0f));
        const auto c = add.getCentre().translated (0.0f, -18.0f);
        g.fillRoundedRectangle (c.x - 26.0f, c.y - 5.0f, 52.0f, 10.0f, 5.0f);
        g.fillRoundedRectangle (c.x - 5.0f, c.y - 26.0f, 10.0f, 52.0f, 5.0f);
        g.setFont (displayFont (21.0f));
        g.drawText (tr8 ("ДОБАВИТЬ"), add.withTrimmedTop (150.0f).withHeight (30.0f), juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragScrollStart = target;
        if (addBounds().contains (e.position) && onAddClicked) onAddClicked();
        else select (-1);
    }
    void mouseDrag (const juce::MouseEvent& e) override { scrollTo (dragScrollStart - (float) e.getDistanceFromDragStartX(), true); }
    void mouseMove (const juce::MouseEvent& e) override
    {
        const bool h = addBounds().contains (e.position);
        if (h != addHover) { addHover = h; repaint(); }
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        const float d = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY;
        scrollTo (target - d * 620.0f);
    }

private:
    juce::Rectangle<float> addBounds() const
    {
        return { (float) (contentWidth() - kBoardMargin - kAddWidth) - scroll, 190.0f, (float) kAddWidth, 230.0f };
    }
    void clampScroll() { target = juce::jlimit (0.0f, (float) juce::jmax (0, contentWidth() - getWidth()), target); }

    void layout()
    {
        int x = kBoardMargin - juce::roundToInt (scroll);
        for (auto& p : panels)
        {
            if (p.get() != dragging) p->setBounds (x, 8, p->panelWidth(), kPanelHeight);
            x += p->panelWidth() + kBoardGap;
        }
    }

    void dragPanel (ModulePanel& pn, const juce::MouseEvent& e)
    {
        const int mx = juce::roundToInt (e.getEventRelativeTo (this).position.x);
        if (dragging != &pn) { dragging = &pn; grab = mx - pn.getX(); pn.toFront (false); }
        pn.setTopLeftPosition (mx - grab, 2);

        // переставляем педали на лету, когда центр перетаскиваемой переходит через соседа
        size_t from = 0;
        while (from < panels.size() && panels[from].get() != &pn) ++from;
        int x = kBoardMargin - juce::roundToInt (scroll);
        size_t to = 0;
        for (auto& p : panels)
        {
            if (p.get() == &pn) continue;
            if (pn.getBounds().getCentreX() > x + p->panelWidth() / 2) ++to;
            x += p->panelWidth() + kBoardGap;
        }
        if (to != from && from < panels.size())
        {
            auto moved = std::move (panels[from]);
            panels.erase (panels.begin() + (std::ptrdiff_t) from);
            panels.insert (panels.begin() + (std::ptrdiff_t) to, std::move (moved));
            layout();
            repaint();
        }
    }
    void dropPanel()
    {
        dragging = nullptr;
        std::vector<int> order;
        for (auto& p : panels) order.push_back (p->moduleIndex);
        layout();
        repaint();
        if (order != proc.rack.order()) proc.setChain (order);
    }

    static void drawCable (juce::Graphics& g, juce::Point<float> a, juce::Point<float> b, int n)
    {
        static const juce::uint32 colours[4] = { 0xff8b5cf6, 0xffe8a53a, 0xff2fb7d8, 0xffe4576a };
        const auto colour = juce::Colour (colours[n % 4]);
        juce::Path p;
        p.startNewSubPath (a.x, a.y);
        const float sag = 46.0f;
        p.cubicTo (a.x + 14.0f, a.y + sag, b.x - 14.0f, b.y + sag, b.x, b.y);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.strokePath (p, juce::PathStrokeType (9.0f), juce::AffineTransform::translation (2.0f, 6.0f));
        g.setColour (colour.darker (0.55f));
        g.strokePath (p, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.strokePath (p, juce::PathStrokeType (1.4f), juce::AffineTransform::translation (-0.6f, -1.4f));
        for (auto pt : { a, b })
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff0f2f6), 0.0f, pt.y - 11.0f, juce::Colour (0xff4a4d55), 0.0f, pt.y + 11.0f, false));
            g.fillRoundedRectangle (pt.x - 9.0f, pt.y - 10.0f, 18.0f, 20.0f, 4.0f);
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.fillRect (juce::Rectangle<float> (pt.x - 3.0f, pt.y - 10.0f, 1.5f, 20.0f));
            g.fillRect (juce::Rectangle<float> (pt.x + 2.0f, pt.y - 10.0f, 1.5f, 20.0f));
        }
    }

    SadAudioProcessor& proc;
    std::vector<std::unique_ptr<ModulePanel>> panels;
    ModulePanel* dragging = nullptr;
    int grab = 0, version = -1, focusPending = -1;
    float scroll = 0.0f, target = 0.0f, dragScrollStart = 0.0f;
    bool addHover = false;
};

//==============================================================================
class MiniMap : public juce::Component
{
public:
    explicit MiniMap (Board& b) : board (b)
    {
        setHelpText (tr8 ("Вся цепочка. Щёлкни, чтобы перейти к модулю"));
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff08070b));
        g.fillRoundedRectangle (r, 12.0f);
        const float k = scale();
        float x = 8.0f + kBoardMargin * k;
        for (auto& p : board.getPanels())
        {
            const auto& s = p->getSkin();
            const juce::Rectangle<float> t (x, 8.0f, p->panelWidth() * k, r.getHeight() - 16.0f);
            g.setGradientFill (juce::ColourGradient (col (s.body).brighter (0.25f), 0.0f, t.getY(), col (s.body).darker (0.3f), 0.0f, t.getBottom(), false));
            g.fillRoundedRectangle (t, 7.0f);
            if (p->moduleIndex == board.selected)
            {
                g.setColour (juce::Colour (0xffc4b0ff));
                g.drawRoundedRectangle (t, 7.0f, 2.0f);
            }
            g.setColour (col (s.face));
            g.setFont (displayFont (juce::jlimit (9.0f, 15.0f, t.getWidth() * 0.17f)));
            g.drawFittedText (s.title, t.toNearestInt().reduced (3, 0), juce::Justification::centred, 1, 0.6f);
            x += (p->panelWidth() + kBoardGap) * k;
        }
        const float vx = 8.0f + board.scrollPosition() * k;
        const float vw = juce::jmin (r.getWidth() - 16.0f, board.getWidth() * k);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.drawRoundedRectangle (vx, 3.0f, vw, r.getHeight() - 6.0f, 9.0f, 1.8f);
    }
    void mouseDown (const juce::MouseEvent& e) override { go (e.position.x); }
    void mouseDrag (const juce::MouseEvent& e) override { go (e.position.x); }

private:
    float scale() const { return (getWidth() - 16.0f) / (float) juce::jmax (board.getWidth(), board.contentWidth()); }
    void go (float x) { board.scrollTo ((x - 8.0f) / scale() - board.getWidth() * 0.5f); }
    Board& board;
};

//==============================================================================
class AddOverlay : public juce::Component
{
public:
    explicit AddOverlay (SadAudioProcessor& p) : proc (p) {}
    std::function<void (int)> onPick;

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xee09080d));
        drawExtruded (g, tr8 ("ДОБАВИТЬ МОДУЛЬ"), 34.0f, { 0.0f, 16.0f, (float) getWidth(), 40.0f },
                      juce::Colour (0xffd8ccff), juce::Colour (0xff3d2a78), 4);
        const auto order = proc.rack.order();
        for (int i = 0; i < proc.rack.numModules(); ++i)
        {
            const auto r = card (i);
            const auto& s = skinFor (proc.rack.getModule (i).getId());
            const bool used = std::find (order.begin(), order.end(), i) != order.end();
            const bool hover = i == hovered;
            const auto rr = hover ? r.translated (0.0f, -4.0f) : r;
            auto& img = cache->images["card" + juce::String (s.id)];
            if (img.isNull())
                img = toImage (r3d::renderEnclosure ((int) r.getWidth(), (int) r.getHeight(), 1.5f, s.material, s.body, s.accent));
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.fillRoundedRectangle (r.translated (3.0f, 8.0f), 20.0f);
            g.drawImage (img, rr);
            g.setColour (col (s.screen).withAlpha (0.8f));
            g.fillRoundedRectangle (rr.reduced (14.0f, 30.0f), 14.0f);
            drawExtruded (g, s.title, 27.0f, rr.reduced (18.0f, 0.0f).withTrimmedTop (38.0f).withHeight (36.0f),
                          col (s.accent == 0x2a2826 ? 0xf2efe8u : s.accent), juce::Colours::black, 3);
            g.setColour (juce::Colours::white.withAlpha (0.82f));
            g.setFont (textFont (15.0f));
            g.drawText (tr8 (s.sub), rr.withTrimmedTop (76.0f).withHeight (20.0f), juce::Justification::centred);
            if (used)
            {
                g.setColour (juce::Colour (0xaa09080d));
                g.fillRoundedRectangle (rr, 22.0f);
                g.setColour (juce::Colour (0xff6ee89a));
                g.setFont (displayFont (16.0f));
                g.drawText (tr8 ("В ЦЕПОЧКЕ"), rr.withTrimmedTop (rr.getHeight() - 32.0f), juce::Justification::centred);
            }
            else if (hover)
            {
                g.setColour (juce::Colour (0xffc4b0ff));
                g.drawRoundedRectangle (rr.reduced (1.0f), 22.0f, 2.5f);
            }
        }
    }
    void mouseMove (const juce::MouseEvent& e) override
    {
        const int h = indexAt (e.position);
        if (h != hovered) { hovered = h; repaint(); setHelpText (h >= 0 ? tr8 (skinFor (proc.rack.getModule (h).getId()).hint) : juce::String()); }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = indexAt (e.position);
        setVisible (false);
        if (i >= 0 && onPick) onPick (i);
    }

private:
    juce::Rectangle<float> card (int i) const
    {
        const int cols = 6;
        const float w = 188.0f, h = 148.0f, gx = 18.0f, gy = 22.0f;
        const float x0 = ((float) getWidth() - (cols * w + (cols - 1) * gx)) * 0.5f;
        return { x0 + (float) (i % cols) * (w + gx), 80.0f + (float) (i / cols) * (h + gy), w, h };
    }
    int indexAt (juce::Point<float> p) const
    {
        for (int i = 0; i < proc.rack.numModules(); ++i) if (card (i).contains (p)) return i;
        return -1;
    }
    SadAudioProcessor& proc;
    juce::SharedResourcePointer<EnclosureCache> cache;
    int hovered = -1;
};
} // namespace sad::ui
