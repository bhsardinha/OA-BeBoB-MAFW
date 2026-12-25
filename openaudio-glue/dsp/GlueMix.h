// OpenAudio Glue - the stereo mix, prototype (docs/GLUE_QUALITY_PLAN_v1.md section 1d; user, 2026-12-22: "a stereo glued mix with pan and
// levels", summing "subtle, like some sort of limiter").
//   tracks (after their strips) -> tape crosstalk -> fader, pan, mute, solo ┐
//   FX returns (stereo)         -> fader, balance, mute ───────────────────┴-> Input -> [ soft limiter -> EQ -> Desk -> bus compressor -> Vari-mu ]
//                                                                                       └────────── oversampled by the Quality ──────────┘
//     -> mixdown tape -> width / mono -> Output -> Limiter (GlueMaster.h) -> meters
// The master section and its meters: user, 2026-12-22 ("a kind of master bus tab with all controls avaliable and possibility to push it up to
// -0.1dBFS with some measurement tools, some limiter that i can control the threshold and some RMS and K-12 scale"). A full rough mix straight
// from Glue, while the DAW records the separate channels. Solo mutes the other tracks; the FX returns stay (solo-safe).
// The limiter is one curve on the clean sum, y = x / sqrt(1 + (0.5 x)^2): what is loud pushes everything else down with it, and it does nearly
// nothing at normal levels. Desk, Vari-mu and Tape are the colour stages of the channels, level-matched, both sides following the louder one.
// Crosstalk is in the mix only: the recorded tracks stay isolated. A muted track still bleeds (the mute is the console's, the bleed the tape's).
#pragma once
#include "GlueBusComp.h"
#include "GlueMaster.h"
#include "GlueProto.h"

namespace glue {

const int kMixTracks = 32, kMixReturns = 6, kMixTracksPerUnit = 16;    // two units: 16 tracks and three stereo returns each
double MixSoftLimit(double x);

struct MixStrip { float levelDb = 0, pan = 0; bool mute = false, solo = false; };    // pan -1 (left) ... +1 (right), constant power: -3 dB in the middle; returns: a balance
const double kMixCompRatio[3] = { 2, 4, 10 }, kMixCompAttackMs[6] = { 0.1, 0.3, 1, 3, 10, 30 }, kMixCompReleaseMs[5] = { 100, 300, 600, 1200, 0 };   // 0: Auto
const double kMixCompKeyHz[5] = { 0, 60, 90, 120, 150 };               // the side-chain's high-pass: the kick stops pumping the mix
struct MixSettings {
    MixStrip track[kMixTracks], fx[kMixReturns];
    bool crosstalk = true;                                             // the driver sets it with the channels' Tape
    bool limiter = true;
    int desk = 0;                                                      // the desk's options, as the channels'
    float inputDb = 0;                                                 // -12 ... +12: how hard the mix goes into the master
    EQBandSetting band[kBandCount] = { { 100, 0 }, { 400, 0 }, { 2500, 0 }, { 8000, 0 } };
    int highpass = 0, lowpass = 0;
    // The bus compressor: an SSL G's own steps. The makeup is what a 0 VU signal loses, as on the channels.
    float compThresholdDb = 0;                                         // 0 = off
    int compRatio = 0, compAttack = 4, compRelease = 4, compKeyHz = 0;  // indices of kMixComp...; 2:1, 10 ms, Auto, no side-chain filter
    float compMix = 1;                                                 // 0 ... 1: parallel; both modes
    int compMode = kCompSsl;                                           // or kCompApi: its own settings, so switching compares two finished ones
    ApiCompSettings api;
    int variMu = 0, tape = 0, ips = 30;
    float width = 1;                                                   // 0 (mono) ... 1.5
    bool mono = false;                                                 // the check button
    float outputDb = 0;                                                // -18 ... +6
    LimiterSettings limiterOut;
};

class MixBus {
public:
    // -40 dB under ~80 Hz (the A800's and A820's limit from 100 Hz up), -50 dB in the mids: design values within it (docs/MIX_SOURCES_v1.md)
    static constexpr double kCrosstalkMid = 0.0031623, kCrosstalkLow = 0.01, kCrosstalkHz = 80.0;
    void reset(const ProtoPresets *presets, uint32_t seed) { reset(presets, seed, MixSettings(fS)); }
    void reset(const ProtoPresets *presets, uint32_t seed, const MixSettings &s);     // starts at these settings: nothing glides in
    void set(const MixSettings &s);
    void setClock(int64_t sample) { fClock = sample; }
    int latency() const { return fP ? fP->latency() + fLimiter.latency() : 0; }       // the limiter looks ahead: the mix comes that much after the channels
    // track[i], fx[2 i], fx[2 i + 1]: `frames` samples each, a null track is silent. Levels and pans glide over the block.
    void process(const float *const *track, int tracks, const float *const *fx, int returns, float *left, float *right, int frames);
    float compGainReductionDb() const { return fMode == kCompApi ? fApi.gainReductionDb() : fComp[0].gainReductionDb(); }
    float variMuGainReductionDb() const { return fVariMu[0].gainReductionDb(); }
    float limiterGainReductionDb() { return fLimiter.gainReductionDb(); }                  // the deepest since the last call
    MasterMeter &meter() { return fMeter; }
private:
    struct Gain2 { double l = 0, r = 0; };
    void bus(double &l, double &r);
    const ProtoPresets *fP = nullptr;
    MixSettings fS;
    bool fSnap = true;
    Gain2 fTrack[kMixTracks], fTrackTo[kMixTracks], fFx[kMixReturns], fFxTo[kMixReturns];
    double fLow[kMixTracks] = {}, fLowA = 0, fOut = 1, fOutTo = 1;
    Oversampler fOs[2];
    Channel9 fDesk[2]; Comp fComp[2]; VariMu fVariMu[2]; ToTape9 fTape[2]; TapeContour fContour[2]; TransportReader fReader[2]; LagLine fLag[2]; double fHeld[2] = {};
    ColourStage fStDesk[2], fStTape[2];
    Transport fTransport;
    int fContourKey = -1;
    double fContourGain = 1, fIn = 1, fInTo = 1, fWidth = 1, fWidthTo = 1, fWet = 1;
    MatchedEQ fEq[2];
    CompVoicing fVoice[2]; int fVoiceAt = 0, fVoiceKey = -1;            // two: the one in use is never written
    OnePoleHighpass fKey[2][2];
    ApiComp fApi; int fMode = kCompSsl;
    Limiter fLimiter; MasterMeter fMeter;
    int64_t fClock = 0;
};

} // namespace glue
