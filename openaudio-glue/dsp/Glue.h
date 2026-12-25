// OpenAudio Glue - public interface of the per-channel chain (docs/DSP_v1.md).
// Order: Transformer -> Tube -> EQ -> Compressor -> Desk colour -> Tape. No allocation and no locks in process();
// settings are applied by the caller on the audio thread between blocks.
#pragma once
#include <cstdint>
#include "AirwindowsMono.h"
#include "GlueTransformer.h"
#include "GlueEQ.h"
#include "GlueComp.h"
#include "GlueFX.h"

namespace glue {

enum Stage { kStageTransformer, kStageTube, kStageDesk, kStageTape, kStageCount };
// Options per stage. Transformer, Tube, Tape: Off / Soft / Medium / High / Full. Desk (user, 2026-10-28): Off, then Medium
// and High for each of Channel9's Neve, API and SSL types.
enum Level { kLevelOff, kLevelSoft, kLevelMedium, kLevelHigh, kLevelFull, kLevelCount };
enum DeskOption { kDeskOff, kDeskNeveMedium, kDeskNeveHigh, kDeskAPIMedium, kDeskAPIHigh, kDeskSSLMedium, kDeskSSLHigh,
                  kDeskOptionCount };
const int kMaxStageOptions = kDeskOptionCount;

const char *StageName(int stage);
int StageOptionCount(int stage);                       // including Off (option 0)
const char *StageOptionName(int stage, int option);

// Operating level (user, 2026-12-17): 0 VU = -18 dBFS. Every colour stage starts to saturate and compress around it and reaches its
// maximum at 0 dBFS (the targets: docs/DSP_v1.md "Colour v3"); presets are level-matched at 0 VU.
const double kZeroVUDb = -18.0;
const float kDriveMaxDb = 18.0f, kOutputMinDb = -18.0f, kOutputDefaultDb = 0.0f;

struct GlobalSettings {                       // one per unit; level[s] is an option index of stage s
    uint8_t level[kStageCount] = { kLevelOff, kLevelOff, kLevelOff, kLevelOff };
    float driveDb = 0.0f;                     // Drive: 0...+18 dB more into the colour stages, like hotter console gain. It is not taken back, so
                                              // the saturation ceiling stays put (user, 2026-12-17; v2 took it back). The EQ and the compressor's
                                              // threshold don't see it. No effect while every stage is Off.
    float outputDb = kOutputDefaultDb;        // Output: -18...0 dB after the last stage, on every channel (switched off and bypassed ones too):
                                              // the converter's reference level, how loud the result lands in the DAW (user, 2026-12-17)
};

const float kSendOffDb = -48.0f, kSendMaxDb = 6.0f;      // the knob's bottom (off) and top
const float kSendFirstDb = -12.0f;                       // a send's level the first time it is switched on (user, 2026-12-17)

struct ChannelSettings {                      // one per input channel
    bool on = true;                           // off = exact pass-through, no DSP at all (user, 2026-10-28: saves processing)
    float thresholdDb = 0.0f;                 // 0 = compressor off
    uint8_t source = kSourceGeneral;          // compressor voicing (CompSource)
    bool linkNext = false;                    // on the first channel of a pair (1, 3, 5 ...): the next one follows it (stereo link;
                                              // the driver copies these settings to it and processes the pair with processPair)
    uint8_t highpass = 0, lowpass = 0;        // the EQ's filters, positions of kEQFilterHz: 0 = Off
    float sendDb[kFxCount] = { kSendFirstDb, kSendFirstDb, kSendFirstDb };     // the FX sends' levels, one per FxKind, up to +6 dB (the driver mixes
                                              // them; the chain doesn't use them). Kept while a send is off, so switching it on returns to it
    uint8_t sendOn = 0;                       // which sends are on, one bit per FxKind
    bool echoLofi = true;                     // the Echo send through a 4 kHz low-pass (user, 2026-12-18: lo-fi by default, off for brighter sources)
    EQBandSetting band[kBandCount] = { { 100.0f, 0.0f }, { 400.0f, 0.0f }, { 2500.0f, 0.0f }, { 8000.0f, 0.0f } };
};

// The preset tables (GluePresets.cpp) and the gains that keep a 0 VU (-18 dBFS) 1 kHz sine at the same level for every
// preset. calibrate() runs each stage offline (about 18 x 0.6 s of audio); call it off the audio thread when the
// sample rate changes, then hand the result to the chains.
class Presets {
public:
    void calibrate(double sampleRate);
    double sampleRate() const { return fRate; }
    double norm(int stage, int level) const { return fNorm[stage][level]; }        // after the stage (its own drive included)
    // Delay compensation (user, 2026-10-28: "delay compensation in bypassed channels to avoid phase issues"). delay() = a stage's
    // phase delay in samples at 1 kHz, -18 dBFS (measured by calibrate()); chainLatency() = the active stages' sum, rounded to whole
    // samples (negative when the chain leads in phase); maxLatency() = the largest chainLatency() of any combination, at least 0
    // (all stages off is one of them). Every channel is delayed up to maxLatency(), so
    // processed, switched-off and bypassed channels stay aligned and the device's latency is one constant per rate.
    double delay(int stage, int level) const { return fDelay[stage][level]; }
    int chainLatency(const uint8_t level[kStageCount]) const;
    int maxLatency() const { return fMaxLatency; }
private:
    double fRate = 0;
    double fDelay[kStageCount][kMaxStageOptions] = {};
    int fMaxLatency = 0;
    double fNorm[kStageCount][kMaxStageOptions] = {};
};

// Values each stage gets for a level (exposed for calibration, tests and docs).
struct StagePreset {
    double drive;                             // gain into the stage: places its curve so the maximum falls at 0 dBFS
    double cornerHz;                          // transformer: the corner its flux follows
    double tubeA, tubeB;                      // Tube2 Input, Tube
    int deskType; double deskDrive;           // Channel9 type, Drive
    ToTape9::Params tape;                     // ToTape9 A..I
};
StagePreset GetStagePreset(int stage, int level);

class ChannelChain {
public:
    void reset(const Presets *presets, uint32_t seed);    // presets->sampleRate() is the rate; resets all state
    void setGlobal(const GlobalSettings &g);
    void setChannel(const ChannelSettings &c);
    void process(const float *in, float *out, int frames);   // in == out is allowed; output delayed to presets->maxLatency()
    // A stereo-linked pair: every stage per side, the compressor linked (Comp::processLinked). Same result as process() on each
    // side when the pair cannot be linked (one side bypassed or switched off).
    static void processPair(ChannelChain &a, ChannelChain &b, const float *inA, const float *inB, float *outA, float *outB, int frames);
    void setBypassAll(bool on) { fBypassAll = on; }           // the unit's bypass: pass-through, still delay-compensated
    int compensationDelay() const { return fCompDelay; }      // samples added after the chain (0..maxLatency)
    float gainReductionDb() const { return fComp.gainReductionDb(); }
    float hitLiftDb() const { return fComp.hitLiftDb(); }
    bool bypassed() const;                                    // nothing would change the signal
private:
    double runStage(int stage, double x);
    void resetState();                        // every stage, the EQ and the compressor from clean state
    inline double step(double x);
    inline double pre(double x);              // transformer, tube, EQ
    inline double post(double x);             // desk, tape
    bool anyStage() const;
    void begin(int frames);                   // per block: EQ smoothing, the compensation delay, the Drive and Output ramps
    void end();                               // the ramps land exactly on their targets
    inline float finish(double x);            // the output gain and the compensation delay
    void body(const float *in, float *out, int frames);
    const Presets *fPresets = nullptr;
    uint32_t fSeed = 1;
    bool fOn = true;
    bool fBypassAll = false;
    double fDriveTarget = 1.0, fDrive = 1.0, fDriveStep = 0.0;    // GlobalSettings::driveDb as a gain, ramped over a block
    double fOutput = 1.0;                                           // GlobalSettings::outputDb as a gain
    double fPostTarget = 1.0, fPost = 1.0, fPostStep = 0.0;        // the gain after the chain: Output, and Drive while a stage is on
    bool fSnapGains = true;                                         // the first block after a reset starts on the targets
    uint8_t fLevel[kStageCount] = {};
    static const int kMaxCompDelay = 32;
    float fDelayLine[kMaxCompDelay] = {};                    // compensation delay (a ring of the last kMaxCompDelay samples)
    int fDelayPos = 0, fCompDelay = 0;
    void updateCompDelay();
    inline float delayed(float x);
    StagePreset fPreset[kStageCount] = {};
    Transformer fTransformer;
    Tube2 fTube;
    Channel9 fDesk;
    ToTape9 fTape;
    EQ fEQ;
    Comp fComp;
};

} // namespace glue
