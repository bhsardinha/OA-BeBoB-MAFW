// OpenAudio Glue - gain matching at every level (docs/GLUE_QUALITY_PLAN_v1.md "Gain structure"; user, 2026-12-22: "every setting must be
// made-up-gain-matched ... every link on the chain acting accordingly with the dbfs value of the input"). A colour stage's gain for a 1 kHz sine
// against its input level is measured once (GainCurve); while running, a follower of the stage's input peak looks the gain up and its inverse
// is applied after the stage, smoothed so it adds no modulation of its own. So the stage adds harmonics but passes on the level it got.
#pragma once
#include "GlueFast.h"
#include <cmath>

namespace glue {

struct GainCurve {
    static const int kPoints = 67;
    static constexpr double kFromDb = -42.0, kStepDb = 1.0;      // -42 ... +24 dBFS (sine peak): Drive can boost a full-scale input by 18 dB
    float gainDb[kPoints] = {};                                  // fundamental out over in, dB
    double at(double levelDb) const
    {
        double t = (levelDb - kFromDb) / kStepDb;
        if (t <= 0) return gainDb[0];
        if (t >= kPoints - 1) return gainDb[kPoints - 1];
        const int i = (int)t;
        t -= i;
        return gainDb[i] + (gainDb[i + 1] - gainDb[i]) * t;
    }
    // Measures a stage: make() returns a fresh instance, run(instance, x) one sample through it.
    template <class Make, class Run> void measure(double rate, Make &&make, Run &&run);
};

class LevelMatch {
public:
    static constexpr double kReleaseMs = 80.0, kSmoothMs = 4.0;
    void reset(double rate)
    {
        fRel = exp(-1.0 / (kReleaseMs * 0.001 * rate));
        fSmooth = 1.0 - exp(-1.0 / (kSmoothMs * 0.001 * rate));
        fPeak = 0; fGain = 1; fWant = 1; fCount = 0;
    }
    void setCurve(const GainCurve *c) { fCurve = c; }
    template <class V> static void Follow(LevelMatch &a, LevelMatch &b, V x);      // GlueStages.h: the 1.2 chain's, one channel or two
    template <class V> static V Apply(LevelMatch &a, LevelMatch &b, V y);
    inline void follow(double x)                                 // the stage's input
    {
        const double a = fabs(x);
        fPeak = a > fPeak ? a : fPeak * fRel;
    }
    inline double apply(double y)                                // the stage's output
    {
        look();
        fGain += (fWant - fGain) * fSmooth;
        return y * fGain;
    }
private:
    inline void look()                                          // the look-up every 16 samples
    {
        if (fCount-- <= 0) { fCount = kControl - 1; fWant = fCurve ? Gain(V1(-fCurve->at(Db(V1(fPeak + 1e-12)).v))).v : 1.0; }
    }
    const GainCurve *fCurve = nullptr;
    static const int kControl = 16;
    double fRel = 0, fSmooth = 0, fPeak = 0, fGain = 1, fWant = 1;
    int fCount = 0;
};

template <class Make, class Run> void GainCurve::measure(double rate, Make &&make, Run &&run)
{
    const double f0 = 1000.0, w = 2 * 3.14159265358979323846 * f0 / rate;
    const int settle = (int)(0.08 * rate), n = (int)lround(80 * rate / f0);     // 80 whole cycles after settling
    for (int p = 0; p < kPoints; p++) {
        const double a = pow(10.0, (kFromDb + p * kStepDb) / 20.0);
        auto stage = make();
        double re = 0, im = 0;
        for (int i = 0; i < settle + n; i++) {
            const double y = run(stage, a * sin(w * i));
            if (i >= settle) { re += y * cos(w * i); im += y * sin(w * i); }
        }
        gainDb[p] = (float)(20.0 * log10(2.0 * sqrt(re * re + im * im) / n / a));
    }
}

} // namespace glue
