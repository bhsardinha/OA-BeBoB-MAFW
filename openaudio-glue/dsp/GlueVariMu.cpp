// OpenAudio Glue - the Vari-mu stage (see GlueVariMu.h).
#include "GlueStages.h"
#include <cmath>

namespace glue {

// The knee of each level puts its reduction of a steady 0 dBFS sine on the ladder (2, 4, 6, 9 dB) from a threshold of -22 dBFS: solved for
// W in W (1 - exp(-22 / W)) - 22 = -reduction (2026-12-22).
static const CompVoicing kVariMu[4] = {
    //            ratio knee     attack slew release  mode                     share  sA   sR    sR2   det    LA-2A  over lift hit gap clip grit makeup
    { "Vari-mu", { 0.0, 113.550, 25.0, 0, 400.0, CompCellVoicing::kAuto, 0.50, 600, 2000, 2000, 20.0 }, false, 0.0, 0.0, 0, 0.0, 0.0, 0.0, 0.0 },
    { "Vari-mu", { 0.0,  52.920, 25.0, 0, 400.0, CompCellVoicing::kAuto, 0.50, 600, 2000, 2000, 20.0 }, false, 0.0, 0.0, 0, 0.0, 0.0, 0.0, 0.0 },
    { "Vari-mu", { 0.0,  32.607, 25.0, 0, 400.0, CompCellVoicing::kAuto, 0.50, 600, 2000, 2000, 20.0 }, false, 0.0, 0.0, 0, 0.0, 0.0, 0.0, 0.0 },
    { "Vari-mu", { 0.0,  18.903, 25.0, 0, 400.0, CompCellVoicing::kAuto, 0.50, 600, 2000, 2000, 20.0 }, false, 0.0, 0.0, 0, 0.0, 0.0, 0.0, 0.0 },
};
const CompVoicing &VariMu::Voicing(int level) { return kVariMu[(level >= 1 && level <= 4 ? level : 1) - 1]; }

void VariMu::reset(double rate)
{
    fRate = rate;
    fComp.reset(rate);
    fPeak = fDc = fAverageDb = fIn = 0;
    fAverageA = 1.0 - exp(-1000.0 / (kLevelMs * rate));
    fPeakR = exp(-1.0 / (0.050 * rate));                        // the followed peak lets go in 50 ms
    fDcA = 1.0 - exp(-2.0 * 3.14159265358979323846 * kCouplingHz / rate);
    setLevel(fLevel);
}

void VariMu::setLevel(int level)
{
    fLevel = (level >= 1 && level < kLevels) ? level : 0;
    if (fLevel) { fComp.setVoicing(Voicing(fLevel)); fComp.setThreshold(kThresholdDb); }
    else fComp.setThreshold(0.0);                                // off: not run
}

double VariMu::process(double x) { return fLevel ? Step(*this, *this, V1(x)).v : x; }

void VariMu::processLinked(VariMu &a, VariMu &b, double &xa, double &xb)
{
    if (!a.fLevel || a.fLevel != b.fLevel) { xa = a.process(xa); xb = b.process(xb); return; }
    StepLinked(a, b, V2::of(xa, xb)).put(xa, xb);
}

} // namespace glue
