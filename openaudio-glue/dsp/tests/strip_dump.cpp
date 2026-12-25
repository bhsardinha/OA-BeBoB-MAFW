// Writes the 1.2 channel's and the mix's output for a fixed set of settings, to compare two builds of the DSP: strip-dump FILE; strip-dump A B compares
// (residual under the signal, dB, per case). Used when code is made faster without meaning to change the sound.
#include "../GlueMix.h"
#include "../GlueStrip.h"
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>
using namespace glue;
static const int kLen = 48000, kCases = 2 * (kSourceCount + 6) + 4;
int main(int argc, char **argv)
{
    if (argc == 3) {
        FILE *a = fopen(argv[1], "rb"), *b = fopen(argv[2], "rb"); if (!a || !b) return 2;
        std::vector<float> x(kLen), y(kLen); double worst = -999;
        for (int c = 0; c < kCases; c++) {
            if (fread(x.data(), 4, kLen, a) != (size_t)kLen || fread(y.data(), 4, kLen, b) != (size_t)kLen) { printf("short file\n"); return 2; }
            double s = 0, d = 0, p = 0; for (int i = 0; i < kLen; i++) { s += (double)x[i] * x[i]; d += ((double)x[i] - y[i]) * ((double)x[i] - y[i]); p = fmax(p, fabs((double)x[i] - y[i])); }
            const double db = 10 * log10(d / s + 1e-30); if (db > worst) worst = db; printf("%.0f(%.0f) ", db, 20 * log10(p + 1e-15));
        }
        printf("\nworst residual %.1f dB under the signal\n", worst); return worst > -100;
    }
    FILE *f = fopen(argv[1], "wb"); std::vector<float> x(kLen), y(kLen), z(kLen); uint32_t r = 7;
    for (int i = 0; i < kLen; i++) {                                    // hits of noise over a low note, -3 dBFS at most, with quiet gaps
        r ^= r << 13; r ^= r >> 17; r ^= r << 5; const double t = i / 48000.0, u = fmod(t, 0.25);
        x[i] = (float)(0.5 * exp(-u / 0.02) * (r / 2147483648.0 - 1) + 0.2 * sin(2 * 3.14159265358979 * 82 * t) * (fmod(t, 0.7) < 0.5 ? 1 : 0.001));
    }
    for (int q : { kQualityLive, kQualityStudio }) {
        std::unique_ptr<ProtoPresets> p(new ProtoPresets); p->build(48000, q);
        for (int c = 0; c < kSourceCount + 6; c++) {
            StripSettings s; ProtoSettings &k = s.chain; const int e = c - kSourceCount;
            if (c < kSourceCount) { k.channel.thresholdDb = -24; k.channel.source = (uint8_t)c; }
            if (e == 0 || e == 5) k.transformer = 3; if (e == 1 || e == 5) k.tube = 3; if (e == 2 || e == 5) k.variMu = 4; if (e == 3 || e == 5) k.desk = 4; if (e == 4 || e == 5) k.tape = 4; if (e == 5) { k.channel.thresholdDb = -20; k.driveDb = 6; }
            std::unique_ptr<Strip> t(new Strip); t->prepare(p.get(), 1); t->set(s); for (int i = 0; i < kLen; i += 64) t->process(&x[i], &y[i], 64); fwrite(y.data(), 4, kLen, f);
        }
        MixSettings m; m.desk = 6; m.variMu = 3; m.tape = 3; m.compThresholdDb = -20; m.limiterOut.on = true; m.limiterOut.thresholdDb = -8; std::unique_ptr<MixBus> b(new MixBus); b->reset(p.get(), 1, m);
        for (int i = 0; i < kLen; i += 64) { const float *t[2] = { &x[i], &x[i] }, *fx[12] = {}; b->process(t, 2, fx, 6, &y[i], &z[i], 64); } fwrite(y.data(), 4, kLen, f); fwrite(z.data(), 4, kLen, f);
    }
    fclose(f); return 0;
}
