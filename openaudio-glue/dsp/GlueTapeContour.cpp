// OpenAudio Glue - the tape contour (see GlueTapeContour.h).
#include "GlueTapeContour.h"
#include "GlueMatched.h"
#include <initializer_list>

namespace glue {

static void Set(Biquad &f, const BiquadCoeffs &c) { f.b0 = c.b0; f.b1 = c.b1; f.b2 = c.b2; f.a1 = c.a1; f.a2 = c.a2; }

static double BiquadDb(const Biquad &f, double rate, double hz)
{
    BiquadCoeffs c; c.b0 = f.b0; c.b1 = f.b1; c.b2 = f.b2; c.a1 = f.a1; c.a2 = f.a2;
    return SectionDb(c, rate, hz);
}

double TapeContour::responseDb(double hz) const
{
    return BiquadDb(fHp, fRate, hz) + BiquadDb(fBump, fRate, hz) + BiquadDb(fDip, fRate, hz) + BiquadDb(fTop, fRate, hz);
}

void TapeContour::reset(double rate)
{
    fRate = rate;
    for (Biquad *f : { &fHp, &fBump, &fDip, &fTop }) f->clear();
    design();
}

void TapeContour::setSpeed(int ips)
{
    const int s = ips == 15 ? 15 : 30;
    if (s == fIps) return;
    fIps = s;
    design();                                                    // the states are kept: a change while playing does not click much; it is rare
}

void TapeContour::design()
{
    struct Speed { double hpHz, hpQ, bumpHz, bumpDb, bumpQ, dipHz, dipDb, dipQ, topHz, topDb; };
    static const Speed k30 = { 33.0, 0.62, 105.0, 1.9, 0.75, 270.0, -1.4, 1.4, 9000.0, 0.0 };
    static const Speed k15 = { 17.0, 0.62, 52.0, 2.3, 0.75, 145.0, -1.6, 1.4, 9000.0, -0.8 };
    const Speed &s = fIps == 15 ? k15 : k30;
    fHp.highpass(s.hpHz, fRate, s.hpQ);
    Set(fBump, MatchedSection(kSectionPeak, s.bumpHz, s.bumpDb, s.bumpQ, fRate));
    Set(fDip, MatchedSection(kSectionPeak, s.dipHz, s.dipDb, s.dipQ, fRate));
    if (s.topDb != 0.0) Set(fTop, MatchedSection(kSectionHighShelf, s.topHz, s.topDb, 0.707, fRate));
    else { fTop.b0 = 1; fTop.b1 = fTop.b2 = fTop.a1 = fTop.a2 = 0; }
}

} // namespace glue
