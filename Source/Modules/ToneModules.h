#pragma once
// Шумодав, эквалайзеры, компрессор, сатурация, де-эссер, лимитер
#include "Module.h"
#include "../DSP/Eq.h"
#include "../DSP/Dynamics.h"
#include "../DSP/Color.h"

namespace sad
{
// ui: 0 уровень входа, дБ; 1 подавление, дБ
class SadNoise : public Module
{
public:
    SadNoise() : Module ("SadNoise", "noise") {}
    void addParameters (Layout& l) override
    {
        addFloat (l, "noise_thresh",  "Noise Threshold", -80.f, -20.f, 0.1f, -55.f, "dB");
        addFloat (l, "noise_reduce",  "Noise Reduction",   0.f,  40.f, 0.1f,  20.f, "dB");
        addFloat (l, "noise_attack",  "Noise Attack",      0.1f, 30.f, 0.1f, 1.5f, "ms", 2.0f);
        addFloat (l, "noise_release", "Noise Release",    20.f, 600.f, 1.f,  150.f, "ms", 150.f);
        addFloat (l, "noise_hold",    "Noise Hold",        0.f, 250.f, 1.f,   45.f, "ms");
        addFloat (l, "noise_hysteresis", "Noise Hysteresis", 0.f, 12.f, 0.1f, 4.f, "dB");
    }
    void attach (Apvts& a) override
    {
        th = a.getRawParameterValue ("noise_thresh");
        red = a.getRawParameterValue ("noise_reduce");
        atk = a.getRawParameterValue ("noise_attack");
        rel = a.getRawParameterValue ("noise_release");
        hold = a.getRawParameterValue ("noise_hold");
        hyst = a.getRawParameterValue ("noise_hysteresis");
    }
    void prepare (double s) override { gate.prepare (s); }
    void reset() override { gate.reset(); }
    void process (float* const* ch, int chs, int n) override
    {
        gate.process (ch, chs, n, { th->load(), red->load(), atk->load(), rel->load(), hold->load(), hyst->load() });
        set (0, gate.meterInDb);
        set (1, gate.meterCutDb);
    }
private:
    dsp::Gate gate;
    Param th = nullptr, red = nullptr, atk = nullptr, rel = nullptr, hold = nullptr, hyst = nullptr;
};

//==============================================================================
class SadEQ : public Module
{
public:
    SadEQ() : Module ("SadEQ", "eq") {}
    void addParameters (Layout& l) override
    {
        addFloat (l, "eq_low",      "EQ Low",       -15.f, 15.f, 0.1f, 0.f, "dB");
        addFloat (l, "eq_mid",      "EQ Mid",       -15.f, 15.f, 0.1f, 0.f, "dB");
        addFloat (l, "eq_midfreq",  "EQ Mid Freq",  150.f, 10000.f, 1.f, 1500.f, "Hz", 1200.f);
        addFloat (l, "eq_high",     "EQ High",      -15.f, 15.f, 0.1f, 0.f, "dB");
        addFloat (l, "eq_q",        "EQ Q",         0.3f, 6.f, 0.01f, 1.f, {}, 1.2f);
        addFloat (l, "eq_lowfreq",  "EQ Low Freq",  40.f, 600.f, 1.f, 120.f, "Hz", 150.f);
        addFloat (l, "eq_highfreq", "EQ High Freq", 2000.f, 16000.f, 10.f, 8000.f, "Hz", 6000.f);
    }
    void attach (Apvts& a) override
    {
        const char* ids[7] = { "eq_low", "eq_mid", "eq_midfreq", "eq_high", "eq_q", "eq_lowfreq", "eq_highfreq" };
        for (int i = 0; i < 7; ++i) p[i] = a.getRawParameterValue (ids[i]);
    }
    void prepare (double s) override { eq.prepare (s); }
    void reset() override { eq.reset(); }

    std::array<dsp::Eq::Band, dsp::Eq::kMaxBands> bands() const
    {
        using T = dsp::SvfCoeffs;
        std::array<dsp::Eq::Band, dsp::Eq::kMaxBands> b {};
        b[0] = { T::LowShelf,  p[5]->load(), 0.707f, p[0]->load(), true };
        b[1] = { T::Bell,      p[2]->load(), p[4]->load(), p[1]->load(), true };
        b[2] = { T::HighShelf, p[6]->load(), 0.707f, p[3]->load(), true };
        return b;
    }
    void process (float* const* ch, int chs, int n) override
    {
        eq.process (ch, chs, n, bands());
        scope.pushBlock (ch, chs, n);
    }
private:
    dsp::Eq eq;
    Param p[7] {};
};

//==============================================================================
class SadChEQ : public Module
{
public:
    SadChEQ() : Module ("SadChEQ", "cheq") {}
    void addParameters (Layout& l) override
    {
        addFloat (l, "cheq_hpf",  "ChEQ HPF",    20.f, 500.f, 1.f, 20.f, "Hz", 100.f);
        addFloat (l, "cheq_lf",   "ChEQ LF",     -15.f, 15.f, 0.1f, 0.f, "dB");
        addFloat (l, "cheq_lmff", "ChEQ LMF Hz", 150.f, 2500.f, 1.f, 600.f, "Hz", 600.f);
        addFloat (l, "cheq_lmf",  "ChEQ LMF",    -15.f, 15.f, 0.1f, 0.f, "dB");
        addFloat (l, "cheq_hmff", "ChEQ HMF Hz", 600.f, 9000.f, 1.f, 3000.f, "Hz", 2500.f);
        addFloat (l, "cheq_hmf",  "ChEQ HMF",    -15.f, 15.f, 0.1f, 0.f, "dB");
        addFloat (l, "cheq_hf",   "ChEQ HF",     -15.f, 15.f, 0.1f, 0.f, "dB");
    }
    void attach (Apvts& a) override
    {
        const char* ids[7] = { "cheq_hpf", "cheq_lf", "cheq_lmff", "cheq_lmf", "cheq_hmff", "cheq_hmf", "cheq_hf" };
        for (int i = 0; i < 7; ++i) p[i] = a.getRawParameterValue (ids[i]);
    }
    void prepare (double s) override { eq.prepare (s); }
    void reset() override { eq.reset(); }

    std::array<dsp::Eq::Band, dsp::Eq::kMaxBands> bands() const
    {
        using T = dsp::SvfCoeffs;
        std::array<dsp::Eq::Band, dsp::Eq::kMaxBands> b {};
        const float hpf = p[0]->load();
        b[0] = { T::HighPass,  hpf, 0.707f, 0.f, hpf > 25.f };
        b[1] = { T::LowShelf,  110.f, 0.707f, p[1]->load(), true };
        b[2] = { T::Bell,      p[2]->load(), 0.9f, p[3]->load(), true };
        b[3] = { T::Bell,      p[4]->load(), 0.9f, p[5]->load(), true };
        b[4] = { T::HighShelf, 8000.f, 0.707f, p[6]->load(), true };
        return b;
    }
    void process (float* const* ch, int chs, int n) override
    {
        eq.process (ch, chs, n, bands());
        scope.pushBlock (ch, chs, n);
    }
private:
    dsp::Eq eq;
    Param p[7] {};
};

//==============================================================================
// ui: 0 подавление, дБ; 1 уровень входа, дБ
class SadComp : public Module
{
public:
    SadComp() : Module ("SadComp", "comp") {}
    void addParameters (Layout& l) override
    {
        addChoice (l, "comp_mode", "Comp Mode", { "Clean", "FET", "Opto" }, 0);
        addFloat (l, "comp_thresh",  "Comp Threshold", -60.f, 0.f,    0.1f, -18.f, "dB");
        addFloat (l, "comp_ratio",   "Comp Ratio",       1.f, 20.f,   0.1f,   3.f, ":1", 4.f);
        addFloat (l, "comp_attack",  "Comp Attack",      0.1f, 100.f, 0.1f,   8.f, "ms", 10.f);
        addFloat (l, "comp_release", "Comp Release",    10.f, 800.f,  1.f,  120.f, "ms", 150.f);
        addFloat (l, "comp_makeup",  "Comp Makeup",      0.f, 24.f,   0.1f,   3.f, "dB");
        addFloat (l, "comp_mix",     "Comp Mix",         0.f, 100.f,  1.f, 100.f, "%");
    }
    void attach (Apvts& a) override
    {
        const char* ids[7] = { "comp_mode", "comp_thresh", "comp_ratio", "comp_attack", "comp_release", "comp_makeup", "comp_mix" };
        for (int i = 0; i < 7; ++i) p[i] = a.getRawParameterValue (ids[i]);
    }
    void prepare (double s) override { comp.prepare (s); }
    void reset() override { comp.reset(); }
    void process (float* const* ch, int chs, int n) override
    {
        comp.process (ch, chs, n, { (int) p[0]->load(), p[1]->load(), p[2]->load(), p[3]->load(), p[4]->load(),
                                    p[5]->load(), p[6]->load() * 0.01f });
        set (0, comp.meterGr);
        set (1, comp.meterInDb);
    }
private:
    dsp::Compressor comp;
    Param p[7] {};
};

//==============================================================================
// ui: 0 "нагрев" 0..1
class SadSat : public Module
{
public:
    SadSat() : Module ("SadSat", "sat") {}
    void addParameters (Layout& l) override
    {
        addChoice (l, "sat_type", "Sat Type", { "Tape", "Tube", "Solid", "Rage" }, 0);
        addFloat (l, "sat_drive", "Sat Drive",  0.f, 30.f, 0.1f, 6.f, "dB");
        addFloat (l, "sat_tone",  "Sat Tone",   0.f, 100.f, 1.f, 70.f, "%");
        addFloat (l, "sat_out",   "Sat Output", -12.f, 12.f, 0.1f, 0.f, "dB");
        addFloat (l, "sat_mix",   "Sat Mix",    0.f, 100.f, 1.f, 40.f, "%");
    }
    void attach (Apvts& a) override
    {
        const char* ids[5] = { "sat_type", "sat_drive", "sat_tone", "sat_out", "sat_mix" };
        for (int i = 0; i < 5; ++i) p[i] = a.getRawParameterValue (ids[i]);
    }
    void prepare (double s) override { sat.prepare (s); }
    void reset() override { sat.reset(); }
    int latency() const override { return dsp::Saturator::kLatency; }
    void process (float* const* ch, int chs, int n) override
    {
        sat.process (ch, chs, n, { (int) p[0]->load(), p[1]->load(), p[2]->load() * 0.01f, p[3]->load(), p[4]->load() * 0.01f });
        set (0, sat.meterHeat);
    }
private:
    dsp::Saturator sat;
    Param p[5] {};
};

//==============================================================================
// ui: 0 подавление, дБ; 1 доля шипящих 0..1
class SadDeEss : public Module
{
public:
    SadDeEss() : Module ("SadDeEss", "deess") {}
    void addParameters (Layout& l) override
    {
        addChoice (l, "deess_mode", "DeEss Mode", { "Split", "Wide" }, 0);
        addFloat (l, "deess_amount", "DeEss Amount", 0.f, 100.f, 1.f, 40.f, "%");
        addFloat (l, "deess_freq",   "DeEss Freq", 3000.f, 12000.f, 10.f, 6500.f, "Hz");
        addFloat (l, "deess_mix",    "DeEss Mix", 0.f, 100.f, 1.f, 100.f, "%");
        addBool (l, "deess_listen", "DeEss Listen", false);
    }
    void attach (Apvts& a) override
    {
        const char* ids[5] = { "deess_mode", "deess_amount", "deess_freq", "deess_mix", "deess_listen" };
        for (int i = 0; i < 5; ++i) p[i] = a.getRawParameterValue (ids[i]);
    }
    void prepare (double s) override { de.prepare (s); }
    void reset() override { de.reset(); }
    void process (float* const* ch, int chs, int n) override
    {
        de.process (ch, chs, n, { (int) p[0]->load(), p[1]->load() * 0.01f, p[2]->load(), p[3]->load() * 0.01f, p[4]->load() > 0.5f });
        set (0, de.meterCut);
        set (1, de.meterSib);
    }
private:
    dsp::DeEsser de;
    Param p[5] {};
};

//==============================================================================
//==============================================================================
// High-band harmonic exciter. Generates band-limited upper harmonics rather than
// applying a static high-shelf boost. All state is allocated in the module object.
class SadAir : public Module
{
public:
    SadAir() : Module ("SadAir", "air") {}

    void addParameters (Layout& l) override
    {
        addFloat (l, "air_amount", "Air Harmonics", 0.f, 100.f, 1.f, 0.f, "%");
        addFloat (l, "air_freq", "Air Frequency", 2000.f, 12000.f, 10.f, 6500.f, "Hz", 6000.f);
        addFloat (l, "air_drive", "Air Drive", 1.f, 8.f, 0.1f, 3.f, "x", 2.5f);
        addFloat (l, "air_mix", "Air Mix", 0.f, 100.f, 1.f, 100.f, "%");
    }

    void attach (Apvts& a) override
    {
        amount = a.getRawParameterValue ("air_amount");
        frequency = a.getRawParameterValue ("air_freq");
        drive = a.getRawParameterValue ("air_drive");
        mix = a.getRawParameterValue ("air_mix");
    }

    void prepare (double sampleRate) override
    {
        sr = juce::jmax (8000.0, sampleRate);
        reset();
    }

    void reset() override
    {
        lowInput.fill (0.0f);
        lowHarmonic.fill (0.0f);
        amountSmooth = amount != nullptr ? amount->load() * 0.01f : 0.0f;
    }

    void process (float* const* ch, int chs, int n) override
    {
        const int channels = juce::jlimit (1, 2, chs);
        const float cutoff = juce::jlimit (2000.0f, (float) (sr * 0.40), frequency->load());
        const float inputAlpha = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * cutoff / (float) sr);
        const float harmonicCutoff = juce::jmin (cutoff * 0.75f, (float) (sr * 0.35));
        const float harmonicAlpha = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * harmonicCutoff / (float) sr);
        const float target = amount->load() * 0.01f * mix->load() * 0.01f;
        const float driveAmount = drive->load();
        float low[2] = { lowInput[0], lowInput[1] };
        float harmonicLow[2] = { lowHarmonic[0], lowHarmonic[1] };

        for (int i = 0; i < n; ++i)
        {
            // One shared control trajectory keeps stereo channels perfectly linked.
            amountSmooth += (target - amountSmooth) * 0.0025f;
            for (int c = 0; c < channels; ++c)
            {
                const float dry = ch[c][i];
                low[c] += inputAlpha * (dry - low[c]);
                const float high = dry - low[c];

                // Softly limited upper band generates a second-harmonic component.
                // A second high-pass keeps low-frequency products out of the mix.
                const float shaped = std::tanh (high * driveAmount);
                const float square = shaped * shaped;
                harmonicLow[c] += harmonicAlpha * (square - harmonicLow[c]);
                const float upperHarmonic = square - harmonicLow[c];
                ch[c][i] = dry + upperHarmonic * (0.35f * amountSmooth);
            }
        }

        for (int c = 0; c < channels; ++c)
        {
            lowInput[(size_t) c] = low[c];
            lowHarmonic[(size_t) c] = harmonicLow[c];
        }
    }

private:
    Param amount = nullptr, frequency = nullptr, drive = nullptr, mix = nullptr;
    double sr = 44100.0;
    std::array<float, 2> lowInput {}, lowHarmonic {};
    float amountSmooth = 0.0f;
};

//==============================================================================
// ui: 0 подавление, дБ; 1 пик выхода
class SadLimiter : public Module
{
public:
    SadLimiter() : Module ("SadLimiter", "limiter") {}
    void addParameters (Layout& l) override
    {
        addFloat (l, "lim_gain",    "Limiter Gain",    0.f,  24.f, 0.1f, 0.f, "dB");
        addFloat (l, "lim_ceiling", "Limiter Ceiling", -12.f, 0.f, 0.1f, -1.f, "dB");
        addFloat (l, "lim_release", "Limiter Release", 10.f, 500.f, 1.f, 80.f, "ms", 100.f);
    }
    void attach (Apvts& a) override
    {
        gain = a.getRawParameterValue ("lim_gain");
        ceiling = a.getRawParameterValue ("lim_ceiling");
        release = a.getRawParameterValue ("lim_release");
    }
    void prepare (double s) override { sr = s; lim.prepare (s); }
    void reset() override { lim.reset(); }
    int latency() const override { return dsp::Limiter::latencyFor (sr); }
    void process (float* const* ch, int chs, int n) override
    {
        lim.process (ch, chs, n, { gain->load(), ceiling->load(), release->load() });
        set (0, lim.meterGr);
        float peak = 0;
        for (int i = 0; i < n; ++i) peak = juce::jmax (peak, std::abs (ch[0][i]));
        set (1, peak);
    }
private:
    dsp::Limiter lim;
    double sr = 44100.0;
    Param gain = nullptr, ceiling = nullptr, release = nullptr;
};
} // namespace sad
