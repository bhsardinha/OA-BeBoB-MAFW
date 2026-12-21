/* ========================================
 *  OpenAudio Glue - ports of the kPlate140 and kWoodRoom networks (see AirwindowsVerbs.h for source, commit and rules).
 *  Copyright (c) Airwindows (Chris Johnson), Airwindows uses the MIT license.
 *  Comments of the form "orig: ..." name the original's variable or block.
 * ======================================== */
#include "AirwindowsVerbs.h"
#include <algorithm>
#include <cmath>

namespace glue {

static const double kTwoPi = 6.28318530717958647692;
static const double kGolden = 0.618033988749894848204586;

// Gives each line its part of one block: `size` = the longest delay it can have, plus the sample being written.
static void Carve(std::vector<double> &mem, std::vector<std::pair<VerbLine *, int>> lines)
{
    size_t total = 0;
    for (auto &l : lines) total += (size_t)l.second + 1;
    mem.assign(total, 0.0);
    size_t at = 0;
    for (auto &l : lines) {
        l.first->b = &mem[at];
        l.first->size = l.second + 1;
        l.first->len = l.first->target = l.second;
        l.first->w = 0;
        at += (size_t)l.second + 1;
    }
}

// ---------------------------------------------------------------- kPlate140

static const int kPlateDelay[25] = { 466, 233, 747, 70, 776, 719, 130, 511, 148, 84, 787, 124, 72, 667, 773, 29, 710, 309, 773, 487, 11, 73,
                                     756, 627, 328 };       // orig: delayA...delayY

PlateNetwork::PlateNetwork()
{
    std::vector<std::pair<VerbLine *, int>> lines;
    for (int i = 0; i < 25; i++) { lines.push_back({ &fL[i], kPlateDelay[i] }); lines.push_back({ &fR[i], kPlateDelay[i] }); }
    lines.push_back({ &fSubL, kMaxSubDelay });
    lines.push_back({ &fSubR, kMaxSubDelay });
    Carve(fMem, lines);
    fSubL.len = fSubR.len = 0;
}

void PlateNetwork::reset(uint32_t seed)
{
    std::fill(fMem.begin(), fMem.end(), 0.0);
    fSubTightL = fSubTightR = Sub();
    fVibL = fVibR = Vib();
    fVibR.phase = kTwoPi / 8.0;                                               // orig: vibratoR = M_PI_4
    fLoopL = fLoopR = Loop();
    fUnInL = fUnInR = 0.0;
    fpdL = seed | 1u;
    fpdR = (seed * 2654435761u) | 1u;
}

void PlateNetwork::setParams(const Params &p)
{
    fP = p;
    fSubL.len = fSubR.len = std::min(std::max(p.subDelay, 0), kMaxSubDelay);
}

// orig: "begin SubTight section", one channel: the deep lows.
double PlateNetwork::subTight(Sub &s, double x)
{
    double out = x * 0.00187;
    double scale = 0.5 + fabs(out * 0.5);
    out = s.a + (sin(s.a - out) * scale); s.a = out * scale;
    scale = 0.5 + fabs(out * 0.5);
    out = s.b + (sin(s.b - out) * scale); s.b = out * scale;
    scale = 0.5 + fabs(out * 0.5);
    out = s.c + (sin(s.c - out) * scale); s.c = out * scale;
    out = -out;
    if (out > 0.25) out = 0.25;
    if (out < -0.25) out = -0.25;
    return out * 16.0;
}

// orig: "a delay slot becomes an allpass" and "pitch drift this allpass slot for very subtle motion".
double PlateNetwork::allpass(VerbLine &l, Vib &v, double x, uint32_t fpd)
{
    int r = l.w - l.len;
    if (r < 0) r += l.size;
    const double old = l.b[r];
    const double in = x - (old * kGolden);
    l.b[l.w] = in;
    if (++l.w == l.size) l.w = 0;
    const double out = (in * kGolden) + old;
    const double before = v.a;                                                // orig: vibB
    v.a = out;
    v.phase += fpd * 0.5e-13;
    if (v.phase > kTwoPi) v.phase -= kTwoPi;
    const double quad = sin(v.phase) + 1.0;
    if (quad < 1.0) return out;                                               // orig: both terms of this branch are the newest sample
    return (out * (1.0 - (quad - 1.0))) + (before * (quad - 1.0));
}

static inline void House5(const double in[5], double out[5])
{
    const double s = 2.0 * (in[0] + in[1] + in[2] + in[3] + in[4]);
    for (int i = 0; i < 5; i++) out[i] = 5.0 * in[i] - s;
}

// orig: the "sb" lines (a level-dependent sag) and the "feedblur" lines.
void PlateNetwork::regenerate(Loop &l, const double mix[5])
{
    for (int i = 0; i < 5; i++) {
        double f = mix[i];
        if (fabs(f) < 2000.0) {
            f += (2.0 * f * f) * l.sb[i];
            l.sb[i] += (f - sin(f)) * fP.sbScale;
        }
        l.sb[i] = sin(l.sb[i] * 0.015625) * fP.sbRebound;
        l.fb[i] = (f * (1.0 - fP.blur)) + (l.prev[i] * fP.blur);
        l.prev[i] = f;
    }
}

void PlateNetwork::tick(double inL, double inR, double &outL, double &outR)
{
    double avgL = (inL + fUnInL) * 0.125, avgR = (inR + fUnInR) * 0.125;
    fUnInL = inL; fUnInR = inR;
    const double subL = subTight(fSubTightL, avgL), subR = subTight(fSubTightR, avgR);
    avgL -= subL; avgR -= subR;
    avgL += fSubL.tick(subL) * 2.0;                                           // orig: "VLF predelay"
    avgR += fSubR.tick(subR) * 2.0;

    double l[5], r[5], ml[5], mr[5];
    for (int i = 0; i < 5; i++) {                                             // left by rows (A-E), right by columns (E, J, O, T, Y)
        l[i] = fL[i].tick(avgL + (fLoopL.fb[i] * fP.regen));
        r[i] = fR[i * 5 + 4].tick(avgR + (fLoopR.fb[i] * fP.regen));
    }
    for (int s = 1; s < 4; s++) {
        House5(l, ml); House5(r, mr);
        for (int i = 0; i < 5; i++) { l[i] = fL[s * 5 + i].tick(ml[i]); r[i] = fR[i * 5 + 4 - s].tick(mr[i]); }
    }
    House5(l, ml); House5(r, mr);
    l[0] = allpass(fL[20], fVibL, ml[0], fpdL);
    r[4] = allpass(fR[20], fVibR, mr[4], fpdR);
    for (int i = 1; i < 5; i++) l[i] = fL[20 + i].tick(ml[i]);
    for (int i = 0; i < 4; i++) r[i] = fR[i * 5].tick(mr[i]);

    House5(l, ml); House5(r, mr);
    regenerate(fLoopR, ml);                                                   // orig: feedbackER...YR come from the left, AL...EL from the right
    regenerate(fLoopL, mr);
    outL = (l[0] + l[1] + l[2] + l[3] + l[4]) * 0.0016;
    outR = (r[0] + r[1] + r[2] + r[3] + r[4]) * 0.0016;
}

// ---------------------------------------------------------------- kWoodRoom

static const int kRoomEarly[36] = { 0, 3, 8, 11, 12, 15, 27, 30, 30, 33, 68, 96, 100, 109, 154, 169, 169, 173, 188, 238, 243, 291, 296, 339,
                                    372, 411, 465, 499, 573, 574, 581, 598, 655, 685, 831, 832 };     // orig: early[]
static const int kRoomLate[36] = { 154, 832, 109, 685, 33, 12, 27, 30, 339, 499, 296, 169, 169, 831, 15, 411, 238, 68, 0, 8, 655, 581, 465, 173,
                                   3, 96, 573, 243, 30, 188, 291, 11, 372, 574, 100, 598 };           // orig: d6A...d6ZK
static const int kRoomEarlySlot[9] = { 3, 7, 8, 2, 4, 6, 0, 1, 5 };            // orig: ld3A = early[start+3], ld3B = early[start+7] ...

RoomNetwork::RoomNetwork()
{
    std::vector<std::pair<VerbLine *, int>> lines;
    for (int i = 0; i < 9; i++) { lines.push_back({ &f3L[i], 832 }); lines.push_back({ &f3R[i], 832 }); }
    for (int i = 0; i < 36; i++) { lines.push_back({ &f6L[i], kRoomLate[i] }); lines.push_back({ &f6R[i], kRoomLate[i] }); }
    Carve(fMem, lines);
    setParams(fP);
    reset();
}

void RoomNetwork::setParams(const Params &p)
{
    fP = p;
    const int start = std::min(std::max(p.position, 0), kPositions - 1);
    const double size = std::min(std::max(p.size, 0.1), 1.0);
    for (int i = 0; i < 9; i++) f3L[i].target = f3R[i].target = kRoomEarly[start + kRoomEarlySlot[i]];
    for (int i = 0; i < 36; i++) f6L[i].target = f6R[i].target = (int)lround(kRoomLate[i] * size);
    fGliding = true;
}

void RoomNetwork::reset()
{
    std::fill(fMem.begin(), fMem.end(), 0.0);
    for (int i = 0; i < 9; i++) { f3L[i].len = f3L[i].target; f3R[i].len = f3R[i].target; }
    for (int i = 0; i < 36; i++) { f6L[i].len = f6L[i].target; f6R[i].len = f6R[i].target; }
    for (int i = 0; i < 6; i++) fFbL[i] = fFbR[i] = fPrevL[i] = fPrevR[i] = 0.0;
    fGliding = false;
    fGlideCount = 0;
}

// One sample every 4 ticks: the longest change takes about 0.14 s.
void RoomNetwork::glide()
{
    if (++fGlideCount < 4) return;
    fGlideCount = 0;
    bool moving = false;
    auto step = [&](VerbLine &l) { if (l.len != l.target) { l.len += l.len < l.target ? 1 : -1; moving = true; } };
    for (int i = 0; i < 9; i++) { step(f3L[i]); step(f3R[i]); }
    for (int i = 0; i < 36; i++) { step(f6L[i]); step(f6R[i]); }
    fGliding = moving;
}

static inline void House3(const double in[3], double out[3])
{
    const double s = 2.0 * (in[0] + in[1] + in[2]);
    for (int i = 0; i < 3; i++) out[i] = 3.0 * in[i] - s;
}
static inline void House6(const double in[6], double out[6])
{
    const double s = in[0] + in[1] + in[2] + in[3] + in[4] + in[5];
    for (int i = 0; i < 6; i++) out[i] = 3.0 * in[i] - s;
}

void RoomNetwork::tick(double inL, double inR, double early[2], double tail[2])
{
    if (fGliding) glide();
    // early reflections: left by rows (ABC, DEF, GHI), right by columns (CFI, BEH, ADG)
    double l3[3] = { inL, inL, inL }, r3[3] = { inR, inR, inR }, m3[3];
    for (int s = 0; s < 3; s++) {
        for (int i = 0; i < 3; i++) { l3[i] = f3L[s * 3 + i].tick(l3[i]); r3[i] = f3R[i * 3 + 2 - s].tick(r3[i]); }
        House3(l3, m3); for (int i = 0; i < 3; i++) l3[i] = m3[i];
        House3(r3, m3); for (int i = 0; i < 3; i++) r3[i] = m3[i];
    }
    early[0] = l3[0] * -0.0625;
    early[1] = r3[0] * -0.0625;
    inL -= early[0];
    inR -= early[1];

    double l[6], r[6], m[6];
    for (int i = 0; i < 6; i++) {                                             // orig: a6AL = in + f6BL*reg6n, a6BL = in + f6CL*reg6n ...
        l[i] = inL + (fFbL[(i + 1) % 6] * fP.regen);
        r[i] = inR + (fFbR[(i + 1) % 6] * fP.regen);
    }
    for (int s = 0; s < 6; s++) {                                             // left by rows, right by columns from the last one
        for (int i = 0; i < 6; i++) { l[i] = f6L[s * 6 + i].tick(l[i]); r[i] = f6R[i * 6 + 5 - s].tick(r[i]); }
        House6(l, m); for (int i = 0; i < 6; i++) l[i] = m[i];
        House6(r, m); for (int i = 0; i < 6; i++) r[i] = m[i];
    }
    tail[0] = l[0] * 0.001953125;
    tail[1] = r[0] * 0.001953125;
    for (int i = 0; i < 6; i++) {                                             // orig: f6FR...ZKR come from the left, f6AL...FL from the right
        fFbR[i] = (l[i] * (1.0 - fP.blur)) + (fPrevR[i] * fP.blur); fPrevR[i] = l[i];
        fFbL[i] = (r[i] * (1.0 - fP.blur)) + (fPrevL[i] * fP.blur); fPrevL[i] = r[i];
    }
}

} // namespace glue
