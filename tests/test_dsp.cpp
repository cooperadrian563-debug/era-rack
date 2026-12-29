#include "../Source/Dsp.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>

static float zeroCrossHz (const std::vector<float>& v, float sr)
{
    float first = -1, last = 0; int n = 0;
    for (size_t i = v.size() / 2; i + 1 < v.size(); ++i)
        if (v[i] <= 0 && v[i + 1] > 0) { float p = (float) i - v[i] / (v[i + 1] - v[i]); if (first < 0) first = p; else ++n; last = p; }
    return (float) n * sr / (last - first);
}

int main()
{
    int fails = 0;
    for (float sr : { 44100.f, 48000.f, 96000.f })
        for (int p = 0; p < era::numPresets; ++p)
        {
            const float* v = era::presets[p].v;
            era::Settings s { v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],v[8],v[9],v[10],v[11],v[12],v[13], 9, 1 };
            era::Chain c; c.prepare (sr); c.update (s, 140);
            float peak = 0, rms = 0, tail = 0; bool ok = true; const int n = (int) (sr * 6);
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < n; ++i)
            {
                float x = 0;
                if (i < (int) (sr * 2)) for (int h = 1; h < 6; ++h) x += .25f / (float) h * std::sin (2 * era::pi * 227.f * (float) h * (float) i / sr);
                float L = x, R = x; c.process (L, R);
                ok = ok && std::isfinite (L) && std::isfinite (R);
                peak = std::max ({ peak, std::fabs (L), std::fabs (R) });
                if (i < (int) (sr * 2)) rms += L * L;
                if (i > n - (int) sr / 2) tail = std::max (tail, std::fabs (L));
            }
            const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 6 * 100;
            rms = std::sqrt (rms / (sr * 2));
            const bool pass = ok && peak <= 1.5f && rms > .01f && tail < .02f;
            fails += ! pass;
            std::printf ("%-17s %6.0f peak %.2f rms %.3f tail %.4f cpu %.1f%% %s\n", era::presets[p].name, sr, peak, rms, tail, cpu, pass ? "ok" : "FAIL");
        }
    // tuning: a 227 Hz tone in A minor should move to A3 (220 Hz)
    era::Tuner t; t.init (48000); era::Settings s {}; s.tune = 1; s.speed = 1; s.key = 9; s.scale = 1;
    std::vector<float> out;
    for (int i = 0; i < 96000; ++i) out.push_back (t.run (.5f * std::sin (2 * era::pi * 227.f * (float) i / 48000), s));
    const float hz = zeroCrossHz (out, 48000);
    std::printf ("tuner: 227.0 Hz -> %.1f Hz\n", hz);
    fails += std::fabs (hz - 220) > 2;
    return fails;
}
