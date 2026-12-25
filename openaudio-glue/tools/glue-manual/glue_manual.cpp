// OpenAudio Glue - glue-manual: the figures of docs/MANUAL_v1.md, measured on the current DSP code (compressor off and EQ flat unless said).
//   1. every colour option alone: THD (harmonics 2-10), H2, H3 and the level change, for a sine at six input levels
//   2. every colour option alone: the small-signal response (-30 dBFS) relative to 1 kHz
//   3. Drive: Tube Medium at 0 VU with Drive 0 / +6 / +12 / +18 dB
//   4. the compressor sources: static reduction and makeup at three thresholds
//   5. the fixed latency per rate
//   glue-manual [rate]
#include "Glue.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace glue;

static const double kPi = 3.14159265358979323846;

struct Harm { double thdPct, h2Db, h3Db, gainDb; };

// A sine of `peakDb` at `f0` through a chain set to `g`; whole cycles after 0.5 s of settling.
static Harm Measure(const Presets &p, double fs, const GlobalSettings &g, double peakDb, double f0)
{
    ChannelChain c; c.reset(&p, 31); c.setGlobal(g); c.setChannel(ChannelSettings());
    const double a = pow(10.0, peakDb / 20.0), w = 2 * kPi * f0 / fs;
    const int settle = (int)(0.5 * fs), cycles = f0 < 200 ? 100 : 1000, n = (int)lround(cycles * fs / f0);
    std::vector<float> y((size_t)(settle + n));
    for (size_t i = 0; i < y.size(); i++) y[i] = (float)(a * sin(w * (double)i));
    for (size_t i = 0; i < y.size(); i += 64) c.process(&y[i], &y[i], (int)std::min<size_t>(64, y.size() - i));
    double h[11] = {};
    for (int k = 1; k <= 10; k++) {
        double re = 0, im = 0;
        for (int i = 0; i < n; i++) { const double t = (double)(settle + i); re += y[(size_t)(settle + i)] * cos(w * k * t); im += y[(size_t)(settle + i)] * sin(w * k * t); }
        h[k] = re * re + im * im;
    }
    double sum = 0; for (int k = 2; k <= 10; k++) sum += h[k];
    Harm r;
    r.thdPct = 100.0 * sqrt(sum / h[1]);
    r.h2Db = 10.0 * log10(h[2] / h[1] + 1e-30);
    r.h3Db = 10.0 * log10(h[3] / h[1] + 1e-30);
    const double fund = 2.0 * sqrt(h[1]) / n;                     // the fundamental's amplitude
    r.gainDb = 20.0 * log10(fund / a);
    return r;
}

struct Option { const char *name; int stage, option; double f0; };

int main(int argc, char **argv)
{
    const double fs = argc > 1 ? atof(argv[1]) : 48000.0;
    Presets p; p.calibrate(fs);
    std::vector<Option> opts;
    for (int s = 0; s < kStageCount; s++)
        for (int o = 1; o < StageOptionCount(s); o++)
            opts.push_back({ StageOptionName(s, o), s, o, 1000.0 });
    for (int o = 1; o < kLevelCount; o++) opts.push_back({ StageOptionName(kStageTransformer, o), kStageTransformer, o, 50.0 });

    const double levels[6] = { -24, -18, -12, -6, -3, 0 };
    printf("1. THD %% | H2 dB | H3 dB | level change dB, sine at the input level (dBFS peak), %.0f Hz\n", fs);
    for (const Option &o : opts) {
        GlobalSettings g; g.level[o.stage] = (uint8_t)o.option;
        printf("%-12s %-12s %5.0f Hz", StageName(o.stage), o.name, o.f0);
        for (double l : levels) { const Harm r = Measure(p, fs, g, l, o.f0); printf(" | %+3.0f: %5.2f%% %6.1f %6.1f %+5.1f", l, r.thdPct, r.h2Db, r.h3Db, r.gainDb); }
        printf("\n");
    }

    const double freqs[8] = { 30, 50, 100, 200, 5000, 10000, 15000, 20000 };
    printf("\n2. response at -30 dBFS relative to 1 kHz (dB)\n%-25s", "");
    for (double f : freqs) printf(" %7.0f", f);
    printf("\n");
    for (const Option &o : opts) {
        if (o.f0 != 1000.0) continue;
        GlobalSettings g; g.level[o.stage] = (uint8_t)o.option;
        const double ref = Measure(p, fs, g, -30, 1000).gainDb;
        printf("%-12s %-12s", StageName(o.stage), o.name);
        for (double f : freqs) printf(" %+7.2f", Measure(p, fs, g, -30, f).gainDb - ref);
        printf("\n");
    }

    printf("\n3. Drive: Tube Medium, 1 kHz at 0 VU (-18 dBFS)\n");
    for (double d : { 0.0, 6.0, 12.0, 18.0 }) {
        GlobalSettings g; g.level[kStageTube] = kLevelMedium; g.driveDb = (float)d;
        const Harm r = Measure(p, fs, g, -18, 1000);
        printf("Drive %+4.0f dB: THD %5.2f%%  level %+5.1f dB\n", d, r.thdPct, r.gainDb);
    }

    printf("\n4. compressor sources: static reduction at -18 / -12 / -6 dBFS input, and makeup (dB)\n");
    for (double t : { -10.0, -20.0, -30.0 }) {
        printf("threshold %+3.0f dB\n", t);
        for (int s = 0; s < kSourceCount; s++) {
            printf("  %-12s", CompSourceName(s));
            for (double l : { -18.0, -12.0, -6.0 }) printf("  %+3.0f: %6.1f", l, CompStaticGainReductionDb(l, t, s));
            printf("   makeup %+5.1f\n", CompMakeupDb(t, s));
        }
    }

    printf("\n5. fixed latency (samples)\n");
    for (double r : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 }) { Presets q; q.calibrate(r); printf("%6.0f Hz: %d\n", r, q.maxLatency()); }
    return 0;
}
