#pragma once
#include "Module.h"
#include "../DSP/Pitch.h"

namespace sad
{
// Ноты лада (бит = полутон от тоники). Последний вариант "Custom": ноты выбираются на клавиатуре.
inline constexpr int kNumScales = 14, kCustomScale = 13;
inline int scaleMask (int scale)
{
    static const int masks[kNumScales] = { 0xFFF, 0xAB5, 0x5AD, 0x9AD, 0x295, 0x4A9, 0x4E9, 0x6AD,
                                           0xAAD, 0x5AB, 0xAD5, 0x6B5, 0x56B, 0xFFF };
    return masks[juce::jlimit (0, kNumScales - 1, scale)];
}
// Поворот лада в абсолютные ноты (бит 0 = C)
inline int rotateMask (int mask, int key) { return ((mask << key) | (mask >> (12 - key))) & 0xFFF; }

inline juce::StringArray keyNames()  { return { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; }
inline juce::StringArray scaleNames()
{
    return { "Chromatic", "Major", "Minor", "Harm Minor", "Pent Major", "Pent Minor", "Blues", "Dorian",
             "Mel Minor", "Phrygian", "Lydian", "Mixolydian", "Locrian", "Custom" };
}

//==============================================================================
// SadTune: автотюн. ui: 0 нота голоса, 1 нота-цель, 2 нота на выходе, 3 активные ноты (маска)
class SadTune : public Module
{
public:
    SadTune() : Module ("SadTune", "tune") {}

    static constexpr int kHistory = 512;
    std::array<std::atomic<float>, kHistory> histIn {}, histOut {};
    std::atomic<int> histPos { 0 };

    void addParameters (Layout& l) override
    {
        addChoice (l, "tune_key", "Tune Key", keyNames(), 0);
        addChoice (l, "tune_scale", "Tune Scale", scaleNames(), 0);
        addFloat (l, "tune_speed",    "Tune Retune Speed", 0.f, 400.f, 1.f, 20.f, "ms", 60.f);
        addFloat (l, "tune_amount",   "Tune Amount",   0.f, 100.f, 1.f, 100.f, "%");
        addFloat (l, "tune_ref",      "Tune Ref",      415.f, 466.f, 0.1f, 440.f, "Hz");
        addFloat (l, "tune_humanize", "Tune Humanize", 0.f, 100.f, 1.f, 25.f, "%");
        addFloat (l, "tune_vibrato",  "Tune Vibrato",  0.f, 100.f, 1.f, 30.f, "%");
        addFloat (l, "tune_flex",     "Tune Flex",     0.f, 100.f, 1.f, 0.f, "%");
        addFloat (l, "tune_transpose","Tune Transpose", -12.f, 12.f, 1.f, 0.f, "st");
        addFloat (l, "tune_formant",  "Tune Formant",  -12.f, 12.f, 0.1f, 0.f, "st");
        addFloat (l, "tune_mix",      "Tune Mix",      0.f, 100.f, 1.f, 100.f, "%");
        addChoice (l, "tune_mode", "Tune Mode", { "Live", "Studio" }, 0);
        addChoice (l, "tune_voice", "Tune Voice", { "Auto", "Low", "Mid", "High" }, 0);
        for (int i = 0; i < 12; ++i)
            addBool (l, "tune_n" + juce::String (i), "Tune Note " + keyNames()[i], true);
    }

    void attach (Apvts& a) override
    {
        const char* ids[13] = { "tune_key", "tune_scale", "tune_speed", "tune_amount", "tune_ref", "tune_humanize",
                                "tune_vibrato", "tune_flex", "tune_transpose", "tune_formant", "tune_mix", "tune_mode", "tune_voice" };
        for (int i = 0; i < 13; ++i) p[i] = a.getRawParameterValue (ids[i]);
        for (int i = 0; i < 12; ++i) notes[i] = a.getRawParameterValue ("tune_n" + juce::String (i));
    }

    void prepare (double s) override { sr = s; engine.prepare (s); histCount = 0; }
    void reset() override { engine.reset(); }
    int latency() const override { return dsp::PitchEngine::latencyFor (sr, p[11] != nullptr && p[11]->load() > 0.5f); }

    // Активные ноты (бит 0 = C); читается и интерфейсом
    int noteMask() const
    {
        const int scale = (int) p[1]->load();
        if (scale != kCustomScale) return rotateMask (scaleMask (scale), (int) p[0]->load());
        int m = 0;
        for (int i = 0; i < 12; ++i) if (notes[i]->load() > 0.5f) m |= 1 << i;
        return m == 0 ? 0xFFF : m;
    }

    void process (float* const* ch, int chs, int n) override
    {
        dsp::PitchEngine::Settings s;
        s.correct = true;
        s.corr.mask = noteMask();
        s.corr.speedMs = p[2]->load();
        s.corr.amount = p[3]->load() * 0.01f;
        s.refHz = p[4]->load();
        s.corr.humanize = p[5]->load() * 0.01f;
        s.corr.vibrato = p[6]->load() * 0.01f;
        s.corr.flex = p[7]->load() * 0.01f;
        s.transpose = p[8]->load();
        s.formant = p[9]->load();
        s.mix = p[10]->load() * 0.01f;
        s.studio = p[11]->load() > 0.5f;
        s.voice = (int) p[12]->load();
        engine.process (ch, chs, n, s);

        set (0, engine.uiMidi);
        set (1, (float) engine.uiTarget);
        set (2, engine.uiOut);
        set (3, (float) s.corr.mask);

        const int step = juce::jmax (1, (int) (sr * 0.012));
        for (histCount += n; histCount >= step; histCount -= step)
        {
            const int pos = histPos.load();
            histIn[(size_t) pos].store (engine.uiMidi);
            histOut[(size_t) pos].store (engine.uiOut);
            histPos.store ((pos + 1) % kHistory);
        }
    }

private:
    dsp::PitchEngine engine;
    double sr = 44100.0;
    int histCount = 0;
    Param p[13] {}, notes[12] {};
};

//==============================================================================
// SadPitch: сдвиг высоты и форманты. ui: 0 нота голоса, 2 нота на выходе
class SadPitch : public Module
{
public:
    SadPitch() : Module ("SadPitch", "pitch") {}

    void addParameters (Layout& l) override
    {
        addFloat (l, "pitch_semi",    "Pitch",         -12.f, 12.f, 1.f, 0.f, "st");
        addFloat (l, "pitch_fine",    "Pitch Fine",    -100.f, 100.f, 1.f, 0.f, "ct");
        addFloat (l, "pitch_mix",     "Pitch Mix",     0.f, 100.f, 1.f, 100.f, "%");
        addFloat (l, "pitch_formant", "Pitch Formant", -12.f, 12.f, 0.1f, 0.f, "st");
        addChoice (l, "pitch_mode", "Pitch Mode", { "Live", "Studio" }, 1);
    }

    void attach (Apvts& a) override
    {
        semi = a.getRawParameterValue ("pitch_semi");
        fine = a.getRawParameterValue ("pitch_fine");
        mix  = a.getRawParameterValue ("pitch_mix");
        formant = a.getRawParameterValue ("pitch_formant");
        mode = a.getRawParameterValue ("pitch_mode");
    }

    void prepare (double s) override { sr = s; engine.prepare (s); }
    void reset() override { engine.reset(); }
    int latency() const override { return dsp::PitchEngine::latencyFor (sr, mode != nullptr && mode->load() > 0.5f); }

    void process (float* const* ch, int chs, int n) override
    {
        dsp::PitchEngine::Settings s;
        s.correct = false;
        s.transpose = semi->load() + fine->load() * 0.01f;
        s.formant = formant->load();
        s.mix = mix->load() * 0.01f;
        s.studio = mode->load() > 0.5f;
        engine.process (ch, chs, n, s);
        set (0, engine.uiMidi);
        set (2, engine.uiOut);
    }

private:
    dsp::PitchEngine engine;
    double sr = 44100.0;
    Param semi = nullptr, fine = nullptr, mix = nullptr, formant = nullptr, mode = nullptr;
};
} // namespace sad
