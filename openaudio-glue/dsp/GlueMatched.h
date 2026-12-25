// OpenAudio Glue - second-order sections that follow their analog response to 20 kHz (docs/GLUE_QUALITY_PLAN_v1.md "EQ to 20 kHz"), and the
// EQ's loudness compensation ("Gain structure").
// Poles by the impulse-invariant mapping (z = e^{sT}); the numerator by a least-squares fit of the analog magnitude, relative error, over a
// log grid up to Nyquist - M. Vicanek, "Matched Second Order Digital Filters" (2016), whose |B|^2 = B0 phi0 + B1 phi1 + B2 phi2 is linear in
// (B0, B1, B2), fitted at many frequencies instead of three. A boost high shelf whose poles would sit near or above Nyquist is the exact
// inverse of the matching cut. Measured (2026-12-22, prototype): worst error to 20 kHz over the EQ's ranges 0.68 dB at 44.1 kHz (a -12 dB cut
// at 12 kHz), 0.34 at 48, 0.07 at 88.2/96, 0.015 at 176.4/192; the cookbook's: 3.8, 3.2, 0.96, 0.24 dB.
#pragma once
#include "GlueEQ.h"

namespace glue {

enum SectionKind { kSectionPeak, kSectionLowShelf, kSectionHighShelf };

// q: the peak's Q (the shelves keep slope S = 1). The analog prototypes of R. Bristow-Johnson's cookbook.
double AnalogSectionDb(int kind, double f0, double gainDb, double q, double atHz);
BiquadCoeffs MatchedSection(int kind, double f0, double gainDb, double q, double rate);
double SectionDb(const BiquadCoeffs &c, double rate, double atHz);

// The gain (dB) that keeps the loudness of pink noise, K-weighted (ITU-R BS.1770-4's pre-filter, its analog equivalent), the same through a
// response: magnitudeDb(hz) is the response. Integrated over 20 Hz ... 20 kHz on a log grid (pink: equal power per octave).
template <class F> double LoudnessCompensationDb(F &&magnitudeDb);
double KWeightingDb(double hz);

template <class F> double LoudnessCompensationDb(F &&magnitudeDb)
{
    const int n = 96;
    double num = 0, den = 0;
    for (int i = 0; i < n; i++) {
        const double hz = 20.0 * pow(1000.0, (i + 0.5) / n), w = pow(10.0, KWeightingDb(hz) / 10.0), h = pow(10.0, magnitudeDb(hz) / 10.0);
        num += w * h; den += w;
    }
    return -10.0 * log10(num / den);
}

} // namespace glue
