#include "PluginEditor.h"

namespace sad::ui
{
void Gem::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const juce::Point<float> c = r.getCentre();
    const float rad = r.getWidth() * 0.30f * (1.0f + energy * 0.12f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff8b5cf6).withAlpha (0.25f + 0.4f * energy), c.x, c.y,
                                             juce::Colour (0x008b5cf6), c.x + r.getWidth() * 0.5f, c.y, true));
    g.fillEllipse (r);

    // икосаэдр: 12 вершин, 20 граней, плоское освещение
    const float t = 1.618034f, k = 1.0f / 1.902113f;
    static const int faces[20][3] = { { 0, 11, 5 }, { 0, 5, 1 }, { 0, 1, 7 }, { 0, 7, 10 }, { 0, 10, 11 }, { 1, 5, 9 }, { 5, 11, 4 },
                                      { 11, 10, 2 }, { 10, 7, 6 }, { 7, 1, 8 }, { 3, 9, 4 }, { 3, 4, 2 }, { 3, 2, 6 }, { 3, 6, 8 },
                                      { 3, 8, 9 }, { 4, 9, 5 }, { 2, 4, 11 }, { 6, 2, 10 }, { 8, 6, 7 }, { 9, 8, 1 } };
    const float base[12][3] = { { -1, t, 0 }, { 1, t, 0 }, { -1, -t, 0 }, { 1, -t, 0 }, { 0, -1, t }, { 0, 1, t },
                                { 0, -1, -t }, { 0, 1, -t }, { t, 0, -1 }, { t, 0, 1 }, { -t, 0, -1 }, { -t, 0, 1 } };
    r3d::Vec v[12];
    for (int i = 0; i < 12; ++i)
    {
        const float x = base[i][0] * k, y = base[i][1] * k, z = base[i][2] * k;
        const float x1 = x * std::cos (ay) + z * std::sin (ay), z1 = -x * std::sin (ay) + z * std::cos (ay);
        v[i] = { x1, y * std::cos (ax) - z1 * std::sin (ax), y * std::sin (ax) + z1 * std::cos (ax) };
    }
    for (const auto& f : faces)
    {
        const auto& a = v[f[0]]; const auto& b = v[f[1]]; const auto& d = v[f[2]];
        const r3d::Vec n = r3d::norm ({ a.x + b.x + d.x, a.y + b.y + d.y, a.z + b.z + d.z });
        if (n.z <= 0.02f) continue;                     // задние грани не видны
        const float light = juce::jlimit (0.0f, 1.0f, r3d::dot (n, r3d::kLight));
        const float spec = std::pow (juce::jmax (0.0f, r3d::dot (n, r3d::kHalf)), 18.0f);
        juce::Path p;
        p.startNewSubPath (c.x + a.x * rad, c.y + a.y * rad);
        p.lineTo (c.x + b.x * rad, c.y + b.y * rad);
        p.lineTo (c.x + d.x * rad, c.y + d.y * rad);
        p.closeSubPath();
        g.setColour (juce::Colour (0xff2a1466).interpolatedWith (juce::Colour (0xffb79bff), light)
                        .interpolatedWith (juce::Colours::white, spec * 0.8f));
        g.fillPath (p);
        g.setColour (juce::Colour (0x55ffffff));
        g.strokePath (p, juce::PathStrokeType (0.8f));
    }
}

void Meter::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff050407));
    g.fillRoundedRectangle (r, 4.0f);
    const int n = 14;
    const float h = (r.getHeight() - 4.0f) / (float) n;
    for (int i = 0; i < n; ++i)
    {
        const float db = -60.0f + 60.0f * (float) (i + 1) / (float) n;
        const auto base = db > -3.0f ? juce::Colour (0xffff5266) : (db > -14.0f ? juce::Colour (0xffffc04a) : juce::Colour (0xff4ce88a));
        g.setColour (value >= db - 3.0f ? base : base.withAlpha (0.13f));
        g.fillRoundedRectangle (r.getX() + 2.0f, r.getBottom() - 2.0f - h * (float) (i + 1) + 1.0f, r.getWidth() - 4.0f, h - 1.0f, 1.0f);
    }
}

void PresetPill::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    drawScreen (g, r.reduced (4.0f), juce::Colour (0xff150f26), 14.0f);
    g.setColour (juce::Colour (0xff8d7cc0));
    g.setFont (textFont (13.0f));
    g.drawText (tr8 ("ПРЕСЕТ"), r.withTrimmedLeft (18.0f).withWidth (70.0f), juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xfff2ecff));
    g.setFont (displayFont (21.0f));
    g.drawFittedText (name, getLocalBounds().reduced (84, 0), juce::Justification::centred, 1, 0.7f);
    juce::Path p;
    const float x = r.getRight() - 30.0f, y = r.getCentreY();
    p.addTriangle (x - 6.0f, y - 3.0f, x + 6.0f, y - 3.0f, x, y + 5.0f);
    g.setColour (juce::Colour (0xffb79bff));
    g.fillPath (p);
    drawGlass (g, r.reduced (4.0f), 14.0f);
}

//==============================================================================
Shell::Shell (SadAudioProcessor& p)
    : board (p), overlay (p), proc (p), minimap (board),
      inKnob (p.apvts, "in_gain", "In", { 0x1b1a20, 0xcfd3dc, 0x8b5cf6, 20, 0, 0.62f }, 38, juce::Colours::white, juce::Colour (0xff8b5cf6), tr8 ("Громкость на входе всей цепочки")),
      outKnob (p.apvts, "out_gain", "Out", { 0x1b1a20, 0xcfd3dc, 0x8b5cf6, 20, 0, 0.62f }, 38, juce::Colours::white, juce::Colour (0xff8b5cf6), tr8 ("Громкость на выходе всей цепочки"))
{
    juce::Component* const all[] = { &board, &minimap, &gem, &inMeter, &outMeter, &preset, &prev, &next, &undo, &redo,
                                     &power, &add, &trash, &inKnob, &outKnob };
    for (auto* c : all) addAndMakeVisible (c);
    addChildComponent (overlay);

    setSize (kBaseWidth, kBaseHeight);
    board.setBounds (0, 72, kBaseWidth, 612);
    overlay.setBounds (0, 72, kBaseWidth, 612);
    minimap.setBounds (16, 692, 1140, 56);
    add.setBounds (1166, 694, 50, 50);
    trash.setBounds (1218, 694, 50, 50);

    gem.setBounds (172, 6, 60, 60);
    prev.setBounds (392, 17, 40, 40);
    preset.setBounds (436, 13, 408, 48);
    next.setBounds (848, 17, 40, 40);
    inKnob.compact = outKnob.compact = true;
    inKnob.place (940, 34);
    inMeter.setBounds (980, 12, 14, 48);
    outKnob.place (1042, 34);
    outMeter.setBounds (1082, 12, 14, 48);
    undo.setBounds (1112, 17, 40, 40);
    redo.setBounds (1154, 17, 40, 40);
    power.setBounds (1212, 13, 48, 48);

    add.setHelpText (tr8 ("Добавить модуль в цепочку"));
    trash.setHelpText (tr8 ("Убрать выбранный модуль"));
    undo.setHelpText (tr8 ("Отменить"));
    redo.setHelpText (tr8 ("Повторить"));
    power.setHelpText (tr8 ("Обход всего плагина (сравнить до и после)"));
    preset.setHelpText (tr8 ("Заводские и свои пресеты"));

    const auto showOverlay = [this] { overlay.setVisible (! overlay.isVisible()); if (overlay.isVisible()) overlay.toFront (false); };
    add.onClick = showOverlay;
    board.onAddClicked = showOverlay;
    overlay.onPick = [this] (int m) { board.addModule (m); };
    trash.onClick = [this] { if (board.selected >= 0) board.removeModule (board.selected); };
    undo.onClick = [this] { proc.undoManager.undo(); };
    redo.onClick = [this] { proc.undoManager.redo(); };
    power.onClick = [this]
    {
        auto& param = paramOf (proc.apvts, "master_on");
        setParam (param, param.getValue() > 0.5f ? 0.0f : 1.0f);
    };
    prev.onClick = [this] { stepPreset (-1); };
    next.onClick = [this] { stepPreset (1); };
    preset.onClick = [this] { showPresetMenu(); };
    power.activeColour = juce::Colour (0xff8b5cf6);

    board.rebuild();
    addMouseListener (this, true);
    refresh();
    startTimerHz (30);
}

Shell::~Shell()
{
    stopTimer();
    removeMouseListener (this);
}

void Shell::refresh()
{
    if (board.needsRebuild()) { board.rebuild(); overlay.repaint(); }
    board.tick();
    const float in = proc.inPeak.load(), out = proc.outPeak.load();
    inMeter.tick (in);
    outMeter.tick (out);
    gem.tick (out);
    minimap.repaint();

    const bool on = proc.apvts.getRawParameterValue ("master_on")->load() > 0.5f;
    power.setState (true, on);
    if (bypassed == on) { bypassed = ! on; repaint(); }
    undo.setState (proc.undoManager.canUndo(), false);
    redo.setState (proc.undoManager.canRedo(), false);
    trash.setState (board.selected >= 0, false);
    const auto name = proc.presetName();
    if (name != preset.name) { preset.name = name; preset.repaint(); }
}

void Shell::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0b0a0f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2e2a3a), 0.0f, 0.0f, juce::Colour (0xff17151f), 0.0f, 72.0f, false));
    g.fillRect (0, 0, kBaseWidth, 72);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.fillRect (0, 0, kBaseWidth, 1);
    g.setColour (juce::Colours::black);
    g.fillRect (0, 70, kBaseWidth, 2);
    g.setColour (juce::Colour (0x668b5cf6));
    g.fillRect (0, 72, kBaseWidth, 1);

    drawExtruded (g, "4SAD", 54.0f, { 18.0f, 6.0f, 150.0f, 54.0f }, juce::Colour (0xffd5c6ff), juce::Colour (0xff4a2a9e), 6,
                  juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xff9c8fc4));
    g.setFont (textFont (14.0f));
    g.drawText (tr8 ("вокальный рэк"), juce::Rectangle<float> (242.0f, 28.0f, 130.0f, 18.0f), juce::Justification::centredLeft);

    g.setColour (juce::Colour (0xffa39cb8));
    g.setFont (textFont (15.0f));
    g.drawText (hint.isEmpty() ? tr8 ("Наведи на ручку, чтобы узнать, что она делает. Shift: точная настройка, двойной клик: сброс") : hint,
                juce::Rectangle<float> (16.0f, 752.0f, kBaseWidth - 32.0f, 24.0f), juce::Justification::centred);
}

void Shell::paintOverChildren (juce::Graphics& g)
{
    if (! bypassed) return;
    g.setColour (juce::Colour (0x8c06050a));
    g.fillRect (0, 73, kBaseWidth, 611);
    drawExtruded (g, "BYPASS", 70.0f, { 0.0f, 330.0f, (float) kBaseWidth, 80.0f }, juce::Colour (0xffd5c6ff), juce::Colour (0xff4a2a9e), 7);
}

void Shell::showHint (juce::Component* c)
{
    juce::String text;
    for (; c != nullptr && c != this; c = c->getParentComponent())
        if (c->getHelpText().isNotEmpty()) { text = c->getHelpText(); break; }
    if (text != hint) { hint = text; repaint (0, 750, kBaseWidth, 30); }
}

void Shell::stepPreset (int delta)
{
    const int n = (int) factoryPresets().size();
    factoryIndex = (factoryIndex + delta + n) % n;
    proc.loadFactoryPreset (factoryIndex);
}

void Shell::showPresetMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader (tr8 ("Заводские"));
    const auto current = proc.presetName();
    const auto& list = factoryPresets();
    for (int i = 0; i < (int) list.size(); ++i)
        menu.addItem (1 + i, tr8 (list[(size_t) i].name), true, tr8 (list[(size_t) i].name) == current);

    std::vector<juce::File> files;
    for (const auto& f : SadAudioProcessor::presetFolder().findChildFiles (juce::File::findFiles, false, "*.sadpreset"))
        files.push_back (f);
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b) { return a.getFileName() < b.getFileName(); });
    if (! files.empty()) menu.addSectionHeader (tr8 ("Мои"));
    for (int i = 0; i < (int) files.size(); ++i)
        menu.addItem (1000 + i, files[(size_t) i].getFileNameWithoutExtension(), true, files[(size_t) i].getFileNameWithoutExtension() == current);
    menu.addSeparator();
    menu.addItem (2000, tr8 ("Сохранить как..."));
    menu.addItem (2001, tr8 ("Открыть папку пресетов"));

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&preset),
                        [safe = juce::Component::SafePointer<Shell> (this), files] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        if (r == 2000) safe->saveAs();
        else if (r == 2001) { const auto dir = SadAudioProcessor::presetFolder(); dir.createDirectory(); dir.revealToUser(); }
        else if (r >= 1000 && r - 1000 < (int) files.size()) safe->proc.loadUserPreset (files[(size_t) (r - 1000)]);
        else if (r < 1000) { safe->factoryIndex = r - 1; safe->proc.loadFactoryPreset (r - 1); }
    });
}

void Shell::saveAs()
{
    const auto dir = SadAudioProcessor::presetFolder();
    dir.createDirectory();
    chooser = std::make_unique<juce::FileChooser> (tr8 ("Сохранить пресет"), dir.getChildFile ("My preset.sadpreset"), "*.sadpreset");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe = juce::Component::SafePointer<Shell> (this)] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (safe != nullptr && file != juce::File())
            safe->proc.saveUserPreset (file.withFileExtension ("sadpreset"));
    });
}
} // namespace sad::ui

//==============================================================================
SadAudioProcessorEditor::SadAudioProcessorEditor (SadAudioProcessor& p)
    : AudioProcessorEditor (p), proc (p), shell (p)
{
    using namespace sad::ui;
    setLookAndFeel (&lnf);
    addAndMakeVisible (shell);

    int width = (int) proc.apvts.state.getProperty ("uiWidth", 0);
    if (width <= 0)
    {
        width = kBaseWidth;   // на небольших экранах окно открывается уменьшенным
        if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            width = juce::jmin (width, (int) (display->userArea.getWidth() * 0.94f),
                                (int) (display->userArea.getHeight() * 0.86f) * kBaseWidth / kBaseHeight);
    }
    width = juce::jlimit (832, 1920, width);
    setResizable (true, true);
    setResizeLimits (832, 832 * kBaseHeight / kBaseWidth, 1920, 1920 * kBaseHeight / kBaseWidth);
    getConstrainer()->setFixedAspectRatio ((double) kBaseWidth / kBaseHeight);
    setSize (width, width * kBaseHeight / kBaseWidth);
}

SadAudioProcessorEditor::~SadAudioProcessorEditor() { setLookAndFeel (nullptr); }

void SadAudioProcessorEditor::resized()
{
    shell.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) sad::ui::kBaseWidth));
    shell.setBounds (0, 0, sad::ui::kBaseWidth, sad::ui::kBaseHeight);
    proc.apvts.state.setProperty ("uiWidth", getWidth(), nullptr);
}
