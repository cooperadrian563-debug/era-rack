#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace era
{
constexpr float pi = 3.14159265358979f;

struct Settings
{
    float tune, speed, drive, crush, lowcut, air, mid, highcut, comp, width, echo, space, mix, out;
    int key = 0, scale = 1; // key: 0 = C. scale: 0 chromatic, 1 minor, 2 major
};

struct Preset { const char* name; float v[14]; };

// tune, speed, drive, crush, lowcut Hz, air dB, mid dB, highcut Hz, comp, width, echo, space, mix, out dB
static const Preset presets[] = {
    { "Seal of Memories", { .70f, .55f, .25f, .10f, 110,  3.0f, -2.0f, 13000, .45f, .60f, .30f, .45f, 1, 0 } },
    { "Pain",             { .95f, .90f, .70f, .35f, 140,  4.0f,  3.0f, 11000, .75f, .45f, .20f, .18f, 1, -3 } },
    { "Rascal 51",        { 1.0f, 1.0f, .85f, .55f, 180,  6.0f,  4.0f, 12000, .85f, .70f, .15f, .12f, 1, -4 } },
    { "Protagonist",      { .90f, .80f, .35f, .08f, 100,  5.0f, -1.0f, 17000, .65f, .55f, .25f, .22f, 1, -1 } },
    { "Kill Your Idols",  { .85f, 1.0f, .90f, .75f, 260,  2.0f,  6.0f,  7500, .80f, .90f, .45f, .35f, 1, -5 } },
};
constexpr int numPresets = 5;

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void set (float B0, float B1, float B2, float A0, float A1, float A2)
    { b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0; }
    float run (float x)
    {
        float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }
    void pass (float f, float sr, bool high)
    {
        float w = 2 * pi * std::min (f, sr * .45f) / sr, c = std::cos (w), al = std::sin (w) / 1.414f;
        float k = high ? 1 + c : 1 - c;
        set (k / 2, high ? -k : k, k / 2, 1 + al, -2 * c, 1 - al);
    }
    void peak (float f, float sr, float db, float q)
    {
        float A = std::pow (10.f, db / 40), w = 2 * pi * f / sr, al = std::sin (w) / (2 * q), c = std::cos (w);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
};

struct Delay
{
    std::vector<float> d; int w = 0;
    void init (int n) { d.assign ((size_t) std::max (n, 4), 0.f); w = 0; }
    void push (float x) { d[(size_t) w] = x; w = (w + 1) % (int) d.size(); }
    float read (float back) const
    {
        const int n = (int) d.size();
        float p = (float) w - std::clamp (back, 1.f, (float) n - 2);
        if (p < 0) p += (float) n;
        int i = (int) p; float f = p - (float) i;
        return d[(size_t) (i % n)] * (1 - f) + d[(size_t) ((i + 1) % n)] * f;
    }
};

// Monophonic pitch correction: YIN detection plus a two-tap delay-line shifter.
struct Tuner
{
    Delay line; std::vector<float> an; float sr = 48000, lp = 0, period = 200, ratio = 1, target = 1, phase = 0, win = 800;
    int step = 4, count = 0, hop = 0;
    void init (float s)
    {
        sr = s; step = std::max (1, (int) std::round (s / 12000));
        line.init ((int) (s * .1f)); an.clear(); lp = 0; ratio = target = 1; phase = 0; count = hop = 0;
        period = s / 200; win = 2 * period;
    }
    static float snap (float midi, int key, int scale)
    {
        static const int masks[] = { 0xfff, 0x5ad, 0xab5 };
        float best = midi, dist = 99;
        for (int n = (int) midi - 3; n <= (int) midi + 3; ++n)
            if ((masks[scale] >> (((n - key) % 12 + 12) % 12)) & 1)
                if (std::fabs ((float) n - midi) < dist) { dist = std::fabs ((float) n - midi); best = (float) n; }
        return best;
    }
    void detect (const Settings& s)
    {
        const float fs = sr / (float) step;
        const int lo = (int) (fs / 600), hi = (int) (fs / 70), W = hi * 2;
        if ((int) an.size() < W + hi) return;
        const float* x = an.data() + an.size() - (size_t) (W + hi);
        float energy = 0; for (int i = 0; i < W; ++i) energy += x[i] * x[i];
        target = 1;
        if (energy / (float) W < 1e-5f) return;
        std::vector<float>& d = diff; d.assign ((size_t) hi + 1, 1.f);
        float sum = 0;
        for (int t = 1; t <= hi; ++t)
        {
            float v = 0; for (int i = 0; i < W; ++i) { float e = x[i] - x[i + t]; v += e * e; }
            sum += v; d[(size_t) t] = sum > 0 ? v * (float) t / sum : 1.f;
        }
        for (int t = std::max (lo, 2); t < hi; ++t)
            if (d[(size_t) t] < .2f)
            {
                while (t + 1 < hi && d[(size_t) t + 1] < d[(size_t) t]) ++t;
                float a = d[(size_t) t - 1], b = d[(size_t) t], c = d[(size_t) t + 1], den = a - 2 * b + c;
                float tt = (float) t + (den != 0 ? .5f * (a - c) / den : 0.f);
                float midi = 69 + 12 * std::log2 (fs / tt / 440);
                period = tt * (float) step;
                target = std::pow (2.f, (snap (midi, s.key, s.scale) - midi) * s.tune / 12);
                return;
            }
    }
    std::vector<float> diff;
    float run (float x, const Settings& s)
    {
        line.push (x);
        lp += .35f * (x - lp);
        if (++count >= step)
        {
            count = 0; an.push_back (lp);
            if (an.size() > 2048) an.erase (an.begin(), an.begin() + 1024);
            if (++hop >= 64) { hop = 0; detect (s); }
        }
        const float ms = 1 + (1 - s.speed) * 120;
        ratio += (target - ratio) * (1 - std::exp (-1000 / (ms * sr)));
        win += (2 * period - win) * .001f;
        phase += (1 - ratio) / win; phase -= std::floor (phase);
        float p2 = phase + .5f; p2 -= std::floor (p2);
        float g = std::sin (pi * phase); g *= g;
        float wet = line.read (2 + phase * win) * g + line.read (2 + p2 * win) * (1 - g);
        float amt = std::min (1.f, s.tune * 10);
        return x + (wet - x) * amt;
    }
};

struct Comb { Delay d; int len = 1000; float lp = 0;
    void init (int n) { len = n; d.init (n + 4); lp = 0; }
    float run (float x) { float y = d.read ((float) len); lp = y * .65f + lp * .35f; d.push (x + lp * .8f); return y; } };
struct Allpass { Delay d; int len = 200;
    void init (int n) { len = n; d.init (n + 4); }
    float run (float x) { float y = d.read ((float) len); d.push (x + y * .5f); return y - x; } };

class Chain
{
public:
    void prepare (double rate)
    {
        sr = (float) rate; tuner.init (sr); env = 0; t = 0; holdN = 0; held = 0;
        for (auto* f : { &hp, &mid, &air, &lpf }) f->reset();
        dbl.init ((int) (sr * .06f));
        for (auto& e : echo) e.init ((int) (sr * 2.1f));
        static const int cl[] = { 1116, 1188, 1277, 1356 }, al[] = { 556, 341 };
        for (int c = 0; c < 2; ++c)
        {
            for (int i = 0; i < 4; ++i) comb[c][i].init ((int) ((float) (cl[i] + c * 23) * sr / 44100));
            for (int i = 0; i < 2; ++i) ap[c][i].init ((int) ((float) (al[i] + c * 23) * sr / 44100));
        }
    }
    void update (const Settings& n, double bpm)
    {
        s = n;
        hp.pass (s.lowcut, sr, true); lpf.pass (s.highcut, sr, false);
        mid.peak (2200, sr, s.mid, .9f); air.peak (std::min (9000.f, sr * .4f), sr, s.air, .6f);
        echoLen = std::min (sr * 45.f / (float) std::clamp (bpm, 60.0, 250.0), sr * 2); // dotted eighth
    }
    void process (float& L, float& R)
    {
        const float inL = L, inR = R;
        float x = hp.run ((L + R) * .5f);
        x = tuner.run (x, s);
        // compressor
        const float a = std::fabs (x);
        env += (a - env) * (a > env ? 1 - std::exp (-1 / (.003f * sr)) : 1 - std::exp (-1 / (.09f * sr)));
        const float th = .5f - .42f * s.comp;
        if (env > th) x *= std::pow (env / th, -.75f * s.comp);
        x *= 1 + 1.5f * s.comp;
        // saturation
        const float g = 1 + s.drive * s.drive * 18;
        x += (std::tanh (x * g) / std::tanh (std::sqrt (g)) * .7f - x) * std::min (1.f, s.drive * 1.5f);
        // bit and sample-rate reduction
        if (s.crush > 0)
        {
            if (++holdN >= 1 + s.crush * 5 * sr / 48000) { holdN = 0; const float q = std::pow (2.f, 13 - 7 * s.crush); held = std::round (x * q) / q; }
            x += (held - x) * std::min (1.f, s.crush * 1.3f);
        }
        x = lpf.run (air.run (mid.run (x)));
        // doubler
        dbl.push (x);
        t += 1 / sr; if (t > 1000) t -= 1000;
        const float dl = dbl.read (sr * (.014f + .0025f * std::sin (2 * pi * .7f * t)));
        const float dr = dbl.read (sr * (.022f + .0030f * std::sin (2 * pi * .5f * t)));
        float wl = x + dl * s.width * .6f, wr = x + dr * s.width * .6f;
        // ping-pong echo
        const float el = echo[0].read (echoLen), er = echo[1].read (echoLen);
        echo[0].push (x * s.echo + er * .4f); echo[1].push (el * .7f);
        // reverb
        float rv[2];
        for (int c = 0; c < 2; ++c)
        {
            float y = 0; for (auto& k : comb[c]) y += k.run (x * .12f);
            for (auto& k : ap[c]) y = k.run (y);
            rv[c] = y;
        }
        wl += el * .7f + rv[0] * s.space;
        wr += er * .7f + rv[1] * s.space;
        const float o = std::pow (10.f, s.out / 20);
        L = inL + (std::tanh (wl * o) - inL) * s.mix;
        R = inR + (std::tanh (wr * o) - inR) * s.mix;
    }
private:
    float sr = 48000, env = 0, t = 0, held = 0, holdN = 0, echoLen = 12000;
    Settings s {};
    Biquad hp, mid, air, lpf; Tuner tuner; Delay dbl, echo[2]; Comb comb[2][4]; Allpass ap[2][2];
};
}
