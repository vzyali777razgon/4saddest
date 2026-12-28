#pragma once
// Дилей, реверберация, модуляции и даблер.
#include "Common.h"

namespace sad::dsp
{
struct Ducker   // приглушает эффект, пока звучит голос
{
    float env = 0, a = 0, r = 0;
    void prepare (double sr) { a = onePoleCoef (4, sr); r = onePoleCoef (220, sr); env = 0; }
    float gain (float level, float amount)
    {
        env = flushTiny (env + (level > env ? a : r) * (level - env));
        return 1.0f - amount * clampv (env * 6.0f, 0.0f, 0.92f);
    }
};

//==============================================================================
struct Delay
{
    struct P { float timeMs = 350, feedback = 0.35f, mix = 0.22f, loCut = 120, hiCut = 9000, duck = 0; bool pingPong = false; };
    float curMs = 350, meterWet = 0;

    void prepare (double s)
    {
        sr = s;
        for (auto& b : buf) b.prepare ((int) (4.2 * sr));
        duck.prepare (sr);
        glide = onePoleCoef (90, sr);
        fbS.prepare (20, sr); mixS.prepare (20, sr);
        reset();
    }
    void reset()
    {
        for (auto& b : buf) b.clear();
        for (auto& f : lp) f.clear();
        for (auto& f : hp) f.clear();
        cur = -1; fbS.snap(); mixS.snap(); duck.env = 0;
    }

    void process (float* const* ch, int chs, int n, const P& p)
    {
        chs = std::min (chs, 2);
        const double target = clampv ((double) p.timeMs, 1.0, 4000.0) * sr * 0.001;
        if (cur < 0) cur = target;
        for (auto& f : lp) f.set (p.hiCut, sr);
        for (auto& f : hp) f.set (p.loCut, sr);
        fbS.set (p.feedback); mixS.set (p.mix);
        const bool pp = chs == 2 && p.pingPong;
        float wetPeak = 0;

        for (int i = 0; i < n; ++i)
        {
            cur += (target - cur) * glide;
            const float fb = fbS.next(), mix = mixS.next();
            float in[2] = { ch[0][i], chs > 1 ? ch[1][i] : 0.0f }, y[2] = { 0, 0 };
            const float dk = duck.gain (std::max (std::abs (in[0]), std::abs (in[1])), p.duck);
            for (int c = 0; c < chs; ++c)
                y[c] = hp[c].hp (lp[c].lp (buf[c].read (cur - 1.0)));
            if (pp)
            {
                buf[0].push (soft (0.5f * (in[0] + in[1]) + y[1] * fb));
                buf[1].push (soft (y[0] * fb));
            }
            else
                for (int c = 0; c < chs; ++c) buf[c].push (soft (in[c] + y[c] * fb));
            for (int c = 0; c < chs; ++c)
            {
                ch[c][i] = in[c] + y[c] * mix * dk;
                wetPeak = std::max (wetPeak, std::abs (y[c] * mix * dk));
            }
        }
        curMs = (float) (cur * 1000.0 / sr);
        meterWet = wetPeak;
    }

private:
    static float soft (float x) { return std::abs (x) < 0.7f ? x : std::copysign (0.7f + 0.3f * std::tanh ((std::abs (x) - 0.7f) / 0.3f), x); }
    double sr = 44100, cur = -1;
    float glide = 0;
    Ring buf[2];
    OnePoleLP lp[2], hp[2];
    Ducker duck;
    Smooth fbS, mixS;
};

//==============================================================================
// Реверберация: ранние отражения, диффузия, 8 линий с матрицей Хаусхолдера,
// раздельное затухание низа и верха, модуляция линий.
struct Reverb
{
    struct P { int type = 1; float size = 0.5f, decay = 0.5f, preMs = 15, hiCut = 11000, loCut = 150, mod = 0.35f, mix = 0.16f, duck = 0; };
    static constexpr int N = 8;
    float meterWet = 0;

    void prepare (double s)
    {
        sr = s;
        for (auto& l : line) l.prepare ((int) (0.32 * sr));
        pre.prepare ((int) (0.4 * sr));
        static const double apMs[4] = { 3.1, 4.7, 7.9, 11.3 };
        for (int i = 0; i < 4; ++i) ap[i].assign ((size_t) (apMs[i] * 0.001 * sr) + 1, 0.0f);
        duck.prepare (sr);
        mixS.prepare (30, sr);
        reset();
    }
    void reset()
    {
        for (auto& l : line) l.clear();
        pre.clear();
        for (int i = 0; i < 4; ++i) { std::fill (ap[i].begin(), ap[i].end(), 0.0f); apPos[i] = 0; }
        for (int i = 0; i < N; ++i) { damp[i] = low[i] = 0; lfo[i] = 0.137f * i; cur[i] = -1; }
        for (auto& f : outLp) f.clear();
        for (auto& f : outHp) f.clear();
        inHp.clear(); mixS.snap(); duck.env = 0;
    }

    static float rt60For (int type, float decay)
    {
        static const float rm[4] = { 0.55f, 1.0f, 1.15f, 1.7f };
        return 0.3f * std::pow (22.0f, decay) * rm[clampv (type, 0, 3)];
    }

    void process (float* const* ch, int chs, int n, const P& p)
    {
        chs = std::min (chs, 2);
        static const float sizeMul[4] = { 0.55f, 0.8f, 1.0f, 1.5f }, dampHz[4] = { 5200, 9500, 6500, 4600 };
        static const float early[4] = { 0.9f, 0.25f, 0.55f, 0.4f };
        static const double baseMs[N] = { 29.7, 37.1, 41.1, 43.7, 53.3, 59.9, 67.7, 73.1 };
        const int t = clampv (p.type, 0, 3);
        const double scale = (0.35 + 1.3 * p.size) * sizeMul[t];
        const float rt = rt60For (t, p.decay);
        double tgt[N]; float gain[N];
        for (int i = 0; i < N; ++i)
        {
            tgt[i] = clampv (baseMs[i] * 0.001 * sr * scale, 32.0, (double) line[i].mask - 64.0);
            gain[i] = (float) std::pow (10.0, -3.0 * tgt[i] / (std::max (0.1f, rt) * sr));
            if (cur[i] < 0) cur[i] = tgt[i];
        }
        const float dampA = 1.0f - std::exp (-2 * kPiF * dampHz[t] / (float) sr);
        const float lowA = 1.0f - std::exp (-2 * kPiF * 220.0f / (float) sr);
        const float depth = p.mod * 0.0005f * (float) sr;
        for (auto& f : outLp) f.set (p.hiCut, sr);
        for (auto& f : outHp) f.set (p.loCut, sr);
        inHp.set (90.0f, sr);
        mixS.set (p.mix * 2.2f);
        const double preS = clampv ((double) p.preMs, 0.0, 200.0) * 0.001 * sr;
        float wetPeak = 0;

        static const double erMs[6] = { 7.1, 11.3, 17.9, 23.3, 31.7, 41.9 };
        static const float erG[6] = { 0.55f, -0.45f, 0.38f, -0.3f, 0.24f, -0.18f };

        for (int i = 0; i < n; ++i)
        {
            const float inL = ch[0][i], inR = chs > 1 ? ch[1][i] : inL;
            pre.push (inHp.hp (0.5f * (inL + inR)));

            float er[2] = { 0, 0 };
            for (int k = 0; k < 6; ++k)
            {
                const int d = (int) (preS + erMs[k] * 0.001 * sr * (0.5 + p.size));
                er[k & 1] += erG[k] * pre.tap (d);
            }

            float x = pre.tap ((int) preS);
            for (int k = 0; k < 4; ++k)
            {
                auto& b = ap[k];
                const float d = b[(size_t) apPos[k]];
                const float y = d - 0.6f * x;
                b[(size_t) apPos[k]] = x + 0.6f * y;
                if (++apPos[k] >= (int) b.size()) apPos[k] = 0;
                x = y;
            }

            float o[N], sum = 0;
            for (int k = 0; k < N; ++k)
            {
                cur[k] += (tgt[k] - cur[k]) * 0.0004;
                lfo[k] += (0.23f + 0.071f * k) / (float) sr;
                if (lfo[k] >= 1) lfo[k] -= 1;
                const float tri = 4.0f * std::abs (lfo[k] - 0.5f) - 1.0f;
                o[k] = line[k].read (cur[k] - 1.0 + depth * tri * (1.5f - 0.5f * tri * tri));
                sum += o[k];
            }
            const float h = 2.0f / N;
            for (int k = 0; k < N; ++k)
            {
                damp[k] = flushTiny (damp[k] + dampA * (o[k] - h * sum - damp[k]));
                low[k] = flushTiny (low[k] + lowA * (damp[k] - low[k]));
                line[k].push (x * 0.35f + gain[k] * (damp[k] - 0.12f * low[k]));
            }

            float wl = 0.35f * (o[0] - o[1] + o[2] - o[3] + o[4] - o[5] + o[6] - o[7]) + er[0] * early[t];
            float wr = 0.35f * (o[0] + o[1] - o[2] - o[3] + o[4] + o[5] - o[6] - o[7]) + er[1] * early[t];
            wl = outHp[0].hp (outLp[0].lp (wl));
            wr = outHp[1].hp (outLp[1].lp (wr));
            const float m = mixS.next() * duck.gain (std::max (std::abs (inL), std::abs (inR)), p.duck);
            wetPeak = std::max (wetPeak, std::abs (wl * m));
            if (chs > 1) { ch[0][i] = inL + wl * m; ch[1][i] = inR + wr * m; }
            else ch[0][i] = inL + 0.5f * (wl + wr) * m;
        }
        meterWet = wetPeak;
    }

private:
    double sr = 44100, cur[N] {};
    Ring line[N], pre;
    std::vector<float> ap[4];
    int apPos[4] {};
    float damp[N] {}, low[N] {}, lfo[N] {};
    OnePoleLP outLp[2], outHp[2], inHp;
    Ducker duck;
    Smooth mixS;
};

//==============================================================================
// Общее ядро хоруса, флэнджера и флэнгуса.
struct ModDelay
{
    struct P { float rate = 0.6f, baseMs = 14, depthMs = 4, feedback = 0, mix = 0.4f; int voices = 3; };
    float phase = 0;

    void prepare (double s)
    {
        sr = s;
        for (auto& b : buf) b.prepare ((int) (0.06 * sr) + 16);
        depth.prepare (30, sr); mix.prepare (20, sr); fb.prepare (20, sr);
        for (auto& f : lp) f.set (7500, sr);
        reset();
    }
    void reset() { for (auto& b : buf) b.clear(); for (auto& f : lp) f.clear(); phase = 0; depth.snap(); mix.snap(); fb.snap(); }

    void process (float* const* ch, int chs, int n, const P& p)
    {
        chs = std::min (chs, 2);
        const float inc = p.rate / (float) sr, ms = (float) sr * 0.001f;
        depth.set (p.depthMs); mix.set (p.mix); fb.set (p.feedback);
        const int v = clampv (p.voices, 1, 3);
        for (int i = 0; i < n; ++i)
        {
            const float d = depth.next(), m = mix.next(), f = fb.next();
            for (int c = 0; c < chs; ++c)
            {
                const float in = ch[c][i];
                float wet = 0;
                for (int k = 0; k < v; ++k)
                {
                    const float ph = phase * (1.0f + 0.0f * k) + 0.25f * c + (float) k / v;
                    const float delay = (p.baseMs * (1.0f + 0.13f * k) + d * std::sin (2 * kPiF * ph)) * ms;
                    wet += buf[c].read (std::max (1.0f, delay) - 1.0f);
                }
                wet /= (float) v;
                buf[c].push (in + f * lp[c].lp (wet));
                ch[c][i] = in * (1 - 0.45f * m) + wet * m;
            }
            phase += inc;
            if (phase >= 1) phase -= 1;
        }
    }

private:
    double sr = 44100;
    Ring buf[2];
    OnePoleLP lp[2];
    Smooth depth, mix, fb;
};

//==============================================================================
// Фейзер: 6 all-pass ступеней, LFO по логарифму частоты, стерео-смещение фазы.
struct Phaser
{
    struct P { float rate = 0.4f, depth = 0.6f, centre = 900, feedback = 0.3f, mix = 0.4f; };
    float phase = 0;

    void prepare (double s) { sr = s; mix.prepare (20, sr); fb.prepare (20, sr); reset(); }
    void reset() { phase = 0; for (int c = 0; c < 2; ++c) { last[c] = 0; for (auto& z : s_[c]) z = 0; } mix.snap(); fb.snap(); count = 0; }

    void process (float* const* ch, int chs, int n, const P& p)
    {
        chs = std::min (chs, 2);
        mix.set (p.mix); fb.set (p.feedback);
        for (int i = 0; i < n; ++i)
        {
            if ((count++ & 7) == 0)
                for (int c = 0; c < chs; ++c)
                {
                    const float f = clampv (p.centre * std::pow (2.0f, 2.2f * p.depth * std::sin (2 * kPiF * (phase + 0.22f * c))),
                                            30.0f, (float) sr * 0.45f);
                    const float tn = std::tan (kPiF * f / (float) sr);
                    coef[c] = (tn - 1) / (tn + 1);
                }
            const float m = mix.next(), k = fb.next();
            for (int c = 0; c < chs; ++c)
            {
                const float in = ch[c][i];
                float x = in + k * last[c];
                for (auto& z : s_[c])
                {
                    const float y = coef[c] * x + z;
                    z = flushTiny (x - coef[c] * y);
                    x = y;
                }
                last[c] = x;
                ch[c][i] = in + m * (0.5f * (in + x) - in) * 1.6f;
            }
            phase += p.rate / (float) sr;
            if (phase >= 1) phase -= 1;
        }
    }

private:
    double sr = 44100;
    float coef[2] {}, last[2] {}, s_[2][6] {};
    int count = 0;
    Smooth mix, fb;
};

//==============================================================================
struct Doubler
{
    struct P { int voices = 2; float cents = 12, delayMs = 22, width = 0.8f, mix = 0.35f; };
    float voiceMs[4] {}, voicePan[4] {};

    void prepare (double s)
    {
        sr = s;
        buf.prepare ((int) (0.14 * sr));
        mixS.prepare (20, sr); delayS.prepare (60, sr);
        reset();
    }
    void reset()
    {
        buf.clear();
        for (int v = 0; v < 4; ++v) { ph[v] = 0.23f * v; ph2[v] = 0.41f * v; }
        for (auto& f : hp) f.clear();
        mixS.snap(); delayS.snap();
    }

    void process (float* const* ch, int chs, int n, const P& p)
    {
        static const float pans[2][4] = { { -1, 1, 0, 0 }, { -1, 1, -0.5f, 0.5f } };
        chs = std::min (chs, 2);
        const int nv = p.voices >= 4 ? 4 : 2;
        const float norm = nv == 2 ? 1.0f : 0.72f;
        for (auto& f : hp) f.set (130, sr);
        mixS.set (p.mix); delayS.set (p.delayMs);
        float depth[4], inc[4];
        for (int v = 0; v < nv; ++v)
        {
            const float rate = 0.37f + 0.21f * v;
            inc[v] = rate / (float) sr;
            depth[v] = (std::pow (2.0f, p.cents / 1200.0f) - 1) * (float) sr / (2 * kPiF * rate);
        }
        for (int i = 0; i < n; ++i)
        {
            float mono = ch[0][i];
            if (chs > 1) mono = 0.5f * (mono + ch[1][i]);
            buf.push (mono);
            const float base = delayS.next() * 0.001f * (float) sr, m = mixS.next();
            float o[2] = { 0, 0 };
            for (int v = 0; v < nv; ++v)
            {
                const float wob = 0.7f * std::sin (2 * kPiF * ph[v]) + 0.3f * std::sin (2 * kPiF * ph2[v]);
                const float d = std::max (2.0f, base * (1 + 0.19f * v) + std::min (depth[v], 0.45f * base) * wob);
                const float s = hp[v].hp (buf.read (d));
                const float pan = pans[nv == 2 ? 0 : 1][v] * p.width;
                o[0] += s * std::sqrt (0.5f * (1 - pan));
                o[1] += s * std::sqrt (0.5f * (1 + pan));
                ph[v] += inc[v];          if (ph[v] >= 1)  ph[v] -= 1;
                ph2[v] += inc[v] * 2.37f; if (ph2[v] >= 1) ph2[v] -= 1;
                voiceMs[v] = d * 1000.0f / (float) sr;
                voicePan[v] = pan;
            }
            if (chs > 1) { ch[0][i] += o[0] * norm * m; ch[1][i] += o[1] * norm * m; }
            else ch[0][i] += 0.5f * (o[0] + o[1]) * norm * m;
        }
    }

private:
    double sr = 44100;
    Ring buf;
    OnePoleLP hp[4];
    float ph[4] {}, ph2[4] {};
    Smooth mixS, delayS;
};
} // namespace sad::dsp
