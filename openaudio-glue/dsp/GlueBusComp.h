// OpenAudio Glue - the bus compressor's API mode (docs/GLUE_QUALITY_PLAN_v1.md 1f; user, 2026-12-22: a switch between SSL and API). Both sides of the
// mix in one register:
//   New: input  ─┐                                                   ┌───────────── makeup
//   Old: output ─┴-> tilt -> RMS -> threshold, knee, ratio -> link -> attack / release -> gain -> amplifier and transformer (Drive)
// Steps, tilt curves and topology from the maker's manual. The detector's times (a 5 ms average; with an Attack of 1 ms or less it follows
// a hit at that speed, or those positions would all sound alike), the knee widths and the Drive stage are design values.
#pragma once
#include "GlueFast.h"
#include "GlueFilters.h"
#include "GlueTransformer.h"

namespace glue {

enum { kCompSsl = 0, kCompApi = 1 };
const int kApiRatios = 7, kApiAttacks = 7, kApiReleases = 12, kApiLinks = 7;
const double kApiRatio[kApiRatios] = { 1.5, 2, 3, 4, 6, 10, 0 };       // 0: infinite
const double kApiAttackMs[kApiAttacks] = { 0.03, 0.1, 0.3, 1, 3, 10, 30 };
const double kApiReleaseMs[kApiReleases] = { 50, 100, 150, 200, 300, 400, 500, 700, 1000, 1500, 2000, 3000 };
const double kApiLink[kApiLinks] = { 0, 0.5, 0.6, 0.7, 0.8, 0.9, 1 };
const double kApiKneeDb[3] = { 0, 5, 10 };                             // Hard, Med, Soft
const float kApiMaxDriveDb = 18;

struct ApiCompSettings {
    float thresholdDb = 0;                                             // 0 = off; dBFS of a sine's peak, as everywhere in Glue
    int ratio = 3, attack = 3, release = 6;                            // 4:1, 1 ms, 0.5 s
    int knee = 1, tilt = 0, old = 0, link = 6;                         // Med; none; New; 100 %
    float driveDb = 6;                                                 // 0 = off
};

class ApiComp {
public:
    static constexpr double kRmsMs = 5.0, kGlideMs = 5.0, kRefDb = -18.0, kPeakReleaseMs = 80.0;
    static constexpr double kCeiling = 0.94406087628592338;            // -0.5 dBFS
    static constexpr double kCoreHz = 80.0, kCoreDrive = 0.8;          // the output transformer
    void reset(double rate);
    void set(const ApiCompSettings &s);
    bool active() const { return fOn || fDriven; }
    float gainReductionDb() const { return fOn ? (float)(fEnv[0] < fEnv[1] ? fEnv[0] : fEnv[1]) : 0.0f; }
    double tiltDb(double hz) const;                                    // for the tests
    V2 process(V2 x);
private:
    void clear();
    double curve(double over) const;                                   // dB over the threshold -> dB of reduction, <= 0
    ApiCompSettings fS;
    double fRate = 48000;
    bool fOn = false, fDriven = false, fFresh = true;
    int fTilts = 0;
    Biquad fTilt[2][3];
    double fMs[2] = {}, fEnv[2] = {}, fLast[2] = {}, fPeak[2] = {};
    double fRms = 0, fOnset = 0, fThreshold = 0, fSlope = 0, fKnee = 0, fBend = 0, fOwn = 1, fOther = 0, fAttack = 0, fRelease = 0, fPeakR = 0, fGlide = 0;
    double fMakeup = 0, fMakeupTo = 0, fIn = 1, fInTo = 1, fOut = 1, fOutTo = 1;
    double fDc[2] = {}, fDcA = 0;
    Transformer fCore[2];
};

} // namespace glue
