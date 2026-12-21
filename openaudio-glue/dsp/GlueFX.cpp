// OpenAudio Glue - the FX buses (see GlueFX.h): the parameter table, the two reverbs around the Airwindows networks, and the bus.
#include "GlueFX.h"
#include "AirwindowsVerbs.h"
#include "GlueEcho.h"
#include "GlueFilters.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>
#include <xmmintrin.h>

namespace glue {

// ---- parameters (the app mirrors this table: panel/Sources/GlueModel.swift) ------------------------------------------------------

static const char *kNames[kFxCount] = { "Plate", "Echo", "Room" };
static const FxParamInfo kParams[kFxCount][kFxParams] = {
    { { "Decay", "s", 0.8f, 6.0f, 2.0f, true },    { "Pre-delay", "ms", 0, 200, 10, false }, { "Low Cut", "Hz", 120, 600, 120, true }, { "Tone", "%", 0, 100, 60, false } },
    { { "Time", "ms", 80, 800, 350, true },        { "Repeats", "%", 0, 100, 35, false },    { "Tone", "%", 0, 100, 55, false },      { "Wobble", "%", 0, 100, 25, false } },
    { { "Size", "%", 40, 100, 80, false },         { "Decay", "s", 0.2f, 2.5f, 0.6f, true }, { "Tone", "%", 0, 100, 60, false },      { "Distance", "%", 0, 100, 35, false } },
};
const char *FxName(int k) { return (k >= 0 && k < kFxCount) ? kNames[k] : "?"; }
const FxParamInfo &FxParam(int k, int i) { return kParams[(k >= 0 && k < kFxCount) ? k : 0][(i >= 0 && i < kFxParams) ? i : 0]; }
float ClampFxParam(int k, int i, double v)
{
    const FxParamInfo &p = FxParam(k, i);
    return !(v > p.min) ? p.min : (v > p.max ? p.max : (float)v);
}
FxSettings::FxSettings()
{
    for (int k = 0; k < kFxCount; k++) for (int i = 0; i < kFxParams; i++) value[k][i] = kParams[k][i].def;
}

// ---- a network's own rate --------------------------------------------------------------------------------------------------------

// The networks run at 22.05 or 24 kHz, as the originals do at 44.1 and 48 kHz, whatever the device's rate is: the same sound and the same
// cost at every rate. Windowed-sinc FIRs in and out (Kaiser, about -65 dB), so nothing above 12 kHz folds down or is mirrored up; the
// originals' averaging leaves mirror images only 8 dB down (docs/DSP_v1.md "FX buses"). Group delay 1.3 ms, inside a reverb's onset.
class NetworkRate {
public:
    void reset(double rate)
    {
        fN = rate > 100000 ? 8 : (rate > 50000 ? 4 : 2);
        const int len = kTaps * fN;
        double sum[8] = {};
        for (int i = 0; i < len; i++) {
            const double t = i - (len - 1) / 2.0, x = 3.14159265358979323846 * t * 0.97 / fN, r = 2.0 * t / (len - 1);
            const double w = Bessel0(6.2 * sqrt(std::max(0.0, 1 - r * r))) / Bessel0(6.2);
            const double h = w * (fabs(x) < 1e-12 ? 1.0 : sin(x) / x);
            fH[i] = (float)h;
            sum[i % fN] += h;
        }
        for (int i = 0; i < len; i++) fH[i] = (float)(fH[i] / sum[i % fN] / fN);      // every phase sums to 1/n: no ripple on steady signals
        for (int p = 0; p < fN; p++) for (int k = 0; k < kTaps; k++) fPhase[p][k] = fH[p + k * fN] * (float)fN;
        memset(fIn, 0, sizeof fIn); memset(fOut, 0, sizeof fOut);
        fInAt = fOutAt = fCount = 0;
    }
    double rate(double deviceRate) const { return deviceRate / fN; }

    template <class Tick> void process(const float *inL, const float *inR, float *outL, float *outR, int frames, Tick tick)
    {
        const int len = kTaps * fN;
        for (int n = 0; n < frames; n++) {
            fInAt = fInAt == 0 ? len - 1 : fInAt - 1;                                   // newest first; written twice, so a window is contiguous
            fIn[0][fInAt] = fIn[0][fInAt + len] = inL[n];
            fIn[1][fInAt] = fIn[1][fInAt + len] = inR[n];
            if (fCount == 0) {
                double l = Dot(fH, fIn[0] + fInAt, len), r = Dot(fH, fIn[1] + fInAt, len);
                tick(l, r);
                fOutAt = fOutAt == 0 ? kTaps - 1 : fOutAt - 1;
                fOut[0][fOutAt] = fOut[0][fOutAt + kTaps] = (float)l;
                fOut[1][fOutAt] = fOut[1][fOutAt + kTaps] = (float)r;
            }
            outL[n] = Dot(fPhase[fCount], fOut[0] + fOutAt, kTaps);
            outR[n] = Dot(fPhase[fCount], fOut[1] + fOutAt, kTaps);
            if (++fCount == fN) fCount = 0;
        }
    }
private:
    static constexpr int kTaps = 32;                                                         // per network sample
    static float Dot(const float *a, const float *b, int n)
    {
        __m128 s = _mm_setzero_ps();
        for (int i = 0; i < n; i += 4) s = _mm_add_ps(s, _mm_mul_ps(_mm_loadu_ps(a + i), _mm_loadu_ps(b + i)));
        float v[4]; _mm_storeu_ps(v, s);
        return (v[0] + v[1]) + (v[2] + v[3]);
    }
    static double Bessel0(double x)
    {
        double s = 1, t = 1;
        for (int k = 1; k < 30; k++) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; }
        return s;
    }
    int fN = 2, fCount = 0, fInAt = 0, fOutAt = 0;
    float fH[kTaps * 8], fPhase[8][kTaps], fIn[2][kTaps * 8 * 2], fOut[2][kTaps * 2];
};

// A stereo delay whose time changes with a 20 ms crossfade.
class PreDelay {
public:
    PreDelay() : fMem(2 * kSize) {}
    void reset(double rate, int ticks) { std::fill(fMem.begin(), fMem.end(), 0.0f); fAt = 0; fNow = fNext = ticks; fMix = 0; fStep = 1.0 / (0.02 * rate); }
    void setTarget(int ticks) { fWanted = std::min(std::max(ticks, 0), kSize - 1); }
    void process(double &l, double &r)
    {
        float *m = fMem.data();
        m[2 * fAt] = (float)l; m[2 * fAt + 1] = (float)r;
        if (fNow == fNext && fWanted != fNow) { fNext = fWanted; fMix = 0; }
        const int a = 2 * ((fAt - fNow) & (kSize - 1));
        l = m[a]; r = m[a + 1];
        if (fNext != fNow) {
            const int b = 2 * ((fAt - fNext) & (kSize - 1));
            l += (m[b] - l) * fMix; r += (m[b + 1] - r) * fMix;
            fMix += fStep;
            if (fMix >= 1) fNow = fNext;
        }
        fAt = (fAt + 1) & (kSize - 1);
    }
private:
    static constexpr int kSize = 8192;                                                       // 341 ms at 24 kHz
    std::vector<float> fMem;
    int fAt = 0, fNow = 0, fNext = 0, fWanted = 0;
    double fMix = 0, fStep = 0.002;
};

// Tone: what the return lets through, 1.5 to 11 kHz.
static double ToneHz(double tone) { return 1500.0 * pow(11000.0 / 1500.0, tone); }

// The feedback that gives a decay time: the network loses 60 dB in `seconds`, `loop` seconds at a time; `unity` would never decay.
static double Regen(double seconds, double loop, double unity) { return unity * pow(10.0, -3.0 * loop / seconds); }

// Nothing under 120 Hz gets into a reverb (user, 2026-12-17): a 24 dB/octave high-pass on the send, in front of the network, so the lows can't build
// up in its feedback. Plate: the Low Cut knob starts there; Room: fixed.
static constexpr double kReverbLowCutHz = 120.0;

static constexpr int kControlTicks = 32;                                                     // parameters move every 32 network samples (1.3 ms)

// ---- Plate -------------------------------------------------------------------------------------------------------------------------

class PlateFx : public FxEngine {
public:
    void set(const float v[kFxParams]) override { for (int i = 0; i < kFxParams; i++) fTo[i] = v[i]; fTo[3] = v[3] / 100.0; }
    void reset(double rate) override
    {
        fIO.reset(rate);
        fRate = fIO.rate(rate);
        fNet.reset(1);
        for (int i = 0; i < kFxParams; i++) fNow[i] = fTo[i];
        fPre.reset(fRate, (int)lround(fTo[1] * 0.001 * fRate));
        for (int c = 0; c < 2; c++) { fCut[c].clear(); fTone[c].clear(); }
        fCount = 0;
        apply();
    }
    void process(const float *inL, const float *inR, float *outL, float *outR, int frames) override
    {
        fIO.process(inL, inR, outL, outR, frames, [this](double &l, double &r) {
            if (++fCount >= kControlTicks) { fCount = 0; control(); }
            fPre.process(l, r);
            l = fCut[0].process(l); r = fCut[1].process(r);
            fSeed ^= fSeed << 13; fSeed ^= fSeed >> 17; fSeed ^= fSeed << 5;             // the network's pitch drift
            fNet.fpdL = fSeed; fNet.fpdR = fSeed * 2654435761u;
            double y[2];
            fNet.tick(4.0 * l, 4.0 * r, y[0], y[1]);                                      // 4: what the original's input accumulator gives
            l = fTone[0].process(y[0] * kGain); r = fTone[1].process(y[1] * kGain);
        });
    }
private:
    void control()
    {
        bool moved = false;
        for (int i = 0; i < kFxParams; i++) {
            const double d = fTo[i] - fNow[i];
            if (fabs(d) > 1e-6 * (fabs(fTo[i]) + 1e-3)) { fNow[i] += d * 0.04; moved = true; }
        }
        if (moved) apply();
    }
    void apply()
    {
        PlateNetwork::Params p;
        p.regen = Regen(fNow[0], kLoopTicks / fRate, 1.0 / 3125.0);
        p.blur = 0.5 * (1.0 - fNow[3]);
        // the original ties the level-dependent sag to its Regen control B; the same B, found back from the feedback
        const double b = 1.0 - sqrt(1.0 - std::min(1.0, std::max(0.0, (p.regen - 0.000195) / 0.0001)));
        p.sbScale = pow(1.0 - b, 3) * -0.0000001;
        p.sbRebound = b * b * 24.448 + 39.552;
        // The original re-launches the deep lows 0.73 s later at 44.1 kHz and 0.1 s at 192 kHz, a second hit on a kick; on a plate the lows do
        // arrive after the highs, by a few tens of ms.
        p.subDelay = (int)(0.030 * fRate);
        fNet.setParams(p);
        fPre.setTarget((int)lround(fTo[1] * 0.001 * fRate));
        for (int c = 0; c < 2; c++) { fCut[c].set(std::max(fNow[2], kReverbLowCutHz), fRate, true); fTone[c].lowpass(ToneHz(fNow[3]), fRate); }
    }
    static constexpr double kLoopTicks = 2130.0;                                          // one pass, measured with tools/glue-fx
    static constexpr double kGain = 0.40;                                                 // steady noise comes back as loud as it was sent
    NetworkRate fIO;
    PlateNetwork fNet;
    PreDelay fPre;
    Cut24 fCut[2];
    Biquad fTone[2];
    double fRate = 24000, fTo[kFxParams] = { 2, 10, 120, 0.6 }, fNow[kFxParams] = { 2, 10, 120, 0.6 };
    uint32_t fSeed = 2463534242u;
    int fCount = 0;
};

// ---- Room --------------------------------------------------------------------------------------------------------------------------

class RoomFx : public FxEngine {
public:
    void set(const float v[kFxParams]) override { fTo[0] = v[0] / 100.0; fTo[1] = v[1]; fTo[2] = v[2] / 100.0; fTo[3] = v[3] / 100.0; }
    void reset(double rate) override
    {
        fIO.reset(rate);
        fRate = fIO.rate(rate);
        for (int i = 0; i < kFxParams; i++) fNow[i] = fTo[i];
        for (int c = 0; c < 2; c++) { fCut[c].clear(); fCut[c].set(kReverbLowCutHz, fRate, true); fTone[c].clear(); }
        fCount = 0;
        apply();
        fNet.reset();
    }
    void process(const float *inL, const float *inR, float *outL, float *outR, int frames) override
    {
        fIO.process(inL, inR, outL, outR, frames, [this](double &l, double &r) {
            if (++fCount >= kControlTicks) { fCount = 0; control(); }
            double early[2], tail[2];
            fNet.tick(fCut[0].process(l), fCut[1].process(r), early, tail);
            l = fTone[0].process(early[0] * fEarly + tail[0] * fTail);
            r = fTone[1].process(early[1] * fEarly + tail[1] * fTail);
        });
    }
private:
    void control()
    {
        bool moved = false;
        for (int i = 0; i < kFxParams; i++) {
            const double d = fTo[i] - fNow[i];
            if (fabs(d) > 1e-6 * (fabs(fTo[i]) + 1e-3)) { fNow[i] += d * 0.04; moved = true; }
        }
        if (moved) apply();
    }
    void apply()
    {
        RoomNetwork::Params p;
        p.size = fTo[0];                                                                  // the network glides its delays itself
        p.position = (int)lround(fTo[3] * (RoomNetwork::kPositions - 1));
        p.blur = 0.4 * (1.0 - fNow[2]);
        p.regen = Regen(fNow[1], kLoopTicks * fNow[0] / fRate, 1.0 / 729.0);
        fNet.setParams(p);
        fEarly = kGain * (1.0 - 0.8 * fNow[3]);                                           // close: the reflections lead; far: the tail does
        fTail = kGain * (0.35 + 0.65 * fNow[3]);
        for (auto &f : fTone) f.lowpass(ToneHz(fNow[2]), fRate);
    }
    static constexpr double kLoopTicks = 1750.0;                                          // one pass at Size 100 %, measured with tools/glue-fx
    static constexpr double kGain = 0.53;                                                 // steady noise comes back as loud as it was sent
    NetworkRate fIO;
    RoomNetwork fNet;
    Cut24 fCut[2];
    Biquad fTone[2];
    double fRate = 24000, fEarly = 0, fTail = 0, fTo[kFxParams] = { 0.8, 0.6, 0.6, 0.35 }, fNow[kFxParams] = { 0.8, 0.6, 0.6, 0.35 };
    int fCount = 0;
};

// ---- the bus -------------------------------------------------------------------------------------------------------------------------

// A tail decays into denormals, which are very slow: flush them to zero while a bus runs, and restore the thread's mode after.
struct FlushDenormals {
    const unsigned saved = _mm_getcsr();
    FlushDenormals() { _mm_setcsr(saved | 0x8040); }
    ~FlushDenormals() { _mm_setcsr(saved); }
};

FxBus::FxBus(int kind)
{
    switch (kind) {
    case kFxPlate: fEngine.reset(new PlateFx()); break;
    case kFxEcho:  fEngine.reset(new TapeEcho()); break;
    default:       fEngine.reset(new RoomFx()); break;
    }
}

void FxBus::reset(double rate)
{
    fRate = rate;                                                    // the effect itself resets when it wakes
    fQuietFrames = 0;
    fAsleep = true;
    fPeak = 0;
}

void FxBus::process(const float *inL, const float *inR, float *outL, float *outR, int frames)
{
    bool silent = true;
    for (int n = 0; n < frames && silent; n++) silent = inL[n] == 0.0f && inR[n] == 0.0f;
    if (fAsleep && silent) {
        memset(outL, 0, (size_t)frames * sizeof(float));
        memset(outR, 0, (size_t)frames * sizeof(float));
        fPeak = 0;
        return;
    }
    const FlushDenormals ftz;
    if (fAsleep) { fAsleep = false; fEngine->reset(fRate); }        // wakes on the current parameters, nothing glides into the first sound
    fEngine->process(inL, inR, outL, outR, frames);
    float peak = 0;
    for (int n = 0; n < frames; n++) peak = std::max(peak, std::max(fabsf(outL[n]), fabsf(outR[n])));
    fPeak = peak;
    // Asleep after 2 s of silence in and less than -120 dBFS out: longer than any delay inside a bus, so nothing is still on its way.
    fQuietFrames = silent && peak < 1e-6f ? fQuietFrames + frames : 0;
    if (fQuietFrames > 2 * fRate) { fAsleep = true; fQuietFrames = 0; }
}

} // namespace glue
