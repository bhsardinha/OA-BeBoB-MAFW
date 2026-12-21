// OpenAudio Glue - per-channel 4-band EQ. Formulas: RBJ Audio-EQ-Cookbook (see GlueEQ.h).
#include "GlueEQ.h"
#include <cmath>

namespace glue {

static const double kPi = 3.14159265358979323846;

// Ranges and defaults: docs/DSP_v1.md (design values).
const EQBandRange kEQBandRanges[kBandCount] = {
    {   30.0f,   600.0f,   100.0f },   // low shelf
    {   60.0f,  2000.0f,   400.0f },   // low-mid
    {  500.0f, 12000.0f,  2500.0f },   // high-mid
    { 1500.0f, 16000.0f,  8000.0f },   // high shelf
};

static double Clamp(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }

static void ClampBand(int band, double sampleRate, double &hz, double &db)
{
    hz = Clamp(hz, kEQBandRanges[band].minHz, kEQBandRanges[band].maxHz);
    if (hz > 0.45 * sampleRate) hz = 0.45 * sampleRate;
    db = Clamp(db, -kEQMaxGainDb, kEQMaxGainDb);
}

BiquadCoeffs EQBandCoeffs(int band, double hz, double db, double sampleRate)
{
    ClampBand(band, sampleRate, hz, db);
    const double A = pow(10.0, db / 40.0);
    const double w0 = 2.0 * kPi * hz / sampleRate;
    const double cw = cos(w0), sw = sin(w0);
    double b0, b1, b2, a0, a1, a2;
    if (band == kBandLowShelf || band == kBandHighShelf) {
        const double alpha = sw / 2.0 * sqrt((A + 1.0 / A) * (1.0 / kEQShelfSlope - 1.0) + 2.0);
        const double k = 2.0 * sqrt(A) * alpha;
        if (band == kBandLowShelf) {
            b0 = A * ((A + 1) - (A - 1) * cw + k);
            b1 = 2 * A * ((A - 1) - (A + 1) * cw);
            b2 = A * ((A + 1) - (A - 1) * cw - k);
            a0 = (A + 1) + (A - 1) * cw + k;
            a1 = -2 * ((A - 1) + (A + 1) * cw);
            a2 = (A + 1) + (A - 1) * cw - k;
        } else {
            b0 = A * ((A + 1) + (A - 1) * cw + k);
            b1 = -2 * A * ((A - 1) + (A + 1) * cw);
            b2 = A * ((A + 1) + (A - 1) * cw - k);
            a0 = (A + 1) - (A - 1) * cw + k;
            a1 = 2 * ((A - 1) - (A + 1) * cw);
            a2 = (A + 1) - (A - 1) * cw - k;
        }
    } else {
        const double alpha = sw / (2.0 * EQProportionalQ(db));
        b0 = 1 + alpha * A;
        b1 = -2 * cw;
        b2 = 1 - alpha * A;
        a0 = 1 + alpha / A;
        a1 = -2 * cw;
        a2 = 1 - alpha / A;
    }
    BiquadCoeffs c = { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
    return c;
}

// |H(e^jw)| in dB, H = (b0 + b1 e^-jw + b2 e^-2jw) / (1 + a1 e^-jw + a2 e^-2jw)
static double MagnitudeDb(double b0, double b1, double b2, double a1, double a2, double w)
{
    const double nr = b0 + b1 * cos(w) + b2 * cos(2 * w), ni = -(b1 * sin(w) + b2 * sin(2 * w));
    const double dr = 1.0 + a1 * cos(w) + a2 * cos(2 * w), di = -(a1 * sin(w) + a2 * sin(2 * w));
    return 10.0 * log10((nr * nr + ni * ni) / (dr * dr + di * di) + 1e-30);
}

double EQBandMagnitudeDb(int band, double hz, double db, double sampleRate, double atHz)
{
    const BiquadCoeffs c = EQBandCoeffs(band, hz, db, sampleRate);
    const double w = 2.0 * kPi * atHz / sampleRate;
    return MagnitudeDb(c.b0, c.b1, c.b2, c.a1, c.a2, w);
}

const float kEQFilterHz[kFilterCount][kFilterPositions] = { { 0, 60, 120, 240 }, { 0, 12000, 8000, 5000 } };

double EQFilterMagnitudeDb(int filter, int position, double sampleRate, double atHz)
{
    if (position <= 0 || position >= kFilterPositions) return 0.0;
    Cut24 c; c.set(kEQFilterHz[filter][position], sampleRate, filter == kFilterHighpass);
    const double w = 2.0 * kPi * atHz / sampleRate;
    return MagnitudeDb(c.s[0].b0, c.s[0].b1, c.s[0].b2, c.s[0].a1, c.s[0].a2, w) + MagnitudeDb(c.s[1].b0, c.s[1].b1, c.s[1].b2, c.s[1].a1, c.s[1].a2, w);
}

void EQ::reset(double sampleRate)
{
    fRate = sampleRate;
    for (int b = 0; b < kBandCount; b++) {
        fBand[b] = Band();
        fBand[b].tgtHz = fBand[b].curHz = kEQBandRanges[b].defaultHz;
    }
    for (auto &c : fCut) c = Cut();
    fActiveMask = 0;
}

void EQ::setTarget(const EQBandSetting bands[kBandCount])
{
    for (int b = 0; b < kBandCount; b++) {
        double hz = bands[b].freqHz, db = bands[b].gainDb;
        ClampBand(b, fRate, hz, db);
        fBand[b].tgtHz = hz;
        fBand[b].tgtDb = db;
    }
}

void EQ::setFilters(int highpass, int lowpass)
{
    const int p[kFilterCount] = { highpass, lowpass };
    for (int i = 0; i < kFilterCount; i++) fCut[i].want = p[i] < 0 || p[i] >= kFilterPositions ? 0 : p[i];
}

void EQ::settle()
{
    beginBlock(1 << 20);
    for (int i = 0; i < kFilterCount; i++) {
        Cut &c = fCut[i];
        if (c.want) { c.f[0].set(kEQFilterHz[i][c.want], fRate, i == kFilterHighpass); c.f[0].clear(); }
        c.now = c.next = c.want;
    }
}

// One-pole smoothing per block, 20 ms time constant (design value); frequency moves in the log domain. The filters have fixed corners, so
// they crossfade instead.
void EQ::beginBlock(int frames)
{
    for (int i = 0; i < kFilterCount; i++) {
        Cut &c = fCut[i];
        if (c.now != c.next || c.want == c.now) continue;            // a fade under way finishes first
        c.next = c.want;
        c.mix = 0;
        c.step = 1.0 / (0.030 * fRate);
        if (c.next) { c.f[1].set(kEQFilterHz[i][c.next], fRate, i == kFilterHighpass); c.f[1].clear(); }
    }
    const double k = 1.0 - exp(-(double)frames / (fRate * 0.020));
    for (int b = 0; b < kBandCount; b++) {
        Band &d = fBand[b];
        if (d.curDb == d.tgtDb && d.curHz == d.tgtHz) continue;
        d.curDb += (d.tgtDb - d.curDb) * k;
        d.curHz = exp(log(d.curHz) + (log(d.tgtHz) - log(d.curHz)) * k);
        if (fabs(d.curDb - d.tgtDb) < 0.01) d.curDb = d.tgtDb;
        if (fabs(d.curHz / d.tgtHz - 1.0) < 1e-4) d.curHz = d.tgtHz;
        const bool on = (d.curDb != 0.0);
        if (on) {
            d.c = EQBandCoeffs(b, d.curHz, d.curDb, fRate);
            fActiveMask |= (1u << b);
        } else {
            fActiveMask &= ~(1u << b);
            d.z1 = d.z2 = 0.0;                     // a band at exactly 0 dB is skipped (bit-exact bypass)
        }
    }
}

double EQ::process(double x)
{
    x = fCut[kFilterHighpass].process(x);
    x = fCut[kFilterLowpass].process(x);
    if (!fActiveMask) return x;
    for (int b = 0; b < kBandCount; b++) {
        if (!(fActiveMask & (1u << b))) continue;
        Band &d = fBand[b];
        const double y = d.c.b0 * x + d.z1;        // transposed direct form II
        d.z1 = d.c.b1 * x - d.c.a1 * y + d.z2;
        d.z2 = d.c.b2 * x - d.c.a2 * y;
        x = y;
    }
    return x;
}

} // namespace glue
