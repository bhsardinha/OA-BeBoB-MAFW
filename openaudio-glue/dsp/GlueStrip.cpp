// OpenAudio Glue - one input channel as the driver runs it (see GlueStrip.h).
#include "GlueStrip.h"
#include <cmath>

namespace glue {

void Strip::reset()
{
    fRun = fWant = false; fSnap = true;
    fWarm = 0; fMix = 0; fAt = 0;
    for (float &v : fRing) v = 0;
}

void Strip::set(const StripSettings &s)
{
    fWant = s.chain.channel.on && !s.bypassAll && !ProtoChain::Idle(s.chain);
    if (fRun) fChain.set(s.chain);
    else if (fWant) {
        fChain.reset(fP, fSeed, s.chain);                             // from a clean state, with these settings
        fRun = true;
        fWarm = fSnap ? 0 : fP->latency();
        fMix = fSnap ? 1.0f : 0.0f;
    }
    fOutTo = pow(10.0, (s.outputDb > 0 ? 0.0 : (s.outputDb < kOutputMinDb ? (double)kOutputMinDb : (double)s.outputDb)) / 20.0);    // exactly 1 at 0 dB
    if (fSnap) fOut = fOutTo;
    fSnap = false;
}

void Strip::begin(int frames) { fOutStep = frames > 0 ? (fOutTo - fOut) / frames : 0; }

inline float Strip::finish(float dry, double wet)
{
    if (fRun) {
        if (fWarm > 0) fWarm--;
        else if (fWant ? fMix < 1.0f : true) { fMix += fWant ? 1.0f / kFade : -1.0f / kFade; if (fMix >= 1.0f) fMix = 1.0f; else if (fMix <= 0.0f) { fMix = 0; fRun = fWant; } }
    }
    const double y = (fMix == 0.0f ? (double)dry : (fMix == 1.0f ? wet : dry + (wet - dry) * fMix)) * fOut;
    fOut += fOutStep;
    return (float)y;
}

void Strip::process(const float *in, float *out, int frames)
{
    if (!fP) { for (int n = 0; n < frames; n++) out[n] = 0; return; }
    begin(frames);
    for (int n = 0; n < frames; n++) { const float x = in[n], d = delayed(x); out[n] = finish(d, fRun ? fChain.process(x) : 0.0); }
    fOut = fOutTo;
}

void Strip::processPair(Strip &a, Strip &b, const float *inA, const float *inB, float *outA, float *outB, int frames, bool linked)
{
    if (!a.fP || !b.fP) { a.process(inA, outA, frames); b.process(inB, outB, frames); return; }
    a.begin(frames); b.begin(frames);
    for (int n = 0; n < frames; n++) {
        const float xa = inA[n], xb = inB[n], da = a.delayed(xa), db = b.delayed(xb);
        double wa = xa, wb = xb;
        if (a.fRun && b.fRun) ProtoChain::processPair(a.fChain, b.fChain, wa, wb, linked);
        else { if (a.fRun) wa = a.fChain.process(xa); if (b.fRun) wb = b.fChain.process(xb); }
        outA[n] = a.finish(da, wa); outB[n] = b.finish(db, wb);
    }
    a.fOut = a.fOutTo; b.fOut = b.fOutTo;
}

} // namespace glue
