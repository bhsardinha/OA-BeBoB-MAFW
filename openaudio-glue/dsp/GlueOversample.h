// OpenAudio Glue - oversampling for the saturating stages (docs/GLUE_QUALITY_PLAN_v1.md "Quality"; user, 2026-12-22: "studio default,
// linear-phase"). Half-band FIR stages with a Kaiser window, polyphase. Up then down is a pure delay of latency() base-rate samples, flat to
// 20 kHz, so processed, switched-off and bypassed channels stay phase-identical (they wait the same samples). No allocation after setup().
#pragma once
#include <emmintrin.h>
#include <vector>

namespace glue {

enum Quality { kQualityLive, kQualityStudio, kQualityMax, kQualityCount };
const char *QualityName(int quality);
// Live 1; Studio: the inside runs at 88.2 kHz or more (2x at 44.1/48); Max: at 176.4 kHz or more (4x at 44.1/48, 2x at 88.2/96).
int OversampleFactor(int quality, double baseRate);

// One stage between a low rate r and 2r. N = 4K - 1 taps; every other tap is 0 except the centre (0.5).
class HalfBand {
public:
    static const int kMaxTaps = 159;
    // The shortest design with at least stopDb from (r - passHz) to r at the high rate (the passband up to passHz is then flat within the same
    // ripple); past kMaxTaps, the deepest stopband reachable at kMaxTaps (stopbandDb() tells).
    void design(double lowRate, double passHz, double stopDb);
    void reset();
    int taps() const { return fTaps; }
    double stopbandDb() const { return fStopDb; }
    double passbandDb() const { return fPassDb; }                // deviation at passHz, up and down together
    int delay() const { return (fTaps - 1) / 2; }                // up and down together, in low-rate samples
    // low rate in, two samples at the high rate out
    inline void up(double x, double &y0, double &y1)
    {
        fUpAt = fUpAt == 0 ? fM - 1 : fUpAt - 1;
        fUp[fUpAt] = fUp[fUpAt + fM] = x;
        const double *b = &fUp[fUpAt];
        y0 = 2.0 * Dot(b);
        y1 = b[fM / 2 - 1];                                      // the centre phase: a pure delay (0.5, times 2)
    }
    // two samples at the high rate in, one out
    inline double down(double x0, double x1)
    {
        fDnAt = fDnAt == 0 ? fM - 1 : fDnAt - 1;
        fDn[fDnAt] = fDn[fDnAt + fM] = x0;
        fOdd[fDnAt] = fOdd[fDnAt + fM] = x1;
        return Dot(&fDn[fDnAt]) + 0.5 * fOdd[fDnAt + fM / 2];
    }
private:
    inline double Dot(const double *b) const                     // M is a multiple of 4 (N = 4K - 1 gives M = 2K; K even or padded)
    {
        const double *c = fC.data();
        __m128d s0 = _mm_setzero_pd(), s1 = s0;
        int i = 0;
        for (; i + 4 <= fM; i += 4) { s0 = _mm_add_pd(s0, _mm_mul_pd(_mm_loadu_pd(c + i), _mm_loadu_pd(b + i))); s1 = _mm_add_pd(s1, _mm_mul_pd(_mm_loadu_pd(c + i + 2), _mm_loadu_pd(b + i + 2))); }
        double t[2]; _mm_storeu_pd(t, _mm_add_pd(s0, s1));
        for (; i < fM; i++) t[0] += c[i] * b[i];
        return t[0] + t[1];
    }
    void make(int taps, double beta);
    double gainDb(double hz, double highRate) const;            // 20 log10 |H| of the filter
    int fTaps = 0, fM = 0;
    double fStopDb = 0, fPassDb = 0;
    std::vector<double> fC;                                      // the M = (N + 1) / 2 taps of the non-centre phase
    std::vector<double> fUp, fDn, fOdd;                          // rings, written twice so a window is contiguous
    int fUpAt = 0, fDnAt = 0;
};

class Oversampler {
public:
    void setup(double baseRate, int factor);                     // factor 1, 2 or 4; allocates and designs (not on the audio thread)
    void reset();
    int factor() const { return fFactor; }
    double innerRate() const { return fBase * fFactor; }
    int latency() const { return fLatency; }                     // base-rate samples, a whole number
    const HalfBand &stage(int i) const { return i == 0 ? fS1 : fS2; }
    // One base-rate sample through `inner` at the inner rate (inner(double) -> double, called factor() times).
    template <class F> inline double process(double x, F &&inner)
    {
        if (fFactor == 1) return inner(x);
        double a, b;
        fS1.up(x, a, b);
        if (fFactor == 2) { const double r0 = inner(a); return fS1.down(r0, inner(b)); }
        double q0, q1, q2, q3;
        fS2.up(a, q0, q1);
        fS2.up(b, q2, q3);
        const double y0 = inner(q0), y1 = inner(q1), y2 = inner(q2), y3 = inner(q3);
        const double r0 = fS2.down(y0, y1), r1 = fS2.down(y2, y3);
        const double d0 = fPad;                                  // one sample at 2x: makes the second stage's delay whole at the base rate
        fPad = r1;
        return fS1.down(d0, r0);
    }
    // A pair in step (a linked pair: inner2(double &a, double &b) sees both sides at every inner sample, for a shared side-chain).
    template <class F> static void processPair(Oversampler &A, Oversampler &B, double &xa, double &xb, F &&inner2)
    {
        if (A.fFactor == 1) { inner2(xa, xb); return; }
        double a0, a1, b0, b1;
        A.fS1.up(xa, a0, a1); B.fS1.up(xb, b0, b1);
        if (A.fFactor == 2) {
            inner2(a0, b0); inner2(a1, b1);
            xa = A.fS1.down(a0, a1); xb = B.fS1.down(b0, b1);
            return;
        }
        double qa[4], qb[4];
        A.fS2.up(a0, qa[0], qa[1]); A.fS2.up(a1, qa[2], qa[3]);
        B.fS2.up(b0, qb[0], qb[1]); B.fS2.up(b1, qb[2], qb[3]);
        for (int i = 0; i < 4; i++) inner2(qa[i], qb[i]);
        const double ra0 = A.fS2.down(qa[0], qa[1]), ra1 = A.fS2.down(qa[2], qa[3]);
        const double rb0 = B.fS2.down(qb[0], qb[1]), rb1 = B.fS2.down(qb[2], qb[3]);
        const double da = A.fPad, db = B.fPad;
        A.fPad = ra1; B.fPad = rb1;
        xa = A.fS1.down(da, ra0); xb = B.fS1.down(db, rb0);
    }
private:
    double fBase = 48000;
    int fFactor = 1, fLatency = 0;
    HalfBand fS1, fS2;
    double fPad = 0;
};

} // namespace glue
