// Host tests of the 1.2 prototype's shared transport, Vari-mu level, uncompensated EQ, mix bus, limiter and meters.
#include "../GlueMix.h"
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>
using namespace glue;
static int fails = 0;
static void check(bool ok, const char *what) { if (!ok) { fails++; printf("FAIL %s\n", what); } }
static void near(double got, double want, double tol, const char *what) { if (!(fabs(got - want) <= tol)) { fails++; printf("FAIL %s: %.4f, want %.4f +- %.4f\n", what, got, want, tol); } }
static const double kPi = 3.14159265358979323846;
typedef std::vector<float> V;
static double Db(double g) { return 20 * log10(g + 1e-30); }
static V Sine(double fs, double hz, double db, double secs) { V x((size_t)(fs * secs)); for (size_t i = 0; i < x.size(); i++) x[i] = (float)(pow(10, db / 20) * sin(2 * kPi * hz * i / fs)); return x; }
static double Tone(const V &y, double fs, double hz, size_t from, size_t n) { double a = 0, b = 0; for (size_t i = from; i < from + n; i++) { a += y[i] * cos(2 * kPi * hz * i / fs); b += y[i] * sin(2 * kPi * hz * i / fs); } return 2 * sqrt(a * a + b * b) / n; }
static double Peak(const V &y, size_t from = 0) { double p = 0; for (size_t i = from; i < y.size(); i++) p = fmax(p, fabs(y[i])); return p; }
struct Out { V l, r; };
static Out Mix(MixBus &m, const std::vector<const V *> &t, int block = 64)
{
    const size_t n = t[0]->size(); Out o{ V(n), V(n) };
    for (size_t i = 0; i < n; i += block) {
        const int f = (int)(n - i < (size_t)block ? n - i : block);
        const float *p[kMixTracks]; for (size_t k = 0; k < t.size(); k++) p[k] = t[k] ? t[k]->data() + i : nullptr;
        m.process(p, (int)t.size(), nullptr, 0, &o.l[i], &o.r[i], f);
    }
    return o;
}
static ProtoPresets gP;
static Out Run(const MixSettings &s, const std::vector<const V *> &t, int block = 64) { std::unique_ptr<MixBus> m(new MixBus); m->set(s); m->reset(&gP, 1); return Mix(*m, t, block); }
static MixSettings Clean() { MixSettings s; s.crosstalk = false; s.limiter = false; return s; }

int main()
{
    const double fs = 48000;
    gP.build(fs, kQualityStudio);

    // transport
    for (int ips = 15; ips <= 30; ips += 15) for (double r : { 44100.0, 48000.0, 192000.0 }) {
        Transport a, b; a.setup(r, ips, kTransportMultitrack); b.setup(r, ips, kTransportMultitrack);
        near(a.weightedPeak(), 0.0004, 1e-9, "transport: 0.04 % weighted");
        double worst = 0, err = 0; for (int64_t n = 0; n < 200000; n++) { const double o = a.offset(n); worst = fmax(worst, fabs(o)); if (n % 7 == 0) err = fmax(err, fabs(o - a.at(n))); }
        check(worst <= a.maxOffset() + 1e-9, "transport: within its maximum");
        check(err < 1e-3, "transport: interpolated within 0.001 sample");
        near(b.offset(150000), a.at(150000 / 32 * 32) + (a.at(150000 / 32 * 32 + 32) - a.at(150000 / 32 * 32)) * (150000 % 32) / 32.0, 1e-12, "transport: a function of the time only");
        printf("transport %.0f Hz %d ips: at most %.1f us\n", r, ips, 1e6 * a.maxOffset() / r);
    }
    {   // two channels on one tape: the same signal stays the same whatever the seeds of their transports would be; reader flat to 18 kHz
        ProtoChain a, b; ProtoSettings s; s.tape = 2; a.reset(&gP, 1); b.reset(&gP, 1); a.set(s); b.set(s); a.setClock(1000000); b.setClock(1000000);
        double d = 0; for (int i = 0; i < 20000; i++) { const double x = 0.1 * sin(i * 0.3); d = fmax(d, fabs(a.process(x) - b.process(x))); }
        check(d < 1e-9, "transport: two channels drift together");
        for (double hz : { 1000.0, 10000.0, 18000.0 }) { TransportReader r; r.reset(fs); V y(24000); for (int i = 0; i < 24000; i++) y[i] = (float)r.process(sin(2 * kPi * hz * i / fs), 0.37); near(Db(Tone(y, fs, hz, 4800, 14400)), 0, 0.2, "transport: reader flat"); }
    }
    // Vari-mu keeps the level, still compresses
    for (int l = 1; l <= 4; l++) for (double L : { -30.0, -18.0, -6.0, -1.0 }) {
        VariMu v; v.reset(fs); v.setLevel(l); const V x = Sine(fs, 1000, L, 9); V y(x.size()); for (size_t i = 0; i < x.size(); i++) y[i] = (float)v.process(x[i]);
        near(Db(Tone(y, fs, 1000, 8 * 48000, 24000)) - L, 0, 0.5, "vari-mu: level kept");
        check(L > -10 ? v.gainReductionDb() < -1 : true, "vari-mu: still reducing");
    }
    {   // a phrase 12 dB louder than the ones around it comes out less than 12 dB louder
        VariMu v; v.reset(fs); v.setLevel(4); double q = 0, h = 0;
        for (int k = 0; k < 12; k++) for (int i = 0; i < 19200; i++) { const bool loud = k % 2; const double y = v.process((loud ? 0.7 : 0.175) * sin(2 * kPi * 500 * i / fs)); if (k >= 10 && i > 9600) (loud ? h : q) += y * y; }
        const double step = 10 * log10(h / q); printf("vari-mu Full: a 12.0 dB step comes out %.1f dB\n", step); check(step < 10.5 && step > 4, "vari-mu: phrases are evened out");
        VariMu u; u.reset(fs); u.setLevel(4); double top = 0; for (int i = 0; i < 480000; i++) { const double a = (i / 24000) % 2 ? 0.94 : 0.05; top = fmax(top, fabs(u.process(a * sin(2 * kPi * 100 * i / fs)))); }
        printf("vari-mu Full: peaks of -0.5 dBFS come out at most %.2f dBFS\n", Db(top)); check(Db(top) < 0.0, "vari-mu: the makeup does not clip");
    }
    {   // EQ: not compensated
        ProtoChain c; ProtoSettings s; s.channel.band[1] = { 1000, 6 }; c.reset(&gP, 1); c.set(s); const V x = Sine(fs, 1000, -20, 1); V y(x.size()); for (size_t i = 0; i < x.size(); i++) y[i] = (float)c.process(x[i]);
        near(Db(Tone(y, fs, 1000, 24000, 14400)) + 20, 6, 0.1, "eq: a +6 dB boost is +6 dB");
        near(Db(Tone(Run([] { MixSettings m = Clean(); m.band[1] = { 1000, 6 }; m.track[0].pan = -1; return m; }(), { &x }).l, fs, 1000, 24000, 14400)) + 20, 6, 0.1, "master eq: +6 dB");
    }
    // mix
    const V tone = Sine(fs, 1000, -12, 1.0), kick = Sine(fs, 60, -6, 1.0), quiet = Sine(fs, 1000, -60, 1.0);
    V silence(tone.size());
    auto lev = [&](const V &y, double hz = 1000) { return Db(Tone(y, fs, hz, 24000, 14400)); };
    { Out o = Run(Clean(), { &tone }); near(lev(o.l), -15.01, 0.02, "mix: centre -3 dB left"); near(lev(o.r), -15.01, 0.02, "mix: centre -3 dB right"); }
    { MixSettings s = Clean(); s.track[0].pan = -1; s.track[0].levelDb = -6; Out o = Run(s, { &tone }); near(lev(o.l), -18, 0.02, "mix: hard left, fader -6"); check(Peak(o.r) == 0, "mix: hard left leaves the right silent");
      std::unique_ptr<MixBus> m(new MixBus); m->reset(&gP, 1); const int L = m->latency(); double e = 0; for (size_t i = 24000; i < 40000; i++) e = fmax(e, fabs(o.l[i] - 0.501187 * tone[i - L])); check(e < 1e-4, "mix: a pure delay of latency()"); printf("mix latency at 48 kHz Studio: %d samples (%.2f ms), the channels' %d\n", L, 1000.0 * L / fs, gP.latency()); }
    { MixSettings s = Clean(); s.track[0].mute = true; check(Peak(Run(s, { &tone }).l) == 0, "mix: mute"); s = Clean(); s.track[1].solo = true; s.track[1].pan = 1; Out o = Run(s, { &tone, &kick }); check(lev(o.l) < -100 && Peak(o.r) > 0.4, "mix: solo leaves only the soloed track"); }
    { Out a = Run(Clean(), { &tone, &kick }, 32), b = Run(Clean(), { &tone, &kick }, 501); double e = 0; for (size_t i = 0; i < a.l.size(); i++) e = fmax(e, fabs(a.l[i] - b.l[i])); check(e < 1e-6, "mix: the same whatever the block size"); }
    { MixSettings s; s.limiter = false; s.track[0].mute = true; s.track[1].pan = -1; near(lev(Run(s, { &tone, &silence }).l), -61.67, 0.1, "crosstalk: -50 dB at 1 kHz, also of a muted track");
      const V low = Sine(fs, 40, -12, 1.0); near(lev(Run(s, { &low, &silence }).l, 40), -53, 1.0, "crosstalk: near -40 dB in the lows");
      std::vector<const V *> t(17, &silence); t[15] = &tone; MixSettings u = s; u.track[15].mute = true; u.track[14].mute = true; u.track[1].mute = true; check(Peak(Run(u, t).l) < 1e-9, "crosstalk: not from one unit to the other"); }
    { MixSettings s = Clean(); s.track[0].pan = s.track[1].pan = -1; const double before = lev(Run(s, { &quiet, &kick }).l); s.limiter = true; const double d = lev(Run(s, { &quiet, &kick }).l) - before; printf("summing: a kick at -6 dBFS moves a quiet tone %+.2f dB\n", d); near(d, -0.40, 0.05, "summing: subtle"); }
    { MixSettings s; s.desk = 2; s.tape = 3; s.variMu = 2; s.ips = 15; const V x = Sine(fs, 1000, -18, 9); Out o = Run(s, { &x }); near(Db(Tone(o.l, fs, 1000, 384000, 24000)), -21, 0.7, "master: colour keeps the level"); double e = 0; for (size_t i = 0; i < o.l.size(); i++) e = fmax(e, fabs(o.l[i] - o.r[i])); printf("master colour: left and right of a centred source differ by at most %.0f dBFS\n", Db(e)); check(e < 0.002, "master: a centred source stays centred"); }
    { MixSettings s = Clean(); s.width = 0; s.track[0].pan = -1; Out o = Run(s, { &tone }); near(lev(o.l), lev(o.r), 0.01, "width 0: mono"); near(lev(o.l), -18.02, 0.03, "width 0: level"); }
    { MixSettings s = Clean(); s.compThresholdDb = -24; s.compRatio = 1; s.track[0].pan = -1; const double g0 = lev(Run(s, { &kick }).l, 60); s.compKeyHz = 4; const double g1 = lev(Run(s, { &kick }).l, 60); check(g1 > g0 + 3, "bus compressor: the side-chain filter lets the kick through"); s.compMix = 0; near(lev(Run(s, { &kick }).l, 60), -6, 0.02, "bus compressor: mix 0 is dry"); }
    // the bus compressor's API mode: tilt, curves, times, link, Drive
    {
        const double in = fs * gP.factor();
        auto api = [](float t, int ratio, int knee, int old, float drive = 0) { ApiCompSettings a; a.thresholdDb = t; a.ratio = ratio; a.knee = knee; a.old = old; a.driveDb = drive; return a; };
        auto run = [&](const ApiCompSettings &a, double hz, double dbL, double dbR, double secs, float *gr = nullptr) {
            ApiComp c; c.reset(in); c.set(a); const size_t n = (size_t)(secs * in); V l, r;
            for (size_t i = 0; i < n; i++) { const double w = sin(2 * kPi * hz * i / in); double x, y; c.process(V2::of(pow(10, dbL / 20) * w, pow(10, dbR / 20) * w)).put(x, y); l.push_back((float)x); r.push_back((float)y); }
            if (gr) *gr = c.gainReductionDb();
            return Out{ l, r };
        };
        auto end = [&](const V &y, double hz) { const size_t n = (size_t)(in / 10); return Db(Tone(y, in, hz, y.size() - n, n)); };
        { ApiComp c; ApiCompSettings a; a.tilt = 2; c.reset(in); c.set(a); double off = 0; for (double f = 20; f <= 20000; f *= 1.1) off = fmax(off, fabs(c.tiltDb(f) - 10 * log10(f / 632.46)));
          printf("api tilt Loud: 20 Hz %.2f, 20 kHz %+.2f dB, at most %.2f dB off a straight line\n", c.tiltDb(20), c.tiltDb(20000), off); check(off < 1.0, "api: Loud is a straight 10 dB a decade");
          a.tilt = 1; c.set(a); printf("api tilt Med: 20 Hz %.2f, 200 Hz %.2f, 2 kHz %+.2f, 20 kHz %+.2f dB\n", c.tiltDb(20), c.tiltDb(200), c.tiltDb(2000), c.tiltDb(20000));
          near(c.tiltDb(20), -15, 0.5, "api: Med at 20 Hz"); near(c.tiltDb(20000), 15, 0.7, "api: Med at 20 kHz"); check(fabs(c.tiltDb(200)) < 1.5 && fabs(c.tiltDb(2000)) < 1.5, "api: Med is flat in the middle"); }
        near(end(run(api(-30, 3, 0, 0), 1000, -10, -10, 1).l, 1000), -30 + 20 / 4.0 + 9, 0.1, "api: New 4:1, the exact ratio");
        near(end(run(api(-30, 6, 0, 0), 1000, -6, -6, 1).l, 1000), -18, 0.1, "api: New, infinite, 12 dB over 0 VU"); near(end(run(api(-30, 6, 0, 0), 1000, -24, -24, 1).l, 1000), -18, 0.1, "api: New, infinite, 6 dB under 0 VU");
        near(end(run(api(-30, 6, 0, 1), 1000, -6, -6, 1).l, 1000), -12, 0.15, "api: Old, infinite, is 2:1 around 0 VU"); near(end(run(api(-30, 3, 0, 1), 1000, -6, -6, 1).l, 1000), -18 + 12 / 1.75, 0.15, "api: Old, 4:1, is 1.75:1");
        for (int k = 0; k < 3; k++) for (int o = 0; o < 2; o++) for (int r = 0; r < 7; r++) near(end(run(api(-28, r, k, o), 1000, -18, -18, 0.4).l, 1000), -18, 0.15, "api: 0 VU stays at 0 VU");
        // the times: a tone that jumps 20 dB; how long until 90 % of the change, and back
        double lastA = 0, lastR = 0; for (int t : { 0, 3, 5, 6 }) { ApiCompSettings a = api(-30, 3, 0, 0); a.attack = t; ApiComp c; c.reset(in); c.set(a); double w = 0; const float to = -15; for (int i = 0; i < (int)in; i++) { c.process(V2(0.316 * 1.0 * sin(2 * kPi * 5000 * i / in))); if (c.gainReductionDb() < 0.9f * to) { w = i / in; break; } }
          printf("api attack %g ms: 90 %% of 15 dB after %.2f ms\n", kApiAttackMs[t], 1000 * w); check(w >= lastA && w > 0, "api: attack in order"); lastA = w; }
        for (int t : { 0, 3, 6, 11 }) { ApiCompSettings a = api(-30, 3, 0, 0); a.release = t; ApiComp c; c.reset(in); c.set(a); for (int i = 0; i < (int)in; i++) c.process(V2(0.316 * sin(2 * kPi * 5000 * i / in))); const float g = c.gainReductionDb(); double w = 0; for (int i = 0; i < (int)(8 * in); i++) { c.process(V2(0.0)); if (c.gainReductionDb() > 0.368f * g) { w = i / in; break; } }
          near(1000 * w, kApiReleaseMs[t], 0.05 * kApiReleaseMs[t] + 25, "api: release time"); check(w > lastR, "api: release in order"); lastR = w; }
        { ApiCompSettings a = api(-30, 3, 0, 0); a.link = 6; Out o = run(a, 1000, -10, -40, 1); near(end(o.l, 1000) + 10, end(o.r, 1000) + 40, 0.01, "api: link 100 %, the same gain on both sides");
          a.link = 0; o = run(a, 1000, -10, -40, 1); near(end(o.r, 1000), -31, 0.1, "api: link off, the quiet side only has the makeup"); near(end(o.l, 1000), -16, 0.1, "api: link off, the loud side alone"); }
        { ApiCompSettings a = api(-30, 3, 0, 0); float g0, g1, g2; run(a, 50, -10, -10, 1, &g0); a.tilt = 1; run(a, 50, -10, -10, 1, &g1); a.tilt = 2; run(a, 50, -10, -10, 1, &g2); printf("api: a 50 Hz tone is reduced %.1f dB; tilt Med %.1f, Loud %.1f\n", g0, g1, g2); check(g1 > g0 + 4 && g2 > g0 + 7, "api: the tilt keeps the lows from pumping"); }
        // Drive: the same level at 0 VU, more harmonics, rounded peaks
        double h = -200; for (float d : { 1.f, 6.f, 12.f, 18.f }) { ApiCompSettings a = api(0, 3, 0, 0, d); const V y = run(a, 1000, -18, -18, 1).l, low = run(a, 50, -18, -18, 1).l, top = run(a, 1000, -1, -1, 1).l; const double h3 = end(y, 3000) - end(y, 1000);
          printf("api Drive %2.0f dB: 0 VU at 1 kHz %+.2f dB, H3 %.1f dB, at 50 Hz H3 %.1f H2 %.1f dB; a -1 dBFS sine peaks at %.1f dBFS, H3 %.1f dB\n", d, end(y, 1000) + 18, h3, end(low, 150) - end(low, 50), end(low, 100) - end(low, 50), Db(Peak(top, top.size() / 2)), end(top, 3000) - end(top, 1000));
          near(end(y, 1000), -18, 0.05, "api: Drive keeps 0 VU"); { double m = 0; const size_t n = (size_t)(in / 5); for (size_t i = low.size() - n; i < low.size(); i++) m += low[i]; check(Db(fabs(m / n)) < end(low, 50) - 60, "api: no DC out of Drive"); } check(h3 > h, "api: more Drive, more harmonics"); h = h3; }
        for (float d : { 0.f, 1.f, 6.f }) { ApiCompSettings a = api(-40, 6, 0, 0, d); a.attack = 6; ApiComp c; c.reset(in); c.set(a); double top = 0; for (int i = 0; i < (int)in; i++) { const double e = (i % (int)(in / 4)) / in, x = 0.9 * exp(-e / 0.05) * sin(2 * kPi * 90 * e); double l, r; c.process(V2(x)).put(l, r); top = fmax(top, fabs(l)); }
          printf("api: hits at -0.9 dBFS, -40 dB, infinite, 30 ms, Drive %.0f: peaks %.2f dBFS\n", d, Db(top)); check(Db(top) < 0.5, "api: the makeup does not send peaks far over full scale"); }
        { MixSettings s = Clean(); s.track[0].pan = -1; const Out plain = Run(s, { &tone }); s.compMode = kCompApi; s.api.driveDb = 0; const Out off = Run(s, { &tone }); double e = 0; for (size_t i = 0; i < plain.l.size(); i++) e = fmax(e, fabs(plain.l[i] - off.l[i])); check(e == 0, "api: threshold and Drive off is the untouched mix");
          s.compThresholdDb = -30; const Out own = Run(s, { &tone }); e = 0; for (size_t i = 0; i < plain.l.size(); i++) e = fmax(e, fabs(own.l[i] - plain.l[i])); check(e == 0, "api: the SSL's settings do nothing in API mode");
          s.api.thresholdDb = -30; s.track[0].pan = 0; near(lev(Run(s, { &tone }).l), -30 + 15 / 4.0 + 9, 0.2, "api: through the mix"); s.track[0].pan = -1; s.compMix = 0; near(lev(Run(s, { &tone }).l), -12, 0.05, "api: Mix 0 % is dry"); }
    }
    // limiter
    for (double r : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (float rel : { 0.f, 10.f, 300.f }) {
        Limiter L; LimiterSettings s; s.on = true; s.thresholdDb = -12; s.releaseMs = rel; L.reset(r); L.set(s); MasterMeter m; m.reset(r); double top = 0; uint32_t z = 7;
        for (int i = 0; i < (int)r; i++) { z ^= z << 13; z ^= z >> 17; z ^= z << 5; double a = 0.9 * (z / 2147483648.0 - 1) * exp(-(i % (int)(r / 8)) / (0.03 * r)) + 0.4 * sin(i * 60 * 2 * kPi / r), b = 0.5 * a; L.process(a, b); top = fmax(top, fabs(a)); m.process(a, b); }
        check(top <= pow(10, -0.1 / 20) + 1e-9, "limiter: never over -0.1 dBFS"); const float tp = m.read().truePeakDb[0];
        if (rel == 0) printf("limiter %.0f Hz, 12 dB pushed: sample peak %.2f dBFS, true peak %+.2f dBTP\n", r, Db(top), tp);
    }
    { Limiter L; L.reset(fs); double e = 0; for (int i = 0; i < 9000; i++) { double a = sin(i * 0.1), b = a; L.process(a, b); if (i > 500) e = fmax(e, fabs(a - sin((i - L.latency()) * 0.1))); } check(e < 1e-12, "limiter off: a pure delay");
      LimiterSettings s; s.on = true; s.thresholdDb = -6; L.set(s); V y; for (int i = 0; i < 48000; i++) { double a = 0.1 * sin(2 * kPi * 1000 * i / fs), b = a; L.process(a, b); y.push_back((float)a); } near(Db(Tone(y, fs, 1000, 24000, 14400)) + 20, 5.9, 0.02, "limiter: threshold -6 raises the rest by 5.9 dB"); }
    // meters: BS.1770: a 997 Hz 0 dBFS sine on both sides is 0.0 LUFS (-3.01 on one); K-12: a -12 dBFS sine reads 0
    for (double r : { 44100.0, 48000.0, 96000.0, 192000.0 }) { MasterMeter m; m.reset(r); for (int i = 0; i < (int)(4 * r); i++) { const double x = pow(10, -12 / 20.) * sin(2 * kPi * 997 * i / r); m.process(x, x); } MeterReading o = m.read();
        near(o.momentary, -12, 0.1, "meter: momentary"); near(o.shortTerm, -12, 0.1, "meter: short-term"); near(o.integrated, -12, 0.1, "meter: integrated"); near(o.k12[0], 0, 0.05, "meter: K-12"); near(o.rmsDb[1], -15.01, 0.05, "meter: RMS"); near(o.peakDb[0], -12, 0.05, "meter: peak"); near(o.correlation, 1, 0.001, "meter: correlation"); near(o.crestDb, 3.01, 0.05, "meter: crest"); }
    { MasterMeter m; m.reset(fs); for (int i = 0; i < 480000; i++) { const double x = sin(2 * kPi * 12000 * i / fs + kPi / 4); m.process(x, -x); } MeterReading o = m.read(); near(o.peakDb[0], -3.01, 0.02, "meter: the samples miss the peak"); near(o.truePeakDb[0], 0, 0.3, "meter: true peak finds it"); near(o.correlation, -1, 0.001, "meter: out of phase");
      for (int i = 0; i < 480000; i++) m.process(0, 0); near(m.read().integrated, o.integrated, 0.2, "meter: silence is gated"); m.restart(); for (int i = 0; i < 96000; i++) m.process(0, 0); check(m.read().truePeakDb[0] < -100 && m.read().integrated < -100, "meter: restart clears the holds"); }
    printf(fails ? "%d FAILED\n" : "ALL PASS\n", fails);
    return fails ? 1 : 0;
}
