// OpenAudio Glue - port-diff for the reverbs: dsp/AirwindowsVerbs.* with the originals' resampling put around them, against kPlate140 and
// kWoodRoom (ref/), fully wet, left and right fed different signals, both outputs compared. Same seeds on both sides.
// The resampling below is transcribed from kPlate140Proc.cpp and kWoodRoomProc.cpp (Copyright (c) Airwindows, MIT licence, ../../NOTICE.md);
// Glue does not ship it (docs/DSP_v1.md "FX buses").
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
#define private public                                                         // the room comparison reproduces a slip of the original (below)
#include "AirwindowsVerbs.h"
#undef private

using namespace glue;
typedef std::vector<float> Buf;

void RunStereo_kPlate140(const std::vector<float> &, double, const float *, const float *, float *, float *, int);
void RunStereo_kWoodRoom(const std::vector<float> &, double, const float *, const float *, float *, float *, int);

static const uint32_t kSeed = 2463534242u;
static double Dither(double x, uint32_t &fpd)
{
    int expon; frexpf((float)x, &expon);
    fpd ^= fpd << 13; fpd ^= fpd >> 17; fpd ^= fpd << 5;
    return x + ((double(fpd) - uint32_t(0x7fffffff)) * 5.5e-36l * ldexp(1.0, expon + 62));
}

static void PortPlate(const std::vector<float> &prm, double rate, const Buf &l, const Buf &r, Buf &ol, Buf &orr)
{
    const double A = prm[0], B = prm[1], C = prm[2], overallscale = rate / 44100.0;
    double derez = C / overallscale;
    if (derez < 0.0005) derez = 0.0005;
    if (derez > 1.0) derez = 1.0;
    derez = 1.0 / ((int)(1.0 / derez));
    PlateNetwork net;
    PlateNetwork::Params p;
    p.regen = ((1.0 - pow(1.0 - B, 2)) * 0.0001) + 0.000195;
    p.blur = (1.0 - B) * 0.5;
    p.sbScale = pow(1.0 - B, 3) * -0.0000001;
    p.sbRebound = (pow(B, 2) * 24.448) + 39.552;
    p.subDelay = (int)(PlateNetwork::kMaxSubDelay * derez);
    net.reset(1); net.setParams(p);
    net.fpdL = net.fpdR = kSeed;
    bool first = true;
    double cycle = 1.0, sL = 0, sR = 0, inL = 0, inR = 0, aL = 0, bL = 0, cL = 0, aR = 0, bR = 0, cR = 0;
    for (size_t n = 0; n < l.size(); n++) {
        double xL = l[n], xR = r[n];
        if (fabs(xL) < 1.18e-23) xL = net.fpdL * 1.18e-17;
        if (fabs(xR) < 1.18e-23) xR = net.fpdR * 1.18e-17;
        if (A < 1.0) { xL *= A; xR *= A; }
        cycle += derez;
        sL += (xL + inL) * derez; sR += (xR + inR) * derez;
        inL = xL; inR = xR;
        if (cycle > 1.0) {
            cycle = 0.0;
            if (first) { first = false; sL = sR = 0.0; }                               // orig: countZ starts at 1, so the first sample is lost
            double tL, tR; net.tick(sL, sR, tL, tR);
            cL = bL; bL = aL; aL = tL; sL = 0.0;
            cR = bR; bR = aR; aR = tR; sR = 0.0;
        }
        const double X = cycle;
        const double cbL = cL * (1 - X) + bL * X, cbR = cR * (1 - X) + bR * X, baL = bL * (1 - X) + aL * X, baR = bR * (1 - X) + aR * X;
        double yL = (bL + cbL * (1 - X) + baL * X) * 0.125, yR = (bR + cbR * (1 - X) + baR * X) * 0.125;
        yL = std::min(1.0, std::max(-1.0, yL)); yR = std::min(1.0, std::max(-1.0, yR));
        ol[n] = (float)Dither(yL, net.fpdL); orr[n] = (float)Dither(yR, net.fpdR);
    }
}

static void PortRoom(const std::vector<float> &prm, double rate, const Buf &l, const Buf &r, Buf &ol, Buf &orr)
{
    const double A = prm[0], B = prm[1], C = prm[2], D = prm[3], E = prm[4], overallscale = rate / 44100.0;
    double derez = fmin(fmax(B * 2.0 / overallscale, 0.0005), 1.0);                // B, C <= 0.5: the originals' "stepped" mode
    const int frac = (int)(1.0 / derez);
    const double trim = 1.0 - ((1.0 / frac) * ((double)frac / (frac + 1.0)));
    derez = 1.0 / frac;
    double df = fmin(fmax(C * 2.0, 0.0005), 1.0);
    const int ff = (int)(1.0 / df);
    const double trimF = 1.0 - ((1.0 / ff) * ((double)ff / (ff + 1.0)));
    df = 1.0 / ff;
    RoomNetwork net;
    RoomNetwork::Params p;
    p.regen = (1.0 - pow(1.0 - A, 1.618033988749894)) * ((0.0009765625 + 0.0009765625 + 0.001953125) * 0.3333333);
    p.position = (int)(E * 27.0);
    net.setParams(p); net.reset();
    net.f6R[25].len = net.f6R[25].target = 0;                                     // the original's slip (AirwindowsVerbs.h): right ZA has no delay,
    VerbLine &zb = net.f6R[26];                                                   // and right ZB reads empty slots: cleared after every tick
    const double loud = pow(D, 2.0);
    uint32_t fpd[2] = { kSeed, kSeed };
    double cycle = 1.0, cycleF = 1.0, s[2] = {}, sF[2] = {}, a[2] = {}, b[2] = {}, c[2] = {}, iir[2] = {}, aF[2] = {}, bF[2] = {}, cF[2] = {}, iirF[2] = {};
    for (size_t n = 0; n < l.size(); n++) {
        double x[2] = { l[n], r[n] };
        for (int k = 0; k < 2; k++) { if (fabs(x[k]) < 1.18e-23) x[k] = fpd[k] * 1.18e-17; s[k] += x[k] * derez; }
        cycle += derez;
        if (cycle > 1.0) {
            cycle = 0.0;
            double early[2], tail[2]; net.tick(s[0], s[1], early, tail);
            zb.b[zb.w == 0 ? zb.size - 1 : zb.w - 1] = 0.0;
            cycleF += df;
            for (int k = 0; k < 2; k++) sF[k] += tail[k] * df;
            if (cycleF > 1.0) { cycleF = 0.0; for (int k = 0; k < 2; k++) { cF[k] = bF[k]; bF[k] = aF[k]; aF[k] = sF[k]; sF[k] = 0.0; } }
            const double X = cycleF * trimF;
            for (int k = 0; k < 2; k++) {
                const double cb = cF[k] * (1 - X) + bF[k] * X, ba = bF[k] * (1 - X) + aF[k] * X;
                double y = (bF[k] + cb * (1 - X) + ba * X) * 0.125;
                y = iirF[k] = y * df + iirF[k] * (1.0 - df);
                y += early[k] * loud;
                c[k] = b[k]; b[k] = a[k]; a[k] = y; s[k] = 0.0;
            }
        }
        const double X = cycle * trim;
        double y[2];
        for (int k = 0; k < 2; k++) {
            const double cb = c[k] * (1 - X) + b[k] * X, ba = b[k] * (1 - X) + a[k] * X;
            y[k] = (b[k] + cb * (1 - X) + ba * X) * -0.25;
            y[k] = iir[k] = y[k] * derez + iir[k] * (1.0 - derez);
        }
        ol[n] = (float)Dither(y[0], fpd[0]); orr[n] = (float)Dither(y[1], fpd[1]);
    }
}

int main()
{
    int fail = 0;
    struct Case { bool plate; std::vector<float> p; };
    const Case cases[] = {
        { true, { 1, 0.5f, 1, 0, 1 } }, { true, { 1, 0, 1, 0, 1 } }, { true, { 0.5f, 1, 0.6f, 0, 1 } },
        { false, { 0.5f, 0.5f, 0.25f, 0.5f, 0.75f, 1 } }, { false, { 0, 0.5f, 0.5f, 1, 0, 1 } }, { false, { 1, 0.25f, 0.5f, 0.2f, 1, 1 } },
    };
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (const Case &c : cases) {
        const int n = (int)(3 * rate);
        Buf l((size_t)n), r((size_t)n), o1 = l, o2 = l, q1 = l, q2 = l;
        uint32_t s = 99;
        for (int i = 0; i < n; i++) {                                              // bursts of tone and noise, then one second of tail
            s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            const double t = i / rate, env = t < 2 ? exp(-fmod(t, 0.5) * 8) : 0;
            l[(size_t)i] = (float)(env * (0.4 * sin(2 * 3.14159265358979 * 220 * t) + 0.2 * ((double)s / 4294967295.0 - 0.5)));
            r[(size_t)i] = (float)(env * (0.3 * sin(2 * 3.14159265358979 * 90 * t) + 0.3 * ((double)(s * 7u) / 4294967295.0 - 0.5)));
        }
        if (c.plate) { RunStereo_kPlate140(c.p, rate, l.data(), r.data(), o1.data(), o2.data(), n); PortPlate(c.p, rate, l, r, q1, q2); }
        else { RunStereo_kWoodRoom(c.p, rate, l.data(), r.data(), o1.data(), o2.data(), n); PortRoom(c.p, rate, l, r, q1, q2); }
        double e = 0, o = 0;
        for (int i = 0; i < n; i++) { e += pow((double)o1[i] - q1[i], 2) + pow((double)o2[i] - q2[i], 2); o += (double)o1[i] * o1[i] + (double)o2[i] * o2[i]; }
        const double db = 10 * log10((e + 1e-300) / (o + 1e-300));
        const bool ok = db < -120 && o > 1e-3;
        if (!ok) fail++;
        printf("%-4s %-9s", ok ? "ok" : "FAIL", c.plate ? "kPlate140" : "kWoodRoom");
        for (float v : c.p) printf(" %.2f", v);
        printf("  %6.0f Hz  residual %7.1f dB\n", rate, db);
    }
    if (fail) printf("%d FAILURE(S)\n", fail); else printf("ALL REVERB PORTS MATCH (limit -120 dB)\n");
    return fail ? 1 : 0;
}
