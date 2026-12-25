// OpenAudio Glue - the Vari-mu stage of 1.2 (docs/GLUE_QUALITY_PLAN_v1.md "Tube split"; user, 2026-12-22: "the varimu style compression but
// i want even harmonics also"). Tube compression on the compressor's gain cell (GlueComp.h) with a voicing per level, one side-chain per
// channel (linked pairs share one), then the moving bias: second harmonic in proportion to the gain reduction.
//   curve     vari-mu: soft, firmer the harder it is pushed (the Overheads source's curve); from -22 dBFS, so it barely touches 0 VU
//   ladder    gain reduction of a steady sine at 0 dBFS: Soft 2, Medium 4, High 6, Full 9 dB (design values)
//   times     attack 25 ms (the Manley Variable Mu's fastest), release 0.4 s after a short burst and up to 2 s after a long one
//             (Manley: 0.2 ... 8 s in steps; Fairchild 670 positions: 0.3 ... 2 s and program-dependent), design values within those
//   level     kept at every input level, like the other colour stages (user, 2026-12-22: "same keep the level method of other colour stages"):
//             the makeup is the average reduction over kLevelMs, held through silence. Following it any faster would undo the compression.
//             It never takes a peak over -0.5 dBFS (a recording must not clip on it).
//   colour    + r * (y^2 - P^2 / 2) / P, P the followed peak of y, r = 0.25 % per dB of reduction; the coupling capacitor (3 Hz) takes the rest
#pragma once
#include "GlueComp.h"

namespace glue {

class VariMu {
public:
    static constexpr double kThresholdDb = -22.0, kH2PerDb = 0.0025, kCouplingHz = 3.0, kLevelMs = 1500.0, kSilenceDb = -50.0, kCeiling = 0.94406;
    static const int kLevels = 5;                                // Off, Soft, Medium, High, Full
    static const CompVoicing &Voicing(int level);                // level 1 ... 4
    void reset(double sampleRate);
    void setLevel(int level);
    int level() const { return fLevel; }
    double process(double x);
    template <class V> static V Step(VariMu &a, VariMu &b, V x);                // GlueStages.h: both on
    static V2 StepLinked(VariMu &a, VariMu &b, V2 x);
    static void processLinked(VariMu &a, VariMu &b, double &xa, double &xb);
    float gainReductionDb() const { return fLevel ? fComp.gainReductionDb() : 0.0f; }
private:
    static constexpr double kSilence = 0.0031622776601683794;   // kSilenceDb
    template <class V> static V Colour(VariMu &a, VariMu &b, V y);
    template <class V> static V Makeup(VariMu &a, VariMu &b, V in, V peak);     // the makeup gain; in: |input|, peak: the followed output peak
    Comp fComp;
    int fLevel = 0;
    double fRate = 48000, fPeak = 0, fPeakR = 0, fDc = 0, fDcA = 0, fAverageDb = 0, fAverageA = 0, fIn = 0;
};

} // namespace glue
