// OpenAudio Glue - the master limiter and meters (see GlueMaster.h).
#include "GlueMaster.h"
#include "GlueFast.h"
#include <cmath>
#include <cstring>

namespace glue {

static const double kPi = 3.14159265358979323846;
static double FromDb(double db) { return pow(10.0, db / 20.0); }

// ---------------------------------------------------------------- true peak

void TruePeak::reset(double rate)
{
    fPhases = rate < 80000 ? 4 : (rate < 160000 ? 2 : 1);
    fAt = 0;
    memset(fX, 0, sizeof fX);
    for (int p = 1; p < fPhases; p++) {
        double sum = 0;
        for (int i = 0; i < kTaps; i++) {
            const double d = i - (kTaps - kDelay - 1) - (double)p / fPhases, w = cos(0.5 * kPi * d / (kTaps / 2 + 0.5));
            fC[p - 1][i] = sin(kPi * d) / (kPi * d) * w * w;
            sum += fC[p - 1][i];
        }
        for (double &c : fC[p - 1]) c /= sum;
    }
}

double TruePeak::process(double x)
{
    fAt = fAt == 0 ? kTaps - 1 : fAt - 1;
    fX[fAt] = fX[fAt + kTaps] = x;
    const double *b = fX + fAt;                               // b[0] the newest; between b[8] and b[7]
    double top = fabs(b[kDelay]);
    for (int p = 0; p < fPhases - 1; p++) {
        double y = 0;
        for (int i = 0; i < kTaps; i++) y += fC[p][i] * b[kTaps - 1 - i];
        if (fabs(y) > top) top = fabs(y);
    }
    return top;
}

// ---------------------------------------------------------------- limiter

void Limiter::reset(double rate)
{
    fRate = rate;
    fWindow = (int)lround(kLookaheadMs * 0.001 * rate);
    if (fWindow > kRing - 32) fWindow = kRing - 32;
    for (TruePeak &p : fPeak) p.reset(rate);
    memset(fL, 0, sizeof fL); memset(fR, 0, sizeof fR);
    for (double &v : fEnvRing) v = 1;
    fSum = fWindow; fEnv = 1; fN = 0; fHead = fTail = 0; fAvgDb = 0; fDeepest = 1;
    fFast = 1 - exp(-1 / (0.040 * rate));
    fSlow = 1 - exp(-1 / (0.400 * rate));
    fAvgA = 1 - exp(-1 / (0.500 * rate));
    set(fS);
}

void Limiter::set(const LimiterSettings &s)
{
    fS = s;
    const double thr = s.thresholdDb < -20 ? -20 : (s.thresholdDb > 0 ? 0 : s.thresholdDb), ceil = s.ceilingDb < -3 ? -3 : (s.ceilingDb > -0.1f ? -0.1 : s.ceilingDb);
    fCeil = FromDb(ceil);
    fPre = fCeil / FromDb(thr);
    const double ms = s.releaseMs < 10 ? 10 : (s.releaseMs > 1000 ? 1000 : s.releaseMs);
    fA = s.releaseMs > 0 ? 1 - exp(-1000.0 / (ms * fRate)) : 0;
}

void Limiter::process(double &l, double &r)
{
    if (fS.on) { l *= fPre; r *= fPre; }
    const int64_t n = fN++;
    fL[n & kMask] = l; fR[n & kMask] = r;
    const double pl = fPeak[0].process(l), pr = fPeak[1].process(r), p = pl > pr ? pl : pr;      // of sample n - 8
    const double want = fS.on && p > fCeil ? fCeil / p : 1.0;
    // the lowest gain asked for in the window
    while (fTail != fHead && fMinV[(fTail - 1) & kMask] >= want) fTail = (fTail - 1) & kMask;
    fMinV[fTail] = want; fMinT[fTail] = n; fTail = (fTail + 1) & kMask;
    while (fMinT[fHead] <= n - fWindow) fHead = (fHead + 1) & kMask;
    const double low = fMinV[fHead];
    if (low <= fEnv) fEnv = low;
    else {
        double a = fA;
        if (a == 0) {                                         // Auto: the nearer to the reduction it has been holding, the slower
            const double over = -Db(V1(fEnv)).v - fAvgDb, t = over > 0 ? Exp(V1(-over / 2.0)).v : 1.0;
            a = fFast + (fSlow - fFast) * t * (fAvgDb < 3 ? fAvgDb / 3 : 1.0);
        }
        fEnv += (low - fEnv) * a;
    }
    fAvgDb += fAvgA * (-Db(V1(fEnv)).v - fAvgDb);
    // averaged over the same window: smooth, and never above what the sample coming out asked for
    fSum += fEnv - fEnvRing[(n - fWindow) & kMask];
    fEnvRing[n & kMask] = fEnv;
    const double g = fSum / fWindow;
    if (g < fDeepest) fDeepest = g;
    const int64_t at = n - latency();
    l = fL[at & kMask] * g; r = fR[at & kMask] * g;
    if (fS.on) {                                              // rounding only
        if (l > fCeil) l = fCeil; else if (l < -fCeil) l = -fCeil;
        if (r > fCeil) r = fCeil; else if (r < -fCeil) r = -fCeil;
    }
}

float Limiter::gainReductionDb()
{
    const double g = fDeepest;
    fDeepest = 1;
    return g < 1 ? (float)(20 * log10(g)) : 0.0f;
}

// ---------------------------------------------------------------- meters

void MasterMeter::reset(double rate)
{
    *this = MasterMeter();
    fRate = rate;
    fLen = (int)lround(0.020 * rate);
    // BS.1770-4's two filters, re-derived for any rate from their analog values (GlueMatched.cpp KWeightingDb)
    const double K = tan(kPi * 1681.974450955533 / rate), Q = 0.7071752369554196, Vh = pow(10.0, 3.999843853973347 / 20), Vb = pow(Vh, 0.4996667741545416), a0 = 1 + K / Q + K * K;
    const double H = tan(kPi * 38.13547087602444 / rate), P = 0.5003270373238773, h0 = 1 + H / P + H * H;
    for (int c = 0; c < 2; c++) {
        Biquad &s = fShelf[c], &h = fHigh[c];
        s.b0 = (Vh + Vb * K / Q + K * K) / a0; s.b1 = 2 * (K * K - Vh) / a0; s.b2 = (Vh - Vb * K / Q + K * K) / a0;
        s.a1 = 2 * (K * K - 1) / a0; s.a2 = (1 - K / Q + K * K) / a0;
        h.b0 = 1; h.b1 = -2; h.b2 = 1; h.a1 = 2 * (H * H - 1) / h0; h.a2 = (1 - H / P + H * H) / h0;
        fTrue[c].reset(rate);
    }
}

void MasterMeter::clearHolds()
{
    fTp[0] = fTp[1] = 0;
    memset(fBin, 0, sizeof fBin); memset(fBinSum, 0, sizeof fBinSum);
    fSince = 0;
}

void MasterMeter::process(double l, double r)
{
    if (fRestart) { fRestart = false; clearHolds(); }
    const double x[2] = { l, r };
    for (int c = 0; c < 2; c++) {
        const double a = fabs(x[c]), t = fTrue[c].process(x[c]), k = fHigh[c].process(fShelf[c].process(x[c]));
        if (a > fPeak[c]) fPeak[c] = a;
        if (a > fTop) fTop = a;
        if (t > fTp[c]) fTp[c] = t;
        fSq[c] += x[c] * x[c];
        fKsq += k * k;
    }
    fCross += l * r;
    if (++fCount >= fLen) block();
}

static double Lufs(double meanSquare) { return meanSquare > 1e-12 ? -0.691 + 10 * log10(meanSquare) : MasterMeter::kSilence; }

void MasterMeter::block()
{
    const double n = fCount;
    fRing[fAt][0] = fSq[0] / n; fRing[fAt][1] = fSq[1] / n; fKRing[fAt] = fKsq / n; fXRing[fAt] = fCross / n; fTopRing[fAt] = fTop;
    fAt = (fAt + 1) % kBlocks;
    if (fFilled < kBlocks) fFilled++;
    fSq[0] = fSq[1] = fKsq = fCross = fTop = 0; fCount = 0;
    double m = 0;
    for (int i = 1; i <= 20; i++) m += fKRing[(fAt - i + kBlocks) % kBlocks];
    fMomentary = m / 20;
    if (++fSince >= 20 && fSince % 5 == 0) {                  // the gate's 400 ms blocks, one every 100 ms
        const double lu = Lufs(fMomentary);
        if (lu > -70) { int b = (int)((lu + 70) * 10); if (b >= kBins) b = kBins - 1; fBin[b]++; fBinSum[b] += fMomentary; }
    }
}

MeterReading MasterMeter::read()
{
    MeterReading o;
    auto db = [](double g) { return g > 1e-6 ? (float)(20 * log10(g)) : kSilence; };
    double sq[2] = {}, x = 0, top = 0, s = 0;
    for (int i = 1; i <= 30; i++) { const int b = (fAt - i + kBlocks) % kBlocks; sq[0] += fRing[b][0]; sq[1] += fRing[b][1]; x += fXRing[b]; if (fTopRing[b] > top) top = fTopRing[b]; }
    for (int i = 0; i < kBlocks; i++) s += fKRing[i];
    for (int c = 0; c < 2; c++) {
        o.peakDb[c] = db(fPeak[c]); fPeak[c] = 0;
        o.truePeakDb[c] = db(fTp[c]);
        o.rmsDb[c] = db(sqrt(sq[c] / 30));
        o.k12[c] = o.rmsDb[c] > kSilence ? o.rmsDb[c] + 3.0103f + 12.0f : kSilence;
    }
    o.momentary = (float)Lufs(fMomentary);
    o.shortTerm = (float)Lufs(s / kBlocks);
    auto gated = [this](int from) { double e = 0, n = 0; for (int b = from; b < kBins; b++) { e += fBinSum[b]; n += fBin[b]; } return n > 0 ? e / n : 0.0; };
    const double first = gated(0);
    int from = first > 0 ? (int)ceil((Lufs(first) - 10 + 70) * 10) : 0;       // the relative gate, 10 LU under
    if (from < 0) from = 0;
    o.integrated = (float)Lufs(gated(from));
    const double e = sqrt(sq[0] * sq[1]);
    o.correlation = e > 1e-9 ? (float)(x / e) : 0.0f;
    const double rms = sqrt((sq[0] > sq[1] ? sq[0] : sq[1]) / 30);
    o.crestDb = rms > 1e-6 && top > 0 ? (float)(20 * log10(top / rms)) : 0.0f;
    return o;
}

} // namespace glue
