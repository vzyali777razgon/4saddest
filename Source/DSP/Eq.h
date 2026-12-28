#pragma once
// Параметрический эквалайзер на SVF: без выделения памяти, с плавным движением ручек.
#include "Common.h"

namespace sad::dsp
{
struct Eq
{
    static constexpr int kMaxBands = 6;
    struct Band { SvfCoeffs::Type type = SvfCoeffs::Bell; float freq = 1000, q = 0.707f, gain = 0; bool on = false; };

    void prepare (double s) { sr = s; smoothK = 1.0f - std::exp (-32.0f / (0.015f * (float) sr)); reset(); }
    void reset() { for (auto& b : st) for (auto& c : b) c.clear(); fresh = true; }

    void process (float* const* ch, int chs, int n, const std::array<Band, kMaxBands>& target)
    {
        chs = std::min (chs, 2);
        for (int pos = 0; pos < n; pos += 32)
        {
            const int len = std::min (32, n - pos);
            for (int k = 0; k < kMaxBands; ++k)
            {
                auto& b = cur[(size_t) k];
                const auto& t = target[(size_t) k];
                if (fresh) b = t;
                b.type = t.type; b.on = t.on;
                b.freq *= std::pow (t.freq / b.freq, smoothK);
                b.q += (t.q - b.q) * smoothK;
                b.gain += (t.gain - b.gain) * smoothK;
                if (! b.on) continue;
                const auto co = SvfCoeffs::make (b.type, sr, b.freq, b.q, b.gain);
                for (int c = 0; c < chs; ++c)
                    for (int i = 0; i < len; ++i) ch[c][pos + i] = st[k][c].tick (co, ch[c][pos + i]);
            }
            fresh = false;
        }
    }

private:
    double sr = 44100;
    float smoothK = 0.1f;
    bool fresh = true;
    std::array<Band, kMaxBands> cur {};
    SvfState st[kMaxBands][2];
};
} // namespace sad::dsp
