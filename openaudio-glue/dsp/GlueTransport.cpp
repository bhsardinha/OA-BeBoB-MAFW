// OpenAudio Glue - the shared tape transport (see GlueTransport.h).
#include "GlueTransport.h"

namespace glue {

static const double kPi = 3.14159265358979323846;
struct Part { double hz15, hz30, share, weight15, weight30; };   // weight: DIN 45507 at that frequency
static const Part kPart[Transport::kParts] = {
    { 1.03,  1.03,  0.20, 0.62, 0.62 },
    { 1.71,  1.71,  0.20, 0.83, 0.83 },
    { 13.33, 26.67, 0.35, 0.65, 0.42 },
    { 26.67, 53.33, 0.25, 0.42, 0.23 },
};
static const double kPhase[2][Transport::kParts] = { { 0.0, 2.1, 4.0, 1.3 }, { 1.7, 5.2, 0.6, 3.9 } };

void Transport::setup(double rate, int ips, int machine)
{
    fRate = rate;
    fWeighted = fMax = 0;
    for (int i = 0; i < kParts; i++) {
        const double hz = ips == 15 ? kPart[i].hz15 : kPart[i].hz30, weight = ips == 15 ? kPart[i].weight15 : kPart[i].weight30;
        const double speed = kWeightedPeak * kPart[i].share / weight;                     // peak speed error of this part, unweighted
        fW[i] = 2 * kPi * hz / rate;
        fA[i] = speed / fW[i];                                                            // its timing error: the integral, in samples
        fP[i] = kPhase[machine == kTransportMixdown][i];
        fWeighted += speed * weight;
        fMax += fA[i];
    }
    fSegment = INT64_MIN;
}

double Transport::MaxSeconds()
{
    double worst = 0;
    for (int ips = 15; ips <= 30; ips += 15) { Transport t; t.setup(1.0, ips, kTransportMultitrack); if (t.fMax > worst) worst = t.fMax; }
    return worst;
}

double Transport::at(int64_t n) const
{
    double y = 0;
    for (int i = 0; i < kParts; i++) y += fA[i] * sin(fmod(fW[i] * (double)n, 2 * kPi) + fP[i]);
    return y;
}

double Transport::offset(int64_t n)
{
    const int64_t seg = n >= 0 ? n / kStep : (n - kStep + 1) / kStep;
    if (seg != fSegment) {
        fFrom = seg == fSegment + 1 ? fTo : at(seg * kStep);
        fTo = at((seg + 1) * kStep);
        fSegment = seg;
    }
    return fFrom + (fTo - fFrom) * (double)(n - seg * kStep) / kStep;
}

static double Bessel0(double x) { double s = 1, t = 1; for (int k = 1; k < 40; k++) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; }

const double *TransportReader::Table()
{
    static const std::vector<double> table = [] {
        std::vector<double> t((size_t)((kPhases + 1) * kTaps));
        const double beta = 7.0;
        for (int p = 0; p <= kPhases; p++) {
            double sum = 0;
            for (int i = 0; i < kTaps; i++) {
                const double d = i - (kTaps / 2 - 1) - (double)p / kPhases, r = d / (kTaps / 2);
                const double sinc = fabs(d) < 1e-12 ? 1.0 : sin(kPi * d) / (kPi * d);
                const double v = fabs(r) >= 1 ? 0.0 : sinc * Bessel0(beta * sqrt(1 - r * r)) / Bessel0(beta);
                t[(size_t)(p * kTaps + i)] = v; sum += v;
            }
            for (int i = 0; i < kTaps; i++) t[(size_t)(p * kTaps + i)] /= sum;
        }
        return t;
    }();
    return table.data();
}

void TransportReader::reset(double rate)
{
    fTable = Table();
    fLatency = Latency(rate);
    fAt = 0;
    for (double &v : fRing) v = 0;
}

} // namespace glue
