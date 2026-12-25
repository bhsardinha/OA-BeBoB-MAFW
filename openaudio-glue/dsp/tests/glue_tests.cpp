// OpenAudio Glue - host tests for the DSP chain (make -C dsp test). Same style as the panel's Tests/LayoutTests.swift.
#include "../Glue.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <vector>

using namespace glue;

static int gFailures = 0;
static void check(bool cond, const char *msg)
{
    if (!cond) { gFailures++; printf("FAIL: %s\n", msg); }
}
static void checkNear(double got, double want, double tol, const char *msg)
{
    if (!(fabs(got - want) <= tol)) { gFailures++; printf("FAIL: %s (got %.4f, want %.4f +- %.4f)\n", msg, got, want, tol); }
}

static const double kPi = 3.14159265358979323846;
static const double kRates[] = { 44100, 48000, 88200, 96000, 176400, 192000 };

static double Db(double rms) { return 20.0 * log10(rms + 1e-30); }
// dB of a sine's peak from its RMS (sine-peak dBFS, the panel's scale)
static double SinePeakDb(double rms) { return Db(rms * sqrt(2.0)); }

// Runs `seconds` of a sine at `hz`, `peakDb` through the chain in 64-frame blocks; returns the RMS of the last `measure` s.
static double RunSine(ChannelChain &c, double rate, double hz, double peakDb, double seconds, double measure)
{
    const double amp = pow(10.0, peakDb / 20.0), w = 2.0 * kPi * hz / rate;
    const int total = (int)(seconds * rate), from = total - (int)(measure * rate);
    float buf[64];
    double sum = 0.0; long n = 0, count = 0;
    while (n < total) {
        const int k = (total - n) < 64 ? (int)(total - n) : 64;
        for (int i = 0; i < k; i++) buf[i] = (float)(amp * sin(w * (double)(n + i)));
        c.process(buf, buf, k);
        for (int i = 0; i < k; i++) if (n + i >= from) { sum += (double)buf[i] * buf[i]; count++; }
        n += k;
    }
    return sqrt(sum / (double)count);
}

// Settings with the Output at 0 dB (the default too; said here because these tests compare levels or bits).
static GlobalSettings AtUnity() { GlobalSettings g; g.outputDb = 0.0f; return g; }

static uint32_t gRand = 22222;
static float Noise() { gRand ^= gRand << 13; gRand ^= gRand >> 17; gRand ^= gRand << 5; return (float)((double)gRand / 4294967295.0 * 2.0 - 1.0); }

static void TestBypass()
{
    Presets p; p.calibrate(48000);
    ChannelChain c; c.reset(&p, 7);
    std::vector<float> in(4096), out(4096);
    for (auto &v : in) v = Noise() * 0.5f;
    const int L = p.maxLatency();
    bool exact = true;
    for (int b = 0; b < 4096; b += 64) {
        c.process(&in[b], &out[b], 64);
        for (int i = b; i < b + 64; i++) if (out[i] != (i >= L ? in[i - L] : 0.0f)) exact = false;
    }
    check(exact, "bypass: default settings are bit-exact, delayed by the fixed latency");
    check(c.bypassed(), "bypass: bypassed() at default settings");

    // Switch everything on, then everything off again: once the EQ has settled the chain is bit-exact again.
    GlobalSettings g = AtUnity(); for (int s = 0; s < kStageCount; s++) g.level[s] = (uint8_t)(StageOptionCount(s) - 1);
    ChannelSettings ch; ch.thresholdDb = -20; for (int b = 0; b < kBandCount; b++) ch.band[b].gainDb = 6;
    c.setGlobal(g); c.setChannel(ch);
    for (int b = 0; b < 4096; b += 64) c.process(&in[b], &out[b], 64);
    check(!c.bypassed(), "bypass: not bypassed with everything on");
    c.setGlobal(AtUnity()); c.setChannel(ChannelSettings());
    for (int r = 0; r < 20; r++) for (int b = 0; b < 4096; b += 64) c.process(&in[b], &out[b], 64);   // ~1.7 s
    exact = true;
    for (int b = 0; b < 4096; b += 64) {
        c.process(&in[b], &out[b], 64);
        for (int i = b + L; i < b + 64; i++) if (out[i] != in[i - L]) exact = false;
    }
    check(c.bypassed(), "bypass: bypassed() after everything is switched off");
    check(exact, "bypass: bit-exact again after everything is switched off (delayed by the fixed latency)");
}

// A channel switched off passes through bit-exact even with every stage at its strongest, and costs nothing.
static void TestChannelOff()
{
    Presets p; p.calibrate(48000);
    ChannelChain c; c.reset(&p, 9);
    GlobalSettings g = AtUnity(); for (int s = 0; s < kStageCount; s++) g.level[s] = (uint8_t)(StageOptionCount(s) - 1);
    ChannelSettings ch; ch.on = false; ch.thresholdDb = -30; ch.band[1].gainDb = 6;
    c.setGlobal(g); c.setChannel(ch);
    std::vector<float> in(2048), out(2048);
    for (auto &v : in) v = Noise() * 0.5f;
    const int L = p.maxLatency();
    bool exact = true;
    for (int b = 0; b < 2048; b += 64) {
        c.process(&in[b], &out[b], 64);
        for (int i = b; i < b + 64; i++) if (out[i] != (i >= L ? in[i - L] : 0.0f)) exact = false;
    }
    check(c.bypassed(), "channel off: bypassed() with every stage on");
    check(exact, "channel off: bit-exact pass-through with every stage on, delayed by the fixed latency");
    ch.on = true; c.setChannel(ch);
    c.process(&in[0], &out[0], 64);
    check(!c.bypassed(), "channel back on: processing again");
}

// Delay compensation: the whole chain's delay at 1 kHz stays at the fixed latency (within half a sample) whatever stages are on.
static double ChainPhaseDelay(const Presets &p, double fs, const GlobalSettings &g, bool on)
{
    ChannelChain c; c.reset(&p, 21); c.setGlobal(g);
    ChannelSettings ch; ch.on = on; c.setChannel(ch);
    const double w = 2 * kPi * 1000 / fs, a = pow(10.0, -18.0 / 20.0);
    double yr = 0, yi = 0, xr = 0, xi = 0; float buf[64];
    const int N = (int)(0.6 * fs);
    for (int n = 0; n < N; n += 64) {
        for (int i = 0; i < 64; i++) buf[i] = (float)(a * sin(w * (n + i)));
        c.process(buf, buf, 64);
        if (n > N / 2) for (int i = 0; i < 64; i++) {
            yr += buf[i] * cos(w * (n + i)); yi += buf[i] * sin(w * (n + i));
            xr += a * sin(w * (n + i)) * cos(w * (n + i)); xi += a * sin(w * (n + i)) * sin(w * (n + i));
        }
    }
    double ph = atan2(yr, yi) - atan2(xr, xi);
    while (ph > kPi) ph -= 2 * kPi;
    while (ph < -kPi) ph += 2 * kPi;
    return -ph / w;
}

static void TestDelayCompensation()
{
    for (double fs : kRates) {
        Presets p; p.calibrate(fs);
        const int L = p.maxLatency();
        double worst = 0;
        GlobalSettings g = AtUnity();
        auto probe = [&](const GlobalSettings &gs, bool on) { const double d = fabs(ChainPhaseDelay(p, fs, gs, on) - L); if (d > worst) worst = d; };
        probe(g, true);                                                   // nothing active
        probe(g, false);                                                  // switched off
        for (int s = 0; s < kStageCount; s++) for (int o = 1; o < StageOptionCount(s); o++) { GlobalSettings one = AtUnity(); one.level[s] = (uint8_t)o; probe(one, true); }
        for (int s = 0; s < kStageCount; s++) g.level[s] = (uint8_t)(StageOptionCount(s) - 1);
        probe(g, true);                                                   // everything at its strongest
        probe(g, false);
        char msg[128];
        snprintf(msg, sizeof msg, "delay: every configuration within 0.6 samples of the fixed latency %d at %.0f Hz (worst %.2f)", L, fs, worst);
        check(worst <= 0.6, msg);
        printf("delay compensation %6.0f Hz: fixed latency %d samples, worst deviation %.2f\n", fs, L, worst);
    }
}

// Stereo link: one side-chain, driven by the louder side: the same gain on both at every instant, so the image stays.
static void TestStereoLink()
{
    const double fs = 48000;
    for (int src = 0; src < kSourceCount; src++) {
        Comp a, b; for (Comp *c : { &a, &b }) { c->reset(fs); c->setSource(src); c->setThreshold(-30); }
        bool same = true;
        for (int n = 0; n < 48000; n++) {
            const double t = n / fs; double l = 0.02 * sin(2 * kPi * 200 * t) * (n % 9000 < 3000 ? 8 : 1), r = 0.1 * l; const double l0 = l, r0 = r;
            Comp::processLinked(a, b, l, r);
            if (GetCompVoicing(src).grit == 0 && GetCompVoicing(src).clipShare == 0 && fabs(l0) > 1e-4 && fabs(l / l0 - r / r0) > 1e-9) same = false;
        }
        char msg[96]; snprintf(msg, sizeof msg, "link: %s gives both sides one gain", CompSourceName(src));
        check(same && a.gainReductionDb() == b.gainReductionDb(), msg);
    }
    Presets p; p.calibrate(fs);
    ChannelSettings ch; ch.thresholdDb = -30; ch.source = kSourceOverheads;
    GlobalSettings g = AtUnity(); g.level[kStageTape] = kLevelMedium;
    ChannelChain c1, c2; c1.reset(&p, 7); c2.reset(&p, 7);
    c1.setGlobal(g); c2.setGlobal(g); c1.setChannel(ch); c2.setChannel(ch);
    std::vector<float> l(64), r(64), ol(64), orr(64);
    bool same = true;
    for (int blk = 0; blk < 200; blk++) {
        for (int i = 0; i < 64; i++) l[i] = r[i] = Noise() * 0.4f;
        ChannelChain::processPair(c1, c2, l.data(), r.data(), ol.data(), orr.data(), 64);
        if (memcmp(ol.data(), orr.data(), 64 * 4) != 0) same = false;
    }
    check(same, "link: identical inputs give identical outputs");
}

// THD (harmonics 2-10, %) and fundamental gain (dB) of a sine through a chain.
struct Tone { double thdPct, gainDb; };
static Tone MeasureTone(const Presets &p, const GlobalSettings &g, double hz, double peakDb)
{
    const double fs = p.sampleRate(), a = pow(10.0, peakDb / 20.0), w = 2 * kPi * hz / fs;
    ChannelChain c; c.reset(&p, 5); c.setGlobal(g);
    const int S = (int)(0.3 * fs), N = (int)(0.2 * fs);                          // 0.2 s = whole cycles of 50 Hz and 1 kHz
    std::vector<float> y((size_t)(S + N));
    for (int n = 0; n < S + N; n++) y[(size_t)n] = (float)(a * sin(w * n));
    for (int n = 0; n < S + N; n += 64) c.process(&y[(size_t)n], &y[(size_t)n], std::min(64, S + N - n));
    double h[11] = {};
    for (int k = 1; k <= 10; k++) {
        double re = 0, im = 0;
        for (int n = S; n < S + N; n++) { re += y[(size_t)n] * cos(w * k * n); im += y[(size_t)n] * sin(w * k * n); }
        h[k] = (re * re + im * im) * 4.0 / N / N;
    }
    double sum = 0; for (int k = 2; k <= 10; k++) sum += h[k];
    return { 100 * sqrt(sum / h[1]), 10 * log10(h[1]) - peakDb };
}

// Operating level (user, 2026-12-17): 0 VU = -18 dBFS; every colour stage starts to saturate and compress around it and reaches its maximum
// at 0 dBFS. Each option, each rate: next to clean at 0 VU, rising all the way, the ladder's maximum at 0 dBFS (docs/DSP_v1.md "Colour v3").
static void TestOperatingLevel()
{
    static const double ladder[4] = { 3, 8, 15, 25 };
    for (double fs : kRates) {
        Presets p; p.calibrate(fs);
        for (int s = 0; s < kStageCount; s++) for (int o = 1; o < StageOptionCount(s); o++) {
            GlobalSettings g = AtUnity(); g.level[s] = (uint8_t)o;
            double want = s == kStageDesk ? ladder[1 + (o - 1) % 2] : ladder[o - 1];
            if ((s == kStageTape || s == kStageTransformer) && o == kLevelFull) want = 20;
            const double hz = s == kStageTransformer ? 50 : 1000;
            Tone t[7]; for (int i = 0; i < 7; i++) t[i] = MeasureTone(p, g, hz, -18.0 + 3.0 * i);
            bool rising = true, compressing = true;
            for (int i = 1; i < 7; i++) { if (t[i].thdPct <= t[i - 1].thdPct) rising = false; if (t[i].gainDb > t[i - 1].gainDb + 0.1) compressing = false; }
            char msg[160];
            snprintf(msg, sizeof msg, "level: %s %s at %.0f Hz only starts to saturate at 0 VU (THD %.2f %%)", StageName(s), StageOptionName(s, o), fs, t[0].thdPct);
            check(t[0].thdPct < 2.0, msg);
            snprintf(msg, sizeof msg, "level: %s %s at %.0f Hz saturates more at every step up to 0 dBFS", StageName(s), StageOptionName(s, o), fs);
            check(rising, msg);
            snprintf(msg, sizeof msg, "level: %s %s at %.0f Hz compresses from 0 VU to 0 dBFS (%.1f dB)", StageName(s), StageOptionName(s, o), fs, t[6].gainDb - t[0].gainDb);
            check(compressing && t[6].gainDb < t[0].gainDb + (o == kLevelSoft && s != kStageDesk ? 0.05 : -0.5), msg);   // Soft: barely
            snprintf(msg, sizeof msg, "level: %s %s at %.0f Hz reaches its maximum at 0 dBFS (THD, %%)", StageName(s), StageOptionName(s, o), fs);
            // ToTape9 saturates a little more at 176.4 and 192 kHz (Soft 5 % instead of 3 %): the original's own behaviour
            checkNear(t[6].thdPct, want, want * (s == kStageTape ? (fs > 100000 ? 0.8 : 0.4) : 0.25), msg);
        }
    }
}

// Global Drive = hotter gain into the colour: the stages give what a louder input gives, and the compressor's threshold doesn't move.
static void TestDrive()
{
    const double fs = 48000;
    Presets p; p.calibrate(fs);
    for (int s = 0; s < kStageCount; s++) {
        GlobalSettings g = AtUnity(); g.level[s] = (uint8_t)(StageOptionCount(s) - 1);
        const Tone loud = MeasureTone(p, g, 100, -6);
        g.driveDb = 12.0f;
        const Tone driven = MeasureTone(p, g, 100, -18);
        char msg[128];
        snprintf(msg, sizeof msg, "drive: %s, -18 dBFS with +12 dB of Drive distorts like -6 dBFS (THD, %%)", StageName(s));
        checkNear(driven.thdPct, loud.thdPct, 0.05 * loud.thdPct + 0.01, msg);
        snprintf(msg, sizeof msg, "drive: %s, and comes out as loud (dB)", StageName(s));
        checkNear(driven.gainDb - 12.0, loud.gainDb, 0.05, msg);
    }
    // the ceiling stays put: +18 dB of Drive on a hot signal does not come out louder than 0 dBFS
    GlobalSettings g = AtUnity(); g.level[kStageTape] = kLevelFull; g.driveDb = 18.0f;
    const Tone hot = MeasureTone(p, g, 1000, -6);
    char msg[128]; snprintf(msg, sizeof msg, "drive: the ceiling stays under 0 dBFS (%.1f dBFS)", hot.gainDb - 6);
    check(hot.gainDb - 6 < 0.0, msg);
    // no stage on: nothing to drive
    GlobalSettings off = AtUnity(); off.driveDb = 18.0f;
    checkNear(MeasureTone(p, off, 1000, -18).gainDb, 0.0, 0.001, "drive: no effect while every stage is Off");
    // the compressor works at the recorded level whatever the Drive is
    ChannelSettings ch; ch.thresholdDb = -30;
    double gr[2];
    for (int k = 0; k < 2; k++) {
        ChannelChain c; c.reset(&p, 5); GlobalSettings d = AtUnity(); d.level[kStageTape] = kLevelSoft; d.driveDb = k ? 12.0f : 0.0f;
        c.setGlobal(d); c.setChannel(ch);
        RunSine(c, fs, 1000, -18, 2.0, 0.1);
        gr[k] = c.gainReductionDb();
    }
    checkNear(gr[1], gr[0], 0.01, "drive: the compressor's threshold does not move");
}

// Output: 0 dB by default (user, 2026-12-17), the same on processed, switched-off and bypassed channels; changes ramp over a block.
static void TestOutput()
{
    const double fs = 48000;
    Presets p; p.calibrate(fs);
    const int L = p.maxLatency();
    for (int k = 0; k < 3; k++) {
        ChannelChain c; c.reset(&p, 5);
        check(GlobalSettings().outputDb == 0.0f, "output: starts at 0 dB");
        GlobalSettings low; low.outputDb = -6.0f; c.setGlobal(low);                // every stage Off, Output -6 dB
        ChannelSettings ch; ch.on = k != 1; c.setChannel(ch);
        c.setBypassAll(k == 2);
        static const char *what[3] = { "an idle chain", "a channel switched off", "the unit's bypass" };
        char msg[96]; snprintf(msg, sizeof msg, "output: -6 dB on %s", what[k]);
        checkNear(SinePeakDb(RunSine(c, fs, 1000, -18, 0.2, 0.1)), -24.0, 0.01, msg);
    }
    ChannelChain c; c.reset(&p, 5); c.setGlobal(AtUnity());
    std::vector<float> x(128, 0.5f);
    for (int i = 0; i < 4; i++) { std::fill(x.begin(), x.end(), 0.5f); c.process(x.data(), x.data(), 128); }
    check(x[127] == 0.5f, "output: exact at 0 dB");
    GlobalSettings g; g.outputDb = -18.0f; c.setGlobal(g);
    std::fill(x.begin(), x.end(), 0.5f); c.process(x.data(), x.data(), 128);
    float step = 0; for (int i = L + 1; i < 128; i++) step = std::max(step, std::fabs(x[(size_t)i] - x[(size_t)i - 1]));
    check(step < 0.5f * 0.75f / 100, "output: a change ramps over the block, no click");
    std::fill(x.begin(), x.end(), 0.5f); c.process(x.data(), x.data(), 128);
    checkNear(20 * log10(x[127] / 0.5), -18.0, 0.001, "output: -18 dB, the lowest, reached after the ramp");
}

// The case this was made for (user, 2026-12-17: "a smashed snare ... peaking around -6 with mediums of -12 dBFS"): a snare recorded at -10
// dBFS, tube High and tape Full, +12 dB of Drive. Output 0 dB gives those numbers; every dB of Output moves them down by a dB.
static void TestSmashedSnare()
{
    const double fs = 48000;
    const int period = 24000;
    Presets p; p.calibrate(fs);
    std::vector<float> x((size_t)period * 6);
    double lp = 0, pk = 0;
    for (size_t n = 0; n < x.size(); n++) {                                        // body at 190 Hz, wires as decaying noise, every 0.5 s
        const double t = (double)(n % period) / fs;
        lp += 0.5 * (Noise() - lp);
        x[n] = (float)(0.9 * exp(-t / 0.06) * sin(2 * kPi * 190 * t) + 0.5 * exp(-t / 0.09) * lp);
        pk = std::max(pk, (double)fabs(x[n]));
    }
    for (auto &v : x) v *= (float)(pow(10.0, -10.0 / 20.0) / pk);
    auto stats = [&](const std::vector<float> &v, double &peak, double &body) {    // peak, and RMS of the first 100 ms of each hit
        double e = 0, m = 0; long k = 0;
        for (size_t n = period * 2; n < v.size(); n++) { m = std::max(m, (double)fabs(v[n])); if (n % period < 4800) { e += (double)v[n] * v[n]; k++; } }
        peak = 20 * log10(m); body = 10 * log10(e / (double)k);
    };
    double p0, b0; stats(x, p0, b0);
    printf("smashed snare: in, peak %.1f body %.1f dBFS\n", p0, b0);
    for (float out : { kOutputDefaultDb, -6.0f }) {
        GlobalSettings g; g.level[kStageTube] = kLevelHigh; g.level[kStageTape] = kLevelFull; g.driveDb = 12.0f; g.outputDb = out;
        ChannelChain c; c.reset(&p, 5); c.setGlobal(g);
        std::vector<float> y = x;
        for (size_t n = 0; n < y.size(); n += 64) c.process(&y[n], &y[n], (int)std::min<size_t>(64, y.size() - n));
        double p1, b1; stats(y, p1, b1);
        printf("  Output %+.0f dB: peak %.1f body %.1f dBFS (crest %.1f -> %.1f dB)\n", out, p1, b1, p0 - b0, p1 - b1);
        checkNear(p1, -6.0 + out, 1.5, "snare: the smashed hit peaks around -6 dBFS plus the Output");
        checkNear(b1, -12.0 + out, 1.5, "snare: and its body sits around -12 dBFS plus the Output");
        check((p1 - b1) < (p0 - b0) - 3.0, "snare: the crest is clearly smashed");
    }
}

static void TestEQAnalytic()
{
    const double fs = 48000;
    checkNear(EQBandMagnitudeDb(kBandLowMid, 400, 6, fs, 400), 6.0, 0.01, "eq: low-mid +6 dB at its centre");
    checkNear(EQBandMagnitudeDb(kBandHighMid, 2500, -4, fs, 2500), -4.0, 0.01, "eq: high-mid -4 dB at its centre");
    checkNear(EQBandMagnitudeDb(kBandLowShelf, 100, 6, fs, 100), 3.0, 0.05, "eq: low shelf is half its gain at f0");
    checkNear(EQBandMagnitudeDb(kBandLowShelf, 100, 6, fs, 10), 6.0, 0.3, "eq: low shelf reaches its gain far below f0");
    checkNear(EQBandMagnitudeDb(kBandLowShelf, 100, 6, fs, 5000), 0.0, 0.05, "eq: low shelf flat far above f0");
    checkNear(EQBandMagnitudeDb(kBandHighShelf, 8000, 6, fs, 8000), 3.0, 0.05, "eq: high shelf is half its gain at f0");
    checkNear(EQBandMagnitudeDb(kBandHighShelf, 8000, 6, fs, 23900), 6.0, 0.3, "eq: high shelf reaches its gain near Nyquist");
    checkNear(EQBandMagnitudeDb(kBandHighShelf, 8000, 6, fs, 100), 0.0, 0.05, "eq: high shelf flat far below f0");
    check(EQProportionalQ(12) > EQProportionalQ(3), "eq: proportional Q narrows as gain grows");
    // Proportional Q: one octave above the centre, a +12 dB bell keeps less of its gain than a +3 dB bell does.
    const double r12 = EQBandMagnitudeDb(kBandLowMid, 400, 12, fs, 800) / 12.0;
    const double r3 = EQBandMagnitudeDb(kBandLowMid, 400, 3, fs, 800) / 3.0;
    check(r12 < r3, "eq: a bigger boost is relatively narrower (API-style)");
    checkNear(EQBandMagnitudeDb(kBandLowMid, 5, 30, fs, 60), 12.0, 0.01, "eq: frequency and gain are clamped to the band's range");
}

static void TestEQFilter()
{
    for (double fs : kRates) {
        Presets p; p.calibrate(fs);
        ChannelChain c; c.reset(&p, 3);
        ChannelSettings ch;
        ch.band[kBandLowMid] = { 400, 6 };
        ch.band[kBandHighMid] = { 2500, -4 };
        c.setChannel(ch);
        const double want = EQBandMagnitudeDb(kBandLowMid, 400, 6, fs, 1000) + EQBandMagnitudeDb(kBandHighMid, 2500, -4, fs, 1000);
        const double got = SinePeakDb(RunSine(c, fs, 1000, -18, 1.0, 0.3)) + 18.0;
        char msg[96]; snprintf(msg, sizeof msg, "eq: filter matches its formula at 1 kHz, %.0f Hz", fs);
        checkNear(got, want, 0.05, msg);
    }
}

// The EQ's filters (user, 2026-12-17): 24 dB/octave, -3 dB at the corner, flat past it; Off is exact; a change crossfades.
static void TestEQFilters()
{
    for (double fs : kRates) {
        Presets p; p.calibrate(fs);
        for (int f = 0; f < kFilterCount; f++) for (int pos = 1; pos < kFilterPositions; pos++) {
            const double hz = kEQFilterHz[f][pos], octave = f == kFilterHighpass ? hz / 2 : hz * 2, pass = f == kFilterHighpass ? 2000 : 500;
            char msg[128];
            snprintf(msg, sizeof msg, "filter: %s %.0f Hz at %.0f Hz is -3 dB at its corner", f ? "LP" : "HP", hz, fs);
            checkNear(EQFilterMagnitudeDb(f, pos, fs, hz), -3.01, 0.05, msg);
            snprintf(msg, sizeof msg, "filter: %s %.0f Hz at %.0f Hz is 24 dB down an octave on", f ? "LP" : "HP", hz, fs);
            if (octave < 0.45 * fs) check(EQFilterMagnitudeDb(f, pos, fs, octave) < -23.8, msg);
            check(fabs(EQFilterMagnitudeDb(f, pos, fs, pass)) < 0.1, "filter: flat in the passband");
            ChannelChain c; c.reset(&p, 3); c.setGlobal(AtUnity());
            ChannelSettings ch; (f ? ch.lowpass : ch.highpass) = (uint8_t)pos; c.setChannel(ch);
            const double at = f == kFilterHighpass ? hz * 0.75 : hz * 1.2;
            snprintf(msg, sizeof msg, "filter: %s %.0f Hz at %.0f Hz does what its formula says", f ? "LP" : "HP", hz, fs);
            checkNear(SinePeakDb(RunSine(c, fs, at, -18, 1.0, 0.5)) + 18.0, EQFilterMagnitudeDb(f, pos, fs, at), 0.1, msg);
        }
    }
    const double fs = 48000;
    Presets p; p.calibrate(fs);
    ChannelChain c; c.reset(&p, 3); c.setGlobal(AtUnity());
    const int L = p.maxLatency(), N = 96000;
    std::vector<float> x((size_t)N), y;
    for (int n = 0; n < N; n++) x[(size_t)n] = (float)(0.5 * sin(2 * kPi * 100 * n / fs));
    y = x;
    const uint8_t hp[4] = { 0, 2, 3, 0 }, lp[4] = { 0, 3, 1, 0 };                       // moved every half second, back to Off
    for (int n = 0; n < N; n += 64) {
        if (n % 24000 < 64) { ChannelSettings ch; ch.highpass = hp[n / 24000]; ch.lowpass = lp[n / 24000]; c.setChannel(ch); }
        c.process(&y[(size_t)n], &y[(size_t)n], 64);
    }
    double click = 0; bool exact = true;
    for (int n = 200; n < N; n++) click = std::max(click, fabs((double)y[(size_t)n] - 2.0 * y[(size_t)n - 1] + y[(size_t)n - 2]));
    for (int n = N - 8000; n < N; n++) if (y[(size_t)n] != x[(size_t)(n - L)]) exact = false;
    char msg[96]; snprintf(msg, sizeof msg, "filter: a change doesn't click (%.5f, the tone itself %.5f)", click, 0.5 * pow(2 * kPi * 100 / fs, 2));
    check(click < 0.003, msg);
    check(exact && c.bypassed(), "filter: Off is exact again after the fade");
}

static void TestCompStatic()
{
    checkNear(CompStaticGainReductionDb(-10, -30), -10.0, 1e-9, "comp: General is 2:1 above the knee");
    checkNear(CompStaticGainReductionDb(-34, -30), 0.0, 1e-9, "comp: no reduction below the knee");
    checkNear(CompStaticGainReductionDb(-10, -30, kSourceBass), -15.0, 1e-9, "comp: Bass is 4:1");
    checkNear(CompStaticGainReductionDb(-10, -30, kSourceRooms), -19.0, 1e-9, "comp: Rooms limits (20:1)");
    const double a = CompStaticGainReductionDb(-26, -30, kSourceOverheads) - CompStaticGainReductionDb(-27, -30, kSourceOverheads);
    const double b = CompStaticGainReductionDb(-10, -30, kSourceOverheads) - CompStaticGainReductionDb(-11, -30, kSourceOverheads);
    check(a > -0.45 && b < -0.8, "comp: Overheads is gentle at first and firmer the harder it is pushed");
    checkNear(CompMakeupDb(0), 0.0, 1e-9, "comp: no makeup when off");
    checkNear(CompMakeupDb(-30), 6.0, 1e-9, "comp: makeup gives back what a 0 VU signal loses");
    checkNear(CompMakeupDb(-30, kSourceSnare), 4.5, 1e-9, "comp: and half of it where the attack lets the hits through");
}

// Every source: the steady reduction of a tone is its curve's, at every rate.
static void TestCompSources()
{
    for (double fs : kRates) for (int src = 0; src < kSourceCount; src++) {
        Comp c; c.reset(fs); c.setSource(src); c.setThreshold(-30);
        for (int n = 0; n < (int)(3 * fs); n++) c.process(0.316227766 * sin(2 * kPi * 1000 * n / fs));
        char msg[120]; snprintf(msg, sizeof msg, "comp %s at %.0f Hz: steady reduction follows its curve", CompSourceName(src), fs);
        checkNear(c.gainReductionDb(), CompStaticGainReductionDb(-10, -30, src), 0.5, msg);
    }
}

// Made for recording live (user, 2026-12-17): no latency. A quiet signal comes out at the same sample, only louder by the makeup; and a click
// leaves at the sample it came in.
static void TestCompNoLatency()
{
    const double fs = 48000;
    for (int src = 0; src < kSourceCount; src++) {
        Comp c; c.reset(fs); c.setSource(src); c.setThreshold(-12);
        const double g = pow(10, CompMakeupDb(-12, src) / 20);
        bool same = true;
        for (int n = 0; n < 4800; n++) {
            const double x = 0.02 * sin(2 * kPi * 3000 * n / fs), y = c.process(x);
            if (n > 2400 && fabs(y - x * g * pow(10, c.hitLiftDb() / 20)) > 5e-5) same = false;
        }
        char msg[96]; snprintf(msg, sizeof msg, "comp %s: no latency, a quiet signal passes sample for sample", CompSourceName(src));
        check(same, msg);
        Comp d; d.reset(fs); d.setSource(src); d.setThreshold(-30);
        double before = 0; for (int n = 0; n < 1000; n++) before = std::max(before, fabs(d.process(0)));
        snprintf(msg, sizeof msg, "comp %s: a click leaves at the sample it came in", CompSourceName(src));
        check(before == 0 && fabs(d.process(0.5)) > 0.05 && fabs(d.process(0)) == 0, msg);
    }
}

struct Timing { double attackMs, shortMs, longHalfMs, long90Ms; };          // to 63 % of the reduction; half of it back after 60 ms; half and 90 % after 3 s
static Timing MeasureTiming(int src)
{
    const double fs = 48000; Timing t = {};
    for (int k = 0; k < 2; k++) {
        Comp c; c.reset(fs); c.setSource(src); c.setThreshold(-24);
        const int on = (int)(fs * (k ? 3.0 : 0.06)); double deep = 0; std::vector<double> g;
        for (int n = 0; n < on; n++) { c.process(0.5 * sin(2 * kPi * 1000 * n / fs)); g.push_back(c.gainReductionDb()); }
        deep = g.back();
        if (k) for (size_t n = 0; n < g.size(); n++) if (g[n] < 0.63 * deep) { t.attackMs = n / fs * 1000; break; }
        double half = 0, ninety = 0;
        for (int n = 0; n < (int)(8 * fs) && ninety == 0; n++) { c.process(0); if (half == 0 && c.gainReductionDb() > 0.5 * deep) half = n / fs * 1000; if (c.gainReductionDb() > 0.1 * deep) ninety = n / fs * 1000; }
        if (k) { t.longHalfMs = half; t.long90Ms = ninety; } else t.shortMs = half;
    }
    return t;
}

// The characters (docs/DSP_v1.md "Compressor v2"): how fast each takes hold and lets go.
static void TestCompTiming()
{
    Timing t[kSourceCount];
    for (int s = 0; s < kSourceCount; s++) {
        t[s] = MeasureTiming(s);
        printf("comp %-12s (%-15s) attack %5.1f ms, half back %4.0f ms after a hit, %4.0f after a long note, 90 %% after %4.0f\n", CompSourceName(s), GetCompVoicing(s).model,
               t[s].attackMs, t[s].shortMs, t[s].longHalfMs, t[s].long90Ms);
    }
    check(t[kSourceRooms].attackMs < 1 && t[kSourceOverheads].attackMs < 1 && t[kSourceBass].attackMs < 2, "comp: Rooms, Overheads and Bass catch the hit");
    check(t[kSourceKick].attackMs > 8 && t[kSourceSnare].attackMs > 3 && t[kSourceGuitar].attackMs > 20, "comp: Kick, Snare and Dst Guitars let it through");
    for (int s : { (int)kSourceKick, (int)kSourceSnare, (int)kSourceRooms, (int)kSourceOverheads }) check(t[s].shortMs < 200, "comp: the drum settings recover before the next beat");
    check(t[kSourceGeneral].long90Ms > 5 * t[kSourceGeneral].shortMs, "comp: the SSL auto release is fast after a hit and slow after a long note");
    check(t[kSourceVocals].longHalfMs < 120 && t[kSourceVocals].long90Ms > 400, "comp: the vocal release drops fast to half and then eases off");
}

// Drum hits every 0.5 s at -10 dBFS (190 Hz and noise) over a quiet bleed. `stand` = the hit's peak over its body 100-150 ms later; `gap` = the bleed
// just before the next hit; `crack` = RMS of the first 10 ms.
struct Hits { double stand, peak, gap, crack; };
static Hits MeasureHits(Comp *c, double decay)
{
    const double fs = 48000; const int period = 24000;
    double lp = 0, pk = 0, body = 0, gap = 0, crack = 0; long kb = 0, kg = 0, kc = 0; gRand = 22222;
    for (int i = 0; i < period * 8; i++) {
        const double t = (double)(i % period) / fs; lp += 0.5 * (Noise() - lp);
        double x = 0.22 * exp(-t / decay) * sin(2 * kPi * 190 * t) + 0.25 * exp(-t / decay) * lp + 0.003 * sin(2 * kPi * 3000 * i / fs);
        if (c) x = c->process(x);
        if (i < period * 4) continue;
        pk = std::max(pk, fabs(x));
        if (t < 0.010) { crack += x * x; kc++; }
        if (t > 0.100 && t < 0.150) { body += x * x; kb++; }
        if (t > 0.42 && t < 0.49) { gap += x * x; kg++; }
    }
    const double p = 20 * log10(pk);
    return { p - 10 * log10(body / kb), p, 10 * log10(gap / kg), 10 * log10(crack / kc) };
}
static void TestCompOnDrums()
{
    const Hits dry = MeasureHits(nullptr, 0.12);
    Hits h[kSourceCount];
    printf("a drum hit's peak over its body: dry %.1f dB", dry.stand);
    for (int s = 0; s < kSourceCount; s++) { Comp c; c.reset(48000); c.setSource(s); c.setThreshold(-28); h[s] = MeasureHits(&c, 0.12); printf(", %s %.1f", CompSourceName(s), h[s].stand); }
    printf("\n");
    check(h[kSourceKick].stand > dry.stand + 3 && h[kSourceSnare].stand > dry.stand + 3, "comp: Kick and Snare make the hit stand out");
    check(h[kSourceOverheads].stand < dry.stand - 1.5 && h[kSourceRooms].stand < dry.stand - 2, "comp: Overheads holds the hits down and Rooms smashes them");
    check(h[kSourceRooms].stand < h[kSourceOverheads].stand, "comp: Rooms goes further than Overheads");
    const Hits d2 = MeasureHits(nullptr, 0.05); Comp k, s; k.reset(48000); k.setSource(kSourceKick); k.setThreshold(-28); s.reset(48000); s.setSource(kSourceSnare); s.setThreshold(-28);
    const Hits hk = MeasureHits(&k, 0.05), hs = MeasureHits(&s, 0.05);
    checkNear(hk.gap - d2.gap, CompMakeupDb(-28, kSourceKick) - 8, 1.5, "comp: Kick lowers the gaps by up to 8 dB");
    checkNear(hs.gap - d2.gap, CompMakeupDb(-28, kSourceSnare) - 4, 1.0, "comp: Snare by up to 4 dB");
    // the snare's clipper: the crack gets louder than the peak does, and a note that isn't lifted isn't cut (TestCompNoLatency)
    const double louder = hs.crack - d2.crack, taller = hs.peak - d2.peak;
    char msg[128]; snprintf(msg, sizeof msg, "comp: Snare makes the crack denser, not just taller (crack %+.1f dB, peak %+.1f dB)", louder, taller);
    printf("%s\n", msg);
    check(louder > taller + 1.0, msg);
}

// Makeup and the expander never turn an input under 0 dBFS into a clip.
static void TestCompCeiling()
{
    for (int s = 0; s < kSourceCount; s++) for (double t : { -10.0, -25.0, -40.0 }) {
        Comp c; c.reset(48000); c.setSource(s); c.setThreshold(t);
        double pk = 0;
        for (int i = 0; i < 48000 * 3; i++) { const double u = (i % 12000) / 48000.0; pk = std::max(pk, fabs(c.process(0.9 * exp(-u / 0.05) * sin(2 * kPi * 150 * u)))); }
        char msg[96]; snprintf(msg, sizeof msg, "comp %s at %.0f dB: no clip from a hit at -1 dBFS (%.2f)", CompSourceName(s), t, pk);
        check(pk <= 0.95, msg);
    }
}

static void TestLevelMatch()
{
    for (double fs : kRates) {
        Presets p; p.calibrate(fs);
        for (int s = 0; s < kStageCount; s++) for (int l = 1; l < StageOptionCount(s); l++) {
            ChannelChain c; c.reset(&p, 11);
            GlobalSettings g = AtUnity(); g.level[s] = (uint8_t)l; c.setGlobal(g);
            const double got = SinePeakDb(RunSine(c, fs, 1000, -18, 0.8, 0.3));
            char msg[96]; snprintf(msg, sizeof msg, "presets: %s %s keeps -18 dBFS at %.0f Hz", StageName(s), StageOptionName(s, l), fs);
            checkNear(got, -18.0, 0.5, msg);
        }
    }
}

static void TestStability()
{
    for (double fs : kRates) {
        Presets p; p.calibrate(fs);
        ChannelSettings ch; ch.thresholdDb = -40;
        ch.band[0].gainDb = 12; ch.band[1].gainDb = -12; ch.band[2].gainDb = 12; ch.band[3].gainDb = 12;
        bool finite = true; double peak = 0;
        for (int deskOpt = 1; deskOpt < kDeskOptionCount; deskOpt++) {      // every other stage Full, each desk option
            GlobalSettings g = AtUnity(); for (int s = 0; s < kStageCount; s++) g.level[s] = kLevelFull;
            g.level[kStageDesk] = (uint8_t)deskOpt;
            ChannelChain c; c.reset(&p, 13); c.setGlobal(g); c.setChannel(ch);
            float buf[64];
            const int blocks = (int)(1.0 * fs / 64);
            for (int b = 0; b < blocks; b++) {
                for (int i = 0; i < 64; i++) buf[i] = (b < blocks / 2) ? Noise() : (float)(4.0 * sin(2 * kPi * 50 * (b * 64 + i) / fs));
                c.process(buf, buf, 64);
                for (int i = 0; i < 64; i++) { if (!std::isfinite(buf[i])) finite = false; if (fabs(buf[i]) > peak) peak = fabs(buf[i]); }
            }
        }
        char msg[96]; snprintf(msg, sizeof msg, "stability: finite under overload at %.0f Hz", fs);
        check(finite, msg);
        snprintf(msg, sizeof msg, "stability: output peak %.2f stays under 2.0 at %.0f Hz", peak, fs);
        check(peak < 2.0, msg);
    }
}

int main()
{
    TestBypass();
    TestChannelOff();
    TestDelayCompensation();
    TestStereoLink();
    TestOperatingLevel();
    TestDrive();
    TestOutput();
    TestSmashedSnare();
    TestEQAnalytic();
    TestEQFilter();
    TestEQFilters();
    TestCompStatic();
    TestCompSources();
    TestCompNoLatency();
    TestCompTiming();
    TestCompOnDrums();
    TestCompCeiling();
    TestLevelMatch();
    TestStability();
    if (gFailures) { printf("%d FAILURE(S)\n", gFailures); return 1; }
    printf("ALL PASS\n");
    return 0;
}
