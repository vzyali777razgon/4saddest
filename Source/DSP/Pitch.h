#pragma once
// Всё для SadTune и SadPitch: детектор высоты, логика нот и два сдвигателя.
#include "Common.h"

namespace sad::dsp
{
//==============================================================================
// Детектор высоты: YIN на децимированном сигнале (~22 кГц) + уточнение периода на полной частоте.
class PitchDetector
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        dec = std::max (1, (int) std::lround (sr / 22050.0));
        rate = sr / dec;
        const float fc = (float) std::min (1900.0, rate * 0.4);
        lpA = SvfCoeffs::make (SvfCoeffs::LowPass, sr, fc, 0.54f);
        lpB = SvfCoeffs::make (SvfCoeffs::LowPass, sr, fc, 1.31f);
        hpC = SvfCoeffs::make (SvfCoeffs::HighPass, sr, 55.0f, 0.707f);
        const int lagCap = (int) std::ceil (rate / 55.0) + 4;
        ring.prepare (lagCap * 3 + 1024);
        full.prepare ((int) (sr * 0.12) + 4096);
        scratch.assign ((size_t) lagCap * 3 + 1024, 0.0f);
        cmnd.assign ((size_t) lagCap + 4, 1.0f);
        hop = std::max (16, (int) std::lround (rate * 0.004));
        setRange (65.0f, 1100.0f);
        reset();
    }

    void setRange (float lo, float hi)
    {
        if (lo == fmin && hi == fmax) return;
        fmin = lo; fmax = hi;
        minLag = std::max (6, (int) std::floor (rate / fmax));
        maxLag = std::min ((int) cmnd.size() - 3, (int) std::ceil (rate / fmin) + 1);
        win = std::max (maxLag, (int) (rate * 0.018));
    }

    void reset()
    {
        lp1.clear(); lp2.clear(); hp1.clear(); ring.clear(); full.clear();
        decCount = sinceHop = 0;
        total = 0; f0 = 0; isVoiced = false; goodRun = badRun = octRun = nHist = 0; rmsNow = 0; clarityNow = 0;
    }

    float frequency() const { return isVoiced ? f0 : 0.0f; }
    bool  voiced() const    { return isVoiced; }
    float level() const     { return rmsNow; }
    float clarity() const   { return clarityNow; }
    int   hopSamples() const { return hop * dec; }

    // true, когда появилась новая оценка (каждые ~4 мс)
    bool push (float x)
    {
        full.push (x);
        const float y = lp2.tick (lpB, lp1.tick (lpA, hp1.tick (hpC, x)));
        if (++decCount < dec) return false;
        decCount = 0;
        ring.push (y);
        ++total;
        if (++sinceHop < hop) return false;
        sinceHop = 0;
        if (total < win + maxLag) return false;
        analyse();
        return true;
    }

private:
    void analyse()
    {
        const int n = win + maxLag;
        for (int i = 0; i < n; ++i) scratch[(size_t) i] = ring.tap (n - 1 - i);

        double e = 0;
        for (int i = n - win; i < n; ++i) e += (double) scratch[(size_t) i] * scratch[(size_t) i];
        rmsNow = (float) std::sqrt (e / win);

        float found = 0.0f, clarityFound = 0.0f;
        if (rmsNow > 0.0015f)
        {
            double run = 0;
            cmnd[0] = 1.0f;
            for (int tau = 1; tau <= maxLag; ++tau)
            {
                // самые свежие win сэмплов против тех же, сдвинутых назад на tau
                const float* x = scratch.data() + (n - win);
                const float* y = x - tau;
                float s = 0.0f;
                for (int j = 0; j < win; ++j) { const float d = x[j] - y[j]; s += d * d; }
                run += s;
                cmnd[(size_t) tau] = run > 0 ? (float) (s * tau / run) : 1.0f;
            }

            int cand[16]; int nc = 0;
            for (int tau = minLag; tau < maxLag && nc < 16; ++tau)
                if (cmnd[(size_t) tau] < 0.45f && cmnd[(size_t) tau] <= cmnd[(size_t) tau - 1]
                    && cmnd[(size_t) tau] < cmnd[(size_t) tau + 1])
                    cand[nc++] = tau;

            if (nc > 0)
            {
                int best = cand[0];
                for (int i = 1; i < nc; ++i) if (cmnd[(size_t) cand[i]] < cmnd[(size_t) best]) best = cand[i];
                // самый короткий период, почти не уступающий лучшему (защита от суб-октавы)
                const float limit = std::max (0.12f, cmnd[(size_t) best] + 0.07f);
                int est = best;
                for (int i = 0; i < nc; ++i) if (cmnd[(size_t) cand[i]] <= limit) { est = cand[i]; break; }

                // непрерывность: внезапную октаву принимаем только после нескольких подтверждений
                if (isVoiced && f0 > 0)
                {
                    const float jump = std::abs (std::log2 ((float) (rate / est) / f0));
                    if (jump > 0.6f)
                    {
                        int near = -1; float nd = 0.2f;
                        for (int i = 0; i < nc; ++i)
                        {
                            const float d = std::abs (std::log2 ((float) (rate / cand[i]) / f0));
                            if (d < nd) { nd = d; near = cand[i]; }
                        }
                        if (near >= 0 && cmnd[(size_t) near] < cmnd[(size_t) est] + 0.12f && ++octRun < 6) est = near;
                        else if (near < 0 && ++octRun < 2) est = -1;
                    }
                    else octRun = 0;
                }

                if (est > 1)
                {
                    clarityFound = 1.0f - cmnd[(size_t) est];
                    found = refine (est);
                }
            }
        }
        clarityNow = clarityFound;

        const bool good = found > fmin * 0.94f && found < fmax * 1.06f
                          && clarityFound > (isVoiced ? 0.55f : 0.68f);
        if (good)
        {
            badRun = 0;
            ++goodRun;
            const float lf = std::log2 (found);
            if (isVoiced && std::abs (lf - hist[0]) > 0.3f) nHist = 0;       // новая нота: без старой истории
            hist[2] = hist[1]; hist[1] = hist[0]; hist[0] = lf;
            nHist = std::min (3, nHist + 1);
            float med = lf;
            if (nHist == 3)
                med = hist[0] + hist[1] + hist[2] - std::min ({ hist[0], hist[1], hist[2] })
                                                  - std::max ({ hist[0], hist[1], hist[2] });
            f0 = std::pow (2.0f, med);
            if (goodRun >= 2) isVoiced = true;
        }
        else
        {
            goodRun = 0;
            if (++badRun >= 3) { isVoiced = false; nHist = 0; octRun = 0; }
        }
    }

    // Период на полной частоте дискретизации с параболической интерполяцией
    float refine (int lag)
    {
        const float a = cmnd[(size_t) lag - 1], b = cmnd[(size_t) lag], c = cmnd[(size_t) lag + 1];
        const float den = a - 2 * b + c;
        const float frac = std::abs (den) > 1.0e-9f ? clampv (0.5f * (a - c) / den, -0.5f, 0.5f) : 0.0f;
        const float coarse = (lag + frac) * dec;
        if (dec == 1) return (float) (sr / coarse);

        const int centre = (int) std::lround (coarse), W = std::min ((int) (sr * 0.02), std::max (256, centre * 2));
        std::array<float, 17> d {};
        const int R = std::min (8, dec + 1);
        int best = -1;
        for (int i = 0; i <= 2 * R; ++i)
        {
            const int tau = centre + i - R;
            if (tau < 2) { d[(size_t) i] = 1.0e30f; continue; }
            float s = 0;
            for (int j = 0; j < W; ++j) { const float x = full.tap (j) - full.tap (j + tau); s += x * x; }
            d[(size_t) i] = s;
            if (best < 0 || s < d[(size_t) best]) best = i;
        }
        if (best <= 0 || best >= 2 * R) return (float) (sr / coarse);
        const float a2 = d[(size_t) best - 1], b2 = d[(size_t) best], c2 = d[(size_t) best + 1];
        const float den2 = a2 - 2 * b2 + c2;
        const float f2 = std::abs (den2) > 1.0e-12f ? clampv (0.5f * (a2 - c2) / den2, -0.5f, 0.5f) : 0.0f;
        const float fine = centre + best - R + f2;
        // уточнение принимаем, только если оно согласуется с грубой оценкой
        return (float) (sr / (std::abs (fine - coarse) < dec * 1.5f ? fine : coarse));
    }

    double sr = 44100, rate = 22050;
    int dec = 2, hop = 88, minLag = 20, maxLag = 340, win = 400, decCount = 0, sinceHop = 0;
    long long total = 0;
    float fmin = 0, fmax = 0, f0 = 0, rmsNow = 0, clarityNow = 0, hist[3] = { 0, 0, 0 };
    int goodRun = 0, badRun = 0, octRun = 0, nHist = 0;
    bool isVoiced = false;
    SvfCoeffs lpA, lpB, hpC;
    SvfState lp1, lp2, hp1;
    Ring ring, full;
    std::vector<float> scratch, cmnd;
};

//==============================================================================
// Музыкальная логика: в какую ноту тянуть и как быстро.
struct CorrectorSettings
{
    int   mask = 0xFFF;          // бит 0 = C ... бит 11 = B (абсолютные ноты)
    float speedMs = 20.0f;       // 0 = мгновенно ("робот")
    float amount = 1.0f;         // 0..1
    float humanize = 0.0f;       // 0..1: на долгих нотах подтяжка медленнее
    float vibrato = 0.0f;        // 0..1: сколько своего вибрато сохранить
    float flex = 0.0f;           // 0..1: не трогать то, что далеко от ноты (подъезды)
};

class NoteCorrector
{
public:
    void reset() { note = -1000; pending = -1000; pendingRun = 0; shift = 0; slow = 0; age = 0; active = false; }

    int target() const { return active ? note : -1; }

    // midi: высота голоса в полутонах; возвращает поправку в полутонах
    float update (float midi, bool voiced, float dt, const CorrectorSettings& s)
    {
        if (! voiced)
        {
            active = false;
            shift *= std::exp (-dt / 0.03f);
            return shift;
        }
        if (! active) { active = true; slow = midi; age = 0; note = -1000; pendingRun = 0; }

        const int cand = nearestAllowed (midi, s.mask);
        if (note < -999 || ! allowed (note, s.mask)) { note = cand; age = 0; slow = midi; }
        else if (cand != note && std::abs (midi - (float) cand) + 0.16f < std::abs (midi - (float) note))
        {
            if (cand == pending) ++pendingRun; else { pending = cand; pendingRun = 1; }
            if (pendingRun >= 2 || std::abs (midi - (float) note) > 1.2f) { note = cand; age = 0; slow = midi; pendingRun = 0; }
        }
        else pendingRun = 0;

        age += dt;
        slow += (midi - slow) * (1.0f - std::exp (-dt / 0.11f));

        const float toNote = (float) note - midi, slowToNote = (float) note - slow;
        float corr = toNote + (slowToNote - toNote) * s.vibrato;

        if (s.flex > 0.001f)
        {
            const float th = 0.6f - 0.52f * s.flex;
            const float t = clampv ((std::abs (slowToNote) - th) / 0.25f, 0.0f, 1.0f);
            corr *= 1.0f - t * t * (3 - 2 * t);
        }

        const float sustain = clampv ((age - 0.18f) / 0.3f, 0.0f, 1.0f);
        const float tau = 0.001f * (s.speedMs + s.humanize * sustain * 260.0f);
        const float a = tau <= 0.0005f ? 1.0f : 1.0f - std::exp (-dt / tau);
        shift += (corr * s.amount - shift) * a;
        return shift;
    }

    static int nearestAllowed (float midi, int mask)
    {
        if ((mask & 0xFFF) == 0) mask = 0xFFF;
        int best = (int) std::lround (midi);
        float bd = 1.0e9f;
        for (int n = (int) std::floor (midi) - 12; n <= (int) std::ceil (midi) + 12; ++n)
            if (allowed (n, mask) && std::abs (n - midi) < bd) { bd = std::abs (n - midi); best = n; }
        return best;
    }
    static bool allowed (int n, int mask) { return (mask & 0xFFF) == 0 || ((mask >> (((n % 12) + 12) % 12)) & 1) != 0; }

private:
    int note = -1000, pending = -1000, pendingRun = 0;
    float shift = 0, slow = 0, age = 0;
    bool active = false;
};

//==============================================================================
// Режим LIVE: чтение с переменной скоростью + склейки по периоду. Задержка 9 мс,
// классический "автотюновый" характер.
class LiveShifter
{
public:
    static int latencyFor (double sr) { return (int) std::lround (0.009 * sr); }

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        d0 = latencyFor (sr);
        const int need = (int) (sr * 0.1) + 64;
        for (auto& r : buf) r.prepare (need);
        mono.prepare (need);
        seg.assign ((size_t) (sr * 0.012) + 8, 0.0f);
        reset();
    }

    void reset()
    {
        for (auto& r : buf) r.clear();
        mono.clear();
        dA = dB = d0; xf = 1.0f; xfInc = 0.01f;
    }

    // frame: сэмплы каналов на входе, на выходе сдвинутые; period в сэмплах
    void tick (float* frame, int chs, float ratio, double period, bool voiced)
    {
        float m = 0;
        for (int c = 0; c < chs; ++c) { buf[c].push (frame[c]); m += frame[c]; }
        mono.push (m / (float) chs);

        const double step = 1.0 - (double) ratio;
        dA += step; dB += step;
        const double T = clampv (period, sr / 1200.0, sr / 60.0);

        if (voiced)
        {
            if (xf >= 1.0f)
            {
                if (dA - d0 < -0.5 * T)     splice (T, T);
                else if (dA - d0 > 0.5 * T) splice (-T, T);
            }
        }
        else if (std::abs ((double) ratio - 1.0) < 0.002)
        {
            const double back = clampv (d0 - dA, -0.012, 0.012);   // незаметно вернуться к центру
            dA += back; dB += back;
        }
        else if (std::abs (dA - d0) > 0.006 * sr && xf >= 1.0f)
            splice (d0 - dA, T);

        dA = clampv (dA, 2.0, d0 + 0.05 * sr);
        dB = clampv (dB, 2.0, d0 + 0.05 * sr);

        const float w = xf >= 1.0f ? 1.0f : 0.5f - 0.5f * std::cos (kPiF * xf);
        for (int c = 0; c < chs; ++c)
        {
            float y = buf[c].read (dA);
            if (w < 1.0f) { const float old = buf[c].read (dB); y = old + (y - old) * w; }
            frame[c] = y;
        }
        if (xf < 1.0f) xf += xfInc;
    }

private:
    // Прыжок на период. Точку стыка подбираем корреляцией с тем, что только что играло.
    void splice (double delta, double T)
    {
        const int W = std::min ((int) seg.size() - 1, (int) clampv (0.8 * T, 48.0, 0.012 * sr));
        const int from = (int) std::lround (dA);
        const int to = (int) std::lround (dA + delta);
        const int K = (int) (0.18 * T);
        const int stride = std::max (1, (int) (sr / 48000.0));

        double ea = 0;
        for (int j = 0; j < W; j += stride) { seg[(size_t) j] = mono.tap (from + j); ea += (double) seg[(size_t) j] * seg[(size_t) j]; }

        int bestK = 0; double best = -1.0e30;
        for (int k = -K; k <= K; ++k)
        {
            const int cand = to + k;
            if (cand < 4 || cand + W >= mono.mask) continue;
            double ab = 0, eb = 0;
            for (int j = 0; j < W; j += stride)
            {
                const double v = mono.tap (cand + j);
                ab += seg[(size_t) j] * v; eb += v * v;
            }
            const double score = ab / std::sqrt (ea * eb + 1.0e-12);
            if (score > best) { best = score; bestK = k; }
        }

        dB = dA;
        dA = std::max (2.0, dA + delta + bestK);
        xf = 0.0f;
        xfInc = 1.0f / (float) clampv (0.5 * T, 32.0, 0.0045 * sr);
    }

    double sr = 44100, d0 = 400, dA = 400, dB = 400;
    float xf = 1.0f, xfInc = 0.01f;
    Ring buf[2], mono;
    std::vector<float> seg;
};

//==============================================================================
// Режим STUDIO: TD-PSOLA. Форманты (тембр) остаются на месте и могут сдвигаться отдельно.
class PsolaShifter
{
public:
    static int latencyFor (double sr) { return (int) std::lround (0.028 * sr); }

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        lat = latencyFor (sr);
        int n = 1;
        while (n < (int) (sr * 0.2)) n <<= 1;
        mask = n - 1;
        for (auto& v : in)  v.assign ((size_t) n, 0.0f);
        for (auto& v : out) v.assign ((size_t) n, 0.0f);
        mono.assign ((size_t) n, 0.0f);
        wsum.assign ((size_t) n, 0.0f);
        reset();
    }

    void reset()
    {
        for (auto& v : in)  std::fill (v.begin(), v.end(), 0.0f);
        for (auto& v : out) std::fill (v.begin(), v.end(), 0.0f);
        std::fill (mono.begin(), mono.end(), 0.0f);
        std::fill (wsum.begin(), wsum.end(), 0.0f);
        now = 0; head = 0; count = 0; synth = 0;
    }

    void tick (float* frame, int chs, float ratio, double period, bool voiced, float formant)
    {
        const int w = (int) (now & mask);
        float m = 0;
        for (int c = 0; c < chs; ++c) { in[c][(size_t) w] = frame[c]; m += frame[c]; }
        mono[(size_t) w] = m / (float) chs;

        addMarks (period, voiced);

        const double deadline = (double) (now - lat);
        int guard = 0;
        while (count > 0 && guard++ < 8)
        {
            const Mark* mk = nearest (synth);
            if (mk == nullptr) break;
            const float f = mk->voiced ? formant : 1.0f;
            const double half = mk->period / (double) f;
            if (synth - half > deadline) break;

            const bool neutral = ! mk->voiced || (std::abs (ratio - 1.0f) < 0.002f && std::abs (f - 1.0f) < 0.002f);
            if (neutral && std::abs ((double) mk->pos - synth) < 0.6 * mk->period)
                synth = (double) mk->pos;   // без коррекции гранулы ложатся ровно на свои места

            grain (*mk, synth, half, f, chs);
            // шаг берём из той же оценки, что и ratio: тогда выходная высота точно равна целевой
            synth += std::max (8.0, mk->voiced ? clampv (period, sr / 1200.0, sr / 65.0) / (double) ratio : mk->period);
        }

        const long long t = now - lat;
        for (int c = 0; c < chs; ++c)
        {
            float y = 0;
            if (t >= 0)
            {
                const size_t i = (size_t) (t & mask);
                y = out[c][i] / std::max (wsum[i], 0.5f);
                out[c][i] = 0;
            }
            frame[c] = y;
        }
        if (t >= 0) wsum[(size_t) (t & mask)] = 0;
        ++now;
    }

private:
    struct Mark { long long pos; double period; bool voiced; };
    static constexpr int kMarks = 256;

    const Mark* nearest (double s) const
    {
        const Mark* best = nullptr;
        double bd = 1.0e18;
        for (int i = 0; i < count; ++i)
        {
            const Mark& m = marks[(size_t) ((head - 1 - i + kMarks) % kMarks)];
            const double d = std::abs ((double) m.pos - s);
            if (d < bd) { bd = d; best = &m; }
            else if ((double) m.pos < s) break;
        }
        return best;
    }

    void push (Mark m)
    {
        marks[(size_t) head] = m;
        head = (head + 1) % kMarks;
        count = std::min (kMarks, count + 1);
    }

    void addMarks (double period, bool voiced)
    {
        const double T = voiced ? clampv (period, sr / 1200.0, sr / 65.0) : sr * 0.005;
        if (count == 0) { push ({ 0, T, false }); return; }

        for (int guard = 0; guard < 4; ++guard)
        {
            const Mark last = marks[(size_t) ((head - 1 + kMarks) % kMarks)];
            const long long expected = last.pos + (long long) std::llround (T);
            const int R = voiced ? (int) (0.14 * T) : 0;
            if (expected + R + (long long) T + 2 > now) return;

            long long pos = expected;
            if (voiced && last.voiced)
            {
                const int half = (int) (0.6 * T);
                const int stride = std::max (1, (int) (sr / 48000.0));
                double best = -1.0e30;
                for (int d = -R; d <= R; ++d)
                {
                    double ab = 0, bb = 1.0e-12;
                    for (int i = -half; i <= half; i += stride)
                    {
                        const double a = mono[(size_t) ((last.pos + i) & mask)];
                        const double b = mono[(size_t) ((expected + d + i) & mask)];
                        ab += a * b; bb += b * b;
                    }
                    const double score = ab / std::sqrt (bb) - std::abs (d) * 1.0e-6;
                    if (score > best) { best = score; pos = expected + d; }
                }
            }
            else if (voiced)
            {
                float peak = -1;   // начало голоса: метку ставим на пик волны
                for (int d = -R; d <= R; ++d)
                {
                    const float v = std::abs (mono[(size_t) ((expected + d) & mask)]);
                    if (v > peak) { peak = v; pos = expected + d; }
                }
            }
            push ({ pos, T, voiced });
        }
    }

    void grain (const Mark& m, double s, double half, float f, int chs)
    {
        long long j0 = (long long) std::ceil (s - half);
        const long long j1 = (long long) std::floor (s + half);
        j0 = std::max (j0, std::max (0LL, now - lat));
        const double step = kPiD / half;
        for (long long j = j0; j <= j1; ++j)
        {
            const double i = (double) j - s;
            const float w = 0.5f + 0.5f * (float) std::cos (step * i);
            double src = (double) m.pos + i * f;
            if (src > (double) (now - 2)) continue;
            if (src < 0) continue;
            const size_t o = (size_t) (j & mask);
            for (int c = 0; c < chs; ++c) out[c][o] += w * readHermite (in[c].data(), mask, src);
            wsum[o] += w;
        }
    }

    double sr = 44100, synth = 0;
    int lat = 1200, mask = 0, head = 0, count = 0;
    long long now = 0;
    std::array<Mark, kMarks> marks {};
    std::vector<float> in[2], out[2], mono, wsum;
};

//==============================================================================
// Общий движок: детектор + логика + выбранный сдвигатель.
class PitchEngine
{
public:
    struct Settings
    {
        CorrectorSettings corr;
        bool  correct = true;        // false: обычный сдвиг (SadPitch)
        bool  studio = false;
        float transpose = 0.0f;      // полутоны
        float formant = 0.0f;        // полутоны (только STUDIO)
        float mix = 1.0f;
        float refHz = 440.0f;
        int   voice = 0;             // 0 авто, 1 низкий, 2 средний, 3 высокий
    };

    // что показывать на экране
    float uiMidi = 0.0f, uiOut = 0.0f;
    int   uiTarget = -1;

    static int latencyFor (double sr, bool studio)
    {
        return studio ? PsolaShifter::latencyFor (sr) : LiveShifter::latencyFor (sr);
    }

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        det.prepare (sr);
        live.prepare (sr);
        psola.prepare (sr);
        for (auto& d : dry) d.prepare (PsolaShifter::latencyFor (sr) + 4);
        reset();
    }

    void reset()
    {
        det.reset(); live.reset(); psola.reset(); corr.reset();
        for (auto& d : dry) d.clear();
        period = sr * 0.01; semis = 0; semisSm = 0; uiMidi = uiOut = 0; uiTarget = -1; lastStudio = false; dryPos = 0;
    }

    void process (float* const* io, int chs, int n, const Settings& s)
    {
        static const float lo[4] = { 65, 65, 100, 180 }, hi[4] = { 1100, 420, 750, 1200 };
        const int v = clampv (s.voice, 0, 3);
        det.setRange (lo[v], hi[v]);
        chs = std::min (chs, 2);

        if (s.studio != lastStudio)
        {
            live.reset(); psola.reset();
            for (auto& d : dry) d.clear();
            lastStudio = s.studio;
        }
        const int lat = latencyFor (sr, s.studio);
        const float smooth = onePoleCoef (1.2f, sr);
        const float formant = std::pow (2.0f, s.formant / 12.0f);

        for (int i = 0; i < n; ++i)
        {
            float mono = 0, frame[2] = { 0, 0 }, clean[2] = { 0, 0 };
            for (int c = 0; c < chs; ++c) { frame[c] = io[c][i]; mono += frame[c]; }
            mono /= (float) chs;

            if (det.push (mono))
            {
                const float f = det.frequency();
                const bool voiced = det.voiced() && f > 0;
                const float dt = (float) det.hopSamples() / (float) sr;
                float midi = 0, shift = 0;
                if (voiced) { midi = 69.0f + 12.0f * std::log2 (f / s.refHz); period = sr / f; }
                if (s.correct) shift = corr.update (midi, voiced, dt, s.corr);
                semis = shift + s.transpose;
                uiMidi = voiced ? midi : 0.0f;
                uiTarget = (voiced && s.correct) ? corr.target() : -1;
                uiOut = voiced ? midi + semis : 0.0f;
            }
            const float wanted = s.correct ? semis : s.transpose;
            semisSm += (wanted - semisSm) * smooth;
            float ratio = clampv (std::pow (2.0f, semisSm / 12.0f), 0.25f, 4.0f);
            if (std::abs (ratio - 1.0f) < 1.0e-5f) ratio = 1.0f;

            // сухой сигнал, задержанный ровно на латентность (для Mix)
            for (int c = 0; c < chs; ++c)
            {
                dry[c].data[(size_t) (dryPos & dry[c].mask())] = frame[c];
                clean[c] = dry[c].data[(size_t) ((dryPos - lat) & dry[c].mask())];
            }
            ++dryPos;

            if (s.studio) psola.tick (frame, chs, ratio, period, det.voiced(), formant);
            else          live.tick (frame, chs, ratio, period, det.voiced());

            for (int c = 0; c < chs; ++c) io[c][i] = clean[c] + (frame[c] - clean[c]) * s.mix;
        }
    }

private:
    struct Dry
    {
        std::vector<float> data;
        void prepare (int minSize) { int n = 1; while (n < minSize) n <<= 1; data.assign ((size_t) n, 0.0f); }
        void clear() { std::fill (data.begin(), data.end(), 0.0f); }
        int mask() const { return (int) data.size() - 1; }
    };

    double sr = 44100, period = 441;
    float semis = 0, semisSm = 0;
    int dryPos = 0;
    bool lastStudio = false;
    PitchDetector det;
    NoteCorrector corr;
    LiveShifter live;
    PsolaShifter psola;
    Dry dry[2];
};
} // namespace sad::dsp
