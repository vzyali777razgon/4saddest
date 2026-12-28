#pragma once
// Базовые кирпичики DSP. Здесь и во всей папке DSP нет JUCE: код проверяется отдельными тестами.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace sad::dsp
{
constexpr double kPiD = 3.14159265358979323846;
constexpr float  kPiF = 3.14159265358979f;

template <typename T> inline T clampv (T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g)  { return 20.0f * std::log10 (std::max (g, 1.0e-7f)); }
inline float onePoleCoef (float ms, double sr) { return ms <= 0.0f ? 1.0f : 1.0f - std::exp (-1.0f / (0.001f * ms * (float) sr)); }
inline float flushTiny (float v) { return std::abs (v) < 1.0e-20f ? 0.0f : v; }

// Плавный переход параметра без щелчков
struct Smooth
{
    float cur = 0.0f, target = 0.0f, coef = 1.0f;
    bool fresh = true;
    void prepare (float ms, double sr) { coef = onePoleCoef (ms, sr); fresh = true; }
    void set (float v) { target = v; if (fresh) { cur = v; fresh = false; } }
    void snap() { fresh = true; }
    float next() { cur += (target - cur) * coef; return cur; }
};

// Интерполяция Эрмита по кольцевому буферу (размер = степень двойки)
inline float readHermite (const float* b, int mask, double pos)
{
    const auto base = std::floor (pos);
    const int i0 = (int) ((long long) base & mask);
    const float f = (float) (pos - base);
    const float ym1 = b[(i0 - 1) & mask], y0 = b[i0], y1 = b[(i0 + 1) & mask], y2 = b[(i0 + 2) & mask];
    const float c1 = 0.5f * (y1 - ym1);
    const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
    const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
    return ((c3 * f + c2) * f + c1) * f + y0;
}

struct Ring
{
    std::vector<float> data;
    int mask = 0, wp = 0;
    void prepare (int minSize)
    {
        int n = 1;
        while (n < minSize) n <<= 1;
        data.assign ((size_t) n, 0.0f);
        mask = n - 1;
        wp = 0;
    }
    void clear() { std::fill (data.begin(), data.end(), 0.0f); wp = 0; }
    void push (float x) { data[(size_t) wp] = x; wp = (wp + 1) & mask; }
    // delay = 0 возвращает только что записанный сэмпл
    float read (double delay) const { return readHermite (data.data(), mask, (double) (wp - 1 + mask + 1) - delay); }
    float tap (int delay) const { return data[(size_t) ((wp - 1 - delay) & mask)]; }
};

struct DelayLine   // целочисленная задержка (компенсация латентности)
{
    std::vector<float> buf;
    int pos = 0;
    void prepare (int len) { buf.assign ((size_t) std::max (0, len), 0.0f); pos = 0; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); pos = 0; }
    float tick (float x)
    {
        if (buf.empty()) return x;
        const float y = buf[(size_t) pos];
        buf[(size_t) pos] = x;
        if (++pos >= (int) buf.size()) pos = 0;
        return y;
    }
};

//==============================================================================
// Фильтр TPT/SVF (Andy Simper): устойчив при быстрой модуляции, без выделения памяти.
struct SvfCoeffs
{
    enum Type { LowPass, HighPass, Bell, LowShelf, HighShelf, BandPass };
    float a1 = 1, a2 = 0, a3 = 0, m0 = 1, m1 = 0, m2 = 0, g = 0.1f, k = 1.0f;

    static SvfCoeffs make (Type type, double sr, float freq, float q, float gainDb = 0.0f)
    {
        SvfCoeffs c;
        const float A = std::pow (10.0f, gainDb / 40.0f);
        float g = std::tan (kPiF * clampv (freq, 10.0f, (float) sr * 0.47f) / (float) sr);
        float k = 1.0f / std::max (q, 0.05f);
        switch (type)
        {
            case LowPass:   c.m0 = 0; c.m1 = 0; c.m2 = 1; break;
            case HighPass:  c.m0 = 1; c.m1 = -k; c.m2 = -1; break;
            case BandPass:  c.m0 = 0; c.m1 = k; c.m2 = 0; break;
            case Bell:      k = 1.0f / (std::max (q, 0.05f) * A); c.m0 = 1; c.m1 = k * (A * A - 1); c.m2 = 0; break;
            case LowShelf:  g /= std::sqrt (A); c.m0 = 1; c.m1 = k * (A - 1); c.m2 = A * A - 1; break;
            case HighShelf: g *= std::sqrt (A); c.m0 = A * A; c.m1 = k * (1 - A) * A; c.m2 = 1 - A * A; break;
        }
        c.g = g; c.k = k;
        c.a1 = 1.0f / (1.0f + g * (g + k));
        c.a2 = g * c.a1;
        c.a3 = g * c.a2;
        return c;
    }

    // Модуль АЧХ на частоте f (для графиков)
    float magnitude (float f, double sr) const
    {
        const float w = std::tan (kPiF * clampv (f, 1.0f, (float) sr * 0.49f) / (float) sr) / g;   // s = jw
        const float dr = 1.0f - w * w, di = k * w;
        const float nr = m0 * dr + m2, ni = m0 * di + m1 * w;
        return std::sqrt ((nr * nr + ni * ni) / std::max (dr * dr + di * di, 1.0e-12f));
    }
};

struct SvfState
{
    float ic1 = 0, ic2 = 0;
    void clear() { ic1 = ic2 = 0; }
    float tick (const SvfCoeffs& c, float v0)
    {
        const float v3 = v0 - ic2;
        const float v1 = c.a1 * ic1 + c.a2 * v3;
        const float v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
        ic1 = flushTiny (2 * v1 - ic1);
        ic2 = flushTiny (2 * v2 - ic2);
        return c.m0 * v0 + c.m1 * v1 + c.m2 * v2;
    }
};

struct OnePoleLP
{
    float a = 1.0f, z = 0.0f;
    void set (float fc, double sr) { a = 1.0f - std::exp (-2.0f * kPiF * std::min (fc, (float) sr * 0.49f) / (float) sr); }
    float lp (float x) { z = flushTiny (z + a * (x - z)); return z; }
    float hp (float x) { return x - lp (x); }
    void clear() { z = 0.0f; }
};
} // namespace sad::dsp
