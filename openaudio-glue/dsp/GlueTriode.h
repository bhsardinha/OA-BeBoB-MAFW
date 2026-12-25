// OpenAudio Glue - the Tube stage of 1.2 (docs/GLUE_QUALITY_PLAN_v1.md "Tube split"; user, 2026-12-22: "i want the varimu style compression
// but i want even harmonics also"). Own code: a single-ended triode's transfer curve, so the second harmonic leads and the third joins when it
// is pushed. No dynamics: the compression is the Vari-mu stage's.
//   grid    v = bias + x, the bias between cutoff (v = -1) and grid conduction (v = 0), nearer cutoff
//   plate   I = softplus(v + 1)^1.5: Child's three-halves law, with a soft cutoff; the grid stops it near v = 0 (grid current)
//   out     (I(bias + x) - I(bias)) / I'(bias): unity for small signals, not inverted; then the coupling capacitor (3 Hz high-pass)
// The shape (bias, softness) is fixed; each level only sets the gain into it (GetStagePreset). Design values (2026-12-22).
#pragma once
#include "GlueFast.h"

namespace glue {

struct Triode {
    static constexpr double kBias = -0.5, kCutoffSoft = 8.0, kGridSoft = 6.0, kCouplingHz = 3.0;
    void reset(double sampleRate);
    double process(double x);
    template <class V> static V Step(Triode &a, Triode &b, V x);                // GlueStages.h
    static bool Same(const Triode &, const Triode &) { return true; }
    static inline V1 Curve(V1 v) { double f; const double *c = At(v.v, f); return c[0] + f * (c[1] + f * (c[2] + f * c[3])); }     // as PlateFast
    static inline V2 Curve(V2 v)
    {
        double fa, fb; const double *a = At(v.lo(), fa), *b = At(v.hi(), fb);
        const V2 f = V2::of(fa, fb), a0 = _mm_loadu_pd(a), a2 = _mm_loadu_pd(a + 2), b0 = _mm_loadu_pd(b), b2 = _mm_loadu_pd(b + 2);
        const V2 c0 = _mm_unpacklo_pd(a0.v, b0.v), c1 = _mm_unpackhi_pd(a0.v, b0.v), c2 = _mm_unpacklo_pd(a2.v, b2.v), c3 = _mm_unpackhi_pd(a2.v, b2.v);
        return c0 + f * (c1 + f * (c2 + f * c3));
    }
    static double Plate(double v);                               // exact (the table is built from it)
    static double PlateFast(double v);                           // the table: v in [-12, 12], 8192 intervals, cubic Hermite; constant outside
private:
    static const int kPieces = 8192;
    static const double *sPieces;                                // four numbers a piece, over [-12, 12]; built at the first reset()
    static inline const double *At(double v, double &f)
    {
        double p = (v + 12.0) * (kPieces / 24.0);
        p = p > 0 ? (p < kPieces - 1e-9 ? p : kPieces - 1e-9) : 0;
        const int i = (int)p;
        f = p - i;
        return sPieces + 4 * i;
    }
    double fRest = 0, fSlope = 1, fInv = 1, fDcA = 0, fDc = 0;
};

} // namespace glue
