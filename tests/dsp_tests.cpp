// Проверки DSP без JUCE: g++ -O2 -std=c++17 tests/dsp_tests.cpp -o dsp_tests && ./dsp_tests
#include <cstdio>
#include <functional>
#include <random>
#include "../Source/DSP/Pitch.h"
#include "../Source/DSP/Dynamics.h"
#include "../Source/DSP/Color.h"
#include "../Source/DSP/Time.h"

using namespace sad::dsp;
static int failures = 0;
static const double SR = 48000.0;

static void check (bool ok, const char* name, double value)
{
    std::printf ("%s  %-58s %.4f\n", ok ? "PASS" : "FAIL", name, value);
    if (! ok) ++failures;
}
static std::vector<float> sine (double f, double amp, int n)
{
    std::vector<float> v ((size_t) n);
    for (int i = 0; i < n; ++i) v[(size_t) i] = (float) (amp * std::sin (2 * kPiD * f * i / SR));
    return v;
}
static std::vector<float> noise (double amp, int n)
{
    std::mt19937 r (7); std::uniform_real_distribution<float> u (-1, 1);
    std::vector<float> v ((size_t) n);
    for (auto& x : v) x = u (r) * (float) amp;
    return v;
}
static void run (std::vector<float>& l, std::vector<float>& r, const std::function<void (float* const*, int)>& fn)
{
    for (size_t p = 0; p < l.size(); p += 137)
    {
        float* io[2] = { l.data() + p, r.data() + p };
        fn (io, (int) std::min<size_t> (137, l.size() - p));
    }
}
static double peak (const std::vector<float>& v, size_t from = 0)
{
    double m = 0;
    for (size_t i = from; i < v.size(); ++i) m = std::max (m, (double) std::abs (v[i]));
    return m;
}
static double rms (const std::vector<float>& v, size_t a, size_t b)
{
    double e = 0;
    for (size_t i = a; i < b; ++i) e += (double) v[i] * v[i];
    return std::sqrt (e / (double) (b - a));
}
static double toneAt (const std::vector<float>& v, double f, size_t from, size_t len)
{
    double re = 0, im = 0, ws = 0;
    for (size_t i = 0; i < len; ++i)
    {
        const double w = 0.42 - 0.5 * std::cos (2 * kPiD * i / len) + 0.08 * std::cos (4 * kPiD * i / len);
        re += w * v[from + i] * std::cos (2 * kPiD * f * i / SR);
        im += w * v[from + i] * std::sin (2 * kPiD * f * i / SR);
        ws += w;
    }
    return 2 * std::sqrt (re * re + im * im) / ws;
}

int main()
{
    // ---- детектор высоты
    for (double f : { 70.0, 110.0, 220.0, 440.0, 880.0 })
    {
        PitchDetector d; d.prepare (SR);
        auto x = sine (f, 0.5, 24000);
        for (size_t i = 0; i < x.size(); ++i) x[i] += 0.5f * (float) std::sin (4 * kPiD * f * i / SR);
        for (float s : x) d.push (s);
        const double cents = d.voiced() ? std::abs (1200 * std::log2 (d.frequency() / f)) : 9999;
        char name[64]; std::snprintf (name, sizeof name, "detector %.0f Hz, error in cents", f);
        check (cents < 5, name, cents);
    }
    {
        PitchDetector d; d.prepare (SR);
        int voiced = 0, total = 0;
        for (float s : noise (0.3, 96000)) if (d.push (s)) { ++total; voiced += d.voiced(); }
        check (voiced < total / 20, "detector: white noise stays unvoiced (share voiced)", (double) voiced / total);
    }
    // ---- прозрачность обоих режимов при ratio = 1
    for (int studio = 0; studio < 2; ++studio)
    {
        PitchEngine e; e.prepare (SR);
        PitchEngine::Settings s; s.correct = false; s.studio = studio != 0;
        auto l = sine (196, 0.4, 48000), r = l; const auto in = l;
        run (l, r, [&] (float* const* io, int n) { e.process (io, 2, n, s); });
        const int lat = PitchEngine::latencyFor (SR, studio != 0);
        double err = 0;
        for (size_t i = 12000; i < l.size(); ++i) err = std::max (err, (double) std::abs (l[i] - in[i - (size_t) lat]));
        check (err < 0.002, studio ? "STUDIO is transparent at ratio 1 (max error)" : "LIVE is transparent at ratio 1 (max error)", err);
    }
    // ---- сдвиг высоты: точность обоих режимов
    for (int studio = 0; studio < 2; ++studio)
        for (float st : { -5.0f, 3.0f, 7.0f })
        {
            PitchEngine e; e.prepare (SR);
            PitchEngine::Settings s; s.correct = false; s.studio = studio != 0; s.transpose = st;
            std::vector<float> l (72000);
            for (size_t i = 0; i < l.size(); ++i)
                for (int h = 1; h <= 8; ++h) l[i] += (float) (0.25 / h * std::sin (2 * kPiD * 180.0 * h * i / SR));
            auto r = l;
            run (l, r, [&] (float* const* io, int n) { e.process (io, 2, n, s); });
            const double want = 180.0 * std::pow (2.0, st / 12.0);
            PitchDetector d; d.prepare (SR);
            for (size_t i = 24000; i < l.size(); ++i) d.push (l[i]);
            const double cents = d.voiced() ? std::abs (1200 * std::log2 (d.frequency() / want)) : 9999;
            char name[64]; std::snprintf (name, sizeof name, "%s shift %+.0f st, error in cents", studio ? "STUDIO" : "LIVE", st);
            check (cents < 12, name, cents);
        }
    // ---- форманты: в STUDIO тембр остаётся на месте при сдвиге вверх
    {
        auto centre = [] (const std::vector<float>& v)   // центр тяжести спектра 300..3000 Гц
        {
            double num = 0, den = 0;
            for (double f = 300; f <= 3000; f += 12.0) { const double a = toneAt (v, f, 30000, 16384); num += f * a * a; den += a * a; }
            return num / den;
        };
        std::vector<float> in (72000);
        for (size_t i = 0; i < in.size(); ++i)
            for (int h = 1; h <= 30; ++h)
            {
                const double f = 150.0 * h, amp = std::exp (-std::pow ((f - 900.0) / 280.0, 2.0)) + 0.02;
                in[i] += (float) (0.12 * amp * std::sin (2 * kPiD * f * i / SR + h * h));
            }
        double c[2];
        for (int studio = 0; studio < 2; ++studio)
        {
            PitchEngine e; e.prepare (SR);
            PitchEngine::Settings s; s.correct = false; s.studio = studio != 0; s.transpose = 7;
            auto l = in, r = in;
            run (l, r, [&] (float* const* io, int n) { e.process (io, 2, n, s); });
            c[studio] = centre (l);
        }
        const double src = centre (in);
        check (std::abs (c[1] / src - 1.0) < 0.12, "STUDIO keeps formants at +7 st (spectral centre ratio)", c[1] / src);
        check (c[0] / src > 1.2, "LIVE moves formants with pitch (classic character)", c[0] / src);
    }
    // ---- лимитер
    {
        Limiter lim; lim.prepare (SR);
        Limiter::P p; p.gainDb = 24; p.ceilingDb = -1;
        auto l = noise (0.9, 96000), r = sine (11025, 1.0, 96000);
        run (l, r, [&] (float* const* io, int n) { lim.process (io, 2, n, p); });
        check (std::max (peak (l), peak (r)) <= dbToGain (-1.0f) + 1.0e-5, "limiter keeps the ceiling (peak)", std::max (peak (l), peak (r)));
        Limiter lim2; lim2.prepare (SR); p.gainDb = 0;
        auto a = sine (500, 0.3, 24000), b = a; const auto in = a;
        run (a, b, [&] (float* const* io, int n) { lim2.process (io, 2, n, p); });
        const int lat = Limiter::latencyFor (SR);
        double err = 0;
        for (size_t i = 2000; i < a.size(); ++i) err = std::max (err, (double) std::abs (a[i] - in[i - (size_t) lat]));
        check (err < 1.0e-4, "limiter: quiet signal passes, delayed by reported latency", err);
    }
    // ---- компрессор
    {
        Compressor c; c.prepare (SR);
        Compressor::P p; p.threshDb = -20; p.ratio = 4; p.makeupDb = 0;
        auto l = sine (1000, 0.5, 48000), r = l;
        run (l, r, [&] (float* const* io, int n) { c.process (io, 2, n, p); });
        const double outDb = gainToDb ((float) peak (l, 24000));
        check (std::abs (outDb - (-20 + 14.0 / 4)) < 1.5, "compressor: -6 dB in, thr -20, 4:1 -> about -16.5 dB", outDb);
    }
    // ---- гейт
    {
        Gate g; g.prepare (SR);
        Gate::P p; p.threshDb = -40; p.reduceDb = 30;
        auto l = noise (0.002, 48000), r = l; const double before = rms (l, 24000, 48000);
        run (l, r, [&] (float* const* io, int n) { g.process (io, 2, n, p); });
        const double cut = gainToDb ((float) (rms (l, 24000, 48000) / before));
        check (cut < -20, "gate: quiet noise is reduced (dB)", cut);
    }
    // ---- де-эссер
    {
        DeEsser d; d.prepare (SR);
        DeEsser::P p; p.amount = 0.8f; p.freq = 5500;
        auto l = sine (8000, 0.4, 48000), r = l;
        run (l, r, [&] (float* const* io, int n) { d.process (io, 2, n, p); });
        const double cut = gainToDb ((float) (peak (l, 24000) / 0.4));
        check (cut < -7, "de-esser cuts a sibilant tone (dB)", cut);
        DeEsser d2; d2.prepare (SR);
        auto a = sine (300, 0.4, 48000), b = a;
        run (a, b, [&] (float* const* io, int n) { d2.process (io, 2, n, p); });
        const double keep = gainToDb ((float) (peak (a, 24000) / 0.4));
        check (std::abs (keep) < 0.3, "de-esser leaves low tone alone (dB)", keep);
    }
    // ---- сатурация: алиасинг и задержка
    {
        Saturator s; s.prepare (SR);
        Saturator::P p; p.driveDb = 24; p.mix = 1; p.tone = 1;
        auto l = sine (5000, 0.5, 48000), r = l;
        run (l, r, [&] (float* const* io, int n) { s.process (io, 2, n, p); });
        const double fund = toneAt (l, 5000, 16000, 16384);
        const double alias = toneAt (l, 48000 - 25000, 16000, 16384);   // 5-я гармоника, отражённая в 23 кГц
        const double alias2 = toneAt (l, 48000 - 35000, 16000, 16384);  // 7-я -> 13 кГц
        check (gainToDb ((float) (alias2 / fund)) < -55, "saturator: 7th harmonic alias at 13 kHz (dB rel.)", gainToDb ((float) (alias2 / fund)));
        (void) alias;
        Saturator s2; s2.prepare (SR);
        p.mix = 0;
        auto a = noise (0.3, 8000), b = a; const auto in = a;
        run (a, b, [&] (float* const* io, int n) { s2.process (io, 2, n, p); });
        double err = 0;
        for (size_t i = 1000; i < a.size(); ++i) err = std::max (err, (double) std::abs (a[i] - in[i - Saturator::kLatency]));
        check (err < 1.0e-5, "saturator: dry path delayed by reported latency", err);
        Saturator s3; s3.prepare (SR);
        p.mix = 1; p.driveDb = 0; p.type = 2;
        auto c = sine (1000, 0.05, 48000), e = c; const auto cin = c;
        run (c, e, [&] (float* const* io, int n) { s3.process (io, 2, n, p); });
        double err3 = 0;
        for (size_t i = 24000; i < c.size(); ++i) err3 = std::max (err3, (double) std::abs (c[i] - cin[i - Saturator::kLatency]));
        check (err3 < 0.002, "saturator: wet path aligned with dry (max error)", err3);
    }
    // ---- дилей
    {
        Delay d; d.prepare (SR);
        Delay::P p; p.timeMs = 100; p.mix = 1; p.feedback = 0; p.loCut = 20; p.hiCut = 20000;
        std::vector<float> l (12000, 0.0f), r; l[10] = 0.5f; r = l;
        run (l, r, [&] (float* const* io, int n) { d.process (io, 2, n, p); });
        size_t best = 100;
        for (size_t i = 100; i < l.size(); ++i) if (std::abs (l[i]) > std::abs (l[best])) best = i;
        check (std::abs ((int) best - 10 - 4800) <= 2, "delay: echo position in samples (4800 expected)", (double) best - 10);
    }
    // ---- ревер: хвост затухает и не взрывается
    for (int type = 0; type < 4; ++type)
    {
        Reverb v; v.prepare (SR);
        Reverb::P p; p.type = type; p.decay = 1; p.size = 1; p.mix = 1;
        std::vector<float> l (48000 * 12, 0.0f), r;
        const auto burst = noise (0.5, 4800);
        std::copy (burst.begin(), burst.end(), l.begin()); r = l;
        run (l, r, [&] (float* const* io, int n) { v.process (io, 2, n, p); });
        const double early = rms (l, 9600, 19200), late = rms (l, l.size() - 9600, l.size());
        char name[64]; std::snprintf (name, sizeof name, "reverb type %d: tail decays, stays bounded (late/early)", type);
        check (peak (l) < 4 && late < early * 0.2, name, late / early);
    }
    // ---- модуляции, даблер, стерео: без NaN и разгона
    {
        ModDelay m; Phaser ph; Doubler db; Stereo st;
        m.prepare (SR); ph.prepare (SR); db.prepare (SR); st.prepare (SR);
        ModDelay::P mp; mp.feedback = 0.9f; mp.depthMs = 2; mp.baseMs = 2.6f; mp.mix = 1;
        Phaser::P pp; pp.feedback = 0.9f; pp.mix = 1;
        Doubler::P dp; dp.voices = 4; dp.mix = 1;
        auto l = noise (0.3, 96000), r = l;
        run (l, r, [&] (float* const* io, int n) { m.process (io, 2, n, mp); ph.process (io, 2, n, pp); db.process (io, 2, n, dp); });
        check (std::isfinite (peak (l)) && peak (l) < 40, "modulation chain stays finite (peak)", peak (l));
        Stereo::P sp; sp.spread = 1; sp.width = 1.5f;
        auto a = sine (600, 0.4, 24000), b = a; const auto in = a;
        run (a, b, [&] (float* const* io, int n) { st.process (io, 2, n, sp); });
        double side = 0, monoErr = 0;
        for (size_t i = 4000; i < a.size(); ++i) { side = std::max (side, (double) std::abs (a[i] - b[i])); monoErr = std::max (monoErr, (double) std::abs (0.5f * (a[i] + b[i]) - in[i])); }
        check (side > 0.05, "stereo spread widens a mono voice (L-R peak)", side);
        check (monoErr < 1.0e-4, "stereo spread is mono compatible (error)", monoErr);
    }
    // ---- частоты дискретизации
    for (double sr : { 44100.0, 88200.0, 96000.0, 192000.0 })
    {
        PitchDetector d; d.prepare (sr);
        for (int i = 0; i < (int) (sr * 0.3); ++i) d.push ((float) (0.4 * std::sin (2 * kPiD * 233.0 * i / sr) + 0.2 * std::sin (4 * kPiD * 233.0 * i / sr)));
        const double cents = d.voiced() ? std::abs (1200 * std::log2 (d.frequency() / 233.0)) : 9999;
        char name[64]; std::snprintf (name, sizeof name, "detector at %.0f Hz sample rate, cents", sr);
        check (cents < 6, name, cents);
    }
    std::printf ("\n%s (%d failed)\n", failures ? "TESTS FAILED" : "ALL TESTS PASSED", failures);
    return failures ? 1 : 0;
}
