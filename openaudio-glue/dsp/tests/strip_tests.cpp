// Host tests of the driver's 1.2 channel (GlueStrip.h): exact bypass, clickless changes, the pair, and what a settings change costs.
#include "../GlueFast.h"
#include "../GlueStrip.h"
#include "../GlueMix.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>
using namespace glue;
static int fails = 0;
static void check(bool ok, const char *what) { if (!ok) { fails++; printf("FAIL %s\n", what); } }
static double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static const double kPi = 3.14159265358979323846;
static StripSettings Full()
{
    StripSettings s; ProtoSettings &c = s.chain; c.transformer = 4; c.tube = 4; c.variMu = 4; c.desk = 2; c.tape = 4; c.channel.thresholdDb = -20;
    for (int b = 0; b < 4; b++) c.channel.band[b].gainDb = 3; c.channel.highpass = 1; c.channel.lowpass = 1;
    return s;
}

static void FastMath()
{
    double e = 0, l = 0, t = 0, s = 0;
    for (int i = 0; i <= 2000000; i++) {
        const double u = i / 2000000.0, x = -60 + 120 * u, m = pow(10, -15 + 18 * u), a = -25 + 50 * u, b = -1.6 + 3.2 * u;
        e = fmax(e, fabs(Exp(V1(x)).v / exp(x) - 1)); l = fmax(l, fabs(Log(V1(m)).v - log(m))); s = fmax(s, fabs(b * SinOver(V1(b * b)).v - sin(b)));
        if (a != 0) t = fmax(t, fabs(Tanh(V1(a)).v / tanh(a) - 1));
    }
    printf("fast math, worst error: exp %.1e, log %.1e, tanh %.1e, sin %.1e\n", e, l, t, s);
    check(e < 1e-9 && l < 1e-9 && t < 1e-9 && s < 1e-9, "fast math is accurate");
}

// A pulse on every channel at the same moment leaves every channel at the same moment, whatever is switched on (user, 2026-12-22): the highest sample,
// and the time to a fraction of a sample (the phase of a quiet noise against the channel that has nothing on). And the same for the mix.
static void PulseTest(double fs, int quality)
{
    std::unique_ptr<ProtoPresets> p(new ProtoPresets); p->build(fs, quality);
    const int N = (int)(fs / 4), at = N / 2;
    std::vector<float> noise((size_t)N), pulse((size_t)N), ref, refPulse; uint32_t r = 7; double lp = 0;                 // below 4 kHz the desk's and the tape's low cuts turn the phase: their tone, no delay
    for (int i = 0; i < N; i++) {
        r ^= r << 13; r ^= r >> 17; r ^= r << 5; lp += 0.5 * ((r / 2147483648.0 - 1) - lp); noise[(size_t)i] = (float)(0.03 * lp);
        const double t = (i - at) / (fs / 48000); pulse[(size_t)i] = (float)(0.05 * exp(-0.5 * t * t));
    }
    // The tape's movement is not latency: it is taken off here. It is common to every channel on tape, and to both units (GlueDevice.cpp).
    Transport multi[2], down; multi[0].setup(fs, 15, kTransportMultitrack); multi[1].setup(fs, 30, kTransportMultitrack); down.setup(fs, 30, kTransportMixdown);
    double worst = 0, worstMix = 0; bool peak = true, peakMix = true; std::string who;
    // The time a channel takes more than the reference, from the phase at 4 ... 12 kHz: the largest of the four, microseconds.
    const auto time = [&](const std::vector<float> &y, const Transport *tape) {
        static const double hz[4] = { 4000, 6000, 8000, 12000 }; double most = 0; const int B = (int)(512 * fs / 48000);
        for (double f : hz) {
            const double w = 2 * kPi * f / fs; double re = 0, im = 0;
            for (int b = N / 4; b + B < N - 64; b += B) {
                double xr = 0, xi = 0, yr = 0, yi = 0;
                for (int i = 0; i < B; i++) { const double g = 0.5 - 0.5 * cos(2 * kPi * i / B), c = g * cos(w * i), q = g * sin(w * i); xr += ref[(size_t)(b + i)] * c; xi -= ref[(size_t)(b + i)] * q; yr += y[(size_t)(b + i)] * c; yi -= y[(size_t)(b + i)] * q; }
                const double cr = yr * xr + yi * xi, ci = yi * xr - yr * xi, mv = tape ? tape->at(b + B / 2) * w : 0;
                re += cr * cos(mv) - ci * sin(mv); im += cr * sin(mv) + ci * cos(mv);
            }
            const double us = -atan2(im, re) / (2 * kPi * f) * 1e6; if (fabs(us) > fabs(most)) most = us;
        }
        return most;
    };
    const auto top = [&](const std::vector<float> &y) { int m = 0; for (int i = 0; i < N; i++) if (fabs(y[(size_t)i]) > fabs(y[(size_t)m])) m = i; return m; };
    for (int c = 0; c < 6 + 6 + 2 + 1; c++) {
        StripSettings s; ProtoSettings &k = s.chain; k.channel.on = true; const bool all = c == 14;
        static const char *name[] = { "off", "transformer", "tube", "vari-mu", "comp", "eq" };
        if (c == 1 || all) k.transformer = 2; if (c == 2 || all) k.tube = 2; if (c == 3 || all) k.variMu = 2; if (c == 4 || all) k.channel.thresholdDb = -20; if (c == 5) k.channel.band[1].gainDb = 0.01f;
        if (c >= 6 && c < 12) k.desk = c - 5; if (all) k.desk = 4; if (c >= 12) k.tape = 2; if (c == 12) k.ips = 15;
        std::vector<float> y((size_t)N), q((size_t)N);
        std::unique_ptr<Strip> t(new Strip); t->prepare(p.get(), 1); t->set(s); t->process(noise.data(), y.data(), N);
        t->reset(); t->set(s); t->setClock(0); t->process(pulse.data(), q.data(), N);
        if (!c) { ref = y; refPulse = q; check(top(q) == at + p->latency(), "pulse: a channel with nothing on is latency() late"); }
        const Transport &tr = multi[k.ips == 30]; const double us = fabs(time(y, k.tape ? &tr : nullptr)); if (us > worst) { worst = us; who = c < 6 ? name[c] : (all ? "all" : c < 12 ? "desk " + std::to_string(c - 5) : "tape"); }
        if (fabs(top(q) - top(refPulse) - (k.tape ? tr.at(at) : 0)) > 0.5 + fs * 3e-6) { peak = false; printf("  %s: the pulse leaves at %d, not %d\n", c < 6 ? name[c] : all ? "all" : c < 12 ? "desk" : "tape", top(q), top(refPulse)); }
    }
    for (int c = 0; c < 4; c++) {                                          // the mix: nothing, desk, tape, both
        MixSettings m; m.desk = c & 1 ? 5 : 0; m.tape = c & 2 ? 2 : 0;
        std::vector<float> y((size_t)N), z((size_t)N); std::unique_ptr<MixBus> b(new MixBus);
        for (int pass = 0; pass < 2; pass++) {
            const float *tr[1] = { pass ? pulse.data() : noise.data() }, *fx[12] = {};
            b->reset(p.get(), 1, m); b->setClock(0); b->process(tr, 1, fx, 0, y.data(), z.data(), N);
            if (!pass) { if (!c) ref = y; worstMix = fmax(worstMix, fabs(time(y, m.tape ? &down : nullptr))); }
            else if (fabs(top(y) - (at + b->latency()) - (m.tape ? down.at(at) : 0)) > 0.5 + fs * 3e-6) { peakMix = false; printf("  mix %d: the pulse leaves at %d, not %d\n", c, top(y), at + b->latency()); }
        }
    }
    printf("pulse %6.0f Hz, quality %d: latency %d samples (%.2f ms); worst %.2f us (%s), in the mix %.2f us\n", fs, quality, p->latency(), p->latency() / fs * 1000, worst, who.c_str(), worstMix);
    check(peak && worst < 3.0, "pulse: every channel leaves at the same moment"); check(peakMix && worstMix < 3.0, "pulse: the mix's time does not depend on what is on");
}

// The stages written for speed against the reference ports (AirwindowsMono.cpp), and two channels in step against each alone.
static void StagesTest(double fs)
{
    const int N = (int)fs; uint32_t r = 11; std::vector<double> x((size_t)N); double low = 0;
    for (int i = 0; i < N; i++) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; low += 0.2 * ((r / 2147483648.0 - 1) - low); x[(size_t)i] = low * 2.5 * (0.02 + fabs(sin(i * 6.0 / fs))); }
    const auto db = [](double e, double s) { return 10 * log10(e / s + 1e-30); };
    double tape = -300, desk = -300;
    for (int l = 1; l < kLevelCount; l++) {
        const StagePreset p = GetStagePreset(kStageTape, l); ToTape9 a, b; a.reset(fs); b.reset(fs); a.prepare(ProtoTapeParams(l, false)); b.prepare(ProtoTapeParams(l, false)); double e = 0, s = 0;
        for (double v : x) { const double u = a.process(v * p.drive), w = ToTape9::Step(b, b, V1(v * p.drive)).v; e += (u - w) * (u - w); s += u * u; }
        tape = fmax(tape, db(e, s));
    }
    for (int o = 1; o < kDeskOptionCount; o++) {
        const StagePreset p = GetStagePreset(kStageDesk, o); Channel9 a, b; a.reset(fs); b.reset(fs); a.prepare(p.deskType, p.deskDrive, 1.0); b.prepare(p.deskType, p.deskDrive, 1.0); double e = 0, s = 0;
        for (double v : x) { const double u = a.process(v * p.drive), w = Channel9::Step(b, b, V1(v * p.drive)).v; e += (u - w) * (u - w); s += u * u; }
        desk = fmax(desk, db(e, s));
    }
    printf("stages at %.0f Hz against the reference ports: tape %.0f dB, desk %.0f dB\n", fs, tape, desk);
    check(tape < -120 && desk < -120, "stages: the fast ports sound like the reference ones");
}
static void PairTest(const ProtoPresets &p)
{
    const int N = 24000; std::vector<float> l((size_t)N), q((size_t)N); uint32_t r = 5;
    for (int i = 0; i < N; i++) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; l[(size_t)i] = (float)(0.6 * exp(-(i % 6000) / 900.0) * (r / 2147483648.0 - 1)); q[(size_t)i] = (float)(0.3 * sin(i * 0.011) + 0.05 * (r & 0xffff) / 65536.0); }
    double worst = 0; int cases = 0; uint32_t k = 99; const auto any = [&k](int n) { k ^= k << 13; k ^= k >> 17; k ^= k << 5; return (int)(k % (uint32_t)n); };
    for (int c = 0; c < 60; c++) {                                          // two channels with nothing in common but the time
        StripSettings s[2]; for (StripSettings &t : s) {
            ProtoSettings &h = t.chain; h.transformer = any(5); h.tube = any(5); h.variMu = any(5); h.desk = any(7); h.tape = any(5); h.channel.source = (uint8_t)any(kSourceCount); h.channel.thresholdDb = (float)-any(40); h.driveDb = (float)any(12);
            h.channel.band[1].gainDb = (float)(any(3) * 4); h.channel.highpass = any(3); h.channel.on = any(8) != 0;
        }
        std::vector<float> y[4]; for (auto &v : y) v.resize((size_t)N);
        std::unique_ptr<Strip> a(new Strip), b(new Strip), a1(new Strip), b1(new Strip);
        for (Strip *t : { a.get(), a1.get() }) { t->prepare(&p, 1); t->set(s[0]); } for (Strip *t : { b.get(), b1.get() }) { t->prepare(&p, 2); t->set(s[1]); }
        for (int i = 0; i < N; i += 60) { Strip::processPair(*a, *b, &l[(size_t)i], &q[(size_t)i], &y[0][(size_t)i], &y[1][(size_t)i], 60, false); a1->process(&l[(size_t)i], &y[2][(size_t)i], 60); b1->process(&q[(size_t)i], &y[3][(size_t)i], 60); }
        double e = 0; for (int i = 0; i < N; i++) e = fmax(e, fmax(fabs(y[0][(size_t)i] - y[2][(size_t)i]), fabs(y[1][(size_t)i] - y[3][(size_t)i])));
        worst = fmax(worst, e); cases++;
    }
    printf("two channels in step against each alone, %d random settings: %.1e\n", cases, worst);
    check(worst < 1e-6, "pair, not linked: the same as each channel alone");
}

int main()
{
    FastMath();
    printf("the tape moves a channel by %.0f us at most\n", Transport::MaxSeconds() * 1e6);
    {
        std::vector<std::thread> t; for (double f : { 44100.0, 48000.0, 96000.0, 192000.0 }) t.emplace_back([f] { StagesTest(f); });
        for (std::thread &x : t) x.join();
        for (double f : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 }) for (int q : { kQualityLive, kQualityStudio, kQualityMax }) if (q == kQualityStudio || f == 48000.0) PulseTest(f, q);
    }
    const double fs = 48000;
    static ProtoPresets p; { const double t = Now(); p.build(fs, kQualityStudio); printf("presets built in %.2f s\n", Now() - t); }
    std::vector<float> noise(48000); uint32_t r = 1; for (float &v : noise) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; v = (float)(r / 4294967296.0 - 0.5); }
    for (int mode = 0; mode < 3; mode++) {                               // nothing on / off / bypassed: the input to the bit, whatever is set
        std::unique_ptr<Strip> s(new Strip); s->prepare(&p, 1); StripSettings t = mode ? Full() : StripSettings(); if (mode == 1) t.chain.channel.on = false; if (mode == 2) t.bypassAll = true; s->set(t);
        std::vector<float> y(noise.size()); for (size_t i = 0; i < y.size(); i += 64) s->process(&noise[i], &y[i], 64);
        const int L = s->latency(); check(L > 0 && L < Strip::kDelay, "latency in range");
        check(memcmp(&y[L], &noise[0], (y.size() - L) * 4) == 0, "off, bypassed or empty: the input to the bit, delayed");
    }
    {   // a processed channel is aligned with a bypassed one
        std::unique_ptr<Strip> s(new Strip); s->prepare(&p, 1); StripSettings t; t.chain.channel.band[3].gainDb = 0.01f; s->set(t);
        std::vector<float> y(noise.size()); for (size_t i = 0; i < y.size(); i += 64) s->process(&noise[i], &y[i], 64);
        std::vector<double> c(9); for (int k = -4; k <= 4; k++) for (size_t i = 1000; i < 40000; i++) c[(size_t)(k + 4)] += y[i + s->latency() + k] * noise[i];
        int best = 0; for (int k = 0; k < 9; k++) if (c[(size_t)k] > c[(size_t)best]) best = k;
        check(best == 4, "a processed channel lines up with a bypassed one");
    }
    // Clicks: a 100 Hz sine while one thing changes; the biggest step of the second difference, against the same without the change.
    auto rough = [&](const StripSettings &a, const StripSettings &b, bool change) {
        std::unique_ptr<Strip> s(new Strip); s->prepare(&p, 1); s->set(a); double worst = 0; float y[64], x[64], h1 = 0, h2 = 0; long n = 0;
        for (int k = 0; k < 900; k++) {
            if (change && k == 450) s->set(b);
            for (int i = 0; i < 64; i++, n++) x[i] = (float)(0.25 * sin(2 * kPi * 100 * n / fs));
            s->process(x, y, 64);
            for (int i = 0; i < 64; i++) { if (k > 440) worst = fmax(worst, fabs(y[i] - 2 * h1 + h2)); h2 = h1; h1 = y[i]; }
        }
        return worst;
    };
    StripSettings base; base.chain.channel.band[1].gainDb = 1;
    struct C { const char *n; std::function<void(StripSettings &)> f; double most; } cs[] = {
        { "EQ gain +12 dB", [](StripSettings &s) { s.chain.channel.band[0].gainDb = 12; }, 0.004 },
        { "EQ frequency", [](StripSettings &s) { s.chain.channel.band[1].freqHz = 1500; }, 0.004 },
        { "HP on", [](StripSettings &s) { s.chain.channel.highpass = 3; }, 0.004 },
        { "bypass", [](StripSettings &s) { s.bypassAll = true; }, 0.004 },
        { "channel off", [](StripSettings &s) { s.chain.channel.on = false; }, 0.004 },
        { "Output -18 dB", [](StripSettings &s) { s.outputDb = -18; }, 0.012 } };
    for (auto &c : cs) { StripSettings b = base; c.f(b); const double w = rough(base, b, true); printf("change %-16s roughness %.5f (steady %.5f)\n", c.n, w, rough(base, base, false)); check(w < c.most, c.n); }
    { StripSettings a = base; a.chain.tube = 2; StripSettings b = a; b.chain.driveDb = 18; const double w = rough(a, b, true), st = rough(b, b, false); printf("change Drive +18 dB     roughness %.5f (steady at +18: %.5f)\n", w, st); check(w < 3 * st + 0.004, "Drive glides"); }
    PairTest(p);
    {   // pair = the two chains with one side-chain: a silent right side is turned down with the left; and both stay in range
        std::unique_ptr<Strip> a(new Strip), b(new Strip); a->prepare(&p, 1); b->prepare(&p, 2); StripSettings s; s.chain.channel.thresholdDb = -30; a->set(s); b->set(s);
        std::vector<float> l(48000), q(48000), yl(48000), yq(48000); for (int i = 0; i < 48000; i++) { l[i] = (float)(0.5 * sin(i * 0.05)); q[i] = 0.001f; }
        for (size_t i = 0; i < 48000; i += 64) Strip::processPair(*a, *b, &l[i], &q[i], &yl[i], &yq[i], 64);
        check(a->gainReductionDb() < -3 && fabs(a->gainReductionDb() - b->gainReductionDb()) < 0.01, "pair: one side-chain");
    }
    {   // what the audio thread pays: a reset, and a settings change of one channel
        std::vector<std::unique_ptr<Strip>> s; for (int i = 0; i < 16; i++) { s.emplace_back(new Strip); s.back()->prepare(&p, (uint32_t)i + 1); s.back()->set(Full()); }
        double t = Now(); for (int k = 0; k < 20; k++) for (auto &x : s) { x->reset(); x->set(Full()); } const double re = (Now() - t) / 20;
        t = Now(); for (int k = 0; k < 200; k++) for (auto &x : s) { StripSettings f = Full(); f.chain.channel.band[1].gainDb = (float)(3 + (k & 1)); x->set(f); } const double one = (Now() - t) / 200;
        t = Now(); for (int k = 0; k < 200; k++) for (auto &x : s) x->set(Full()); const double none = (Now() - t) / 200;
        std::unique_ptr<MixBus> m(new MixBus); MixSettings ms; ms.tape = 2; ms.desk = 6; m->set(ms); m->reset(&p, 1);
        t = Now(); for (int k = 0; k < 200; k++) { ms.track[3].levelDb = -(float)(k & 7); m->set(ms); } const double mix = (Now() - t) / 200;
        printf("16 channels: reset %.0f us, one band changed on each %.0f us, nothing changed %.0f us; a mix change %.0f us (a 32-sample block lasts 667 us)\n", re * 1e6, one * 1e6, none * 1e6, mix * 1e6);
        check(none < 300e-6 && mix < 300e-6, "settings: a change fits in a block");
    }
    printf(fails ? "%d FAILED\n" : "ALL PASS\n", fails);
    return fails != 0;
}
