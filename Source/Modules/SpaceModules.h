#pragma once
// Даблер, стерео, дилей, ревер, модуляции
#include "Module.h"
#include "../DSP/Color.h"
#include "../DSP/Time.h"

namespace sad
{
// ui: 0..3 задержка голосов, мс; 4..7 панорама
class SadDoubler : public Module
{
public:
    SadDoubler() : Module ("SadDoubler", "doubler") {}
    void addParameters (Layout& l) override
    {
        addChoice (l, "doubler_voices", "Doubler Voices", { "2", "4" }, 0);
        addFloat (l, "doubler_detune", "Doubler Detune", 0.f, 40.f, 0.1f, 12.f, "ct");
        addFloat (l, "doubler_delay",  "Doubler Delay",  5.f, 50.f, 0.1f, 22.f, "ms");
        addFloat (l, "doubler_width",  "Doubler Width",  0.f, 100.f, 1.f, 80.f, "%");
        addFloat (l, "doubler_mix",    "Doubler Mix",    0.f, 100.f, 1.f, 35.f, "%");
    }
    void attach (Apvts& a) override
    {
        const char* ids[5] = { "doubler_voices", "doubler_detune", "doubler_delay", "doubler_width", "doubler_mix" };
        for (int i = 0; i < 5; ++i) p[i] = a.getRawParameterValue (ids[i]);
    }
    void prepare (double s) override { dbl.prepare (s); }
    void reset() override { dbl.reset(); }
    void process (float* const* ch, int chs, int n) override
    {
        dbl.process (ch, chs, n, { p[0]->load() > 0.5f ? 4 : 2, p[1]->load(), p[2]->load(), p[3]->load() * 0.01f, p[4]->load() * 0.01f });
        for (int v = 0; v < 4; ++v) { set (v, dbl.voiceMs[v]); set (4 + v, dbl.voicePan[v]); }
    }
private:
    dsp::Doubler dbl;
    Param p[5] {};
};

//==============================================================================
class SadStereo : public Module
{
public:
    SadStereo() : Module ("SadStereo", "stereo") {}
    void addParameters (Layout& l) override
    {
        addFloat (l, "stereo_width",   "Stereo Width",    0.f, 200.f, 1.f, 100.f, "%");
        addFloat (l, "stereo_mix",     "Stereo Mix",      0.f, 100.f, 1.f, 100.f, "%");
        addFloat (l, "stereo_rotate",  "Stereo Rotate", -100.f, 100.f, 1.f, 0.f, "%");
        addFloat (l, "stereo_sidecut", "Stereo Side Cut", 20.f, 600.f, 1.f, 20.f, "Hz", 120.f);
        addFloat (l, "stereo_spread",  "Stereo Spread",   0.f, 100.f, 1.f, 0.f, "%");
    }
    void attach (Apvts& a) override
    {
        const char* ids[5] = { "stereo_width", "stereo_mix", "stereo_rotate", "stereo_sidecut", "stereo_spread" };
        for (int i = 0; i < 5; ++i) p[i] = a.getRawParameterValue (ids[i]);
    }
    void prepare (double s) override { st.prepare (s); }
    void reset() override { st.reset(); }
    void process (float* const* ch, int chs, int n) override
    {
        st.process (ch, chs, n, { p[0]->load() * 0.01f, p[1]->load() * 0.01f, p[2]->load() * 0.01f, p[3]->load(), p[4]->load() * 0.01f });
        for (int i = 0; i < n; i += 4) scope.push (ch[0][i], ch[chs > 1 ? 1 : 0][i]);
    }
private:
    dsp::Stereo st;
    Param p[5] {};
};

//==============================================================================
// ui: 0 время, мс; 1 уровень эха
class SadDelay : public Module
{
public:
    SadDelay() : Module ("SadDelay", "delay") {}
    void addParameters (Layout& l) override
    {
        addChoice (l, "delay_sync", "Delay Sync", { "Free", "1/2", "1/4", "1/8", "1/16", "1/4D", "1/8D", "1/8T", "1/1", "1/4T" }, 2);
        addChoice (l, "delay_mode", "Delay Mode", { "Stereo", "Ping-Pong" }, 0);
        addFloat (l, "delay_time", "Delay Time",    1.f, 1500.f, 1.f, 350.f, "ms", 300.f);
        addFloat (l, "delay_fb",   "Delay Repeats", 0.f, 95.f, 1.f, 35.f, "%");
        addFloat (l, "delay_mix",  "Delay Mix",     0.f, 100.f, 1.f, 22.f, "%");
        addFloat (l, "delay_lo",   "Delay Lo Cut",  20.f, 2000.f, 1.f, 120.f, "Hz", 250.f);
        addFloat (l, "delay_hi",   "Delay Hi Cut",  1000.f, 20000.f, 10.f, 9000.f, "Hz", 6000.f);
        addFloat (l, "delay_duck", "Delay Duck",    0.f, 100.f, 1.f, 0.f, "%");
    }
    void attach (Apvts& a) override
    {
        const char* ids[8] = { "delay_sync", "delay_mode", "delay_time", "delay_fb", "delay_mix", "delay_lo", "delay_hi", "delay_duck" };
        for (int i = 0; i < 8; ++i) p[i] = a.getRawParameterValue (ids[i]);
    }
    void prepare (double s) override { dl.prepare (s); }
    void reset() override { dl.reset(); }
    void setBpm (double b) override { if (b > 20.0 && b < 400.0) bpm = b; }
    void process (float* const* ch, int chs, int n) override
    {
        static const double beats[10] = { 0, 2, 1, 0.5, 0.25, 1.5, 0.75, 1.0 / 3.0, 4, 2.0 / 3.0 };
        const int s = juce::jlimit (0, 9, (int) p[0]->load());
        dsp::Delay::P d;
        d.timeMs = s == 0 ? p[2]->load() : (float) (60000.0 / bpm * beats[s]);
        d.pingPong = p[1]->load() > 0.5f;
        d.feedback = p[3]->load() * 0.01f;
        d.mix = p[4]->load() * 0.01f;
        d.loCut = p[5]->load();
        d.hiCut = p[6]->load();
        d.duck = p[7]->load() * 0.01f;
        dl.process (ch, chs, n, d);
        set (0, d.timeMs);
        set (1, dl.meterWet);
    }
private:
    dsp::Delay dl;
    double bpm = 120.0;
    Param p[8] {};
};

//==============================================================================
// ui: 0 уровень хвоста; 1 RT60, с
class SadReverb : public Module
{
public:
    SadReverb() : Module ("SadReverb", "reverb") {}
    void addParameters (Layout& l) override
    {
        addChoice (l, "reverb_type", "Reverb Type", { "Room", "Plate", "Chamber", "Hall" }, 1);
        addFloat (l, "reverb_size",  "Reverb Size",  0.f, 100.f, 1.f, 50.f, "%");
        addFloat (l, "reverb_decay", "Reverb Decay", 0.f, 100.f, 1.f, 50.f, "%");
        addFloat (l, "reverb_pre",   "Reverb Pre",   0.f, 200.f, 1.f, 15.f, "ms", 40.f);
        addFloat (l, "reverb_hicut", "Reverb Hi Cut", 2000.f, 20000.f, 10.f, 11000.f, "Hz", 7000.f);
        addFloat (l, "reverb_mod",   "Reverb Mod",   0.f, 100.f, 1.f, 35.f, "%");
        addFloat (l, "reverb_mix",   "Reverb Mix",   0.f, 100.f, 1.f, 16.f, "%");
        addFloat (l, "reverb_lowcut","Reverb Lo Cut", 20.f, 1000.f, 1.f, 150.f, "Hz", 200.f);
        addFloat (l, "reverb_duck",  "Reverb Duck",  0.f, 100.f, 1.f, 0.f, "%");
    }
    void attach (Apvts& a) override
    {
        const char* ids[9] = { "reverb_type", "reverb_size", "reverb_decay", "reverb_pre", "reverb_hicut",
                               "reverb_mod", "reverb_mix", "reverb_lowcut", "reverb_duck" };
        for (int i = 0; i < 9; ++i) p[i] = a.getRawParameterValue (ids[i]);
    }
    void prepare (double s) override { rv.prepare (s); }
    void reset() override { rv.reset(); }
    void process (float* const* ch, int chs, int n) override
    {
        const int type = (int) p[0]->load();
        rv.process (ch, chs, n, { type, p[1]->load() * 0.01f, p[2]->load() * 0.01f, p[3]->load(), p[4]->load(),
                                  p[7]->load(), p[5]->load() * 0.01f, p[6]->load() * 0.01f, p[8]->load() * 0.01f });
        set (0, rv.meterWet);
        set (1, dsp::Reverb::rt60For (type, p[2]->load() * 0.01f));
    }
private:
    dsp::Reverb rv;
    Param p[9] {};
};

//==============================================================================
// Хорус, флэнджер, флэнгус на общем ядре. ui: 0 фаза LFO
class ModModule : public Module
{
public:
    enum class Kind { Chorus, Flanger, Flangus };
    explicit ModModule (Kind k)
        : Module (k == Kind::Chorus ? "SadChorus" : (k == Kind::Flanger ? "SadFlanger" : "SadFlangus"),
                  k == Kind::Chorus ? "chorus" : (k == Kind::Flanger ? "flanger" : "flangus")), kind (k) {}

    void addParameters (Layout& l) override
    {
        const auto i = getId();
        const juce::String n = getName().substring (3);
        const float rate = kind == Kind::Chorus ? 0.6f : (kind == Kind::Flanger ? 0.3f : 0.45f);
        const float depth = kind == Kind::Chorus ? 50.f : (kind == Kind::Flanger ? 60.f : 55.f);
        const float mix = kind == Kind::Chorus ? 40.f : (kind == Kind::Flanger ? 50.f : 45.f);
        addFloat (l, i + "_rate",  n + " Rate",  0.05f, 5.f, 0.01f, rate, "Hz", 0.8f);
        addFloat (l, i + "_depth", n + " Depth", 0.f, 100.f, 1.f, depth, "%");
        if (kind == Kind::Flanger)
            addFloat (l, "flanger_fb", "Flanger Feedback", -90.f, 90.f, 1.f, 45.f, "%");
        addFloat (l, i + "_mix",   n + " Mix",   0.f, 100.f, 1.f, mix, "%");
    }
    void attach (Apvts& a) override
    {
        rate = a.getRawParameterValue (getId() + "_rate");
        depth = a.getRawParameterValue (getId() + "_depth");
        mix = a.getRawParameterValue (getId() + "_mix");
        if (kind == Kind::Flanger) fb = a.getRawParameterValue ("flanger_fb");
    }
    void prepare (double s) override { core.prepare (s); }
    void reset() override { core.reset(); }
    void process (float* const* ch, int chs, int n) override
    {
        const float d = depth->load() * 0.01f;
        dsp::ModDelay::P m;
        m.rate = rate->load();
        m.mix = mix->load() * 0.01f;
        if (kind == Kind::Chorus)       { m.baseMs = 14.f; m.depthMs = 3.5f * d; m.feedback = 0.f;  m.voices = 3; }
        else if (kind == Kind::Flanger) { m.baseMs = 2.6f; m.depthMs = 2.0f * d; m.feedback = fb->load() * 0.01f; m.voices = 1; }
        else                            { m.baseMs = 6.5f; m.depthMs = 4.0f * d; m.feedback = 0.35f; m.voices = 2; }
        core.process (ch, chs, n, m);
        set (0, core.phase);
    }
private:
    Kind kind;
    dsp::ModDelay core;
    Param rate = nullptr, depth = nullptr, mix = nullptr, fb = nullptr;
};

struct SadChorus  : ModModule { SadChorus()  : ModModule (Kind::Chorus) {} };
struct SadFlanger : ModModule { SadFlanger() : ModModule (Kind::Flanger) {} };
struct SadFlangus : ModModule { SadFlangus() : ModModule (Kind::Flangus) {} };

//==============================================================================
// ui: 0 фаза LFO
class SadPhaser : public Module
{
public:
    SadPhaser() : Module ("SadPhaser", "phaser") {}
    void addParameters (Layout& l) override
    {
        addFloat (l, "phaser_rate",  "Phaser Rate",  0.05f, 5.f, 0.01f, 0.4f, "Hz", 0.8f);
        addFloat (l, "phaser_depth", "Phaser Depth", 0.f, 100.f, 1.f, 60.f, "%");
        addFloat (l, "phaser_freq",  "Phaser Center", 200.f, 4000.f, 1.f, 900.f, "Hz", 900.f);
        addFloat (l, "phaser_fb",    "Phaser Feedback", -90.f, 90.f, 1.f, 30.f, "%");
        addFloat (l, "phaser_mix",   "Phaser Mix",   0.f, 100.f, 1.f, 40.f, "%");
    }
    void attach (Apvts& a) override
    {
        const char* ids[5] = { "phaser_rate", "phaser_depth", "phaser_freq", "phaser_fb", "phaser_mix" };
        for (int i = 0; i < 5; ++i) p[i] = a.getRawParameterValue (ids[i]);
    }
    void prepare (double s) override { ph.prepare (s); }
    void reset() override { ph.reset(); }
    void process (float* const* ch, int chs, int n) override
    {
        ph.process (ch, chs, n, { p[0]->load(), p[1]->load() * 0.01f, p[2]->load(), p[3]->load() * 0.01f, p[4]->load() * 0.01f });
        set (0, ph.phase);
    }
private:
    dsp::Phaser ph;
    Param p[5] {};
};
} // namespace sad
