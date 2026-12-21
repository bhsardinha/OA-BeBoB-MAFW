// OpenAudio Glue - per-channel compressor (see GlueComp.h).
#include "GlueComp.h"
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
static const double kDbToLog = 0.11512925464970229;             // ln(10)/20

static double Curve(const CompCellVoicing &v, double L, double T)
{
    const double over = L - T, W = v.kneeDb;
    if (v.ratio == 0.0) return over <= 0 ? 0.0 : W * (1.0 - exp(-over / W)) - over;      // vari-mu: what gets through approaches W dB
    const double slope = 1.0 / v.ratio - 1.0;
    if (2.0 * over <= -W) return 0.0;
    if (2.0 * fabs(over) <= W) { const double x = over + W / 2.0; return slope * x * x / (2.0 * W); }      // soft knee (quadratic)
    return slope * over;
}

double CompStaticGainReductionDb(double L, double T, int source)
{
    const CompVoicing &v = GetCompVoicing(source);
    const double first = Curve(v.cell, L, T + v.cellOffsetDb);
    return v.opto ? first + Curve(kOptoCell, L + first, T) : first;
}

double CompMakeupDb(double T, int source)
{
    if (T >= 0.0) return 0.0;
    return -GetCompVoicing(source).makeupShare * CompStaticGainReductionDb(CompDesign::kMakeupRefDb, T, source);
}

void Comp::Cell::coefs(const CompCellVoicing &v, double rate)
{
    cA = Coef(v.attackMs, rate);
    cR = Coef(v.releaseMs, rate);
    slew = v.slewMs > 0 ? 20.0 / (rate * v.slewMs * 0.001) : 1e9;
    cSA = Coef(v.slowAttackMs, rate);
    cSR = Coef(v.slowReleaseMs, rate);
    cSRslow = Coef(v.slowestReleaseMs, rate);
    cDet = Coef(v.detectorMs, rate);
}

double Comp::Cell::step(const CompCellVoicing &v, double a, double T, double cWork, double cRest)
{
    peak = a > peak ? a : peak + (a - peak) * cDet;             // the side-chain follows peaks at once; the cell's attack shapes the reduction
    level = 20.0 * log10(peak + 1e-10);
    target = Curve(v, level, T);
    if (target < fast) {
        const double d = (fast - target) * cA;
        fast -= d < slew ? d : slew;
    } else {
        fast += (target - fast) * cR;
    }
    if (v.slowMode == CompCellVoicing::kOpto) {
        const double load = target < -10.0 ? 1.0 : -target / 10.0;
        worked += (load - worked) * (load > worked ? cWork : cRest);
        slow += (target - slow) * (target < slow ? cSA : cSR + (cSRslow - cSR) * worked);
        return 0.5 * (fast + slow);
    }
    slow += (target - slow) * (target < slow ? cSA : cSR);
    const double held = v.slowShare * slow;
    return fast < held ? fast : held;                           // after a short hit the slow memory is nearly empty: it lets go fast
}

void Comp::reset(double sampleRate)
{
    fRate = sampleRate;
    updateCoefs();
    fCell.clear(); fOpto.clear();
    fHitFast = fHitSlow = fGap = fGrDb = fLiftDb = 0.0;
    fGapHold = 0;
    setThreshold(fThresh);
}

void Comp::updateCoefs()
{
    const CompVoicing &v = GetCompVoicing(fSource);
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
    fMakeupDb = CompMakeupDb(fThresh, fSource);
    fRef = pow(10.0, (fThresh + GetCompVoicing(fSource).cellOffsetDb) / 20.0);
    fDrive = GetCompVoicing(fSource).grit;
}

void Comp::setSource(int source)
{
    if (source < 0 || source >= kSourceCount) source = kSourceGeneral;
    if (source == fSource) return;
    fSource = source;
    updateCoefs();
    setThreshold(fThresh);
}

double Comp::control(double a)
{
    const CompVoicing &v = GetCompVoicing(fSource);
    double gr = fCell.step(v.cell, a, fThresh + v.cellOffsetDb, cWork, cRest);
    if (v.opto) gr += fOpto.step(kOptoCell, a * exp(gr * kDbToLog), fThresh, cWork, cRest);
    fGrDb = gr;

    fLiftDb = fCutDb = 0.0;
    if (v.liftDb > 0.0) {
        // Two followers share one release: on a hit the fast one leads, and the distance between them is the hit. How far it is lifted follows
        // how hard that hit is compressed (full at 8 dB), so a quiet note under the threshold is left alone.
        fHitFast += (a - fHitFast) * (a > fHitFast ? cHitFast : cHitR);
        fHitSlow += (fHitFast - fHitSlow) * (fHitFast > fHitSlow ? cHitSlow : cHitR);
        const double hit = 20.0 * log10((fHitFast + 1e-10) / (fHitSlow + 1e-10));
        if (hit > 0.0) {
            const double push = fCell.target < -8.0 ? 1.0 : -fCell.target / 8.0, lift = 0.7 * hit * push;
            fLiftDb = lift < v.liftDb ? lift : v.liftDb;
            fCutDb = v.clipShare * fLiftDb;
        }
    }
    if (v.gapDb > 0.0) {
        // Downward expander, 2:1, at most gapDb: opens in 1 ms, stays open 60 ms, closes slowly. Its range grows with the compression (all of it
        // from a threshold of -20 dB), because it is the compression that brings the gaps up.
        const double depth = fThresh < -20.0 ? 1.0 : -fThresh / 20.0, range = v.gapDb * depth;
        const double under = fThresh - CompDesign::kGapUnderDb - fCell.level;
        const double want = under <= 0.0 ? 0.0 : (under < range ? -under : -range);
        if (want >= fGap) { fGap += (want - fGap) * cGapOpen; fGapHold = fGapHoldLen; }
        else if (fGapHold > 0) fGapHold--;
        else fGap += (want - fGap) * cGapClose;
        fLiftDb += fGap;
    }
    const double gain = fGrDb + fMakeupDb + fLiftDb, room = CompDesign::kCeilingDb - fCell.level;
    return gain <= 0.0 || gain <= room ? gain : (room > 0.0 ? room : 0.0);
}

// Snare (user, 2026-12-17: "some ultra fast modern clipping waves in the snare transients"): while the expander pushes a hit up, the top of its
// wave is cut by a little more than that push, so the crack gets denser, not taller. No push, no cut: nothing else is touched. Straight up to
// 85 % of the ceiling, then rounded into it.
// The grit's harmonics follow the level over the threshold, so quiet parts stay clean and a smashed one gets dense.
double Comp::shape(double y, double gain) const
{
    if (fCutDb > 0.0) {
        const double top = fCell.peak * gain * exp(-fCutDb * kDbToLog), k = 1.0 - 0.15 * (fCutDb < 1.0 ? fCutDb : 1.0), u = top > 1e-9 ? fabs(y) / top : 0.0;
        if (u > k) { const double c = k + (1 - k) * tanh((u - k) / (1 - k)); y = y < 0 ? -c * top : c * top; }
    }
    if (fDrive == 0.0) return y;
    const double m = exp(fMakeupDb * kDbToLog) * fRef / fDrive;
    return m * tanh(y / m);
}

double Comp::process(double x)
{
    if (!fOn) return x;
    const double g = exp(control(fabs(x)) * kDbToLog);
    return shape(x * g, g);
}

void Comp::processLinked(Comp &a, Comp &b, double &xa, double &xb)
{
    if (!a.fOn || !b.fOn || a.fSource != b.fSource) { xa = a.process(xa); xb = b.process(xb); return; }
    const double la = fabs(xa), lb = fabs(xb), g = exp(a.control(la > lb ? la : lb) * kDbToLog);
    b.fGrDb = a.fGrDb; b.fLiftDb = a.fLiftDb;
    b.fCell.peak = a.fCell.peak; b.fCutDb = a.fCutDb;
    xa = a.shape(xa * g, g);
    xb = b.shape(xb * g, g);
}

} // namespace glue
