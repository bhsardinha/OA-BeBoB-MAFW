// OpenAudio Glue - the Echo bus (see GlueEcho.h).
#include "GlueEcho.h"
#include <algorithm>

namespace glue {

static const double kTwoPi = 6.28318530717958647692;
static const double kMaxMs = 800.0;
static const double kTapeDrive = 1.4;          // where the programme sits on the tape's curve: next to clean at 0 VU, 3 dB of compression at 0 dBFS
static const double kMaxRepeats = 1.25;        // loop gain at 100 %: self-oscillation from about 80 %

// Airwindows TapeHack (TapeHackProc.cpp): "a degenerate form of a Taylor Series to approximate sin()", clamped at its top. Slope 1 at zero.
static inline double TapeHack(double x)
{
    x = std::max(std::min(x, 2.305929007734908), -2.305929007734908);
    const double sq = x * x;
    double p = x * sq;
    double y = x - p / 6.0;
    p *= sq; y += p / 69.0;
    p *= sq; y -= p / 2530.08;
    p *= sq; y += p / 224985.6;
    p *= sq; y -= p / 9979200.0;
    return y;
}

// Power of two: the longest delay plus the wobble.
static unsigned TapeSize(double rate)
{
    unsigned n = 1;
    while (n < (unsigned)(rate * (kMaxMs + 20) / 1000)) n <<= 1;
    return n;
}

TapeEcho::TapeEcho()
{
    for (auto &t : fTape) t.assign(TapeSize(192000), 0.0f);
}

void TapeEcho::set(const float v[kFxParams])
{
    fTargetMs = v[0];
    fRepeatsTo = v[1] / 100.0 * kMaxRepeats;
    fToneTo = v[2] / 100.0;
    fWobbleTo = v[3] / 100.0;
}

void TapeEcho::reset(double rate)
{
    fRate = rate;
    const unsigned size = std::min(TapeSize(rate), (unsigned)fTape[0].size());
    fMask = size - 1;
    for (auto &t : fTape) std::fill(t.begin(), t.begin() + size, 0.0f);
    for (int c = 0; c < 2; c++) { fHead[c].clear(); fLow[c].clear(); fLow[c].corner(80.0, rate); }
    fWrite = 0;
    fDelay = fTargetMs * 0.001 * rate;
    fRepeats = fRepeatsTo; fTone = fToneTo; fWobble = fWobbleTo;
    fGlide = 1 - exp(-1.0 / (0.12 * rate));
    fMod = fModStep = fDrift = 0;
    for (int i = 0; i < 3; i++) { fPhase[i] = i * 2.1; fRandom[i] = 0; }
    fToneSet = -1;
    fSeed = 2463534242u;
    fCount = 0;
}

double TapeEcho::noise()
{
    fSeed ^= fSeed << 13; fSeed ^= fSeed >> 17; fSeed ^= fSeed << 5;
    return fSeed / 4294967295.0 * 2.0 - 1.0;
}

void TapeEcho::control()
{
    const double dt = kControl / fRate, k = 1 - exp(-dt / 0.03);
    fRepeats += (fRepeatsTo - fRepeats) * k;
    fTone += (fToneTo - fTone) * k;
    fWobble += (fWobbleTo - fWobble) * k;
    if (fabs(fTone - fToneSet) > 1e-4) {                     // 1.5 kHz (dark) to 9 kHz per pass
        fToneSet = fTone;
        const double hz = 1500.0 * pow(6.0, fTone);
        for (auto &f : fHead) f.lowpass(hz, fRate);
    }
    // The transport. 70 % of Wobble is the measured unit; the wheels' speeds wander by a few percent, so the pattern never repeats.
    static const double hz[3] = { 2.5, 5.0, 26.0 }, ms[3] = { 0.75, 0.15, 0.15 };
    const double amount = 2.0 * fWobble * fWobble, span = fDelay / (kMaxMs * 0.001 * fRate);
    double m = 0;
    for (int i = 0; i < 3; i++) {
        fRandom[i] += (noise() - fRandom[i]) * (1 - exp(-dt * kTwoPi * 0.5 * hz[i] * 0.2));
        fPhase[i] += kTwoPi * hz[i] * dt * (1.0 + 1.5 * fRandom[i]);
        if (fPhase[i] > kTwoPi) fPhase[i] -= kTwoPi;
        m += ms[i] * sin(fPhase[i]) * (i < 2 ? span : 1.0);
    }
    const double a = 1 - exp(-dt * kTwoPi * 0.7);
    fDrift += (noise() - fDrift) * a;
    m += 0.4 * span * fDrift / sqrt(a / (2 - a) / 3.0);      // drift, about 0.4 ms RMS at the longest delay
    fModStep = (m * amount * 0.001 * fRate - fMod) / kControl;
}

void TapeEcho::process(const float *inL, const float *inR, float *outL, float *outR, int frames)
{
    const double target = fTargetMs * 0.001 * fRate;
    float *tape[2] = { fTape[0].data(), fTape[1].data() };
    const unsigned mask = fMask;
    for (int n = 0; n < frames; n++) {
        if (fCount == 0) control();
        if (++fCount == kControl) fCount = 0;
        fMod += fModStep;
        fDelay += std::max(-0.6, std::min(0.6, (target - fDelay) * fGlide));      // the head slides at most this fast
        const double d = std::max(8.0, fDelay + fMod);
        const int whole = (int)d;
        const double f = d - whole;
        // 6-point Lagrange between delays `whole` and `whole` + 1
        const double f1 = f + 1, f2 = f + 2, g1 = f - 1, g2 = f - 2, g3 = f - 3;
        const double c0 = -f1 * f * g1 * g2 * g3 / 120, c1 = f2 * f * g1 * g2 * g3 / 24, c2 = -f2 * f1 * g1 * g2 * g3 / 12,
                     c3 = f2 * f1 * f * g2 * g3 / 12, c4 = -f2 * f1 * f * g1 * g3 / 24, c5 = f2 * f1 * f * g1 * g2 / 120;
        const double in[2] = { inL[n], inR[n] };
        double out[2];
        for (int c = 0; c < 2; c++) {
            const float *t = tape[c];
            const unsigned r = fWrite - (unsigned)whole;
            double y = c0 * t[(r + 2) & mask] + c1 * t[(r + 1) & mask] + c2 * t[r & mask] + c3 * t[(r - 1) & mask] + c4 * t[(r - 2) & mask] +
                       c5 * t[(r - 3) & mask];
            y = fLow[c].process(fHead[c].process(y));
            tape[c][fWrite & mask] = (float)(TapeHack((in[c] + fRepeats * y) * kTapeDrive) / kTapeDrive);
            out[c] = y;
        }
        fWrite++;
        outL[n] = (float)out[0];
        outR[n] = (float)out[1];
    }
}

} // namespace glue
