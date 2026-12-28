#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>

namespace sad
{
using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;
using Apvts  = juce::AudioProcessorValueTreeState;
using Param  = std::atomic<float>*;

// Кольцевой буфер "аудио -> интерфейс" для спектра и гониометра
struct Scope
{
    static constexpr int kSize = 4096;
    std::array<std::atomic<float>, kSize> l {}, r {};
    std::atomic<int> pos { 0 };

    void push (float a, float b)
    {
        const int p = pos.load (std::memory_order_relaxed);
        l[(size_t) p].store (a, std::memory_order_relaxed);
        r[(size_t) p].store (b, std::memory_order_relaxed);
        pos.store ((p + 1) & (kSize - 1), std::memory_order_release);
    }
    void pushBlock (const float* const* ch, int chs, int n)
    {
        for (int i = 0; i < n; ++i) push (ch[0][i], ch[chs > 1 ? 1 : 0][i]);
    }
};

// Базовый класс любого модуля цепочки
class Module
{
public:
    Module (juce::String displayName, juce::String moduleId) : name (std::move (displayName)), id (std::move (moduleId)) {}
    virtual ~Module() = default;

    const juce::String& getName() const noexcept { return name; }
    const juce::String& getId() const noexcept   { return id; }

    virtual void addParameters (Layout&) = 0;
    virtual void attach (Apvts&) = 0;
    virtual void prepare (double sampleRate) = 0;
    virtual void reset() = 0;
    virtual void process (float* const* channels, int numChannels, int numSamples) = 0;
    virtual int  latency() const { return 0; }
    virtual void setBpm (double) {}

    // телеметрия для интерфейса (значения зависят от модуля)
    std::array<std::atomic<float>, 16> ui {};
    Scope scope;

protected:
    static void addFloat (Layout& layout, const juce::String& paramId, const juce::String& label,
                          float lo, float hi, float step, float def, const juce::String& unit = {}, float centre = 0.0f)
    {
        juce::NormalisableRange<float> range (lo, hi, step);
        if (centre > lo && centre < hi)
            range.setSkewForCentre (centre);
        const int decimals = step >= 1.0f ? 0 : (step >= 0.1f ? 1 : 2);
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { paramId, 1 }, label, range, def,
            juce::AudioParameterFloatAttributes()
                .withLabel (unit)
                .withStringFromValueFunction ([decimals] (float v, int)
                {
                    return decimals == 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, decimals);
                })));
    }
    static void addChoice (Layout& layout, const juce::String& paramId, const juce::String& label,
                           const juce::StringArray& items, int def)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { paramId, 1 }, label, items, def));
    }
    static void addBool (Layout& layout, const juce::String& paramId, const juce::String& label, bool def)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { paramId, 1 }, label, def));
    }
    void set (int slot, float v) { ui[(size_t) slot].store (v, std::memory_order_relaxed); }

private:
    juce::String name, id;
};
} // namespace sad
