/* ========================================
 *  OpenAudio Glue - ports of the reverb networks of two Airwindows plug-ins.
 *  kPlate140, kWoodRoom: Copyright (c) Airwindows (Chris Johnson), Airwindows uses the MIT license.
 *  Source: github.com/airwindows/airwindows @ dfa54018e788fd67b8e57ae6c8012a05f1f086a6 (2026-10-24),
 *  plugins/MacVST/<name>/source/<name>Proc.cpp, processReplacing (the float path). Licence text: ../NOTICE.md.
 *
 *  Both are delay lines mixed by Householder matrices: left and right go through the same grid of delays, one by rows and the other by
 *  columns, and feed back into each other. What is ported is that network, one tick per sample at its own (undersampled) rate: everything
 *  the originals do between reading and writing their "bez" resampler. Glue brings its own resampling, pre-delay and tone filters
 *  (GlueFX.cpp), because the originals' leave images above the network's Nyquist (docs/DSP_v1.md "FX buses"). tools/port-diff puts the
 *  originals' resampling around these networks and compares both outputs with the plug-ins.
 *
 *  Written as loops over the grid instead of the originals' one variable per line; the arithmetic is the same: 3a - 2(b+c+d+e) is computed
 *  as 5a - 2*sum, 2a - (b+...+f) as 3a - sum, a - 2(b+c) as 3a - 2*sum.
 *
 *  One slip of the original is fixed: kWoodRoomProc.cpp, right channel, after the a6ZGR line, advances c6ZBR a second time where c6ZAR is
 *  meant. There the right side's ZA line has no delay and its ZB line always reads empty slots (one path of 36 is silent). Here both
 *  sides run the whole grid; tools/port-diff reproduces the slip to compare the rest.
 * ======================================== */
#pragma once
#include <cstdint>
#include <vector>

namespace glue {

// One delay line: the value written `len` ticks ago. The length can glide one sample at a time.
struct VerbLine {
    double *b = nullptr;
    int size = 0, len = 0, target = 0, w = 0;
    inline double tick(double x)
    {
        b[w] = x;
        int r = w - len;
        if (r < 0) r += size;
        if (++w == size) w = 0;
        return b[r];
    }
};

// kPlate140: 5 stages of 5x5, 3125 echoes per pass; "sagging" feedback and a slow pitch drift in one allpass per side.
class PlateNetwork {
public:
    static constexpr int kMaxSubDelay = 16000;         // orig: vlfpredelay
    struct Params {
        double regen = 0.00027;                    // feedback; 1/3125 = 0.00032 would never decay
        double blur = 0.25;                        // orig: (1-B)*0.5, averages neighbouring samples in the loop: the highs decay faster
        double sbScale = -1.25e-8, sbRebound = 45.664;    // orig: the level-dependent term, from B
        int subDelay = 0;                          // how much later the deep lows arrive, in ticks (orig: vlfpredelay*derez)
    };
    PlateNetwork();
    void reset(uint32_t seed);
    void setParams(const Params &p);
    void tick(double inL, double inR, double &outL, double &outR);
    uint32_t fpdL = 17, fpdR = 17;                 // the pitch drift's random source; the caller advances it (orig: the dither's)
private:
    struct Sub { double a = 0, b = 0, c = 0; };
    struct Vib { double phase = 0, a = 0; };
    struct Loop { double fb[5] = {}, prev[5] = {}, sb[5] = {}; };
    static double subTight(Sub &s, double x);
    static double allpass(VerbLine &l, Vib &v, double x, uint32_t fpd);
    void regenerate(Loop &l, const double mix[5]);
    Params fP;
    std::vector<double> fMem;
    VerbLine fL[25], fR[25], fSubL, fSubR;         // A..Y by index; U (20) is the allpass
    Sub fSubTightL, fSubTightR;
    Vib fVibL, fVibR;
    Loop fLoopL, fLoopR;
    double fUnInL = 0, fUnInR = 0;
};

// kWoodRoom: a 3x3 early-reflection network in front of 6 stages of 6x6 (46656 echoes per pass).
class RoomNetwork {
public:
    static constexpr int kPositions = 28;              // orig: start = (int)(E*27.0)
    struct Params {
        double regen = 0.0009;                     // feedback; 1/729 = 0.00137 would never decay
        double blur = 0.0;                         // Glue's: averages neighbouring samples in the loop, 0 = the original (no damping)
        double size = 1.0;                         // Glue's: scales the 36 late delays, 1 = the original
        int position = 20;                         // which early delays are used: later and wider apart as it grows
    };
    RoomNetwork();
    void reset();                                  // clears, and takes the parameters' delays at once
    void setParams(const Params &p);               // delays glide to the new values
    // early: the reflections alone; tail: the late network (orig: before its filter)
    void tick(double inL, double inR, double early[2], double tail[2]);
private:
    void glide();
    Params fP;
    std::vector<double> fMem;
    VerbLine f3L[9], f3R[9], f6L[36], f6R[36];
    double fFbL[6] = {}, fFbR[6] = {}, fPrevL[6] = {}, fPrevR[6] = {};
    bool fGliding = false;
    int fGlideCount = 0;
};

} // namespace glue
