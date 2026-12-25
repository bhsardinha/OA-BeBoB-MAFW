// OpenAudio Glue - the bus compressor's API mode (see GlueBusComp.h).
#include "GlueBusComp.h"
#include "GlueStages.h"
#include <cmath>
#include <complex>

namespace glue {

static const double kPi = 3.14159265358979323846;
static double Coef(double ms, double rate) { return 1.0 - exp(-1.0 / (rate * ms * 0.001)); }
static int Held(int v, int n) { return v < 0 ? 0 : (v >= n ? n - 1 : v); }

// ---- the tilt: first-order sections, two to a biquad ----
struct First { double b0, b1, a1; };
static double Warp(double hz, double rate) { return tan(kPi * (hz < 0.45 * rate ? hz : 0.45 * rate) / rate); }
static First Shelf(double zeroHz, double poleHz, double rate)          // 1 at DC, rising from zeroHz to poleHz
{
    const double z = 1 / Warp(zeroHz, rate), p = 1 / Warp(poleHz, rate), n = 1 / (1 + p);
    return { (1 + z) * n, (1 - z) * n, (1 - p) * n };
}
static First Highpass(double hz, double rate) { const double k = Warp(hz, rate), n = 1 / (1 + k); return { n, -n, (k - 1) * n }; }
static void Join(Biquad &q, First a, First b)
{
    q.b0 = a.b0 * b.b0; q.b1 = a.b0 * b.b1 + a.b1 * b.b0; q.b2 = a.b1 * b.b1;
    q.a1 = a.a1 + b.a1; q.a2 = a.a1 * b.a1;
}
double ApiComp::tiltDb(double hz) const
{
    const std::complex<double> z = std::polar(1.0, -2 * kPi * hz / fRate);
    double db = 0;
    for (int i = 0; i < fTilts; i++) { const Biquad &q = fTilt[0][i]; db += 20 * log10(std::abs((q.b0 + z * (q.b1 + z * q.b2)) / (1.0 + z * (q.a1 + z * q.a2)))); }
    return db;
}

double ApiComp::curve(double over) const
{
    if (2 * over >= fKnee) return over > 0 ? fSlope * over : 0;
    const double t = over + 0.5 * fKnee;
    return t > 0 ? fBend * t * t : 0;
}

void ApiComp::clear()
{
    for (int c = 0; c < 2; c++) { fMs[c] = fEnv[c] = fLast[c] = fPeak[c] = 0; for (Biquad &q : fTilt[c]) q.z1 = q.z2 = 0; }
    fMakeup = 0;                                                       // it comes in with the reduction
}

void ApiComp::reset(double rate)
{
    fRate = rate;
    clear();
    for (Transformer &t : fCore) { t.reset(rate); t.prepare(kCoreHz); }
    fRms = Coef(kRmsMs, rate); fGlide = Coef(kGlideMs, rate); fDcA = 1 - exp(-2 * kPi * 3.0 / rate); fPeakR = exp(-1.0 / (kPeakReleaseMs * 0.001 * rate));
    fOn = fDriven = false; fFresh = true;
    set(fS);
}

void ApiComp::set(const ApiCompSettings &s)
{
    const bool tilt = fFresh || s.tilt != fS.tilt, drive = fFresh || s.driveDb != fS.driveDb;
    fS = s;
    const double ratio = kApiRatio[Held(s.ratio, kApiRatios)], link = kApiLink[Held(s.link, kApiLinks)];
    fThreshold = s.thresholdDb < -40 ? -40.0 : (double)s.thresholdDb;
    fSlope = ratio > 0 ? 1 / ratio - 1 : -1;
    fKnee = kApiKneeDb[Held(s.knee, 3)];
    fBend = fKnee > 0 ? fSlope / (2 * fKnee) : 0;
    fOther = 0.5 * link; fOwn = 1 - fOther;
    fAttack = Coef(kApiAttackMs[Held(s.attack, kApiAttacks)], fRate);
    const double attack = kApiAttackMs[Held(s.attack, kApiAttacks)];
    fOnset = attack < 2 ? Coef(attack, fRate) : 0;
    fRelease = Coef(kApiReleaseMs[Held(s.release, kApiReleases)], fRate);
    fMakeupTo = -curve(kRefDb - fThreshold);
    if (tilt) {
        Biquad q[3] = {};
        if (s.tilt == 1) {                                             // 15 dB down at 20 Hz, 15 up at 20 kHz: the zero that gives it at this rate
            fTilts = 1;
            double lo = 1000, hi = 15000;
            for (int n = 0; n < 24; n++) { const double mid = sqrt(lo * hi); Join(fTilt[0][0], Highpass(110.6, fRate), Shelf(mid, 100000, fRate)); if (tiltDb(20000) - tiltDb(632.5) > 15) lo = mid; else hi = mid; }
            q[0] = fTilt[0][0];
        }
        else if (s.tilt == 2) {                                        // 10 dB a decade: zeros and poles in turn, 0.4 decades apart
            fTilts = 3;
            First f[6];
            for (int i = 0; i < 6; i++) { const double zero = 2.4 * pow(10, 0.8 * i); f[i] = Shelf(zero, zero * pow(10, 0.4), fRate); }
            for (int i = 0; i < 3; i++) Join(q[i], f[2 * i], f[2 * i + 1]);
        } else fTilts = 0;
        for (int c = 0; c < 2; c++) for (int i = 0; i < 3; i++) fTilt[c][i] = q[i];
        if (fTilts) { const double g = pow(10, -tiltDb(632.5) / 20); for (int c = 0; c < 2; c++) { Biquad &b = fTilt[c][0]; b.b0 *= g; b.b1 *= g; b.b2 *= g; } }   // 0 dB in the middle
    }
    if (drive) {
        const double g = pow(10, (s.driveDb > kApiMaxDriveDb ? kApiMaxDriveDb : s.driveDb) / 20), a = g * pow(10, kRefDb / 20);
        double sum = 0;                                                // the amplifier's gain for a sine at 0 VU, taken back
        for (int i = 0; i < 64; i++) { const double w = sin(2 * kPi * (i + 0.5) / 64), u = a * w; sum += w * u / sqrt(sqrt(1 + u * u * u * u)); }
        fInTo = g; fOutTo = a / (sum / 32) / g;
    }
    const bool on = s.thresholdDb < 0, driven = s.driveDb > 0;
    if (on && !fOn) clear();
    if (driven && !fDriven) { for (Transformer &t : fCore) { t.reset(fRate); t.prepare(kCoreHz); } fDc[0] = fDc[1] = 0; fIn = fInTo; fOut = fOutTo; }
    if (fFresh) fMakeup = fMakeupTo;
    fOn = on; fDriven = driven; fFresh = false;
}

V2 ApiComp::process(V2 x)
{
    if (fOn) {
        V2 d = fS.old ? V2::get(fLast[0], fLast[1]) : x;
        for (int i = 0; i < fTilts; i++) d = BiquadStep(fTilt[0][i], fTilt[1][i], d);
        const V2 was = V2::get(fMs[0], fMs[1]), d2 = d * d;
        V2 ms = was + V2(fRms) * (d2 - was);
        if (fOnset > 0) {                                              // over what a steady tone reaches: a hit begins, the average would be late
            const M2 hit = d2 > V2(3.0) * was;
            if (Any(hit)) ms = Sel(hit, Max(ms, was + V2(fOnset) * (V2(0.5) * d2 - was)), ms);
        }
        ms.put(fMs[0], fMs[1]);
        const V2 over = V2(4.3429448190325183) * Log(ms + V2(1e-20)) + V2(3.0102999566398120 - fThreshold);        // a sine's peak level
        V2 g = V2(fSlope) * Max(over, V2(0.0));
        if (fKnee > 0) { const V2 t = Max(over + V2(0.5 * fKnee), V2(0.0)); g = Sel(over + over > V2(fKnee), g, V2(fBend) * t * t); }
        g = V2(fOwn) * g + V2(fOther) * Swap(g);
        const V2 e = V2::get(fEnv[0], fEnv[1]), env = e + (g - e) * Sel(e > g, V2(fAttack), V2(fRelease));
        env.put(fEnv[0], fEnv[1]);
        fMakeup += fGlide * (fMakeupTo - fMakeup);
        V2 k = Gain(env + V2(fMakeup));
        if (!fDriven) {                                                // nothing after it to round a peak: the makeup stops at the ceiling
            const V2 a = Abs(x), p = V2::get(fPeak[0], fPeak[1]) * V2(fPeakR), one = Max(a, p), peak = Max(one, Swap(one));
            one.put(fPeak[0], fPeak[1]);
            k = Min(k, Max(V2(kCeiling) / Max(peak, V2(1e-9)), V2(1.0)));
        }
        x = x * k;
        x.put(fLast[0], fLast[1]);
    }
    if (fDriven) {
        fIn += fGlide * (fInTo - fIn); fOut += fGlide * (fOutTo - fOut);
        const V2 u = x * V2(fIn), u2 = u * u, s = u / Sqrt(Sqrt(V2(1.0) + u2 * u2));
        x = Transformer::Step(fCore[0], fCore[1], s * V2(kCoreDrive)) * V2(fOut / kCoreDrive);
        const V2 dc = V2::get(fDc[0], fDc[1]), now = dc + V2(fDcA) * (x - dc);       // no transformer passes DC, and the core's off-centre curve makes some
        now.put(fDc[0], fDc[1]);
        x = x - now;
    }
    return x;
}

} // namespace glue
