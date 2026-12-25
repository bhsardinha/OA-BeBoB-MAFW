// OpenAudio Glue - one tape transport for every channel (docs/GLUE_QUALITY_PLAN_v1.md section 1d; user, 2026-12-22: "shared transport
// everywhere"). The tape's timing error is a function of the sample time only, so every channel that asks for the same time gets the same
// answer: the tracks drift together and the phase between microphones never moves. It replaces ToTape9's own flutter, random per channel.
//   amount   0.04 % weighted peak at 15 and at 30 ips: Studer A800, DIN 45507 (docs/MIX_SOURCES_v1.md)
//   spectrum design values (no published spectrum found): two slow wows (1.03 and 1.71 Hz) with 20 % each, the capstan's once-per-turn and
//            twice-per-turn with 35 and 25 %. Capstan: 6 2/3 and 13 1/3 Hz, which the A80 manual adjusts at 7.5 ips, scaled with the speed (inferred).
//   weighting the DIN curve's values at those frequencies are quoted from memory: unverified, check against IEC 386.
#pragma once
#include <cmath>
#include <emmintrin.h>
#include <cstdint>
#include <vector>

namespace glue {

enum TransportMachine { kTransportMultitrack, kTransportMixdown };   // two machines: the same amount, other phases

class Transport {
public:
    static constexpr double kWeightedPeak = 0.0004;              // 0.04 %
    static const int kParts = 4;
    void setup(double sampleRate, int ips, int machine);
    double at(int64_t sample) const;                             // the timing error in samples
    double offset(int64_t sample);                               // the same, computed every kStep samples and interpolated between
    double weightedPeak() const { return fWeighted; }            // of the speed error, every part at its worst at once
    double maxOffset() const { return fMax; }                    // samples
    static double MaxSeconds();                                  // over both speeds
private:
    static const int kStep = 32;
    double fRate = 48000, fWeighted = 0, fMax = 0;
    double fW[kParts] = {}, fA[kParts] = {}, fP[kParts] = {};
    int64_t fSegment = INT64_MIN;
    double fFrom = 0, fTo = 0;
};

// Reads a channel a constant latency back, plus the transport's offset: 16-point windowed sinc. With no offset it is an exact delay.
class TransportReader {
public:
    static const int kTaps = 16, kPhases = 512;
    static int Latency(double sampleRate) { return kTaps / 2 + (int)ceil(Transport::MaxSeconds() * sampleRate) + 1; }
    void reset(double sampleRate);
    int latency() const { return fLatency; }
    inline double process(double x) { push(x); return fRing[(fAt - fLatency) & kMask]; }
    inline double process(double x, double offset)
    {
        push(x);
        const double back = fLatency + offset;
        const int whole = (int)back;
        const double ph = (back - whole) * kPhases;
        const int p = (int)ph;
        const double f = ph - p;
        const double *c0 = fTable + p * kTaps, *c1 = c0 + kTaps;
        const double *r = fRing + kMask + 1 + ((fAt - whole + kTaps / 2 - 1) & kMask);      // newest first, going back; the ring is written twice
        const __m128d vf = _mm_set1_pd(f);
        __m128d s0 = _mm_setzero_pd(), s1 = s0;
        for (int i = 0; i < kTaps; i += 4) {
            const __m128d a0 = _mm_loadu_pd(c0 + i), a1 = _mm_loadu_pd(c0 + i + 2), r0 = _mm_loadu_pd(r - i - 1), r1 = _mm_loadu_pd(r - i - 3);
            const __m128d k0 = _mm_add_pd(a0, _mm_mul_pd(_mm_sub_pd(_mm_loadu_pd(c1 + i), a0), vf)), k1 = _mm_add_pd(a1, _mm_mul_pd(_mm_sub_pd(_mm_loadu_pd(c1 + i + 2), a1), vf));
            s0 = _mm_add_pd(s0, _mm_mul_pd(k0, _mm_shuffle_pd(r0, r0, 1)));
            s1 = _mm_add_pd(s1, _mm_mul_pd(k1, _mm_shuffle_pd(r1, r1, 1)));
        }
        s0 = _mm_add_pd(s0, s1);
        return _mm_cvtsd_f64(_mm_add_sd(s0, _mm_unpackhi_pd(s0, s0)));
    }
private:
    static const int kMask = 63;
    static const double *Table();
    inline void push(double x) { fAt = (fAt + 1) & kMask; fRing[fAt] = fRing[fAt + kMask + 1] = x; }
    const double *fTable = nullptr;
    double fRing[2 * (kMask + 1)] = {};
    int fAt = 0, fLatency = 0;
};

} // namespace glue
