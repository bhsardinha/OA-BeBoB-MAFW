// OpenAudio Glue - one input channel as the driver runs it from 1.2 on: the chain of GlueProto.h with what a live device needs around it.
//   on / off      a channel that is off, bypassed or has nothing switched on is the input to the bit, delayed like the others (latency()); going
//                 from one to the other fades over 64 samples, once the chain has filled
//   Output        -18 ... 0 dB on every channel, also bypassed ones, gliding over a block
// prepare() copies the designed filters and may allocate: not on the audio thread. Everything after it is safe there.
#pragma once
#include "GlueProto.h"

namespace glue {

struct StripSettings {
    ProtoSettings chain;                                              // with the channel's own settings (ChannelSettings::on included)
    bool bypassAll = false;
    float outputDb = 0;
};

class Strip {
public:
    static const int kDelay = 512, kFade = 64;                        // the longest latency: under 200 samples at 192 kHz, Max
    void prepare(const ProtoPresets *presets, uint32_t seed) { fP = presets; fSeed = seed; fChain.reset(presets, seed); reset(); }
    void reset();                                                     // clean; the next set() applies at once
    void set(const StripSettings &s);
    void setClock(int64_t sample) { fChain.setClock(sample); }
    int latency() const { return fP ? fP->latency() : 0; }
    void process(const float *in, float *out, int frames);
    static void processPair(Strip &a, Strip &b, const float *inA, const float *inB, float *outA, float *outB, int frames, bool linked = true);     // linked: one side-chain; or just two channels at once
    float gainReductionDb() const { return fRun ? fChain.compGainReductionDb() : 0.0f; }
    float variMuGainReductionDb() const { return fRun ? fChain.variMuGainReductionDb() : 0.0f; }
    float hitLiftDb() const { return fRun ? fChain.hitLiftDb() : 0.0f; }
private:
    void begin(int frames);
    inline float finish(float dry, double wet);
    inline float delayed(float x) { fRing[fAt] = x; const float y = fRing[(fAt - fP->latency()) & (kDelay - 1)]; fAt = (fAt + 1) & (kDelay - 1); return y; }
    const ProtoPresets *fP = nullptr;
    ProtoChain fChain;
    uint32_t fSeed = 1;
    bool fWant = false, fRun = false, fSnap = true;                   // the chain is heard; it is running (heard, or fading in or out)
    int fWarm = 0;                                                    // samples until a started chain has filled
    float fMix = 0;                                                   // 0 the delayed input ... 1 the chain
    float fRing[kDelay] = {}; int fAt = 0;
    double fOut = 1, fOutTo = 1, fOutStep = 0;
};

} // namespace glue
