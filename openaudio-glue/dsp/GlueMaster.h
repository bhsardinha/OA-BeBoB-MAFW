// OpenAudio Glue - the end of the master bus: the limiter and the meters (docs/GLUE_QUALITY_PLAN_v1.md section 1d; user, 2026-12-22:
// "possibility to push it up to -0.1dBFS with some measurement tools, some limiter that i can control the threshold and some RMS and K-12 scale").
#pragma once
#include "GlueFilters.h"
#include <cstdint>

namespace glue {

// The peaks between the samples: 4 points per sample at 44.1/48 kHz, 2 at 88.2/96, none above (16-tap windowed sinc). peak() belongs to the
// sample kDelay ago.
class TruePeak {
public:
    static const int kTaps = 16, kDelay = 8;
    void reset(double sampleRate);
    double process(double x);
private:
    double fC[3][kTaps] = {}, fX[2 * kTaps] = {};
    int fPhases = 1, fAt = 0;
};

struct LimiterSettings {
    bool on = false;
    float thresholdDb = 0;                       // -20 ... 0: what reaches it comes out at the ceiling, so lower is louder (the usual mastering limiter)
    float ceilingDb = -0.1f;                     // -3 ... -0.1
    float releaseMs = 0;                         // 10 ... 1000; 0 = Auto: 40 ms after a lone peak, up to 400 ms under steady limiting
};

// Look-ahead peak limiter, both sides linked. No sample passes the ceiling. Always the same latency, also when off.
class Limiter {
public:
    static constexpr double kLookaheadMs = 1.5;
    void reset(double sampleRate);
    void set(const LimiterSettings &s);
    int latency() const { return TruePeak::kDelay + fWindow - 1; }
    void process(double &l, double &r);
    float gainReductionDb();                     // the deepest since the last call, <= 0
private:
    static const int kRing = 512, kMask = kRing - 1;          // 1.5 ms at 192 kHz is 288
    LimiterSettings fS;
    double fRate = 48000, fPre = 1, fCeil = 1, fA = 0, fFast = 0, fSlow = 0, fAvgA = 0;
    int fWindow = 1;
    TruePeak fPeak[2];
    double fL[kRing] = {}, fR[kRing] = {}, fEnvRing[kRing] = {}, fMinV[kRing] = {};
    int64_t fMinT[kRing] = {}, fN = 0;
    int fHead = 0, fTail = 0;                    // the sliding minimum's queue
    double fEnv = 1, fSum = 0, fAvgDb = 0, fDeepest = 1;
};

struct MeterReading {
    float peakDb[2], truePeakDb[2], rmsDb[2];    // since the last read; the highest since reset; 600 ms
    float k12[2];                                // K-12: RMS with a sine reading its peak (+3.01 dB), 0 = -12 dBFS
    float momentary, shortTerm, integrated;      // LUFS, ITU-R BS.1770-4: 400 ms, 3 s, gated since reset
    float correlation, crestDb;                  // -1 ... +1; the highest peak in 600 ms over the RMS
};

class MasterMeter {
public:
    static constexpr float kSilence = -120.0f;
    void reset(double sampleRate);
    void restart() { fRestart = true; }          // clears the holds and the integrated loudness at the next sample
    void process(double l, double r);
    MeterReading read();                         // call from the thread that runs process(), then hand it over
private:
    void block();
    void clearHolds();
    static const int kBlocks = 150, kBins = 800; // 20 ms blocks (3 s); the gate's histogram: -70 ... +10 LUFS in 0.1 LU
    double fRate = 48000;
    Biquad fShelf[2], fHigh[2];
    TruePeak fTrue[2];
    double fPeak[2] = {}, fTp[2] = {}, fSq[2] = {}, fKsq = 0, fCross = 0, fTop = 0;
    int fCount = 0, fLen = 960, fAt = 0, fFilled = 0, fSince = 0;
    double fRing[kBlocks][2] = {}, fKRing[kBlocks] = {}, fXRing[kBlocks] = {}, fTopRing[kBlocks] = {};
    uint32_t fBin[kBins] = {}; double fBinSum[kBins] = {};
    double fMomentary = 0;
    bool fRestart = false;
};

} // namespace glue
