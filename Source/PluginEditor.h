#pragma once
#include "PluginProcessor.h"
#include "UI/Board.h"

namespace sad::ui
{
constexpr int kBaseWidth = 1280, kBaseHeight = 780;

// Вращающийся 3D-кристалл в шапке: крутится быстрее, когда звучит голос
class Gem : public juce::Component
{
public:
    void tick (float level)
    {
        energy += (juce::jlimit (0.0f, 1.0f, level * 2.0f) - energy) * 0.15f;
        ay += 0.025f + energy * 0.16f;
        ax += 0.011f;
        repaint();
    }
    void paint (juce::Graphics&) override;
private:
    float ax = 0.4f, ay = 0.0f, energy = 0.0f;
};

class Meter : public juce::Component
{
public:
    void tick (float peak)
    {
        const float db = juce::jlimit (-60.0f, 3.0f, juce::Decibels::gainToDecibels (peak, -60.0f));
        value = db > value ? db : value - 2.0f;
        value = juce::jmax (-60.0f, value);
        repaint();
    }
    void paint (juce::Graphics&) override;
private:
    float value = -60.0f;
};

class PresetPill : public juce::Component
{
public:
    juce::String name;
    std::function<void()> onClick;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); }
};

// Всё содержимое окна в базовом размере 1280 x 780; редактор только масштабирует его
class Shell : public juce::Component,
              private juce::Timer
{
public:
    explicit Shell (SadAudioProcessor&);
    ~Shell() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent& e) override { showHint (e.eventComponent); }
    void mouseMove (const juce::MouseEvent& e) override  { showHint (e.eventComponent); }

    Board board;
    AddOverlay overlay;
    void refresh();     // один кадр анимации

private:
    void timerCallback() override { refresh(); }
    void showHint (juce::Component*);
    void showPresetMenu();
    void stepPreset (int delta);
    void saveAs();

    SadAudioProcessor& proc;
    MiniMap minimap;
    Gem gem;
    Meter inMeter, outMeter;
    PresetPill preset;
    IconButton prev { IconButton::Icon::Prev }, next { IconButton::Icon::Next }, undo { IconButton::Icon::Undo },
               redo { IconButton::Icon::Redo }, power { IconButton::Icon::Power }, add { IconButton::Icon::Plus },
               trash { IconButton::Icon::Trash };
    Knob inKnob, outKnob;
    juce::String hint;
    std::unique_ptr<juce::FileChooser> chooser;
    int factoryIndex = 0;
    bool bypassed = false;
};
} // namespace sad::ui

class SadAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit SadAudioProcessorEditor (SadAudioProcessor&);
    ~SadAudioProcessorEditor() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff0b0a0f)); }
    void resized() override;

private:
    SadAudioProcessor& proc;
    sad::ui::SadLookAndFeel lnf;
    sad::ui::Shell shell;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SadAudioProcessorEditor)
};
