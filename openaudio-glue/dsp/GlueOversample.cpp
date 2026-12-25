// OpenAudio Glue - oversampling (see GlueOversample.h).
#include "GlueOversample.h"
#include <algorithm>
#include <cmath>

namespace glue {

static const double kPi = 3.14159265358979323846;
static const double kPassHz = 20000.0, kStopDb = 90.0;

static const char *kQualityNames[kQualityCount] = { "Live", "Studio", "Max" };
const char *QualityName(int q) { return (q >= 0 && q < kQualityCount) ? kQualityNames[q] : "?"; }

int OversampleFactor(int quality, double baseRate)
{
    const double want = quality == kQualityMax ? 176400.0 : (quality == kQualityStudio ? 88200.0 : 0.0);
    int f = 1;
    while (f < 4 && baseRate * f < want - 1.0) f *= 2;
    return f;
}

static double Bessel0(double x)
{
    double s = 1, t = 1;
    for (int k = 1; k < 50; k++) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; if (t < 1e-17 * s) break; }
    return s;
}

void HalfBand::make(int taps, double beta)
{
    fTaps = taps;
    fM = (taps + 1) / 2;
    const int mid = (taps - 1) / 2;
    fC.assign(fM, 0.0);
    double sum = 0;
    for (int i = 0, j = 0; i < taps; i += 2, j++) {              // even indices: the non-centre phase (the centre, mid, is odd)
        const double t = i - mid, r = 2.0 * t / (taps - 1);
        fC[j] = sin(kPi * t / 2) / (kPi * t) * Bessel0(beta * sqrt(std::max(0.0, 1 - r * r))) / Bessel0(beta);
        sum += fC[j];
    }
    for (double &c : fC) c *= 0.5 / sum;                         // that phase sums to 0.5: unity at DC
    fUp.assign(2 * fM, 0.0); fDn.assign(2 * fM, 0.0); fOdd.assign(2 * fM, 0.0);
    fUpAt = fDnAt = 0;
}

double HalfBand::gainDb(double hz, double highRate) const
{
    const double w = 2 * kPi * hz / highRate;
    const int mid = (fTaps - 1) / 2;
    double re = 0.5 * cos(w * mid), im = -0.5 * sin(w * mid);    // the centre tap
    for (int i = 0, j = 0; i < fTaps; i += 2, j++) { re += fC[j] * cos(w * i); im -= fC[j] * sin(w * i); }
    return 20 * log10(sqrt(re * re + im * im) + 1e-300);        // H itself: the up path's x2 only makes up for the zero-stuffing
}

void HalfBand::design(double lowRate, double passHz, double stopDb)
{
    // A half-band is symmetric about lowRate / 2: |H| at (lowRate - f) is 1 - |H| at f, so the stopband's edge mirrors the passband's droop
    // at passHz. For each length, the window that gives the deepest stopband over the whole band; the shortest length that reaches stopDb.
    const double high = 2 * lowRate, stopFrom = lowRate - passHz;
    auto worstStop = [&](void) { double s = -1e9; for (int k = 0; k <= 48; k++) s = std::max(s, gainDb(stopFrom + (lowRate - stopFrom) * k / 48.0, high)); return s; };
    int bestTaps = 0; double bestBeta = 0, bestStop = 1e9;
    for (int taps = 7; taps <= kMaxTaps; taps += 4) {
        double b = 0, s = 1e9;
        for (double beta = 3.0; beta <= 14.0; beta += 0.25) { make(taps, beta); const double w = worstStop(); if (w < s) { s = w; b = beta; } }
        if (s < bestStop) { bestStop = s; bestTaps = taps; bestBeta = b; }
        if (-s >= stopDb) break;
    }
    make(bestTaps, bestBeta);
    fStopDb = -bestStop;
    fPassDb = 2 * gainDb(passHz, high);
}

void HalfBand::reset()
{
    std::fill(fUp.begin(), fUp.end(), 0.0); std::fill(fDn.begin(), fDn.end(), 0.0); std::fill(fOdd.begin(), fOdd.end(), 0.0);
    fUpAt = fDnAt = 0;
}

void Oversampler::setup(double baseRate, int factor)
{
    fBase = baseRate;
    fFactor = factor == 4 ? 4 : (factor == 2 ? 2 : 1);
    fLatency = 0;
    if (fFactor >= 2) { fS1.design(baseRate, std::min(kPassHz, 0.46 * baseRate), kStopDb); fLatency += fS1.delay(); }
    if (fFactor == 4) { fS2.design(2 * baseRate, std::min(kPassHz, 0.46 * baseRate), kStopDb); fLatency += (fS2.taps() + 1) / 4; }
    reset();
}

void Oversampler::reset()
{
    fS1.reset(); fS2.reset();
    fPad = 0;
}

} // namespace glue
