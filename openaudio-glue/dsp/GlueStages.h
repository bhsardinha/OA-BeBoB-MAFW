// OpenAudio Glue - the 1.2 chain's stages, each written once for one channel (V1) or two in step (V2, GlueFast.h). Step(a, b, x): a and b hold the two
// channels' states (the same object twice for one channel). The same arithmetic either way, so a channel does not depend on its neighbour.
// Channel9 and ToTape9 here are the ports of AirwindowsMono.cpp (Airwindows, MIT) without what a double-precision chain does not need: the dither to
// 32-bit float after each stage, the noise that keeps denormals away (NoDenormals does), library calls and divisions. The reference ports stay
// as they are; tests/strip_tests.cpp holds these to them.
#pragma once
#include "AirwindowsMono.h"
#include "GlueComp.h"
#include "GlueFast.h"
#include "GlueFilters.h"
#include "GlueLevelMatch.h"
#include "GlueTapeContour.h"
#include "GlueTransformer.h"
#include "GlueTriode.h"
#include "GlueVariMu.h"
#include <initializer_list>

#define GLUE_GET(m) V::get(a.m, b.m)
#define GLUE_PUT(m, x) (x).put(a.m, b.m)

namespace glue {

template <class V> inline V BiquadStep(Biquad &a, Biquad &b, V x)
{
    const V y = GLUE_GET(b0) * x + GLUE_GET(z1);
    GLUE_PUT(z1, GLUE_GET(b1) * x - GLUE_GET(a1) * y + GLUE_GET(z2));
    GLUE_PUT(z2, GLUE_GET(b2) * x - GLUE_GET(a2) * y);
    return y;
}

template <class V> inline V TapeContour::Step(TapeContour &a, TapeContour &b, V x)
{
    x = BiquadStep(a.fHp, b.fHp, x);
    x = BiquadStep(a.fBump, b.fBump, x);
    x = BiquadStep(a.fDip, b.fDip, x);
    return BiquadStep(a.fTop, b.fTop, x);
}

template <class V> inline V Transformer::Step(Transformer &a, Transformer &b, V x)
{
    const V flux = GLUE_GET(flux) + GLUE_GET(a) * (x - GLUE_GET(flux));
    GLUE_PUT(flux, flux);
    const V c = GLUE_GET(slope) * flux + GLUE_GET(scale) * (Tanh(flux + GLUE_GET(remanence)) - GLUE_GET(offset));
    const V y = c * GLUE_GET(invA) - GLUE_GET(keep) * GLUE_GET(last);
    GLUE_PUT(last, c);
    return y;
}

template <class V> inline V Triode::Step(Triode &a, Triode &b, V x)
{
    const V y = (Triode::Curve(x + V(kBias)) - GLUE_GET(fRest)) * GLUE_GET(fInv), dc = GLUE_GET(fDc) + GLUE_GET(fDcA) * (y - GLUE_GET(fDc));
    GLUE_PUT(fDc, dc);
    return y - dc;
}

// ---- the level matching of a colour stage ----
template <class V> inline void LevelMatch::Follow(LevelMatch &a, LevelMatch &b, V x)
{
    const V l = Abs(x);
    const V p = GLUE_GET(fPeak);
    GLUE_PUT(fPeak, Sel(l > p, l, p * GLUE_GET(fRel)));
}
template <class V> inline V LevelMatch::Apply(LevelMatch &a, LevelMatch &b, V y)
{
    a.look(); if (V::kPair) b.look();
    const V g = GLUE_GET(fGain) + (GLUE_GET(fWant) - GLUE_GET(fGain)) * GLUE_GET(fSmooth);
    GLUE_PUT(fGain, g);
    return y * g;
}

// ---- the time a stage takes ----
// Every channel leaves at the same moment, whatever is switched on (user, 2026-12-22: "a pulse on all channels entering the same time must exit the same
// time"). The desk is a fraction of a sample late, so the oversampled part ends in a delay line: whole() samples with the desk off, less the desk's
// own lag with it on. 12 points at the inner rate, where 20 kHz is under a quarter of the rate: flat there (tests/strip_tests.cpp).
struct LagTaps {
    static const int kTaps = 12;
    double c[kTaps] = {};
    bool design(double delay)                                                // samples; false: not possible, too short
    {
        const double pi = 3.14159265358979323846, half = 1.0 + (delay < kTaps - 1 - delay ? delay : kTaps - 1 - delay);
        if (half < 5.0) return false;
        const auto bessel = [](double x) { double s = 1, t = 1; for (int k = 1; k < 40; k++) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
        double sum = 0;
        for (int k = 0; k < kTaps; k++) {
            const double t = k - delay, u = t / half;
            c[k] = fabs(u) >= 1 ? 0.0 : (fabs(t) < 1e-12 ? 1.0 : sin(pi * t) / (pi * t)) * bessel(9.0 * sqrt(1 - u * u)) / bessel(9.0);
            sum += c[k];
        }
        for (double &v : c) v /= sum;
        return true;
    }
};
class LagLine {
public:
    static const int kLongest = 15;
    void clear() { for (double &v : fRing) v = 0; }
    void set(int whole, const LagTaps *taps) { fWhole = whole; fTaps = taps; }    // taps: the rest of the wait after a stage that is late itself
    template <class V> static inline V Step(LagLine &a, LagLine &b, V x)
    {
        a.fAt = (a.fAt + 1) & kLongest; if (V::kPair) b.fAt = (b.fAt + 1) & kLongest;
        double *ra = a.fRing + a.fAt, *rb = b.fRing + b.fAt;
        x.put(ra[0], rb[0]); x.put(ra[kLongest + 1], rb[kLongest + 1]);      // written twice: no wrapping while reading
        ra += kLongest + 1; rb += kLongest + 1;
        if (!a.fTaps && !b.fTaps) return V::get(ra[-a.fWhole], rb[-b.fWhole]);
        if (a.fTaps && b.fTaps) {
            const double *ca = a.fTaps->c, *cb = b.fTaps->c;
            V s = V::get(ca[0], cb[0]) * V::get(ra[0], rb[0]), t = V::get(ca[1], cb[1]) * V::get(ra[-1], rb[-1]);
            for (int k = 2; k < LagTaps::kTaps; k += 2) { s = s + V::get(ca[k], cb[k]) * V::get(ra[-k], rb[-k]); t = t + V::get(ca[k + 1], cb[k + 1]) * V::get(ra[-k - 1], rb[-k - 1]); }
            return s + t;
        }
        return V::of(a.one(ra), b.one(rb));
    }
private:
    double one(const double *r) const { if (!fTaps) return r[-fWhole]; double s = 0; for (int k = 0; k < LagTaps::kTaps; k++) s += fTaps->c[k] * r[-k]; return s; }
    double fRing[2 * (kLongest + 1)] = {};
    const LagTaps *fTaps = nullptr;
    int fAt = 0, fWhole = 0;
};

// ---- Channel9 ----
inline double Channel9::lag() const
{
    double d = 0;
    for (const double *q : { bqA, bqB }) if (q[0] < 0.49999) d += 1.0 - (q[5] + 2.0 * q[6]) / (1.0 + q[5] + q[6]);       // the group delay at 0 Hz; it hardly moves below 10 kHz
    return d;
}
inline bool Channel9::Same(const Channel9 &a, const Channel9 &b)
{
    return (a.bqA[0] < 0.49999) == (b.bqA[0] < 0.49999) && (a.bqB[0] < 0.49999) == (b.bqB[0] < 0.49999) && (a.phattity < 1.0) == (b.phattity < 1.0) && (a.phattity > 0.0) == (b.phattity > 0.0);
}
template <class V> inline V Channel9::Step(Channel9 &a, Channel9 &b, V x)
{
    if (a.bqA[0] < 0.49999) {
        const V y = GLUE_GET(bqA[2]) * x + GLUE_GET(bqA[3]) * GLUE_GET(bqA[7]) + GLUE_GET(bqA[4]) * GLUE_GET(bqA[8]) - GLUE_GET(bqA[5]) * GLUE_GET(bqA[9]) - GLUE_GET(bqA[6]) * GLUE_GET(bqA[10]);
        GLUE_PUT(bqA[8], GLUE_GET(bqA[7])); GLUE_PUT(bqA[7], x); GLUE_PUT(bqA[10], GLUE_GET(bqA[9])); GLUE_PUT(bqA[9], y);
        x = y;
    }
    // the highpass: two states, taking turns; its corner follows the level
    double &ia = a.flip ? a.iirA : a.iirB, &ib = b.flip ? b.iirA : b.iirB;
    const V k = GLUE_GET(localiirAmount) * Abs(V(1.0) - x * GLUE_GET(invNonLin)), iir = V::get(ia, ib) * (V(1.0) - k) + x * k;
    iir.put(ia, ib);
    a.flip = !a.flip; if (V::kPair) b.flip = !b.flip;
    x = x - iir;
    const V dry = x, c = Max(Min(x, V(1.0)), V(-1.0));
    V y(0.0);
    if (a.phattity < 1.0) {                                                  // sin(u |u|) / |u| = u S(u^4)
        const V u = c * V(1.2533141373155), z = u * u;
        const V dist = u * SinOver(z * z);
        y = dry + (dist - dry) * GLUE_GET(density);
    }
    if (a.phattity > 0.0) { const V u = c * V(1.57079633), phat = u * SinOver(u * u); y = y + (phat - y) * GLUE_GET(phattity); }
    x = y;
    const V la = GLUE_GET(lastA), lb = GLUE_GET(lastB), th = GLUE_GET(localthreshold);
    const V clamp = (lb - GLUE_GET(lastC)) * V(0.381966011250105) - (la - lb) * V(0.6180339887498948482045) + (x - la);
    const V now = x;
    x = Sel(clamp > th, la + th, x);
    x = Sel(V(0.0) - clamp > th, la - th, x);
    GLUE_PUT(lastC, lb); GLUE_PUT(lastB, la);
    GLUE_PUT(lastA, now * V(0.381966011250105) + x * V(0.6180339887498948482045));
    x = x * GLUE_GET(C);
    if (a.bqB[0] < 0.49999) {
        const V o = GLUE_GET(bqB[2]) * x + GLUE_GET(bqB[3]) * GLUE_GET(bqB[7]) + GLUE_GET(bqB[4]) * GLUE_GET(bqB[8]) - GLUE_GET(bqB[5]) * GLUE_GET(bqB[9]) - GLUE_GET(bqB[6]) * GLUE_GET(bqB[10]);
        GLUE_PUT(bqB[8], GLUE_GET(bqB[7])); GLUE_PUT(bqB[7], x); GLUE_PUT(bqB[10], GLUE_GET(bqB[9])); GLUE_PUT(bqB[9], o);
        x = o;
    }
    return x;
}

// ---- ToTape9, as the 1.2 chain sets it: bias neutral, its own flutter and head bump off (the transport and the contour do those) ----
inline bool ToTape9::Plain() const { return fabs(bias) <= 0.001 && flutDepth <= 0.0 && headBumpMix <= 0.0; }
inline bool ToTape9::Same(const ToTape9 &a, const ToTape9 &b) { return a.Plain() && b.Plain() && a.spacing == b.spacing && a.slewsing == b.slewsing; }

namespace fast {
template <class V, int N> inline V Average(double *a, double *b, int pa, int pb, V x)
{
    x.put(a[pa & (N - 1)], b[pb & (N - 1)]);
    V s = V::get(a[0], b[0]) + V::get(a[1], b[1]);
    for (int i = 2; i < N; i += 2) s = s + (V::get(a[i], b[i]) + V::get(a[i + 1], b[i + 1]));
    return s * V(1.0 / N);
}
}

template <class V> inline V ToTape9::Dubly(V high, V &x, V &comp, V freq, V amount)
{
    // the original's law: d / (ln(1 + 255 d) / 2.408...), smoothed, times the high part. At 0 nothing moves.
    const V d = Abs(high), adjust = Log(V(1.0) + V(255.0) * d) * V(1.0 / 2.40823996531);
    const V r = d / Sel(adjust > V(0.0), adjust, V(1.0));
    comp = Sel(d > V(0.0), comp * (V(1.0) - freq) + r * freq, comp);
    x = x + high * comp * amount;
    return comp;
}

// ClipOnly3 and the slew limit after it; one channel. The original's two histories are filled by loops that run downwards, so every slot holds the
// newest value: the limit follows this sample's step alone, and the stage is one sample late at any rate (kLag).
inline double ToTape9::clip(double x)
{
    if (wasPosClip || wasNegClip || x > 0.9085097 || x < -0.9085097) {
        const double noise = 1.0 - double(fpd) * (0.076 / UINT32_MAX);
        if (wasPosClip) lastSample = x < lastSample ? (0.9085097 * noise) + (x * (1.0 - noise)) : 0.94;
        wasPosClip = false;
        if (x > 0.9085097) { wasPosClip = true; x = (0.9085097 * noise) + (lastSample * (1.0 - noise)); }
        if (wasNegClip) lastSample = x > lastSample ? (-0.9085097 * noise) + (x * (1.0 - noise)) : -0.94;
        wasNegClip = false;
        if (x < -0.9085097) { wasNegClip = true; x = (-0.9085097 * noise) + (lastSample * (1.0 - noise)); }
    }
    fpd ^= fpd << 13; fpd ^= fpd >> 17; fpd ^= fpd << 5;                     // once a sample, as the original's dither does
    const double out = lastSample, room = 1.0 + fabs(out - x) * 1.3986013;  // |out| is held under 0.94 / room; the division only when it is over
    lastSample = wasPosClip || wasNegClip ? x * (spacing + 1) / spacing : x;
    if (fabs(out) * room > 0.94) return out < 0 ? -0.94 / room : 0.94 / room;
    return out;
}

template <class V> inline V ToTape9::Step(ToTape9 &a, ToTape9 &b, V x)
{
    if (!a.Plain()) return V::of(a.process(x.first()), V::kPair ? b.process(x.second()) : 0.0);
    x = x * GLUE_GET(inputGain);
    {   // Dubly encode
        const V f = GLUE_GET(iirEncFreq), iir = GLUE_GET(iirEnc) * (V(1.0) - f) + x * f, rest = x - iir;
        GLUE_PUT(iirEnc, iir);
        const V high = Max(Min(rest * V(2.848) + GLUE_GET(avgEnc), V(1.0)), V(-1.0));
        GLUE_PUT(avgEnc, rest * V(1.152));
        V comp = GLUE_GET(compEnc);
        GLUE_PUT(compEnc, Dubly(high, x, comp, f, GLUE_GET(dublyAmount)));
    }
    {   // tiny hysteresis
        const V m = Abs(x), q = V(1.0) - m;
        const V h = Max(Min(GLUE_GET(hysteresis) + x * m, V(0.011449)), V(-0.011449)) * V(0.999);
        GLUE_PUT(hysteresis, h);
        x = x + h * q * q * V(0.012);
    }
    const int pa = a.avgPos, pb = b.avgPos, n = a.slewsing;
    const auto dark = [&](V d, double *a32, double *b32, double *a16, double *b16, double *a8, double *b8, double *a4, double *b4, double *a2, double *b2) {
        if (n > 31) d = fast::Average<V, 32>(a32, b32, pa, pb, d);
        if (n > 15) d = fast::Average<V, 16>(a16, b16, pa, pb, d);
        if (n > 7) d = fast::Average<V, 8>(a8, b8, pa, pb, d);
        if (n > 3) d = fast::Average<V, 4>(a4, b4, pa, pb, d);
        return fast::Average<V, 2>(a2, b2, pa, pb, d);
    };
    const V before = dark(x, a.avg32, b.avg32, a.avg16, b.avg16, a.avg8, b.avg8, a.avg4, b.avg4, a.avg2, b.avg2);
    const V depth = V(2.0) * Min(Abs(GLUE_GET(lastDark) - x) * V(0.12) * GLUE_GET(overallscale), V(1.0));
    GLUE_PUT(lastDark, before);
    x = x * (V(1.0) - depth) + before * depth;
    {   // TapeHack: the original's own series
        x = Max(Min(x, V(2.305929007734908)), V(-2.305929007734908));
        const V z = x * x, z2 = z * z;
        x = x * ((V(1.0) + z * V(-1.0 / 6.0)) + z2 * ((V(1.0 / 69.0) + z * V(-1.0 / 2530.08)) + z2 * (V(1.0 / 224985.6) + z * V(-1.0 / 9979200.0))));
    }
    const V after = dark(x, a.post32, b.post32, a.post16, b.post16, a.post8, b.post8, a.post4, b.post4, a.post2, b.post2);
    a.avgPos = (pa + 1) & 31; if (V::kPair) b.avgPos = (pb + 1) & 31;
    x = x * (V(1.0) - depth) + after * depth;
    {   // Dubly decode
        const V f = GLUE_GET(iirDecFreq), iir = GLUE_GET(iirDec) * (V(1.0) - f) + x * f, rest = x - iir;
        GLUE_PUT(iirDec, iir);
        const V high = Max(Min(rest * V(2.628) + GLUE_GET(avgDec), V(1.0)), V(-1.0));
        GLUE_PUT(avgDec, rest * V(1.372));
        V comp = GLUE_GET(compDec);
        GLUE_PUT(compDec, Dubly(high, x, comp, f, GLUE_GET(outlyAmount)));
    }
    x = x * GLUE_GET(outputGain);
    return V::of(a.clip(x.first()), V::kPair ? b.clip(x.second()) : 0.0);
}

// ---- the compressor ----
template <class V> inline V Comp::CurveOf(const Cell &a, const Cell &b, V over)
{
    V g(0.0);
    const V W = GLUE_GET(knee);
    if (!a.vari || !b.vari) {                                                // a ratio with a quadratic knee
        const V t = Max(over + V(0.5) * W, V(0.0));
        g = Sel(over + over > W, GLUE_GET(slope) * over, GLUE_GET(bend) * t * t);
    }
    if (a.vari || b.vari) {                                                  // vari-mu: what gets through approaches W dB
        const V s = Sel(over > V(0.0), W * (V(1.0) - Exp(V(0.0) - over * GLUE_GET(invKnee))) - over, V(0.0));
        g = Sel(GLUE_GET(isVari) > V(0.5), s, g);
    }
    return g;
}
template <class V> inline V Comp::DetectStep(Cell &a, Cell &b, V x, V T)     // |x| -> where the reduction is heading, dB
{
    const V p = GLUE_GET(peak), k = p + (x - p) * GLUE_GET(cDet), peak = Sel(x > p, x, k), level = Db(peak + V(1e-10)), target = CurveOf(a, b, level - T);
    GLUE_PUT(peak, peak); GLUE_PUT(level, level); GLUE_PUT(target, target);
    return target;
}
template <class V> inline V Comp::FastStep(Cell &a, Cell &b, V target)
{
    const V fast = GLUE_GET(fast), down = fast - Min((fast - target) * GLUE_GET(cA), GLUE_GET(slew)), up = fast + (target - fast) * GLUE_GET(cR);
    const V f = Sel(fast > target, down, up);
    GLUE_PUT(fast, f);
    return f;
}
template <class V> inline V Comp::CellStep(Cell &a, Cell &b, V x, V T)
{
    const V target = DetectStep(a, b, x, T), f = FastStep(a, b, target), slow = GLUE_GET(slow);
    const V s = slow + (target - slow) * Sel(slow > target, GLUE_GET(cSA), GLUE_GET(cSR));
    GLUE_PUT(slow, s);
    return Min(f, GLUE_GET(share) * s);                                      // after a short hit the slow memory is nearly empty: it lets go fast
}
template <class V> inline V Comp::OptoStep(Cell &a, Cell &b, V x, V T, V cWork, V cRest)
{
    const V target = DetectStep(a, b, x, T), f = FastStep(a, b, target), slow = GLUE_GET(slow), worked = GLUE_GET(worked);
    const V load = Min(V(0.0) - target * V(0.1), V(1.0)), w = worked + (load - worked) * Sel(load > worked, cWork, cRest);
    GLUE_PUT(worked, w);
    const V s = slow + (target - slow) * Sel(slow > target, GLUE_GET(cSA), GLUE_GET(cSR) + (GLUE_GET(cSRslow) - GLUE_GET(cSR)) * w);
    GLUE_PUT(slow, s);
    return V(0.5) * (f + s);
}
template <class V> inline void Comp::LiftStep(Comp &a, Comp &b, V x)
{
    // Two followers share one release: on a hit the fast one leads, and the distance between them is the hit. How far it is lifted follows how
    // hard that hit is compressed (full at 8 dB), so a quiet note under the threshold is left alone.
    V f = GLUE_GET(fHitFast), s = GLUE_GET(fHitSlow);
    const V r = GLUE_GET(cHitR);
    f = f + (x - f) * Sel(x > f, GLUE_GET(cHitFast), r);
    s = s + (f - s) * Sel(f > s, GLUE_GET(cHitSlow), r);
    GLUE_PUT(fHitFast, f); GLUE_PUT(fHitSlow, s);
    const auto hit = f > s;
    V lift(0.0);
    if (Any(hit)) {
        const V h = Db((f + V(1e-10)) / (s + V(1e-10))), push = Min(GLUE_GET(fCell.target) * V(-0.125), V(1.0));
        lift = Sel(hit, Min(V(0.7) * h * push, GLUE_GET(fLiftMost)), V(0.0));
    }
    GLUE_PUT(fLiftDb, lift); GLUE_PUT(fCutDb, lift * GLUE_GET(fClipShare));
}
inline void Comp::gapStep()                                                   // downward expander, 2:1: opens in 1 ms, stays open 60 ms, closes slowly
{
    const double under = fThresh - CompDesign::kGapUnderDb - fCell.level, want = under <= 0.0 ? 0.0 : (under < fGapRange ? -under : -fGapRange);
    if (want >= fGap) { fGap += (want - fGap) * cGapOpen; fGapHold = fGapHoldLen; }
    else if (fGapHold > 0) fGapHold--;
    else fGap += (want - fGap) * cGapClose;
    fLiftDb = (fLiftMost > 0 ? fLiftDb : 0.0) + fGap;
}
template <class V> inline V Comp::Control(Comp &a, Comp &b, V x)              // |x| -> the gain in dB
{
    V gr = CellStep(a.fCell, b.fCell, x, GLUE_GET(fCellT));
    if (a.fOptoOn && b.fOptoOn) gr = gr + OptoStep(a.fOpto, b.fOpto, x * Gain(gr), GLUE_GET(fThresh), GLUE_GET(cWork), GLUE_GET(cRest));
    else if (a.fOptoOn || b.fOptoOn) {
        double g[2]; gr.put(g[0], g[1]);
        if (a.fOptoOn) g[0] += OptoStep(a.fOpto, a.fOpto, V1(x.first()) * Gain(V1(g[0])), V1(a.fThresh), V1(a.cWork), V1(a.cRest)).v;
        else g[1] += OptoStep(b.fOpto, b.fOpto, V1(x.second()) * Gain(V1(g[1])), V1(b.fThresh), V1(b.cWork), V1(b.cRest)).v;
        gr = V::get(g[0], g[1]);
    }
    GLUE_PUT(fGrDb, gr);
    if (a.fLiftMost > 0 && b.fLiftMost > 0) LiftStep(a, b, x);
    else if (a.fLiftMost > 0) LiftStep(a, a, V1(x.first()));
    else if (b.fLiftMost > 0) LiftStep(b, b, V1(x.second()));
    if (a.fGapRange > 0) a.gapStep();
    if (V::kPair && b.fGapRange > 0) b.gapStep();
    const V gain = gr + GLUE_GET(fMakeupDb) + GLUE_GET(fLiftDb), room = V(CompDesign::kCeilingDb) - GLUE_GET(fCell.level);
    return Min(gain, Max(room, V(0.0)));                                     // makeup and lift never take a peak over the ceiling
}
template <class V> inline V Comp::Shape(Comp &a, Comp &b, V y, V gain)
{
    if (a.fCutDb > 0.0 || b.fCutDb > 0.0) {                                  // the top of a lifted hit, cut and rounded
        const V cut = GLUE_GET(fCutDb), top = GLUE_GET(fCell.peak) * gain * Gain(V(0.0) - cut), k = V(1.0) - V(0.15) * Min(cut, V(1.0)), m = Abs(y);
        const auto over = Both(m > k * top, Both(cut > V(0.0), top > V(1e-9)));
        if (Any(over)) {
            const V r = V(1.0) - k, safe = Sel(over, top, V(1.0)), room = Sel(over, r, V(1.0));
            const V c = (k + r * Tanh((m / safe - k) / room)) * top;
            y = Sel(over, Sel(y > V(0.0), c, V(0.0) - c), y);
        }
    }
    if (a.fDrive > 0.0 && b.fDrive > 0.0) return GLUE_GET(fGritTop) * Tanh(y * GLUE_GET(fGritInv));
    if (a.fDrive > 0.0 || b.fDrive > 0.0) {
        double o[2]; y.put(o[0], o[1]);
        if (a.fDrive > 0.0) o[0] = a.fGritTop * Tanh(V1(o[0] * a.fGritInv)).v; else o[1] = b.fGritTop * Tanh(V1(o[1] * b.fGritInv)).v;
        return V::get(o[0], o[1]);
    }
    return y;
}
template <class V> inline V Comp::Step(Comp &a, Comp &b, V x)                 // both on; each with its own side-chain
{
    const V g = Gain(Control(a, b, Abs(x)));
    return Shape(a, b, x * g, g);
}
inline V2 Comp::StepLinked(Comp &a, Comp &b, V2 x, double key)                // both on: one side-chain
{
    const double g = Gain(Control(a, a, V1(key))).v;
    b.fGrDb = a.fGrDb; b.fLiftDb = a.fLiftDb; b.fCell.peak = a.fCell.peak; b.fCutDb = a.fCutDb;
    return Shape(a, b, x * V2(g), V2(g));
}

// ---- Vari-mu ----
template <class V> inline V VariMu::Colour(VariMu &a, VariMu &b, V y)
{
    const V l = Abs(y), p = GLUE_GET(fPeak), peak = Sel(l > p, l, p * GLUE_GET(fPeakR)), r = GLUE_GET(fComp.fGrDb) * V(-kH2PerDb);
    GLUE_PUT(fPeak, peak);
    const auto on = peak > V(1e-9);
    const V z = y + Sel(on, r * (y * y - V(0.5) * peak * peak) / Sel(on, peak, V(1.0)), V(0.0)), dc = GLUE_GET(fDc) + GLUE_GET(fDcA) * (z - GLUE_GET(fDc));
    GLUE_PUT(fDc, dc);
    return z - dc;
}
template <class V> inline V VariMu::Makeup(VariMu &a, VariMu &b, V in, V peak)
{
    const V was = GLUE_GET(fIn), level = Sel(in > was, in, was * GLUE_GET(fPeakR)), avg = GLUE_GET(fAverageDb);
    GLUE_PUT(fIn, level);
    const V now = Sel(level > V(kSilence), avg + GLUE_GET(fAverageA) * (V(0.0) - GLUE_GET(fComp.fGrDb) - avg), avg);
    GLUE_PUT(fAverageDb, now);
    const V g = Gain(now), over = g * peak;
    const auto high = over > V(kCeiling);
    if (!Any(high)) return g;
    return Sel(high, Sel(V(kCeiling) > peak, V(kCeiling) / Max(peak, V(1e-9)), V(1.0)), g);
}
template <class V> inline V VariMu::Step(VariMu &a, VariMu &b, V x)           // both on
{
    const V y = Colour(a, b, Comp::Step(a.fComp, b.fComp, x));
    return y * Makeup(a, b, Abs(x), GLUE_GET(fPeak));
}
inline V2 VariMu::StepLinked(VariMu &a, VariMu &b, V2 x)                      // both on: one side-chain and one makeup, or the image moves
{
    const double la = fabs(x.lo()), lb = fabs(x.hi()), in = la > lb ? la : lb;
    const V2 y = Colour(a, b, Comp::StepLinked(a.fComp, b.fComp, x, in));
    const double g = Makeup(a, a, V1(in), V1(a.fPeak > b.fPeak ? a.fPeak : b.fPeak)).v;
    b.fAverageDb = a.fAverageDb; b.fIn = a.fIn;
    return y * V2(g);
}

} // namespace glue

#undef GLUE_GET
#undef GLUE_PUT
