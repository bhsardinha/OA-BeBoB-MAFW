// OpenAudio Glue - the 1.2 channel chain, prototype (docs/GLUE_QUALITY_PLAN_v1.md, step 1). Used by tools/glue-quality (the tables) and
// tools/glue-listen (listening); the driver still runs ChannelChain (Glue.h) until step 2.
//   Transformer -> [ Tube (triode) -> Vari-mu -> HP/LP + EQ -> Compressor -> Desk ] -> Tape -> tape contour
//                  └─ oversampled by the Quality: Live 1x, Studio >= 88.2 kHz, Max >= 176.4 kHz ─┘
// Gain structure ("Gain structure", user 2026-12-22): Transformer, Tube, Desk and Tape are matched at every level (GlueLevelMatch.h);
// Vari-mu keeps the average level (GlueVariMu.h); the compressor is made up at 0 VU; the tape contour keeps the K-weighted loudness of pink noise.
// The EQ and HP/LP are not compensated: a boost is louder, a cut quieter (user, 2026-12-22). Tape runs on the unit's shared transport
// (GlueTransport.h): every channel, also one without tape, waits the same. Drive is an input boost for the four colour stages only (user, 2026-12-22), for sources that are too cold: Transformer, Tube, Desk and Tape see the hotter signal, the
// EQ, Vari-mu and compressor stay at the recorded level, and the boost is put back once after the chain, so it comes out louder (as in 1.1).
// `match = false` gives the 1.1 behaviour for comparison: stages matched at 0 VU only, no loudness matching.
#pragma once
#include "Glue.h"
#include "GlueLevelMatch.h"
#include "GlueMatched.h"
#include "GlueOversample.h"
#include "GlueStages.h"
#include "GlueTapeContour.h"
#include "GlueTransport.h"
#include "GlueTriode.h"
#include "GlueVariMu.h"

namespace glue {

struct ProtoSettings {
    int quality = kQualityStudio;
    int transformer = 0, tube = 0, variMu = 0, desk = 0, tape = 0;   // levels; the desk's are its seven options
    int ips = 30;
    float driveDb = 0;
    bool match = true;
    ChannelSettings channel;                                          // threshold, source, EQ bands, HP/LP (Glue.h)
};

// What a base rate and a Quality need, measured once (not on the audio thread): the oversampler's design and every colour option's gain curve.
class ProtoPresets {
public:
    static const double kTriodeDrive[4];                              // Soft ... Full: the gain into the triode (THD 3 / 8 / 15 / 25 % at 0 dBFS)
    void build(double baseRate, int quality);
    double baseRate() const { return fBase; }
    int quality() const { return fQuality; }
    int factor() const { return fFactor; }
    int latency() const { return fLatency; }                          // base-rate samples, the same whatever is on: oversampler, stage lags, transport
    int oversamplerLatency() const { return fOsLatency; }
    int lagWhole() const { return fLagWhole; }                        // the delay line after the desk, inner samples (GlueStages.h)
    const LagTaps *lagTaps(int desk) const { return desk > 0 && desk < kDeskOptionCount && fLagOn[desk] ? &fLag[desk] : nullptr; }
    const Oversampler &oversampler() const { return fOs; }            // designed: the chains copy it, they never design one themselves
    const GainCurve &curve(int stage, int option) const { return fCurve[stage][option]; }   // stage: kStageTransformer, kStageTube, kStageDesk, kStageTape
private:
    double fBase = 0;
    int fQuality = 0, fFactor = 1, fLatency = 0, fOsLatency = 0;
    int fLagWhole = 0;
    LagTaps fLag[kDeskOptionCount];
    bool fLagOn[kDeskOptionCount] = {};
    Oversampler fOs;
    GainCurve fCurve[kStageCount][kMaxStageOptions];
};

// A colour stage's gain staging: into its curve, and its level matching after it.
struct ColourStage {
    bool on = false;
    double in = 1, out = 1;                                           // into the stage, and after it (the preset's drive and Drive taken back)
    LevelMatch match;
    double fixed = 1;                                                 // match off: the 1.1 level-matching at 0 VU
    bool dynamic = true;
    template <class F> inline double run(double x, F &&stage)
    {
        const double u = x * in;
        if (dynamic) { match.follow(u); return match.apply(stage(u)) * out; }
        return stage(u) * fixed * out;
    }
    // One channel or two through a stage S (GlueStages.h).
    template <class V, class S> static inline V Run(ColourStage &sa, ColourStage &sb, S &a, S &b, V x)
    {
        const V u = x * V::get(sa.in, sb.in), out = V::get(sa.out, sb.out);
        if (!sa.dynamic) return S::Step(a, b, u) * V::get(sa.fixed, sb.fixed) * out;
        LevelMatch::Follow(sa.match, sb.match, u);
        return LevelMatch::Apply(sa.match, sb.match, S::Step(a, b, u)) * out;
    }
    template <class S> static inline V1 One(ColourStage &s, S &a, V1 x) { return s.on ? Run(s, s, a, a, x) : x; }
    template <class S> static inline V2 Two(ColourStage &sa, ColourStage &sb, S &a, S &b, V2 x)
    {
        if (!sa.on && !sb.on) return x;
        if (sa.on && sb.on && sa.dynamic == sb.dynamic && S::Same(a, b)) return Run(sa, sb, a, b, x);
        return V2::of(One(sa, a, V1(x.lo())).v, One(sb, b, V1(x.hi())).v);
    }
    // Both sides of a stereo bus follow the louder one, so the image stays.
    template <class S> static inline V2 Linked(ColourStage &sa, ColourStage &sb, S &a, S &b, V2 x)
    {
        const V2 u = x * V2::get(sa.in, sb.in), m = Abs(u), top = Max(m, V2(_mm_shuffle_pd(m.v, m.v, 1)));
        LevelMatch::Follow(sa.match, sb.match, top);
        return LevelMatch::Apply(sa.match, sb.match, S::Step(a, b, u)) * V2::get(sa.out, sb.out);
    }
};
// A biquad whose coefficients glide in a straight line to new ones. Stable coefficients form a triangle in (a1, a2), so every point between two
// stable filters is stable. Off is the identity filter, so switching on and off glides too.
class GlideBiquad {
public:
    void clear() { fF.clear(); }
    void to(const Biquad &target, int samples)                        // samples 0: at once
    {
        fTo = target;
        fLeft = samples;
        if (samples <= 0) { const double z1 = fF.z1, z2 = fF.z2; fF = fTo; fF.z1 = z1; fF.z2 = z2; }
        else { const double k = 1.0 / samples; fD[0] = (fTo.b0 - fF.b0) * k; fD[1] = (fTo.b1 - fF.b1) * k; fD[2] = (fTo.b2 - fF.b2) * k; fD[3] = (fTo.a1 - fF.a1) * k; fD[4] = (fTo.a2 - fF.a2) * k; }
        fOn = fLeft > 0 || !identity();
        if (!fOn) fF.clear();
    }
    bool on() const { return fOn; }
    inline double process(double x)
    {
        if (fLeft > 0) {
            fF.b0 += fD[0]; fF.b1 += fD[1]; fF.b2 += fD[2]; fF.a1 += fD[3]; fF.a2 += fD[4];
            if (--fLeft == 0) to(fTo, 0);
        }
        return fF.process(x);
    }
    static inline V2 Two(GlideBiquad &a, GlideBiquad &b, V2 x)
    {
        if (!a.fOn && !b.fOn) return x;
        if (a.fLeft > 0 || b.fLeft > 0) return V2::of(a.fOn ? a.process(x.lo()) : x.lo(), b.fOn ? b.process(x.hi()) : x.hi());
        return BiquadStep(a.fF, b.fF, x);                              // one that is off is the identity, at rest: its side comes through as it is
    }
private:
    bool identity() const { return fTo.b0 == 1 && fTo.b1 == 0 && fTo.b2 == 0 && fTo.a1 == 0 && fTo.a2 == 0; }
    Biquad fF, fTo;
    double fD[5] = {};
    int fLeft = 0;
    bool fOn = false;
};
// Four matched bands (GlueMatched.h) and HP/LP 24 dB/octave, at the rate it runs at. Changes glide over kGlideMs.
class MatchedEQ {
public:
    static constexpr double kGlideMs = 12.0;
    void clear() { for (GlideBiquad &s : fS) s.clear(); fSnap = true; }   // the next set() applies at once
    void set(const EQBandSetting *band, int highpass, int lowpass, double rate);   // works only on what changed
    inline double process(double x)
    {
        for (GlideBiquad &s : fS) if (s.on()) x = s.process(x);
        return x;
    }
    static inline V2 Two(MatchedEQ &a, MatchedEQ &b, V2 x) { for (int i = 0; i < kBand + kBandCount; i++) x = GlideBiquad::Two(a.fS[i], b.fS[i], x); return x; }
private:
    static const int kHp = 0, kLp = 2, kBand = 4;                     // two sections each, then the bands
    GlideBiquad fS[kBand + kBandCount];
    EQBandSetting fIs[kBandCount] = { { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 } };
    int fIsHp = 0, fIsLp = 0;
    double fRate = 0;
    bool fSnap = true;
};
ToTape9::Params ProtoTapeParams(int level, bool ownFlutter);          // the bump is the contour's, the flutter the transport's (ownFlutter: 1.1's)

class ProtoChain {
public:
    void reset(const ProtoPresets *presets, uint32_t seed) { reset(presets, seed, ProtoSettings(fS)); }
    void reset(const ProtoPresets *presets, uint32_t seed, const ProtoSettings &s);
    void set(const ProtoSettings &s);
    void setClock(int64_t sample) { fClock = sample; }                // the unit's sample time: the same on every channel, so the tape moves as one
    double process(double x);
    void process(const float *in, float *out, int frames) { for (int i = 0; i < frames; i++) out[i] = (float)process(in[i]); }
    static void processPair(ProtoChain &a, ProtoChain &b, double &xa, double &xb, bool linked = true);   // two channels in step; linked: one side-chain for the compressor and one for Vari-mu
    static bool Idle(const ProtoSettings &s);                                            // nothing switched on: the driver passes the input on, to the bit
    float hitLiftDb() const { return fComp.hitLiftDb(); }
    float compGainReductionDb() const { return fComp.gainReductionDb(); }
    float variMuGainReductionDb() const { return fVariMu.gainReductionDb(); }
    double contourLoudnessDb() const { return fContourGainDb; }
private:
    void stageSetup(ColourStage &st, int stage, int option, double presetDrive);
    void stageGains();                                                // from fDrive: into the stages and back
    inline void glide() { if (fDrive != fDriveTo) driveStep(); }
    void driveStep();
    double inner(double x);
    double tail(double x);
    const ProtoPresets *fP = nullptr;
    ProtoSettings fS;
    uint32_t fSeed = 1;
    double fPresetDrive[kStageCount] = { 1, 1, 1, 1 }, fDriveTo = 1;
    int fContourIps = 0;
    bool fSnap = true;
    double fDrive = 1, fPost = 1;                                     // fPost: Drive put back once after the chain
    Oversampler fOs;
    Transformer fTr; Triode fTube; VariMu fVariMu; Channel9 fDesk; ToTape9 fTape; TapeContour fContour; Comp fComp;
    ColourStage fStTr, fStTube, fStDesk, fStTape;
    MatchedEQ fEq;
    LagLine fLag; double fHeld = 0;                                   // each stage's own lag taken out: the desk's, and the tape's one sample
    TransportReader fReader; Transport fTransport; int64_t fClock = 0;
    double fContourGain = 1, fContourGainDb = 0;
};

} // namespace glue
