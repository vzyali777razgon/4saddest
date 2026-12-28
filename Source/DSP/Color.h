#pragma once
// Сатурация с 4x передискретизацией и стерео-процессор.
#include "Common.h"

namespace sad::dsp
{
class Fir
{
public:
    void design (int taps, double cutoff)   // cutoff в долях частоты дискретизации
    {
        h.assign ((size_t) taps, 0.0f);
        const double mid = (taps - 1) * 0.5, beta = 7.5;
        auto bessel = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
        double sum = 0;
        for (int i = 0; i < taps; ++i)
        {
            const double m = i - mid, r = m / mid;
            const double sinc = std::abs (m) < 1.0e-9 ? 2 * cutoff : std::sin (2 * kPiD * cutoff * m) / (kPiD * m);
            h[(size_t) i] = (float) (sinc * bessel (beta * std::sqrt (std::max (0.0, 1 - r * r))) / bessel (beta));
            sum += h[(size_t) i];
        }
        for (auto& v : h) v = (float) (v / sum);
        z.assign ((size_t) taps * 2, 0.0f);
        pos = 0;
    }
    void clear() { std::fill (z.begin(), z.end(), 0.0f); pos = 0; }
    float tick (float x)
    {
        const int n = (int) h.size();
        pos = pos == 0 ? n - 1 : pos - 1;
        z[(size_t) pos] = z[(size_t) (pos + n)] = x;
        const float* d = z.data() + pos;
        float y = 0;
        for (int i = 0; i < n; ++i) y += h[(size_t) i] * d[i];
        return y;
    }
private:
    std::vector<float> h, z;
    int pos = 0;
};

//==============================================================================
struct Saturator
{
    struct P { int type = 0; float driveDb = 6, tone = 0.7f, outDb = 0, mix = 0.4f; };
    float meterHeat = 0;

    static constexpr int kLatency = 27;    // (47-1)/2 + (17-1)/4

    void prepare (double s)
    {
        sr = s;
        for (auto& c : ch_)
        {
            c.up1.design (47, 0.24); c.down1.design (47, 0.24);
            c.up2.design (17, 0.22); c.down2.design (17, 0.22);
            c.dry.prepare (kLatency);
        }
        g.prepare (20, sr); o.prepare (20, sr); m.prepare (20, sr);
        reset();
    }
    void reset()
    {
        for (auto& c : ch_) { c.up1.clear(); c.up2.clear(); c.down1.clear(); c.down2.clear(); c.dry.clear(); c.dc = 0; c.tone.clear(); }
        g.snap(); o.snap(); m.snap(); heat = 0;
    }

    static float shape (int type, float v)
    {
        switch (type)
        {
            case 0:  return std::tanh (v);                                                   // Tape
            case 1:  return std::tanh (v + 0.35f) - 0.33637555f;                             // Tube
            case 2:  { const float a = clampv (v / 1.5f, -1.0f, 1.0f); return 1.5f * (a - a * a * a / 3.0f); } // Solid
            default: { const float a = std::tanh (v * 1.6f); return 0.75f * a + 0.25f * std::sin (clampv (v, -6.0f, 6.0f) * 1.7f); } // Rage
        }
    }

    void process (float* const* ch, int chs, int n, const P& p)
    {
        chs = std::min (chs, 2);
        g.set (dbToGain (p.driveDb)); o.set (dbToGain (p.outDb)); m.set (p.mix);
        const float fc = 1500.0f * std::pow (13.0f, p.tone);
        const float dcA = 2 * kPiF * 12.0f / (float) sr;
        for (auto& c : ch_) c.tone.set (fc, sr);
        float hmax = 0;

        for (int i = 0; i < n; ++i)
        {
            const float drive = g.next(), out = o.next(), mix = m.next();
            const float comp = std::pow (drive, -0.55f);
            for (int c = 0; c < chs; ++c)
            {
                auto& s = ch_[c];
                const float x = ch[c][i];
                float y = 0;
                for (int a = 0; a < 2; ++a)
                {
                    const float u = s.up1.tick (a == 0 ? 2 * x : 0);
                    float d2 = 0;
                    for (int b = 0; b < 2; ++b)
                    {
                        const float u2 = s.up2.tick (b == 0 ? 2 * u : 0);
                        const float v = u2 * drive;
                        hmax = std::max (hmax, std::abs (v - std::tanh (v)));
                        const float r = s.down2.tick (shape (p.type, v));
                        if (b == 0) d2 = r;
                    }
                    const float r1 = s.down1.tick (d2);
                    if (a == 0) y = r1;
                }
                y *= comp;
                s.dc += dcA * (y - s.dc);
                y -= s.dc;
                if (p.tone < 0.999f) y = s.tone.lp (y);
                const float dry = s.dry.tick (x);
                ch[c][i] = dry + mix * (y * out - dry);
            }
        }
        heat += (clampv (hmax * 0.8f, 0.0f, 1.0f) - heat) * 0.3f;
        meterHeat = heat;
    }

private:
    struct Chan { Fir up1, up2, down1, down2; DelayLine dry; float dc = 0; OnePoleLP tone; };
    double sr = 44100;
    float heat = 0;
    Chan ch_[2];
    Smooth g, o, m;
};

//==============================================================================
// Ширина M/S, поворот, моно-низ и Spread (стерео из моно-вокала).
struct Stereo
{
    struct P { float width = 1, mix = 1, rotate = 0, sideCut = 20, spread = 0; };
    void prepare (double s)
    {
        sr = s;
        for (int i = 0; i < 3; ++i) { static const double ms[3] = { 4.3, 7.9, 13.1 }; ap[i].assign ((size_t) (ms[i] * 0.001 * sr) + 1, 0.0f); }
        bass = SvfCoeffs::make (SvfCoeffs::HighPass, sr, 220.0f, 0.707f);
        w.prepare (20, sr); r.prepare (20, sr); sp.prepare (20, sr);
        reset();
    }
    void reset()
    {
        for (int i = 0; i < 3; ++i) { std::fill (ap[i].begin(), ap[i].end(), 0.0f); apPos[i] = 0; }
        cutState.clear(); bassState.clear(); w.snap(); r.snap(); sp.snap();
    }

    void process (float* const* ch, int chs, int n, const P& p)
    {
        if (chs < 2) return;
        const bool cutOn = p.sideCut > 25.0f;
        const auto cut = SvfCoeffs::make (SvfCoeffs::HighPass, sr, p.sideCut, 0.707f);
        w.set (p.width); r.set (p.rotate); sp.set (p.spread);
        for (int i = 0; i < n; ++i)
        {
            const float l = ch[0][i], rr = ch[1][i];
            const float mid = 0.5f * (l + rr);
            float side = 0.5f * (l - rr);
            // декоррелированная копия середины: в сумме в моно она полностью вычитается
            float d = bassState.tick (bass, mid);
            for (int k = 0; k < 3; ++k)
            {
                const float z = ap[k][(size_t) apPos[k]];
                const float y = z - 0.6f * d;
                ap[k][(size_t) apPos[k]] = d + 0.6f * y;
                if (++apPos[k] >= (int) ap[k].size()) apPos[k] = 0;
                d = y;
            }
            side += sp.next() * 0.6f * d;
            if (cutOn) side = cutState.tick (cut, side);
            side *= w.next();
            const float rot = r.next();
            const float gl = std::cos ((rot + 1) * kPiF * 0.25f) * 1.41421356f;
            const float gr = std::sin ((rot + 1) * kPiF * 0.25f) * 1.41421356f;
            ch[0][i] = l + p.mix * ((mid + side) * gl - l);
            ch[1][i] = rr + p.mix * ((mid - side) * gr - rr);
        }
    }

private:
    double sr = 44100;
    std::vector<float> ap[3];
    int apPos[3] {};
    SvfCoeffs bass;
    SvfState cutState, bassState;
    Smooth w, r, sp;
};
} // namespace sad::dsp
