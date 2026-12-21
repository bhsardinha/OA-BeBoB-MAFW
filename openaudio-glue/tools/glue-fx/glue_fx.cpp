// OpenAudio Glue - glue-fx: measures the three FX buses (docs/DSP_v1.md "FX buses") and renders listening examples.
//   glue-fx                   decay per octave against the Decay setting, return level, spectrum, stereo, CPU, at 48 and 192 kHz
//   glue-fx render <folder>   WAVs (48 kHz stereo): a snare and a plucked note through each bus at its defaults and extremes (dry + return), and
//                             the same snare smashed by the colour stages (docs/DSP_v1.md "Colour v3")
#include "Glue.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace glue;
typedef std::vector<float> Buf;
static const double kPi = 3.14159265358979323846;
static uint32_t gR = 12345;
static double Rnd() { gR ^= gR << 13; gR ^= gR >> 17; gR ^= gR << 5; return gR / 4294967295.0 * 2 - 1; }

static void Run(int kind, const FxSettings &s, double fs, const Buf &l, const Buf &r, Buf &ol, Buf &orr)
{
    FxBus b(kind); b.set(s.value[kind]); b.reset(fs);
    ol.assign(l.size(), 0); orr = ol;
    for (size_t n = 0; n < l.size(); n += 64) b.process(&l[n], &r[n], &ol[n], &orr[n], (int)std::min<size_t>(64, l.size() - n));
}

static Buf Band(const Buf &x, double fs, double hz)                                  // two-pole band-pass, one octave, twice
{
    Buf y = x;
    for (int p = 0; p < 2; p++) {
        const double w = 2 * kPi * hz / fs, al = sin(w) / (2 * 1.41), a0 = 1 + al, b0 = al / a0, a1 = -2 * cos(w) / a0, a2 = (1 - al) / a0;
        double z1 = 0, z2 = 0;
        for (auto &v : y) { const double in = v, o = b0 * in + z1; z1 = -a1 * o + z2; z2 = -b0 * in - a2 * o; v = (float)o; }
    }
    return y;
}

static double Rt60(const Buf &h, double fs)                                          // Schroeder integral, -5 to -25 dB, times 3
{
    std::vector<double> e(h.size() + 1, 0.0);
    for (size_t i = h.size(); i-- > 0;) e[i] = e[i + 1] + (double)h[i] * h[i];
    size_t a = 0, b = 0;
    for (size_t i = 0; i < h.size(); i++) { const double d = 10 * log10(e[i] / e[0] + 1e-30); if (!a && d < -5) a = i; if (d < -25) { b = i; break; } }
    return 3.0 * (double)(b - a) / fs;
}

static void Decays(int kind, int param, std::initializer_list<float> values, double fs, int other = -1, float otherValue = 0)
{
    for (float v : values) {
        FxSettings s; s.value[kind][param] = v; if (other >= 0) s.value[kind][other] = otherValue;
        Buf l((size_t)(fs * 12), 0.0f), a, b;
        for (int i = 0; i < (int)(fs / 1000); i++) l[(size_t)i] = (float)(0.5 * Rnd());
        Run(kind, s, fs, l, l, a, b);
        printf("%-6s %6.0f Hz %s %5.2f", FxName(kind), fs, FxParam(kind, param).name, v);
        if (other >= 0) printf(" %s %3.0f", FxParam(kind, other).name, otherValue);
        printf("  RT60");
        for (double hz : { 125., 250., 500., 1000., 2000., 4000., 8000. }) printf(" %5.2f", Rt60(Band(a, fs, hz), fs));
        double pk = 0; for (float x : a) pk = std::max(pk, (double)fabs(x));
        size_t first = 0; while (first < a.size() && fabs(a[first]) < pk * 0.05) first++;
        printf("  first sound %.1f ms\n", first / fs * 1000);
    }
}

static void Report()
{
    printf("RT60 in s at 125, 250, 500, 1k, 2k, 4k, 8k Hz\n");
    for (double fs : { 48000.0, 192000.0 }) { Decays(kFxPlate, 0, { 0.8f, 2, 6 }, fs, 1, 0); Decays(kFxRoom, 1, { 0.2f, 0.6f, 2.5f }, fs); }
    Decays(kFxPlate, 0, { 2 }, 48000, 3, 0); Decays(kFxPlate, 0, { 2 }, 48000, 3, 100);
    Decays(kFxRoom, 1, { 0.6f }, 48000, 0, 40); Decays(kFxRoom, 1, { 0.6f }, 48000, 0, 100);
    Decays(kFxRoom, 1, { 0.6f }, 48000, 3, 0); Decays(kFxRoom, 1, { 0.6f }, 48000, 3, 100);
    Decays(kFxPlate, 0, { 1, 1.5f, 3, 4 }, 48000); Decays(kFxRoom, 1, { 0.3f, 1, 1.5f }, 48000);
    printf("return level for pink-ish noise sent at -18 dBFS RMS, stereo correlation from a mono send, CPU (one core)\n");
    for (double fs : { 48000.0, 96000.0, 192000.0 }) for (int k = 0; k < kFxCount; k++) {
        Buf l((size_t)(fs * 8)), a, b; double p = 0, e = 0;
        for (auto &v : l) { p += (Rnd() - p) * (1 - exp(-2 * kPi * 400 / fs)); v = (float)(p * 3 + 0.1 * Rnd()); e += (double)v * v; }
        const double g = pow(10, -18 / 20.0) / sqrt(e / (double)l.size()); for (auto &v : l) v *= (float)g;
        FxSettings s;
        const auto t0 = std::chrono::steady_clock::now();
        Run(k, s, fs, l, l, a, b);
        const double cpu = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / 8 * 100;
        double ea = 0, eb = 0, ab = 0; for (size_t i = l.size() / 2; i < l.size(); i++) { ea += (double)a[i] * a[i]; eb += (double)b[i] * b[i]; ab += (double)a[i] * b[i]; }
        printf("%-6s %6.0f Hz  return %+5.1f dB  correlation %+.2f  CPU %.2f %%\n", FxName(k), fs, 10 * log10(ea / (double)(l.size() / 2)) + 18, ab / sqrt(ea * eb), cpu);
    }
}

static void Wav(const std::string &path, const Buf &l, const Buf &r)
{
    FILE *f = fopen(path.c_str(), "wb"); if (!f) { perror(path.c_str()); return; }
    const uint32_t data = (uint32_t)l.size() * 8, riff = 36 + data, fmt = 16, rate = 48000, bytes = rate * 8;
    const uint16_t tag = 3, ch = 2, align = 8, bits = 32;
    fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&fmt, 4, 1, f); fwrite(&tag, 2, 1, f); fwrite(&ch, 2, 1, f);
    fwrite(&rate, 4, 1, f); fwrite(&bytes, 4, 1, f); fwrite(&align, 2, 1, f); fwrite(&bits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
    for (size_t i = 0; i < l.size(); i++) { fwrite(&l[i], 4, 1, f); fwrite(&r[i], 4, 1, f); }
    fclose(f);
    printf("%s\n", path.c_str());
}

static void Render(const std::string &dir)
{
    const double fs = 48000;
    Buf x((size_t)(fs * 9), 0.0f);
    double lp = 0;
    for (size_t n = 0; n < x.size(); n++) {                                          // snare at 0 and 1 s, plucked A2-E3 at 3.5 s, then the tail
        const double t = n / fs;
        for (double at : { 0.0, 1.0 }) if (t >= at && t < at + 0.6) {
            const double u = t - at; lp += 0.5 * (Rnd() - lp);
            x[n] += (float)(0.45 * exp(-u / 0.06) * sin(2 * kPi * 190 * u) + 0.35 * exp(-u / 0.08) * lp);
        }
        if (t >= 3.5) for (double hz : { 110.0, 164.8 }) for (int h = 1; h < 14; h++)
            x[n] += (float)(0.16 / h * exp(-(t - 3.5) * (1.2 + 0.9 * h)) * sin(2 * kPi * hz * h * (t - 3.5)));
    }
    struct Ex { const char *name; int kind; float v[kFxParams]; };
    const Ex ex[] = {
        { "plate-default", kFxPlate, { 2, 10, 120, 60 } }, { "plate-short-bright", kFxPlate, { 0.9f, 0, 250, 90 } }, { "plate-long-dark", kFxPlate, { 5, 40, 120, 25 } },
        { "echo-default", kFxEcho, { 350, 35, 55, 25 } }, { "echo-slap", kFxEcho, { 110, 10, 70, 25 } }, { "echo-runaway", kFxEcho, { 420, 90, 45, 60 } },
        { "room-default", kFxRoom, { 80, 0.6f, 60, 35 } }, { "room-small-close", kFxRoom, { 45, 0.3f, 75, 5 } }, { "room-big-far", kFxRoom, { 100, 1.6f, 50, 95 } },
    };
    Wav(dir + "/dry.wav", x, x);
    for (const Ex &e : ex) {
        FxSettings s; memcpy(s.value[e.kind], e.v, sizeof e.v);
        Buf send = x, a, b; for (auto &v : send) v *= 0.5f;                             // the send at -6 dB
        Run(e.kind, s, fs, send, send, a, b);
        for (size_t i = 0; i < x.size(); i++) { a[i] = (float)std::max(-1.0f, std::min(1.0f, a[i] + x[i])); b[i] = (float)std::max(-1.0f, std::min(1.0f, b[i] + x[i])); }
        Wav(dir + "/" + e.name + ".wav", a, b);
    }
    Presets p; p.calibrate(fs);
    struct Smash { const char *name; int tr, tube, desk, tape; float drive; };
    const Smash sm[] = { { "colour-medium", kLevelMedium, kLevelMedium, kDeskNeveMedium, kLevelMedium, 0 }, { "colour-driven-6", 0, kLevelMedium, 0, kLevelHigh, 6 },
                         { "colour-smashed-12", 0, kLevelHigh, 0, kLevelFull, 12 }, { "colour-destroyed-18", kLevelFull, kLevelFull, kDeskSSLHigh, kLevelFull, 18 } };
    for (const Smash &m : sm) {                                                         // recorded at about -10 dBFS peak, Output 0 dB
        GlobalSettings g; g.outputDb = 0; g.driveDb = m.drive;
        g.level[kStageTransformer] = (uint8_t)m.tr; g.level[kStageTube] = (uint8_t)m.tube; g.level[kStageDesk] = (uint8_t)m.desk; g.level[kStageTape] = (uint8_t)m.tape;
        ChannelChain c; c.reset(&p, 5); c.setGlobal(g);
        Buf y = x; for (auto &v : y) v *= 0.45f;
        for (size_t n = 0; n < y.size(); n += 64) c.process(&y[n], &y[n], (int)std::min<size_t>(64, y.size() - n));
        Wav(dir + "/" + m.name + ".wav", y, y);
    }
}

int main(int argc, char **argv)
{
    if (argc > 2 && !strcmp(argv[1], "render")) Render(argv[2]);
    else Report();
    return 0;
}
