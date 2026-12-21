// OpenAudio Glue - glue-voice: finds the gain into each colour preset that puts its maximum at 0 dBFS (colour v3, user 2026-12-17: 0 VU =
// -18 dBFS, saturation starts around it and peaks at 0 dBFS). One stage at a time, its other parameters from the preset table.
//   Targets, THD (harmonics 2-10) of a 0 dBFS sine: Soft 3 %, Medium 8 %, High 15 %, Full 25 % (transformer and tape Full 20 %; desk Medium 8 %, High 15 %).
//   Test tone: 1 kHz; the transformer at 50 Hz, where a transformer saturates.
// Also finds the tape's Tilt per level: 10 kHz +0.5 dB over 1 kHz at 0 VU. Prints the values to copy into dsp/GluePresets.cpp and the
// resulting curve: THD and gain (relative to 0 VU) against level.
//   glue-voice [rate]
#include "Glue.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace glue;
static double gFs = 48000;
static const double kPi = 3.14159265358979323846;

struct Runner {
    int stage; StagePreset p;
    Transformer tr; Tube2 tu; Channel9 de; ToTape9 ta;
    void reset()
    {
        tr.reset(gFs); tu.reset(gFs); de.reset(gFs); ta.reset(gFs);
        tr.prepare(p.cornerHz); tu.prepare(p.tubeA, p.tubeB); de.prepare(p.deskType, p.deskDrive, 1.0); ta.prepare(p.tape);
    }
    double run(double x)
    {
        x *= p.drive;
        switch (stage) {
        case kStageTransformer: return tr.process(x);
        case kStageTube: return tu.process(x);
        case kStageDesk: return de.process(x);
        default: return ta.process(x);
        }
    }
};

struct Point { double thdPct, gainDb; };
static Point Measure(Runner &r, double hz, double peakDb)
{
    r.reset();
    const double a = pow(10.0, peakDb / 20.0), w = 2 * kPi * hz / gFs;
    const int S = (int)(0.3 * gFs), N = (int)(0.2 * gFs);                     // 0.2 s: whole cycles of 50 Hz, 1 kHz and 10 kHz
    std::vector<double> y((size_t)N);
    for (int n = 0; n < S + N; n++) { const double v = r.run(a * sin(w * n)); if (n >= S) y[(size_t)(n - S)] = v; }
    double h[11] = {};
    for (int k = 1; k <= 10 && k * hz < gFs / 2; k++) {
        double re = 0, im = 0;
        for (int n = 0; n < N; n++) { re += y[(size_t)n] * cos(w * k * (n + S)); im += y[(size_t)n] * sin(w * k * (n + S)); }
        h[k] = (re * re + im * im) * 4.0 / N / N;
    }
    double sum = 0; for (int k = 2; k <= 10; k++) sum += h[k];
    return { 100.0 * sqrt(sum / h[1]), 10 * log10(h[1]) - peakDb };
}

template <class F> static double Bisect(double lo, double hi, double target, F f)   // f grows with its argument
{
    for (int i = 0; i < 24; i++) { const double m = 0.5 * (lo + hi); if (f(m) < target) lo = m; else hi = m; }
    return 0.5 * (lo + hi);
}

int main(int argc, char **argv)
{
    if (argc > 1) gFs = atof(argv[1]);
    static const double target[4] = { 3, 8, 15, 25 };
    const double levels[] = { -30, -24, -18, -12, -9, -6, -3, 0, 6, 12 };
    printf("%-24s drive  tilt |", "");
    for (double l : levels) printf(" %6.0f", l);
    printf("  dBFS\n");
    for (int st = 0; st < kStageCount; st++) for (int o = 1; o < StageOptionCount(st); o++) {
        Runner r; r.stage = st; r.p = GetStagePreset(st, o);
        const double hz = st == kStageTransformer ? 50 : 1000;
        double t = st == kStageDesk ? target[1 + (o - 1) % 2] : target[o - 1];
        if ((st == kStageTape || st == kStageTransformer) && o == kLevelFull) t = 20;
        double db = 0;
        for (int pass = 0; pass < (st == kStageTape ? 3 : 1); pass++) {       // drive and tilt pull on each other
            db = Bisect(-24, 12, t, [&](double d) { r.p.drive = pow(10.0, d / 20.0); return Measure(r, hz, 0).thdPct; });
            r.p.drive = pow(10.0, db / 20.0);
            if (st == kStageTape)
                r.p.tape.B = Bisect(0.4, 1.0, 0.5, [&](double b) { r.p.tape.B = b; return Measure(r, 10000, kZeroVUDb).gainDb - Measure(r, 1000, kZeroVUDb).gainDb; });
        }
        const double g0 = Measure(r, hz, kZeroVUDb).gainDb;
        printf("%-11s %-12s %+5.1f %5.2f |", StageName(st), StageOptionName(st, o), db, st == kStageTape ? r.p.tape.B : 0.0);
        for (double l : levels) printf(" %6.2f", Measure(r, hz, l).thdPct);
        printf("  THD %%\n%36s |", "");
        for (double l : levels) printf(" %6.1f", Measure(r, hz, l).gainDb - g0);
        printf("  gain dB\n");
    }
    return 0;
}
