// OpenAudio Glue - host tests for the FX buses (make -C dsp test).
#include "../GlueFX.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace glue;
typedef std::vector<float> Buf;

static int gFailures = 0;
static void check(bool cond, const char *msg) { if (!cond) { gFailures++; printf("FAIL: %s\n", msg); } }
static const double kPi = 3.14159265358979323846;
static const double kRates[] = { 44100, 48000, 88200, 96000, 176400, 192000 };
static uint32_t gR = 777;
static double Rnd() { gR ^= gR << 13; gR ^= gR >> 17; gR ^= gR << 5; return gR / 4294967295.0 * 2 - 1; }
static char gMsg[200];

static void Run(FxBus &b, const Buf &l, const Buf &r, Buf &ol, Buf &orr, int block = 64)
{
    ol.assign(l.size(), 0); orr = ol;
    for (size_t n = 0; n < l.size(); n += (size_t)block) b.process(&l[n], &r[n], &ol[n], &orr[n], (int)std::min<size_t>((size_t)block, l.size() - n));
}
static void Run(int kind, const FxSettings &s, double fs, const Buf &l, Buf &ol, Buf &orr)
{
    FxBus b(kind); b.set(s.value[kind]); b.reset(fs); Run(b, l, l, ol, orr);
}
static double Amp(const Buf &x, double fs, double hz, size_t from, size_t count)
{
    double re = 0, im = 0;
    for (size_t i = 0; i < count; i++) { const double p = 2 * kPi * hz * (double)(from + i) / fs; re += x[from + i] * cos(p); im += x[from + i] * sin(p); }
    return 2 * sqrt(re * re + im * im) / (double)count;
}
static double Rms(const Buf &x, size_t from, size_t to) { double e = 0; for (size_t i = from; i < to; i++) e += (double)x[i] * x[i]; return sqrt(e / (double)(to - from)); }
static Buf Tone(double fs, double hz, double amp, double seconds)
{
    Buf x((size_t)(fs * seconds)); for (size_t i = 0; i < x.size(); i++) x[i] = (float)(amp * sin(2 * kPi * hz * (double)i / fs)); return x;
}

static void TestParams()
{
    FxSettings s;
    for (int k = 0; k < kFxCount; k++) for (int i = 0; i < kFxParams; i++) {
        const FxParamInfo &p = FxParam(k, i);
        check(p.min < p.max && p.def >= p.min && p.def <= p.max && (!p.log || p.min > 0), "params: ranges and defaults make sense");
        check(s.value[k][i] == p.def, "params: settings start at the defaults");
        check(ClampFxParam(k, i, NAN) == p.min && ClampFxParam(k, i, 1e9) == p.max && ClampFxParam(k, i, -1e9) == p.min, "params: clamped, NaN refused");
    }
}

// Decay: the time the knob says (500 Hz to 1 kHz), at every rate.
static void TestDecay()
{
    for (double fs : kRates) for (int k : { (int)kFxPlate, (int)kFxRoom }) for (double t : { 0.5, 1.0, 2.0 }) {
        const int param = k == kFxPlate ? 0 : 1;
        if (k == kFxPlate && t < 0.8) continue;
        FxSettings s; s.value[k][param] = (float)t;
        Buf x((size_t)(fs * (0.4 + t * 1.6)), 0.0f), a, b;
        for (size_t i = 0; i < (size_t)(fs * 0.2); i++) x[i] = (float)(0.3 * Rnd());
        Run(k, s, fs, x, a, b);
        double lp = 0, hp = 0;                                                            // 500 Hz - 1.5 kHz, roughly
        for (auto &v : a) { lp += (v - lp) * (1 - exp(-2 * kPi * 1500 / fs)); hp += (lp - hp) * (1 - exp(-2 * kPi * 500 / fs)); v = (float)(lp - hp); }
        const double at = 0.3 + 0.1 * t, span = 0.5 * t, w = 0.15 * t;                  // from after the burst, over half the decay time
        const double d = 20 * log10(Rms(a, (size_t)(fs * at), (size_t)(fs * (at + w))) / Rms(a, (size_t)(fs * (at + span)), (size_t)(fs * (at + span + w))));
        const double got = 60 * span / d;
        snprintf(gMsg, sizeof gMsg, "decay: %s set to %.1f s at %.0f Hz measures %.2f s", FxName(k), t, fs, got);
        check(fabs(got / t - 1) < 0.2, gMsg);
    }
}

// The networks run at about 24 kHz inside: nothing of a 6 kHz tone may come back mirrored at 18 kHz, or of 16 kHz folded to 8 kHz.
static void TestCleanResampling()
{
    const double fs = 48000;
    for (int k : { (int)kFxPlate, (int)kFxRoom }) {
        FxSettings s; Buf a, b;
        Run(k, s, fs, Tone(fs, 6000, 0.25, 3), a, b);
        const double image = 20 * log10(Amp(a, fs, 18000, 96000, 48000) / Amp(a, fs, 6000, 96000, 48000));
        Run(k, s, fs, Tone(fs, 2000, 0.25, 3), a, b); const double ref = Amp(a, fs, 2000, 96000, 48000);
        Run(k, s, fs, Tone(fs, 16000, 0.25, 3), a, b);
        const double alias = 20 * log10(Amp(a, fs, 8000, 96000, 48000) / ref);
        snprintf(gMsg, sizeof gMsg, "%s: no mirror images (%.0f dB) and no aliases (%.0f dB)", FxName(k), image, alias);
        check(image < -50 && alias < -50, gMsg);
    }
}

static void TestReverbCharacter()
{
    const double fs = 48000;
    for (int k : { (int)kFxPlate, (int)kFxRoom }) {
        FxSettings s; Buf x((size_t)(fs * 4)), a, b; for (auto &v : x) v = (float)(0.2 * Rnd());
        Run(k, s, fs, x, a, b);
        double aa = 0, bb = 0, ab = 0; for (size_t i = 48000; i < x.size(); i++) { aa += (double)a[i] * a[i]; bb += (double)b[i] * b[i]; ab += (double)a[i] * b[i]; }
        snprintf(gMsg, sizeof gMsg, "%s: a mono send comes back wide (correlation %.2f)", FxName(k), ab / sqrt(aa * bb));
        check(fabs(ab / sqrt(aa * bb)) < 0.35, gMsg);
        check(fabs(10 * log10(aa / bb)) < 1.5, "reverb: left and right are equally loud");
    }
    // the original plate hits a second time 0.7 s after a kick (GlueFX.cpp, subDelay): here the lows only decay
    FxSettings s; s.value[kFxPlate][0] = 1.0f;
    Buf x((size_t)fs, 0.0f), a, b; for (int i = 0; i < 3840; i++) x[(size_t)i] = (float)(0.4 * sin(2 * kPi * 150 * i / fs) * sin(kPi * i / 3840));
    Run(kFxPlate, s, fs, x, a, b);
    check(Rms(a, 30000, 40000) < 0.35 * Rms(a, 14400, 24000), "plate: the lows decay, no second hit");
}

// Nothing under 120 Hz gets into a reverb: 24 dB/octave on the send, also if the Low Cut is asked for less.
static void TestReverbLowCut()
{
    const double fs = 48000;
    for (int k : { (int)kFxPlate, (int)kFxRoom }) {
        FxSettings s; if (k == kFxPlate) s.value[k][2] = 20;
        auto level = [&](double centre) {                                                     // several tones: a network is uneven from one to the next
            double e = 0; Buf a, b;
            for (double r : { 0.94, 0.97, 1.0, 1.03, 1.06 }) { Run(k, s, fs, Tone(fs, centre * r, 0.2, 4), a, b); e += pow(Rms(a, 96000, 192000), 2) + pow(Rms(b, 96000, 192000), 2); }
            return 10 * log10(e);
        };
        const double ref = level(500), at60 = level(60) - ref, at40 = level(40) - ref;
        snprintf(gMsg, sizeof gMsg, "%s: the send is cut under 120 Hz (60 Hz %.0f dB, 40 Hz %.0f dB)", FxName(k), at60, at40);
        check(at60 < -18 && at40 < -32, gMsg);
        printf("%s\n", gMsg);
    }
}

static void TestEcho()
{
    for (double fs : kRates) {
        for (float ms : { 80.0f, 350.0f, 800.0f }) {                                      // a click comes back on time, then again
            FxSettings s; float *v = s.value[kFxEcho]; v[0] = ms; v[1] = 40; v[2] = 100; v[3] = 0;
            Buf x((size_t)(fs * 2), 0.0f), a, b; for (int i = 0; i < (int)(fs / 1000); i++) x[(size_t)i] = 0.2f;
            Run(kFxEcho, s, fs, x, a, b);
            auto peakAt = [&](double from, double to) { size_t at = (size_t)from; for (size_t i = (size_t)from; i < (size_t)to; i++) if (fabs(a[i]) > fabs(a[at])) at = i; return at; };
            const double d = ms * fs / 1000;
            const size_t p1 = peakAt(d * 0.5, d * 1.5), p2 = peakAt(d * 1.5, d * 2.5);
            snprintf(gMsg, sizeof gMsg, "echo: %.0f ms at %.0f Hz comes back after %.1f ms", ms, fs, 1000.0 * p1 / fs);
            check(fabs(1000.0 * p1 / fs - ms) < 1.5, gMsg);
            const double ratio = fabs(a[p2] / a[p1]);
            snprintf(gMsg, sizeof gMsg, "echo: the second repeat is softer by the Repeats setting (%.2f)", ratio);
            check(ratio > 0.25 && ratio < 0.55, gMsg);
        }
    }
    {   // the tape line is clean: a quiet 5 kHz tone at a delay that falls between samples (TapeDelay2 measured -19 dB here)
        const double fs = 48000; FxSettings s; float *v = s.value[kFxEcho]; v[0] = 333.33f; v[1] = 0; v[2] = 100; v[3] = 0;
        Buf a, b; Run(kFxEcho, s, fs, Tone(fs, 5000, 0.01, 2), a, b);
        const double t = Amp(a, fs, 5000, 48000, 48000) / sqrt(2.0), all = Rms(a, 48000, 96000), res = 10 * log10(std::max(1e-20, all * all - t * t) / (t * t));
        snprintf(gMsg, sizeof gMsg, "echo: a 5 kHz tone stays clean (residual %.0f dB)", res);
        check(res < -70, gMsg);
    }
    for (double fs : { 44100.0, 48000.0, 192000.0 }) for (float tone : { 0.0f, 100.0f }) {        // runaway: keeps going, never blows up
        FxSettings s; float *v = s.value[kFxEcho]; v[0] = 80; v[1] = 100; v[2] = tone; v[3] = 100;
        Buf x((size_t)(fs * 12), 0.0f), a, b; for (size_t i = 0; i < (size_t)(fs * 0.1); i++) x[i] = (float)Rnd();
        Run(kFxEcho, s, fs, x, a, b);
        double pk = 0; bool finite = true; for (float y : a) { if (!std::isfinite(y)) finite = false; pk = std::max(pk, (double)fabs(y)); }
        const double late = Rms(a, (size_t)(fs * 11), (size_t)(fs * 12));
        snprintf(gMsg, sizeof gMsg, "echo: full Repeats at %.0f Hz oscillates (%.2f RMS) and stays bounded (peak %.2f)", fs, late, pk);
        check(finite && pk < 1.2 && late > 0.1, gMsg);
        v[1] = 60; Run(kFxEcho, s, fs, x, a, b);
        check(Rms(a, (size_t)(fs * 11), (size_t)(fs * 12)) < 1e-3, "echo: at 60 % the repeats die away");
    }
    {   // Wobble moves the pitch; without it the delay stands still
        const double fs = 48000; double side[2];
        for (int k = 0; k < 2; k++) {
            FxSettings s; float *v = s.value[kFxEcho]; v[1] = 0; v[3] = k ? 70.0f : 0.0f;
            Buf a, b; Run(kFxEcho, s, fs, Tone(fs, 1000, 0.05, 4), a, b);
            const double c = Amp(a, fs, 1000, 96000, 96000) / sqrt(2.0), r = Rms(a, 96000, 192000); side[k] = 10 * log10(std::max(1e-12, r * r - c * c) / (r * r));
        }
        snprintf(gMsg, sizeof gMsg, "echo: Wobble spreads the pitch (%.0f dB off the carrier at 0 %%, %.0f dB at 70 %%)", side[0], side[1]);
        check(side[0] < -45 && side[1] > -25, gMsg);
    }
}

static void TestSleepAndBlocks()
{
    const double fs = 48000;
    for (int k = 0; k < kFxCount; k++) {
        FxSettings s; FxBus b(k); b.set(s.value[k]); b.reset(fs);
        check(b.asleep(), "sleep: a fresh bus sleeps");
        Buf x((size_t)(fs * 14), 0.0f), a, c, a2, c2; for (size_t i = 0; i < 4800; i++) x[i] = (float)(0.5 * Rnd());
        Run(b, x, x, a, c);
        snprintf(gMsg, sizeof gMsg, "sleep: %s sleeps once its tail is gone", FxName(k)); check(b.asleep(), gMsg);
        check(a[a.size() - 1] == 0.0f && c[c.size() - 1] == 0.0f, "sleep: exact silence");
        FxBus b2(k); b2.set(s.value[k]); b2.reset(fs);
        Run(b2, x, x, a2, c2, 113);
        snprintf(gMsg, sizeof gMsg, "blocks: %s gives the same samples at any buffer size", FxName(k));
        check(memcmp(a.data(), a2.data(), (size_t)(fs * 2) * 4) == 0, gMsg);
        Buf y(4800, 0.1f), o, p; Run(b, y, y, o, p); check(!b.asleep() && Rms(o, 0, 4800) >= 0 && b.peak() >= 0, "sleep: wakes with the next sound");
    }
}

// Every knob moved at random 30 times a second under a tone: finite, bounded, and no click (a jump in the second difference).
static void TestKnobs()
{
    for (double fs : { 48000.0, 192000.0 }) for (int k = 0; k < kFxCount; k++) {
        FxBus b(k); FxSettings s; b.set(s.value[k]); b.reset(fs);
        const Buf x = Tone(fs, 220, 0.2, 10); Buf a(x.size()), c(x.size());
        const int block = (int)(fs / 30);
        bool finite = true; double pk = 0, click = 0;
        for (size_t n = 0; n + (size_t)block <= x.size(); n += (size_t)block) {
            for (int i = 0; i < kFxParams; i++) { const FxParamInfo &p = FxParam(k, i); s.value[k][i] = ClampFxParam(k, i, p.min + (p.max - p.min) * (0.5 + 0.5 * Rnd()) * (k == kFxEcho && i == 1 ? 0.7 : 1)); }
            b.set(s.value[k]); b.process(&x[n], &x[n], &a[n], &c[n], block);
        }
        for (size_t i = 2; i < a.size(); i++) { if (!std::isfinite(a[i])) finite = false; pk = std::max(pk, (double)fabs(a[i])); click = std::max(click, fabs((double)a[i] - 2.0 * a[i - 1] + a[i - 2])); }
        snprintf(gMsg, sizeof gMsg, "knobs: %s at %.0f Hz stays finite (peak %.2f) and smooth (%.4f) while every knob moves", FxName(k), fs, pk, click);
        check(finite && pk < 3 && click < 0.12 * 48000 / fs, gMsg);
        printf("%s\n", gMsg);
    }
}

int main()
{
    TestParams();
    TestDecay();
    TestCleanResampling();
    TestReverbCharacter();
    TestReverbLowCut();
    TestEcho();
    TestSleepAndBlocks();
    TestKnobs();
    if (gFailures) { printf("%d FAILURE(S)\n", gFailures); return 1; }
    printf("ALL PASS\n");
    return 0;
}
