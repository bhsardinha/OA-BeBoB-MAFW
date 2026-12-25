// OpenAudio Glue - glue-quality: the tables of docs/GLUE_QUALITY_PLAN_v1.md step 1, measured on the 1.2 prototype chain (dsp/GlueProto.h).
//   glue-quality [section ...]      sections: os triode varimu alias eq tape gain cpu (default: all)
// A. the oversampler per rate and Quality; B. the triode; C. the Vari-mu; D. aliasing per Quality; E. the EQ against its analog response;
// F. the tape contour; G. the gain structure (every option alone and stacked, sine and pink noise); H. CPU per channel.
#include "GlueProto.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

using namespace glue;
static const double kPi = 3.14159265358979323846;
static double Db(double g) { return 20 * log10(g + 1e-300); }

// ---- measuring helpers -----------------------------------------------------------------------------------------------------------------

static std::vector<double> Sine(double fs, double f, double db, double secs)
{
    std::vector<double> x((size_t)(fs * secs)); const double a = pow(10, db / 20), w = 2 * kPi * f / fs;
    for (size_t i = 0; i < x.size(); i++) x[i] = a * sin(w * (double)i);
    return x;
}
// amplitude of f in y[from, from + n) (n whole cycles), and the harmonics 2 ... 10
static double Amp(const std::vector<double> &y, size_t from, size_t n, double f, double fs)
{
    double re = 0, im = 0; const double w = 2 * kPi * f / fs;
    for (size_t i = 0; i < n; i++) { re += y[from + i] * cos(w * (double)(from + i)); im += y[from + i] * sin(w * (double)(from + i)); }
    return 2 * sqrt(re * re + im * im) / (double)n;
}
struct Harm { double thd, h2, h3, gain; };
static Harm Harmonics(const std::vector<double> &y, size_t from, double f0, double fs, double inAmp)
{
    const size_t n = (size_t)lround(floor(0.25 * fs / (fs / f0)) * fs / f0);
    const double h1 = Amp(y, from, n, f0, fs);
    double s = 0, h[11] = {};
    for (int k = 2; k <= 10; k++) if (k * f0 < fs / 2) { h[k] = Amp(y, from, n, k * f0, fs); s += h[k] * h[k]; }
    return { 100 * sqrt(s) / h1, Db(h[2] / h1), Db(h[3] / h1), Db(h1 / inAmp) };
}
static void FFT(std::vector<std::complex<double>> &a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; i++) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap(a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1) {
        const std::complex<double> wl = std::polar(1.0, -2 * kPi / (double)len);
        for (size_t i = 0; i < n; i += len) { std::complex<double> w(1); for (size_t j = 0; j < len / 2; j++) { auto u = a[i + j], v = a[i + j + len / 2] * w; a[i + j] = u + v; a[i + j + len / 2] = u - v; w *= wl; } }
    }
}
// non-harmonic content under 20 kHz against the fundamental (Blackman window, 65536 points)
static double AliasDb(const std::vector<double> &y, size_t from, double f0, double fs)
{
    const size_t n = 65536;
    std::vector<std::complex<double>> a(n);
    for (size_t i = 0; i < n; i++) { const double w = 0.42 - 0.5 * cos(2 * kPi * i / (n - 1)) + 0.08 * cos(4 * kPi * i / (n - 1)); a[i] = y[from + i] * w; }
    FFT(a);
    auto bin = [&](double f) { return (long)lround(f * n / fs); };
    std::vector<bool> skip(n / 2, false);
    for (long b = 0; b < 12; b++) skip[(size_t)b] = true;
    for (int k = 1; k * f0 < fs / 2; k++) for (long b = bin(k * f0) - 8; b <= bin(k * f0) + 8; b++) if (b >= 0 && b < (long)n / 2) skip[(size_t)b] = true;
    double fund = 0, alias = 0;
    for (long b = bin(f0) - 8; b <= bin(f0) + 8; b++) fund += std::norm(a[(size_t)b]);
    for (size_t b = 0; b < n / 2; b++) if (!skip[b] && b * fs / n < 20000) alias += std::norm(a[b]);
    return 10 * log10(alias / fund + 1e-30);
}
static std::vector<double> Pink(double fs, double db, double secs, uint32_t seed = 1)
{
    std::vector<double> x((size_t)(fs * secs)); double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0, sum2 = 0;
    for (auto &v : x) {                                  // Paul Kellet's pinking filter on white noise
        seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; const double w = seed / 4294967295.0 * 2 - 1;
        b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759; b2 = 0.96900 * b2 + w * 0.1538520; b3 = 0.86650 * b3 + w * 0.3104856;
        b4 = 0.55000 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.0168980; v = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362; b6 = w * 0.115926; sum2 += v * v;
    }
    const double g = pow(10, db / 20) / sqrt(sum2 / x.size());                      // db = RMS level
    for (auto &v : x) v *= g;
    return x;
}
static double RmsDb(const std::vector<double> &y, size_t from) { double s = 0; for (size_t i = from; i < y.size(); i++) s += y[i] * y[i]; return 10 * log10(s / (double)(y.size() - from)); }
static std::vector<double> Run(ProtoChain &c, const std::vector<double> &x) { std::vector<double> y(x.size()); for (size_t i = 0; i < x.size(); i++) y[i] = c.process(x[i]); return y; }
static double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static bool Want(int argc, char **argv, const char *s) { if (argc < 2) return true; for (int i = 1; i < argc; i++) if (!strcmp(argv[i], s)) return true; return false; }

// ---- sections ----------------------------------------------------------------------------------------------------------------------

static void SectionOs()
{
    printf("A. Oversampler: taps, passband at 20 kHz (up and down together), stopband, added delay; and up-down against a pure delay (error at 1 / 10 / 19 kHz)\n");
    for (double fs : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 }) for (int q = kQualityStudio; q <= kQualityMax; q++) {
        const int f = OversampleFactor(q, fs);
        Oversampler o; o.setup(fs, f);
        printf("  %6.0f Hz %-6s %dx", fs, QualityName(q), f);
        if (f == 1) { printf("  (no oversampling)\n"); continue; }
        printf("  stage 1: %3d taps, %+6.3f dB, %5.1f dB", o.stage(0).taps(), o.stage(0).passbandDb(), -o.stage(0).stopbandDb());
        if (f == 4) printf("  stage 2: %2d taps, %5.1f dB", o.stage(1).taps(), -o.stage(1).stopbandDb());
        printf("  delay %3d samples = %.2f ms |", o.latency(), 1000.0 * o.latency() / fs);
        for (double hz : { 1000.0, 10000.0, 19000.0 }) {
            if (hz > 0.45 * fs) continue;
            o.reset(); auto x = Sine(fs, hz, -6, 0.5); std::vector<double> y(x.size());
            for (size_t i = 0; i < x.size(); i++) y[i] = o.process(x[i], [](double v) { return v; });
            double e = 0, s = 0;
            for (size_t i = 20000; i < x.size(); i++) { const double d = y[i] - x[i - (size_t)o.latency()]; e += d * d; s += x[i] * x[i]; }
            printf(" %2.0fk %6.1f dB", hz / 1000, 10 * log10(e / s + 1e-30));
        }
        printf("\n");
    }
}

static void SectionTriode()
{
    printf("\nB. Tube (triode), alone, 48 kHz: THD %% | H2 | H3 | gain of the stage before matching (dB), 1 kHz sine at the input level\n");
    const double fs = 48000, levels[6] = { -24, -18, -12, -6, -3, 0 };
    for (int l = 1; l <= 4; l++) {
        printf("  %-6s drive %.3f", StageOptionName(kStageTube, l), ProtoPresets::kTriodeDrive[l - 1]);
        for (double L : levels) {
            Triode t; t.reset(fs); const double k = ProtoPresets::kTriodeDrive[l - 1];
            auto x = Sine(fs, 1000, L, 0.5); std::vector<double> y(x.size());
            for (size_t i = 0; i < x.size(); i++) y[i] = t.process(x[i] * k) / k;
            const Harm h = Harmonics(y, (size_t)(0.2 * fs), 1000, fs, pow(10, L / 20));
            printf(" | %+3.0f: %5.2f%% %6.1f %6.1f %+4.1f", L, h.thd, h.h2, h.h3, h.gain);
        }
        printf("\n");
    }
}

static void SectionVariMu()
{
    printf("\nC. Vari-mu, 48 kHz: steady reduction | level out against in (makeup included) | H2 at 0 dBFS; then the times\n");
    const double fs = 48000;
    for (int l = 1; l <= 4; l++) {
        printf("  %-6s", StageOptionName(kStageTube, l));
        for (double L : { -24.0, -18.0, -12.0, -6.0, 0.0 }) {
            VariMu v; v.reset(fs); v.setLevel(l);
            auto x = Sine(fs, 1000, L, 3.0); std::vector<double> y(x.size());
            for (size_t i = 0; i < x.size(); i++) y[i] = v.process(x[i]);
            const Harm h = Harmonics(y, (size_t)(2.5 * fs), 1000, fs, pow(10, L / 20));
            printf(" | %+3.0f: gr %5.2f out %+5.2f", L, v.gainReductionDb(), h.gain);
            if (L == 0.0) printf(" H2 %5.1f dB (%.2f %%) H3 %5.1f", h.h2, 100 * pow(10, h.h2 / 20), h.h3);
        }
        printf("\n");
    }
    for (int l = 1; l <= 4; l += 3) {
        // attack: from -40 to 0 dBFS; release: after a 50 ms burst and after a 3 s one, back to -40
        VariMu v; v.reset(fs); v.setLevel(l);
        const double w = 2 * kPi * 1000 / fs;
        std::vector<double> gr;
        auto runFor = [&](double secs, double db) { const double a = pow(10, db / 20); for (int i = 0; i < (int)(secs * fs); i++) { v.process(a * sin(w * i)); gr.push_back(v.gainReductionDb()); } };
        runFor(1.0, -40); const size_t a0 = gr.size(); runFor(2.0, 0);
        const double final = gr.back(); size_t t63 = a0; while (t63 < gr.size() && gr[t63] > 0.63 * final) t63++;
        const size_t r0 = gr.size(); runFor(4.0, -40);
        size_t th = r0; while (th < gr.size() && gr[th] < 0.5 * final) th++;
        size_t t90 = r0; while (t90 < gr.size() && gr[t90] < 0.1 * final) t90++;
        VariMu v2; v2.reset(fs); v2.setLevel(l); gr.clear(); v = v2;
        runFor(1.0, -40); runFor(0.05, 0); const double peak = *std::min_element(gr.begin(), gr.end()); const size_t s0 = gr.size(); runFor(4.0, -40);
        size_t sh = s0; while (sh < gr.size() && gr[sh] < 0.5 * peak) sh++;
        printf("  %-6s attack (63 %%) %.1f ms; after 2 s at 0 dBFS: half back %.0f ms, 90 %% back %.0f ms; after a 50 ms burst (%.1f dB): half back %.0f ms\n",
               StageOptionName(kStageTube, l), 1000.0 * (t63 - a0) / fs, 1000.0 * (th - r0) / fs, 1000.0 * (t90 - r0) / fs, peak, 1000.0 * (sh - s0) / fs);
    }
}

static void SectionAlias()
{
    printf("\nD. Aliasing: non-harmonic content under 20 kHz against the tone, 10 kHz sine (dB): Live / Studio / Max\n");
    struct C { const char *n; ProtoSettings s; } cfg[4];
    cfg[0].n = "Tube Full"; cfg[0].s.tube = 4;
    cfg[1].n = "Desk Neve High"; cfg[1].s.desk = 2;
    cfg[2].n = "Desk SSL High"; cfg[2].s.desk = 6;
    cfg[3].n = "Tr+Tube+Desk Full, Vari-mu Full"; cfg[3].s.transformer = 4; cfg[3].s.tube = 4; cfg[3].s.desk = 2; cfg[3].s.variMu = 4;
    for (double fs : { 44100.0, 48000.0 }) {
        ProtoPresets p[3]; for (int q = 0; q < 3; q++) p[q].build(fs, q);
        for (auto &c : cfg) {
            printf("  %5.1f kHz %-32s", fs / 1000, c.n);
            for (double L : { -18.0, -12.0, -6.0 }) {
                printf(" | %+3.0f dBFS:", L);
                for (int q = 0; q < 3; q++) {
                    ProtoChain ch; ProtoSettings s = c.s; s.quality = q; ch.reset(&p[q], 1); ch.set(s);
                    auto y = Run(ch, Sine(fs, 10000, L, 2.2));
                    printf(" %6.1f", AliasDb(y, (size_t)(0.6 * fs), 10000, fs));
                }
            }
            printf("\n");
        }
    }
}

static void SectionEQ()
{
    printf("\nE. EQ against its analog response, worst error 20 Hz ... 20 kHz over the bands' ranges (dB): cookbook / matched\n");
    struct Case { int kind; double f, db; };
    std::vector<Case> cases;
    for (double f : { 1000.0, 2000.0, 5000.0, 8000.0, 10000.0, 12000.0 }) for (double g : { -12.0, -6.0, -3.0, 3.0, 6.0, 12.0 }) cases.push_back({ kSectionPeak, f, g });
    for (double f : { 1500.0, 4000.0, 8000.0, 12000.0, 16000.0 }) for (double g : { -12.0, -6.0, 6.0, 12.0 }) cases.push_back({ kSectionHighShelf, f, g });
    for (double f : { 30.0, 100.0, 300.0, 600.0 }) for (double g : { -12.0, 12.0 }) cases.push_back({ kSectionLowShelf, f, g });
    for (double fs : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 }) {
        double wr = 0, wm = 0; Case cr{}, cm{};
        for (const Case &c : cases) {
            const int band = c.kind == kSectionPeak ? kBandHighMid : (c.kind == kSectionHighShelf ? kBandHighShelf : kBandLowShelf);
            const double q = c.kind == kSectionPeak ? EQProportionalQ(c.db) : 0.7071;
            const BiquadCoeffs m = MatchedSection(c.kind, c.f, c.db, q, fs);
            double er = 0, em = 0;
            for (int i = 0; i <= 400; i++) {
                const double hz = 20 * pow(1000.0, i / 400.0), a = AnalogSectionDb(c.kind, c.f, c.db, q, hz);
                er = std::max(er, fabs(EQBandMagnitudeDb(band, c.f, c.db, fs, hz) - a));
                em = std::max(em, fabs(SectionDb(m, fs, hz) - a));
            }
            if (er > wr) { wr = er; cr = c; }
            if (em > wm) { wm = em; cm = c; }
        }
        const char *kn[3] = { "bell", "low shelf", "high shelf" };
        printf("  %6.0f Hz: cookbook %.2f dB (%s %.0f Hz %+.0f) | matched %.3f dB (%s %.0f Hz %+.0f)\n", fs, wr, kn[cr.kind], cr.f, cr.db, wm, kn[cm.kind], cm.f, cm.db);
    }
}

static void SectionTape()
{
    printf("\nF. Tape contour at 48 kHz (dB, small signal), its loudness compensation, and the Endino read-offs it follows\n");
    for (int ips : { 30, 15 }) {
        TapeContour c; c.reset(48000); c.setSpeed(ips);
        printf("  %d ips:", ips);
        for (double hz : { 20.0, 25.0, 30.0, 40.0, 50.0, 60.0, 70.0, 80.0, 100.0, 120.0, 140.0, 160.0, 200.0, 250.0, 300.0, 400.0, 1000.0, 5000.0, 10000.0, 20000.0 })
            printf(" %.0f:%+.1f", hz, c.responseDb(hz));
        double best = -99, bf = 0, worst = 99, wf = 0;
        for (double hz = 20; hz < 1000; hz *= 1.01) { const double d = c.responseDb(hz); if (d > best) { best = d; bf = hz; } }
        for (double hz = bf; hz < 1000; hz *= 1.01) { const double d = c.responseDb(hz); if (d < worst) { worst = d; wf = hz; } }
        printf("\n         peak %+.2f dB at %.0f Hz, dip %+.2f dB at %.0f Hz, loudness compensation %+.2f dB\n", best, bf, worst, wf,
               LoudnessCompensationDb([&](double hz) { return c.responseDb(hz); }));
    }
    printf("  targets: 30 ips +1.5 dB at ~100 Hz, -2 dB at 40 Hz, a dip of -0.7 to -1 dB at 200-300 Hz; 15 ips +1.6 to +1.8 dB at 45-55 Hz, -1 dB at ~150 Hz, -0.3 at 10 kHz\n");
}

static void SectionGain()
{
    printf("\nG. Gain structure, 48 kHz, Studio, compressor off: level out minus level in (dB) for a 1 kHz sine (fundamental) and pink noise (RMS)\n");
    const double fs = 48000;
    ProtoPresets p; p.build(fs, kQualityStudio);
    struct C { const char *n; ProtoSettings s; };
    std::vector<C> cfg;
    auto add = [&](const char *n, int tr, int tu, int de, int ta, float drive = 0) { C c; c.n = n; c.s.transformer = tr; c.s.tube = tu; c.s.desk = de; c.s.tape = ta; c.s.driveDb = drive; cfg.push_back(c); };
    add("Transformer Full", 4, 0, 0, 0); add("Tube Soft", 0, 1, 0, 0); add("Tube Full", 0, 4, 0, 0); add("Desk Neve High", 0, 0, 2, 0); add("Desk SSL High", 0, 0, 6, 0);
    add("Tape Full (30 ips)", 0, 0, 0, 4); add("all Medium, Desk API M", 2, 2, 3, 2); add("all Full, Desk Neve H", 4, 4, 2, 4); add("all Full + Drive +12", 4, 4, 2, 4, 12); add("Drive +12, stages Off", 0, 0, 0, 0, 12); add("Tube Medium + Drive +6", 0, 2, 0, 0, 6); add("Tube Medium + Drive +18", 0, 2, 0, 0, 18);
    for (int match = 1; match >= 0; match--) {
        printf("  %s\n", match ? "1.2, every link matched, Drive a boost into the colour stages, put back after the chain:" : "1.1 behaviour for comparison (matched at 0 VU only):");
        printf("  %-26s %s\n", "", "sine -30   -24   -18   -12    -6     0 | pink RMS -36  -30  -24  -18  -12 dBFS");
        for (auto &c : cfg) {
            printf("  %-26s     ", c.n);
            for (double L : { -30.0, -24.0, -18.0, -12.0, -6.0, 0.0 }) {
                ProtoChain ch; ProtoSettings s = c.s; s.match = match; ch.reset(&p, 1); ch.set(s);
                auto y = Run(ch, Sine(fs, 1000, L, 1.0));
                printf("%+5.1f ", Db(Amp(y, (size_t)(0.6 * fs), (size_t)(0.3 * fs), 1000, fs) / pow(10, L / 20)));
            }
            printf("|         ");
            for (double L : { -36.0, -30.0, -24.0, -18.0, -12.0 }) {
                ProtoChain ch; ProtoSettings s = c.s; s.match = match; ch.reset(&p, 1); ch.set(s);
                auto x = Pink(fs, L, 3.0); auto y = Run(ch, x);
                printf("%+4.1f ", RmsDb(y, (size_t)(0.5 * fs)) - RmsDb(x, (size_t)(0.5 * fs)));
            }
            printf("\n");
        }
    }
    printf("  EQ, not compensated (pink noise RMS out minus in):\n");
    struct E { const char *n; float b[8]; int hp, lp; } eqs[] = {
        { "smile (80 Hz +6, 10 kHz +5)", { 80, 6, 400, 0, 2500, 0, 10000, 5 }, 0, 0 }, { "low-end cut (100 Hz -5, 250 Hz -5)", { 100, -5, 250, -5, 2500, 0, 8000, 0 }, 0, 0 },
        { "presence (3 kHz +6)", { 100, 0, 400, 0, 3000, 6, 8000, 0 }, 0, 0 }, { "HP 120 Hz", { 100, 0, 400, 0, 2500, 0, 8000, 0 }, 2, 0 }, { "LP 5 kHz", { 100, 0, 400, 0, 2500, 0, 8000, 0 }, 0, 3 } };
    for (auto &e : eqs) {
        ProtoChain ch; ProtoSettings s; for (int b = 0; b < 4; b++) s.channel.band[b] = { e.b[2 * b], e.b[2 * b + 1] }; s.channel.highpass = (uint8_t)e.hp; s.channel.lowpass = (uint8_t)e.lp;
        ch.reset(&p, 1); ch.set(s);
        auto x = Pink(fs, -18, 3.0); auto y = Run(ch, x);
        printf("    %-36s pink RMS %+5.2f dB\n", e.n, RmsDb(y, (size_t)(0.5 * fs)) - RmsDb(x, (size_t)(0.5 * fs)));
    }
}

static void SectionCpu()
{
    printf("\nH. CPU, one channel, everything on (Transformer, Tube, Vari-mu Full, Desk Neve H, Tape Full, 4 EQ bands + HP/LP, compressor -20 dB): %% of one core\n");
    for (double fs : { 44100.0, 48000.0, 96000.0 }) {
        const double secs = 6;
        auto x = Sine(fs, 220, -12, secs);
        { Presets old; old.calibrate(fs); ChannelChain c; c.reset(&old, 1); GlobalSettings g; g.level[0] = 4; g.level[1] = 4; g.level[2] = 2; g.level[3] = 4; c.setGlobal(g);
          ChannelSettings cs; cs.thresholdDb = -20; for (int b = 0; b < 4; b++) cs.band[b].gainDb = 3; cs.highpass = 1; cs.lowpass = 1; c.setChannel(cs);
          std::vector<float> in(x.begin(), x.end()), out(in.size()); double best = 1e9;
          for (int r = 0; r < 3; r++) { const double t0 = Now(); for (size_t i = 0; i + 32 <= in.size(); i += 32) c.process(&in[i], &out[i], 32); best = std::min(best, Now() - t0); }
          printf("  %6.0f Hz  1.1 chain: %5.2f %% (x16 = %5.1f %%)", fs, 100 * best / secs, 1600 * best / secs); }
        for (int q = 0; q < 3; q++) {
            ProtoPresets p; p.build(fs, q); ProtoChain c; c.reset(&p, 1);
            ProtoSettings s; s.quality = q; s.transformer = 4; s.tube = 4; s.variMu = 4; s.desk = 2; s.tape = 4; s.channel.thresholdDb = -20;
            for (int b = 0; b < 4; b++) s.channel.band[b].gainDb = 3; s.channel.highpass = 1; s.channel.lowpass = 1; c.set(s);
            double best = 1e9;
            for (int r = 0; r < 3; r++) { const double t0 = Now(); double acc = 0; for (double v : x) acc += c.process(v); best = std::min(best, Now() - t0); if (acc == 12345) printf(" "); }
            printf(" | %s %dx: %5.2f %% (x16 = %5.1f %%)", QualityName(q), p.factor(), 100 * best / secs, 1600 * best / secs);
        }
        printf("\n");
    }
}

int main(int argc, char **argv)
{
    if (Want(argc, argv, "os")) SectionOs();
    if (Want(argc, argv, "triode")) SectionTriode();
    if (Want(argc, argv, "varimu")) SectionVariMu();
    if (Want(argc, argv, "alias")) SectionAlias();
    if (Want(argc, argv, "eq")) SectionEQ();
    if (Want(argc, argv, "tape")) SectionTape();
    if (Want(argc, argv, "gain")) SectionGain();
    if (Want(argc, argv, "cpu")) SectionCpu();
    return 0;
}
