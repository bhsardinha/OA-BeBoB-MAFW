// OpenAudio Glue - per-channel compressor (see GlueComp.h).
#include "GlueStages.h"
#include <cmath>

namespace glue {

static const char *kSourceNames[kSourceCount] = { "General", "Kick & Toms", "Vocals", "Dst Guitars", "Bass", "Snare", "Overheads", "Rooms" };
const char *CompSourceName(int s) { return (s >= 0 && s < kSourceCount) ? kSourceNames[s] : "?"; }

// The units' published figures (sources: docs/PROVENANCE_v1.md G16) bound the times and ratios; the choice within them is ours, to tune by ear.
//   SSL G bus: ratios 2, 4, 10; release 0.1 ... 1.2 s or auto. SSL E channel: attack 30 ms per 20 dB, release 0.1 ... 4 s, expander.
//   Fairchild 670, position 1: attack 0.2 ms (here 90 % of the reduction by then), release 0.3 s. Distressor: attack from 0.05 ms, release from 0.05 s; "Nuke" = brick-wall limiting.
//   1176: attack 0.02 ... 0.8 ms, release 0.05 ... 1.1 s, program-dependent. LA-2A: attack 10 ms, half the release in 60 ms, the rest in 0.5 ... 5 s.
static const CompVoicing kVoicings[kSourceCount] = {
    //                     ratio knee  attack slew release  mode                      share  sA    sR    sR2  det     LA-2A  over  lift hit  gap  clip  grit  makeup
    { "SSL G bus",       { 2.0,  6.0, 10.0,   0, 120.0, CompCellVoicing::kAuto, 0.55, 400, 1500, 1500, 25.0 }, false, 0.0, 0.0,  0, 0.0, 0.0, 0.00, 1.0 },
    { "SSL E channel",   { 4.0,  8.0, 10.0,  30, 150.0, CompCellVoicing::kAuto, 0.00, 400, 1000, 1000, 25.0 }, false, 0.0, 3.0, 25, 8.0, 0.0, 0.00, 0.5 },
    { "1176 + LA-2A",    { 4.0,  4.0,  0.3,   0,  60.0, CompCellVoicing::kAuto, 0.30, 200,  400,  400, 12.0 }, true,  6.0, 0.0,  0, 0.0, 0.0, 0.15, 1.0 },
    { "SSL G bus",       { 2.0,  6.0, 30.0,   0, 120.0, CompCellVoicing::kAuto, 0.55, 400, 1500, 1500, 25.0 }, false, 0.0, 0.0,  0, 0.0, 0.0, 0.00, 1.0 },
    { "1176",            { 4.0,  4.0,  0.8,   0, 250.0, CompCellVoicing::kAuto, 0.50, 300,  700,  700, 45.0 }, false, 0.0, 2.0, 15, 0.0, 0.0, 0.20, 1.0 },
    { "SSL E channel",   { 4.0,  8.0,  9.0,  14, 100.0, CompCellVoicing::kAuto, 0.00, 400, 1000, 1000, 15.0 }, false, 0.0, 5.0, 12, 4.0, 1.2, 0.00, 0.5 },
    { "Fairchild 670",   { 0.0,  8.0, 0.08,   0, 180.0, CompCellVoicing::kAuto, 0.40, 500, 1200, 1200, 12.0 }, false, 0.0, 0.0,  0, 0.0, 0.0, 0.20, 1.0 },
    { "Distressor Nuke", { 20.0, 4.0, 0.05,   0,  60.0, CompCellVoicing::kAuto, 0.20, 150,  500,  500,  8.0 }, false, 0.0, 0.0,  0, 0.0, 0.0, 0.50, 1.0 },
};
static const CompCellVoicing kOptoCell = { 3.0, 10.0, 10.0, 0, 70.0, CompCellVoicing::kOpto, 0.5, 10, 250, 1800, 15.0 };
const CompVoicing &GetCompVoicing(int s) { return kVoicings[(s >= 0 && s < kSourceCount) ? s : 0]; }

static double Coef(double ms, double rate) { return ms > 0 ? 1.0 - exp(-1.0 / (rate * ms * 0.001)) : 1.0; }

static double Curve(const CompCellVoicing &v, double L, double T)
{
    const double over = L - T, W = v.kneeDb;
    if (v.ratio == 0.0) return over <= 0 ? 0.0 : W * (1.0 - exp(-over / W)) - over;      // vari-mu: what gets through approaches W dB
    const double slope = 1.0 / v.ratio - 1.0;
    if (2.0 * over <= -W) return 0.0;
    if (2.0 * fabs(over) <= W) { const double x = over + W / 2.0; return slope * x * x / (2.0 * W); }      // soft knee (quadratic)
    return slope * over;
}

double CompStaticGainReductionDb(double L, double T, const CompVoicing &v)
{
    const double first = Curve(v.cell, L, T + v.cellOffsetDb);
    return v.opto ? first + Curve(kOptoCell, L + first, T) : first;
}
double CompStaticGainReductionDb(double L, double T, int source) { return CompStaticGainReductionDb(L, T, GetCompVoicing(source)); }

double CompMakeupDb(double T, const CompVoicing &v)
{
    if (T >= 0.0) return 0.0;
    return -v.makeupShare * CompStaticGainReductionDb(CompDesign::kMakeupRefDb, T, v);
}
double CompMakeupDb(double T, int source) { return CompMakeupDb(T, GetCompVoicing(source)); }

void Comp::Cell::coefs(const CompCellVoicing &v, double rate)
{
    cA = Coef(v.attackMs, rate);
    cR = Coef(v.releaseMs, rate);
    slew = v.slewMs > 0 ? 20.0 / (rate * v.slewMs * 0.001) : 1e9;
    cSA = Coef(v.slowAttackMs, rate);
    cSR = Coef(v.slowReleaseMs, rate);
    cSRslow = Coef(v.slowestReleaseMs, rate);
    cDet = Coef(v.detectorMs, rate);
    vari = v.ratio == 0.0; isVari = vari ? 1.0 : 0.0;
    slope = vari ? 0.0 : 1.0 / v.ratio - 1.0; knee = v.kneeDb; invKnee = 1.0 / v.kneeDb; bend = slope / (2.0 * v.kneeDb);
    share = v.slowShare;
}

void Comp::reset(double sampleRate)
{
    if (!fVoicing) fVoicing = &GetCompVoicing(fSource);
    fRate = sampleRate;
    updateCoefs();
    fCell.clear(); fOpto.clear();
    fHitFast = fHitSlow = fGap = fGrDb = fLiftDb = 0.0;
    fGapHold = 0;
    setThreshold(fThresh);
}

void Comp::updateCoefs()
{
    if (!fVoicing) fVoicing = &GetCompVoicing(fSource);
    const CompVoicing &v = *fVoicing;
    fCell.coefs(v.cell, fRate);
    fOpto.coefs(kOptoCell, fRate);
    cWork = Coef(1500.0, fRate);
    cRest = Coef(3000.0, fRate);
    cHitFast = Coef(0.5, fRate);
    cHitSlow = Coef(v.hitMs, fRate);
    cHitR = Coef(60.0, fRate);
    cGapOpen = Coef(1.0, fRate);
    cGapClose = Coef(80.0, fRate);
    fGapHoldLen = (int)(0.060 * fRate);
}

void Comp::setThreshold(double t)
{
    if (t < CompDesign::kMinThresholdDb) t = CompDesign::kMinThresholdDb;
    const bool on = (t < 0.0);
    if (!on && fOn) { fCell.clear(); fOpto.clear(); fHitFast = fHitSlow = fGap = fGrDb = fLiftDb = 0.0; }
    fOn = on;
    fThresh = on ? t : 0.0;
    if (!fVoicing) fVoicing = &GetCompVoicing(fSource);
    fMakeupDb = CompMakeupDb(fThresh, *fVoicing);
    fRef = pow(10.0, (fThresh + fVoicing->cellOffsetDb) / 20.0);
    fDrive = fVoicing->grit;
    fGritTop = fDrive > 0 ? pow(10.0, fMakeupDb / 20.0) * fRef / fDrive : 1.0;
    fGritInv = 1.0 / fGritTop;
    fCellT = fThresh + fVoicing->cellOffsetDb;
    fOptoOn = fVoicing->opto;
    fLiftMost = fVoicing->liftDb; fClipShare = fVoicing->clipShare;
    fGapRange = fVoicing->gapDb * (fThresh < -20.0 ? 1.0 : -fThresh / 20.0);          // it grows with the compression, which is what brings the gaps up
    fLiftDb = fCutDb = 0.0;
}

void Comp::setSource(int source)
{
    if (source < 0 || source >= kSourceCount) source = kSourceGeneral;
    if (source == fSource) return;
    fSource = source;
    fVoicing = &GetCompVoicing(source);
    updateCoefs();
    setThreshold(fThresh);
}

void Comp::setVoicing(const CompVoicing &v)
{
    if (fVoicing == &v) return;
    fSource = -1;
    fVoicing = &v;
    updateCoefs();
    setThreshold(fThresh);
}

double Comp::process(double x) { return fOn ? Step(*this, *this, V1(x)).v : x; }

void Comp::processLinked(Comp &a, Comp &b, double &xa, double &xb)
{
    if (!a.fOn || !b.fOn || a.fVoicing != b.fVoicing) { xa = a.process(xa); xb = b.process(xb); return; }
    const double la = fabs(xa), lb = fabs(xb);
    processLinked(a, b, xa, xb, la > lb ? la : lb);
}

void Comp::processLinked(Comp &a, Comp &b, double &xa, double &xb, double key)
{
    if (!a.fOn || !b.fOn) return;
    StepLinked(a, b, V2::of(xa, xb), key).put(xa, xb);
}

} // namespace glue
