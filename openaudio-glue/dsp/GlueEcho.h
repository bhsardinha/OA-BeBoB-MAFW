// OpenAudio Glue - the Echo bus: a stereo tape loop in the manner of the Maestro Echoplex (docs/DSP_v1.md "FX buses", "Echo").
// Own code. What it follows:
//   - the transport: S. Arnardottir, J. Abel, J. O. Smith, "A Digital Model of the Echoplex Tape Delay" (AES 125, 2008) measured the delay of a
//     real unit wandering at 2.5, 5 and 26 Hz (pinch wheel and capstan) plus a slow drift; the amplitudes are those R. Russo's "Faust Model of
//     the Echoplex Tape Delay" read from its graphs: 0.75, 0.15 and 0.15 ms, the first two in proportion to the delay;
//   - the feedback goes past 1 ("Repeats ... 0 to 2", same source): the tape's saturation holds the self-oscillation;
//   - moving the delay slides the head: the repeats bend in pitch while it moves.
// The tape's saturation curve is Airwindows' TapeHack (MIT, ../NOTICE.md).
#pragma once
#include "GlueFX.h"
#include "GlueFilters.h"
#include <cstdint>
#include <vector>

namespace glue {

class TapeEcho : public FxEngine {
public:
    TapeEcho();
    void reset(double sampleRate) override;
    void set(const float value[kFxParams]) override;
    void process(const float *inL, const float *inR, float *outL, float *outR, int frames) override;
private:
    void control();                           // every kControl samples: the transport's wobble, parameter smoothing
    double noise();
    static constexpr int kControl = 16;
    std::vector<float> fTape[2];
    unsigned fMask = 0, fWrite = 0;
    double fRate = 48000;
    double fTargetMs = 350, fRepeatsTo = 0.4, fToneTo = 0.55, fWobbleTo = 0.25;
    double fDelay = 0, fRepeats = 0, fTone = 0, fWobble = 0;       // fDelay in samples, on its way to the target
    double fGlide = 0, fMod = 0, fModStep = 0;
    double fPhase[3] = {}, fRandom[3] = {}, fDrift = 0;
    double fToneSet = -1;
    uint32_t fSeed = 1;
    int fCount = 0;
    Biquad fHead[2];                          // playback: the highs each pass loses
    OnePoleHighpass fLow[2];                  // and the lows (80 Hz, gentle: each pass a little thinner)
};

} // namespace glue
