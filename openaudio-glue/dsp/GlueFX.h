// OpenAudio Glue - the three FX buses (user, 2026-12-17): Plate, Echo, Room. Each is a stereo send effect, fully wet, with four parameters;
// the channels' sends feed it and its return is a pair of extra channels of the Glue device. docs/DSP_v1.md "FX buses".
//   Plate  Airwindows' kPlate140 network (AirwindowsVerbs.h) with a pre-delay and a low cut in front
//   Echo   an Echoplex-style tape loop (GlueEcho.h)
//   Room   Airwindows' kWoodRoom network
// No added latency: a bus runs in the same block as the sends. No allocation and no locks after construction. A bus that is fed silence
// and has died away sleeps: exact zeros, no work.
#pragma once
#include <memory>

namespace glue {

enum FxKind { kFxPlate, kFxEcho, kFxRoom, kFxCount };
const int kFxParams = 4;

struct FxParamInfo { const char *name, *unit; float min, max, def; bool log; };     // the app's GlueFxOptions mirrors this table
const char *FxName(int kind);
const FxParamInfo &FxParam(int kind, int index);
float ClampFxParam(int kind, int index, double value);

struct FxSettings {                           // in the parameters' own units
    float value[kFxCount][kFxParams];
    FxSettings();                             // the defaults
};

class FxEngine {                              // one effect; processes whole blocks, the result does not depend on the block size
public:
    virtual ~FxEngine() {}
    virtual void reset(double sampleRate) = 0;             // clears, and jumps to the current parameters
    virtual void set(const float value[kFxParams]) = 0;    // glides there, no clicks
    virtual void process(const float *inL, const float *inR, float *outL, float *outR, int frames) = 0;
};

class FxBus {
public:
    explicit FxBus(int kind);                 // allocates for rates up to 192 kHz
    void reset(double sampleRate);
    void set(const float value[kFxParams]) { fEngine->set(value); }
    void process(const float *inL, const float *inR, float *outL, float *outR, int frames);
    bool asleep() const { return fAsleep; }
    float peak() const { return fPeak; }      // of the last block's return
private:
    std::unique_ptr<FxEngine> fEngine;
    double fRate = 48000;
    long fQuietFrames = 0;                    // silence in and out for this long
    bool fAsleep = true;
    float fPeak = 0;
};

} // namespace glue
