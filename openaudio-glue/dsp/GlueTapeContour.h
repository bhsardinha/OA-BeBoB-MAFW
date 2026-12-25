// OpenAudio Glue - the tape's playback contour per speed (docs/GLUE_QUALITY_PLAN_v1.md "Tape"; user, 2026-12-22: "a toggle next to tape to
// change between 15 and 30 ips"). Linear, after ToTape9 (whose own head bump is off): it depends on the speed, not on how hard the tape is hit.
// Fitted to J. Endino, "Response Curves of Analog Recorders" (endino.com/graphs, 2000-2006): 2-inch 24-track machines aligned on 499 tape at
// 0 VU, curves read off the graphs (approximate):
//   30 ips  Studer A80 Mk II +1.5 dB at ~100 Hz, -2.5 at 40 Hz; A820 +1.4 at ~110 Hz; Otari MTR-90 +1.3 at ~70 Hz, -0.8 at ~200 Hz,
//           -1 at 40 Hz; MX-80 +1.2 at ~130 Hz, -0.7 at ~300 Hz
//   15 ips  the bump an octave lower (Endino: "one octave apart"): A80 +1.8 at ~45-50 Hz; MX-80 +1.6 at ~55 Hz, -1.0 at ~150 Hz; A827
//           -0.3 dB at 4-10 kHz, -0.5 at 20 kHz
// Design: 30 ips a +1.5 dB bump at ~110 Hz, -2 dB at 40 Hz, a dip near 270 Hz; 15 ips a +1.9 dB bump at ~54 Hz, a dip near 145 Hz, a little
// less top.
#pragma once
#include "GlueFilters.h"

namespace glue {

struct TapeContour {
    void reset(double sampleRate);
    void setSpeed(int ips);                                      // 15 or 30
    int speed() const { return fIps; }
    double responseDb(double hz) const;                          // of the four sections, at the current rate
    template <class V> static V Step(TapeContour &a, TapeContour &b, V x);     // GlueStages.h
    double process(double x)
    {
        x = fHp.process(x);
        x = fBump.process(x);
        x = fDip.process(x);
        return fTop.process(x);
    }
private:
    void design();
    double fRate = 48000;
    int fIps = 30;
    Biquad fHp, fBump, fDip, fTop;
};

} // namespace glue
