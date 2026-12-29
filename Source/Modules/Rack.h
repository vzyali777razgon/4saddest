#pragma once
// Рэк: все модули и текущая цепочка. Поток UI меняет цепочку под короткой блокировкой,
// аудиопоток забирает копию через tryEnter и никогда не ждёт.
#include <juce_audio_basics/juce_audio_basics.h>
#include "PitchModules.h"
#include "ToneModules.h"
#include "SpaceModules.h"

namespace sad
{
class Rack
{
public:
    static constexpr int kMax = 32;

    Rack()
    {
        add<SadNoise>();  add<SadTune>();    add<SadPitch>();   add<SadEQ>();     add<SadChEQ>();  add<SadComp>();
        add<SadSat>();    add<SadAir>();    add<SadDeEss>();   add<SadDoubler>(); add<SadDelay>();  add<SadReverb>(); add<SadStereo>();
        add<SadFlanger>(); add<SadChorus>(); add<SadPhaser>();  add<SadFlangus>(); add<SadLimiter>();
        setOrderFromString (defaultOrder());
    }

    static juce::String defaultOrder() { return "noise,tune,eq,comp,sat,air,deess,doubler,stereo,delay,reverb,limiter"; }

    int numModules() const noexcept { return (int) modules.size(); }
    Module& getModule (int index) { return *modules[(size_t) index]; }
    int version() const noexcept { return revision.load(); }

    //==========================================================================
    // Цепочка (поток интерфейса / хоста)
    std::vector<int> order() const
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        return std::vector<int> (ui.ids.begin(), ui.ids.begin() + ui.count);
    }

    juce::String getOrderString() const
    {
        juce::StringArray ids;
        for (int i : order()) ids.add (modules[(size_t) i]->getId());
        return ids.joinIntoString (",");
    }

    juce::String orderStringFor (const std::vector<int>& list) const
    {
        juce::StringArray ids;
        for (int i : list) ids.add (modules[(size_t) i]->getId());
        return ids.joinIntoString (",");
    }

    void setOrderFromString (const juce::String& s)
    {
        Chain c;
        for (auto& id : juce::StringArray::fromTokens (s, ",", ""))
            for (int i = 0; i < numModules(); ++i)
                if (modules[(size_t) i]->getId() == id && c.count < kMax && ! c.has (i))
                    c.ids[(size_t) c.count++] = i;

        const juce::SpinLock::ScopedLockType sl (lock);
        ui = c;
        dirty = true;
        ++revision;
    }

    //==========================================================================
    void addParameters (Layout& layout)
    {
        for (auto& m : modules)
        {
            m->addParameters (layout);
            layout.add (std::make_unique<juce::AudioParameterBool> (
                juce::ParameterID { m->getId() + "_on", 1 }, m->getName() + " On", true));
        }
    }

    void attach (Apvts& apvts)
    {
        for (size_t i = 0; i < modules.size(); ++i)
        {
            modules[i]->attach (apvts);
            slots[i].on = apvts.getRawParameterValue (modules[i]->getId() + "_on");
        }
    }

    void prepare (double sampleRate, int maxBlock)
    {
        block = juce::jmax (32, maxBlock);
        temp.setSize (2, block);
        const int maxLat = dsp::PsolaShifter::latencyFor (sampleRate) + 64;
        for (size_t i = 0; i < modules.size(); ++i)
        {
            modules[i]->prepare (sampleRate);
            for (auto& r : slots[i].dry) r.prepare (maxLat + block);
        }
        mixStep = (float) (1.0 / (0.012 * sampleRate));
        reset();
    }

    void reset()
    {
        for (size_t i = 0; i < modules.size(); ++i)
        {
            modules[i]->reset();
            for (auto& r : slots[i].dry) r.clear();
            slots[i].mix = slots[i].on != nullptr && slots[i].on->load() > 0.5f ? 1.f : 0.f;
        }
    }

    // Общая задержка зависит от состава цепочки и режимов (выключенные модули задерживают так же)
    int latency() const
    {
        int total = 0;
        for (int i : order()) total += modules[(size_t) i]->latency();
        return total;
    }

    void setBpm (double bpm) { for (auto& m : modules) m->setBpm (bpm); }

    // Только для аудиопотока: принять новую цепочку и посчитать её задержку без блокировок и аллокаций
    void sync() { takeNewChain(); }
    int liveLatency() const
    {
        int total = 0;
        for (int k = 0; k < live.count; ++k) total += modules[(size_t) live.ids[(size_t) k]]->latency();
        return total;
    }

    void process (float* const* io, int chs, int n)
    {
        takeNewChain();
        for (int pos = 0; pos < n; pos += block)
        {
            const int len = juce::jmin (block, n - pos);
            float* ch[2] = { io[0] + pos, io[chs > 1 ? 1 : 0] + pos };
            for (int k = 0; k < live.count; ++k)
                runModule (live.ids[(size_t) k], ch, juce::jmin (chs, 2), len);
        }
    }

private:
    struct Chain
    {
        std::array<int, kMax> ids {};
        int count = 0;
        bool has (int m) const { for (int i = 0; i < count; ++i) if (ids[(size_t) i] == m) return true; return false; }
    };

    struct Slot
    {
        Param on = nullptr;
        float mix = 1.f;
        dsp::Ring dry[2];
    };

    void takeNewChain()
    {
        if (! lock.tryEnter()) return;
        if (dirty)
        {
            for (int i = 0; i < ui.count; ++i)
            {
                const int m = ui.ids[(size_t) i];
                if (! live.has (m))
                {
                    modules[(size_t) m]->reset();
                    for (auto& r : slots[(size_t) m].dry) r.clear();
                    slots[(size_t) m].mix = 0.f;
                }
            }
            live = ui;
            dirty = false;
        }
        lock.exit();
    }

    void runModule (int index, float* const* ch, int chs, int n)
    {
        auto& m = *modules[(size_t) index];
        auto& s = slots[(size_t) index];
        const bool on = s.on == nullptr || s.on->load() > 0.5f;
        const int lat = m.latency();

        if (lat == 0)
        {
            if (! on && s.mix <= 0.f) return;
            if (on && s.mix >= 1.f) { m.process (ch, chs, n); return; }
            if (on && s.mix <= 0.f) m.reset();
        }

        // сухая копия, задержанная на латентность модуля: переключение без щелчков и без сдвига по времени
        for (int c = 0; c < chs; ++c)
        {
            auto* t = temp.getWritePointer (c);
            for (int i = 0; i < n; ++i)
            {
                s.dry[c].push (ch[c][i]);
                t[i] = s.dry[c].tap (lat);
            }
        }
        m.process (ch, chs, n);

        const float target = on ? 1.f : 0.f;
        float mix = s.mix;
        for (int i = 0; i < n; ++i)
        {
            if (mix < target) mix = juce::jmin (target, mix + mixStep);
            else if (mix > target) mix = juce::jmax (target, mix - mixStep);
            for (int c = 0; c < chs; ++c)
            {
                const float d = temp.getReadPointer (c)[i];
                ch[c][i] = mix >= 1.f ? ch[c][i] : d + (ch[c][i] - d) * mix;
            }
        }
        s.mix = mix;
    }

    template <typename T> void add() { modules.push_back (std::make_unique<T>()); }

    std::vector<std::unique_ptr<Module>> modules;
    std::array<Slot, kMax> slots;
    mutable juce::SpinLock lock;
    Chain ui, live;
    bool dirty = false;
    std::atomic<int> revision { 0 };
    juce::AudioBuffer<float> temp;
    int block = 512;
    float mixStep = 0.002f;
};
} // namespace sad
