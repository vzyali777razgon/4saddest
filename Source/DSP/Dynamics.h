#pragma once
// Гейт, компрессор, де-эссер, лимитер.
#include "Common.h"

namespace sad::dsp
{
//==============================================================================
struct Gate
{
    struct P { float threshDb = -55, reduceDb = 20, attackMs = 1.5f, releaseMs = 150, holdMs = 45, hysteresisDb = 4; };
    float meterInDb = -90, meterCutDb = 0;

    void prepare (double s) { sr = s; hp = SvfCoeffs::make (SvfCoeffs::HighPass, sr, 100.0f, 0.707f); reset(); }
    void reset() { env = 0; gain = 1; hold = 0; open = true; for (auto& f : sc) f.clear(); }

    void process (float* const* ch, int chs, int n, const P& p)
    {
        const float aEnv = onePoleCoef (0.6f, sr), rEnv = onePoleCoef (35.0f, sr);
        const float aG = onePoleCoef (p.attackMs, sr), rG = onePoleCoef (p.releaseMs, sr);
        const int holdLen = (int) (p.holdMs * 0.001 * sr);
        float peak = 0, cutMax = 0;
        for (int i = 0; i < n; ++i)
        {
            float lvl = 0;
            for (int c = 0; c < std::min (chs, 2); ++c) lvl = std::max (lvl, std::abs (sc[c].tick (hp, ch[c][i])));
            env = flushTiny (env + (lvl > env ? aEnv : rEnv) * (lvl - env));
            peak = std::max (peak, env);
            const float db = gainToDb (env);
            // гистерезис 4 дБ и удержание: гейт не дребезжит на хвостах слов
            if (db > p.threshDb)             { open = true; hold = holdLen; }
            else if (db < p.threshDb - p.hysteresisDb) { if (hold > 0) --hold; else open = false; }
            const float cut = open ? 0.0f : std::min (p.reduceDb, (p.threshDb - db) * 2.0f);
            const float target = dbToGain (-std::max (0.0f, cut));
            gain += (target - gain) * (target > gain ? aG : rG);
            cutMax = std::max (cutMax, -gainToDb (gain));
            for (int c = 0; c < chs; ++c) ch[c][i] *= gain;
        }
        meterInDb = gainToDb (peak);
        meterCutDb = cutMax;
    }

private:
    double sr = 44100;
    float env = 0, gain = 1;
    int hold = 0;
    bool open = true;
    SvfCoeffs hp;
    SvfState sc[2];
};

//==============================================================================
struct Compressor
{
    struct P { int mode = 0; float threshDb = -18, ratio = 3, attackMs = 8, releaseMs = 120, makeupDb = 3, mix = 1; };
    float meterGr = 0, meterInDb = -90;

    void prepare (double s)
    {
        sr = s;
        hp = SvfCoeffs::make (SvfCoeffs::HighPass, sr, 90.0f, 0.707f);
        make.prepare (20, sr); wet.prepare (20, sr);
        reset();
    }
    void reset() { gr = slow = rms = 0; for (auto& f : sc) f.clear(); make.snap(); wet.snap(); }

    static float curve (float inDb, float thr, float ratio, float knee)   // сколько дБ снять
    {
        const float over = inDb - thr, slope = 1.0f - 1.0f / std::max (1.0f, ratio);
        if (2 * over < -knee) return 0.0f;
        if (2 * std::abs (over) <= knee) return slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2 * knee);
        return slope * over;
    }
    static float kneeFor (int mode) { return mode == 1 ? 1.0f : (mode == 2 ? 10.0f : 5.0f); }

    void process (float* const* ch, int chs, int n, const P& p)
    {
        float atk = p.attackMs, rel = p.releaseMs;
        if (p.mode == 1) { atk *= 0.25f; rel *= 0.6f; }    // FET: быстрый, с гармониками
        if (p.mode == 2) { atk *= 1.6f; }                  // Opto: RMS и двухступенчатое отпускание
        const float aA = onePoleCoef (atk, sr), aR = onePoleCoef (rel, sr);
        const float slowR = onePoleCoef (rel * 6.0f, sr), slowA = onePoleCoef (250.0f, sr), rmsA = onePoleCoef (7.0f, sr);
        const float knee = kneeFor (p.mode);
        make.set (dbToGain (p.makeupDb)); wet.set (p.mix);
        float peakGr = 0, peakIn = 0;

        for (int i = 0; i < n; ++i)
        {
            float lvl = 0, raw = 0;
            for (int c = 0; c < std::min (chs, 2); ++c)
            {
                lvl = std::max (lvl, std::abs (sc[c].tick (hp, ch[c][i])));
                raw = std::max (raw, std::abs (ch[c][i]));
            }
            peakIn = std::max (peakIn, raw);
            if (p.mode == 2) { rms += rmsA * (lvl * lvl - rms); rms = flushTiny (rms); lvl = std::sqrt (std::max (rms, 0.0f)) * 1.41421f; }

            const float target = curve (gainToDb (lvl), p.threshDb, p.ratio, knee);
            gr += (target - gr) * (target > gr ? aA : aR);
            float applied = gr;
            if (p.mode == 2)
            {
                slow += (gr - slow) * (gr > slow ? slowA : slowR);   // "память" оптопары
                applied = std::max (gr, slow * 0.7f);
            }
            gr = flushTiny (gr); slow = flushTiny (slow);
            peakGr = std::max (peakGr, applied);

            const float g = dbToGain (-applied), mk = make.next(), m = wet.next();
            for (int c = 0; c < chs; ++c)
            {
                const float x = ch[c][i];
                float y = x * g;
                if (p.mode == 1)
                {
                    const float k = 0.10f + 0.02f * std::min (applied, 12.0f);
                    y = std::tanh (y * (1 + k)) / (1 + k);
                }
                ch[c][i] = x + m * (y * mk - x);
            }
        }
        meterGr = peakGr;
        meterInDb = gainToDb (peakIn);
    }

private:
    double sr = 44100;
    float gr = 0, slow = 0, rms = 0;
    SvfCoeffs hp;
    SvfState sc[2];
    Smooth make, wet;
};

//==============================================================================
// Де-эссер: сравнивает долю шипящей полосы с общей громкостью (не зависит от уровня записи).
struct DeEsser
{
    struct P { int mode = 0; float amount = 0.4f, freq = 6500, mix = 1; bool listen = false; };
    float meterCut = 0, meterSib = 0;

    void prepare (double s) { sr = s; reset(); }
    void reset() { envS = envF = 0; gDb = 0; counter = 0; for (int c = 0; c < 2; ++c) { det[c].clear(); shelf[c].clear(); } last = -1; }

    void process (float* const* ch, int chs, int n, const P& p)
    {
        if (p.freq != last) { hp = SvfCoeffs::make (SvfCoeffs::HighPass, sr, p.freq, 0.9f); last = p.freq; }
        const float aE = onePoleCoef (0.8f, sr), rE = onePoleCoef (35.0f, sr);
        const float aG = onePoleCoef (0.7f, sr), rG = onePoleCoef (28.0f, sr);
        const float thr = 0.62f - 0.45f * p.amount, maxCut = p.amount <= 0 ? 0.0f : 6.0f + 18.0f * p.amount;
        float cutPeak = 0, sibPeak = 0;
        chs = std::min (chs, 2);

        for (int i = 0; i < n; ++i)
        {
            float hi[2] = { 0, 0 }, hMax = 0, fMax = 0;
            for (int c = 0; c < chs; ++c)
            {
                hi[c] = det[c].tick (hp, ch[c][i]);
                hMax = std::max (hMax, std::abs (hi[c]));
                fMax = std::max (fMax, std::abs (ch[c][i]));
            }
            envS = flushTiny (envS + (hMax > envS ? aE : rE) * (hMax - envS));
            envF = flushTiny (envF + (fMax > envF ? aE : rE) * (fMax - envF));

            float target = 0;
            const float ratio = envF > 2.0e-4f ? envS / envF : 0.0f;
            sibPeak = std::max (sibPeak, ratio);
            if (ratio > thr) target = -std::min (maxCut, 26.0f * (ratio - thr) / std::max (0.1f, 1.0f - thr));
            gDb += (target - gDb) * (target < gDb ? aG : rG);
            cutPeak = std::max (cutPeak, -gDb);

            if ((counter++ & 7) == 0) sh = SvfCoeffs::make (SvfCoeffs::HighShelf, sr, p.freq * 0.85f, 0.75f, gDb);
            const float wide = dbToGain (gDb * 0.7f);
            for (int c = 0; c < chs; ++c)
            {
                const float x = ch[c][i];
                const float s = shelf[c].tick (sh, x);
                const float y = p.mode == 1 ? x * wide : s;
                ch[c][i] = p.listen ? hi[c] : x + p.mix * (y - x);
            }
        }
        meterCut = cutPeak;
        meterSib = sibPeak;
    }

private:
    double sr = 44100;
    float envS = 0, envF = 0, gDb = 0, last = -1;
    int counter = 0;
    SvfCoeffs hp, sh;
    SvfState det[2], shelf[2];
};

//==============================================================================
// Лимитер с упреждением: потолок соблюдается строго (включая межсэмпловые пики по оценке).
struct Limiter
{
    struct P { float gainDb = 0, ceilingDb = -1, releaseMs = 80; };
    float meterGr = 0;

    static int latencyFor (double s) { return (int) std::lround (0.002 * s) + 1; }

    void prepare (double s)
    {
        sr = s;
        la = latencyFor (sr) - 1;                // длина окна
        for (auto& d : delay) d.assign ((size_t) la + 2, 0.0f);
        minVal.assign ((size_t) la + 4, 1.0f);
        minIdx.assign ((size_t) la + 4, 0);
        avg.assign ((size_t) la, 1.0f);
        drive.prepare (15, sr);
        reset();
    }
    void reset()
    {
        for (auto& d : delay) std::fill (d.begin(), d.end(), 0.0f);
        std::fill (avg.begin(), avg.end(), 1.0f);
        sum = (double) la; avgPos = 0; head = tail = 0; t = 0; env = 1; dpos = 0;
        for (auto& h : hist) h = { 0, 0, 0 };
        drive.snap();
    }

    void process (float* const* ch, int chs, int n, const P& p)
    {
        chs = std::min (chs, 2);
        const float ceil = dbToGain (p.ceilingDb), rel = onePoleCoef (p.releaseMs, sr);
        drive.set (dbToGain (p.gainDb));
        const int cap = (int) minVal.size(), dlen = (int) delay[0].size();
        const int lat = latencyFor (sr);
        float minG = 1;

        for (int i = 0; i < n; ++i)
        {
            const float g = drive.next();
            float peak = 0;
            float x[2] = { 0, 0 };
            for (int c = 0; c < chs; ++c)
            {
                x[c] = ch[c][i] * g;
                auto& h = hist[c];
                // оценка пика между h[1] и h[2] кубической интерполяцией
                const float mid = (9.0f * (h[1] + h[2]) - (h[0] + x[c])) / 16.0f;
                peak = std::max ({ peak, std::abs (x[c]), std::abs (mid) });
                h = { h[1], h[2], x[c] };
            }
            const float need = peak > ceil ? ceil / peak : 1.0f;

            // минимум за окно (монотонная очередь)
            while (tail != head && minVal[(size_t) ((tail + cap - 1) % cap)] >= need) tail = (tail + cap - 1) % cap;
            minVal[(size_t) tail] = need; minIdx[(size_t) tail] = t; tail = (tail + 1) % cap;
            while (minIdx[(size_t) head] <= t - (la + 2)) head = (head + 1) % cap;
            const float held = minVal[(size_t) head];
            env = held < env ? held : env + (held - env) * rel;

            sum += (double) env - (double) avg[(size_t) avgPos];
            avg[(size_t) avgPos] = env;
            if (++avgPos >= la) avgPos = 0;
            const float gain = (float) (sum / (double) la);
            minG = std::min (minG, gain);

            for (int c = 0; c < chs; ++c)
            {
                delay[c][(size_t) dpos] = x[c];
                const float y = delay[c][(size_t) ((dpos + dlen - lat) % dlen)] * gain;
                ch[c][i] = clampv (y, -ceil, ceil);
            }
            dpos = (dpos + 1) % dlen;
            ++t;
        }
        meterGr = -gainToDb (minG);
    }

private:
    double sr = 44100, sum = 0;
    int la = 88, avgPos = 0, head = 0, tail = 0, dpos = 0;
    long long t = 0;
    float env = 1;
    std::vector<float> delay[2], minVal, avg;
    std::vector<long long> minIdx;
    std::array<float, 3> hist[2] {};
    Smooth drive;
};
} // namespace sad::dsp
