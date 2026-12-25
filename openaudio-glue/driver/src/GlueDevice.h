// OpenAudio Glue driver - one Glue device (one unit): its Core Audio properties, its timeline and its IO.
// The device carries the unit's inputs, then the returns of the three FX buses (kFxReturns channels: Plate, Echo, Room, left and right), then the
// stereo mix (Mix L, Mix R; GlueMix.h), which comes MixBus::latency() after the rest. Timeline: sample time = wrapCount * 8192 + ring frame, at the wrap times the kext
// stamps (GlueTap.h), so a frame has the same sample time here as in the unit's own Core Audio device; ReadInput reads the ring at
// those frames with the kext's underrun rule (FWBaseEngine::ConvertInputSamplesCore), the model's map and the same int->float
// multiply (FWInt24ScaledToFloat32), then runs each channel through glue::Strip.
#pragma once
#include <CoreAudio/AudioServerPlugIn.h>
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include "GlueAlignRun.h"
#include "GlueFilters.h"
#include "GlueMixPlist.h"
#include "GlueSettings.h"
#include "GlueStrip.h"
#include "GlueTapClient.h"
#include "GlueWorkers.h"

namespace gluedrv {

// Custom properties (CFPropertyList): settings (settable), meters (read-only), the phase align's run (GlueAlignRun.h), the stereo mix
// (GlueMixPlist.h) and its meters (set { "restart": 1 } to clear the holds and the integrated loudness).
enum : AudioObjectPropertySelector { kGluePropertySettings = 'glst', kGluePropertyMeters = 'glmt', kGluePropertyAlign = 'glal', kGluePropertyMix = 'glmx',
                                      kGluePropertyMixMeters = 'glmm' };

class Device {
public:
    Device(AudioObjectID deviceID, io_service_t service, AudioServerPlugInHostRef host, Workers *workers);
    ~Device();

    AudioObjectID deviceID() const { return fDeviceID; }
    AudioObjectID streamID() const { return fDeviceID + 1; }
    io_service_t service() const { return fService; }
    bool published() const { return fPublished.load(); }
    bool alive() const { return fAlive.load(); }
    bool listed() const { return fPublished.load() && fAlive.load(); }   // in the plug-in's device list
    const std::string &uid() const { return fPub.uid; }

    // Monitor (the plug-in's serial queue, every 50 ms): open the tap, publish once geometry is valid, follow changes.
    // Returns true when the device became visible (the plug-in then announces its device list).
    bool poll();
    void retire();                                      // the unit went away
    void performConfigurationChange();                  // host-approved: take the new rate / channel count

    // Properties (HAL threads)
    bool hasProperty(AudioObjectID obj, const AudioObjectPropertyAddress &a) const;
    OSStatus isSettable(AudioObjectID obj, const AudioObjectPropertyAddress &a, Boolean &out) const;
    OSStatus getSize(AudioObjectID obj, const AudioObjectPropertyAddress &a, UInt32 qs, const void *q, UInt32 &out) const;
    OSStatus get(AudioObjectID obj, const AudioObjectPropertyAddress &a, UInt32 qs, const void *q, UInt32 inSize, UInt32 &outSize, void *out) const;
    OSStatus set(AudioObjectID obj, const AudioObjectPropertyAddress &a, UInt32 qs, const void *q, UInt32 inSize, const void *in);

    // Host tests (driver/tests): take a test tap and registry info instead of the unit's, and publish.
    void attachForTest(TapClient *tap, const UnitInfo &info)
    {
        fTap.store(tap);
        fInfo = info;
        fSeenGeneration = tap->page()->generation;
        loadSettings();
        takeGeometry();
        fPublished.store(true);
    }

    // IO (the IO thread)
    OSStatus startIO();
    OSStatus stopIO();
    OSStatus zeroTimeStamp(Float64 &sampleTime, UInt64 &hostTime, UInt64 &seed);
    void readInput(Float64 sampleTime, UInt32 frames, float *out);

private:
    static const UInt32 kFxReturns = 2 * glue::kFxCount, kMixChannels = 2, kExtra = kFxReturns + kMixChannels;
    struct Published {                                   // what Core Audio was told; changed only at publish / configuration change
        UInt32 rate = 0, inputs = 0, channels = 0,       // channels = inputs + kExtra
               latency = 0, safety = 0, domain = 0;
        int quality = -1;                                // the Quality the presets are for; it sets the latency
        UInt32 wait = 0;                                 // frames every channel is held back for the phase align; part of the latency
        std::string name, uid;
        std::vector<std::string> channelNames;
    };
    struct Job { Device *dev; UInt32 first, frames, outOffset, channels; float *out; const uint32_t *ring; const GlueTapPage *page; int64_t sample; };
    struct RetiredTap { TapClient *tap; uint64_t at; };
    static void ChannelPart(void *ctx, int pair);
    void processPair(const Job &j, int c);               // channels c (even) and c + 1, side by side
    void keepTapeClock(const GlueTapPage *g, bool start);
    void unpack(const Job &j, int c);                    // the ring -> fScratch, polarity and the phase align's delay applied
    UInt32 wantedWait() const;                           // the settings' wait at the published rate, in frames
    void store(const Job &j, int c);
    static void SetPart(void *ctx, int channel);
    int wantedQuality() const;
    void processMix(const Job &j);
    void applyMix(bool force);
    CFDictionaryRef copyMixMeters() const;
    static void FxPart(void *ctx, int bus);
    bool mixSends(const Job &j);                         // every channel's send -> fFxIn; true if anything is being sent
    void processFx(const Job &j);
    static bool readWrap(const GlueTapPage *g, uint64_t &count, uint64_t &host);
    static bool enoughInput(const GlueTapPage *g, UInt32 first, UInt32 num);
    bool pollLocked(bool &request);
    void takeGeometry();                                 // page + registry -> fPub, presets for the rate (monitor queue)
    void reapTaps(bool all);
    void loadSettings();                                 // host storage -> fSettings (publish time)
    void saveSettings();                                 // fSettings -> host storage (fSetLock held)
    CFStringRef storageKey() const;
    void applySettingsOnIOThread(bool force);
    AudioStreamBasicDescription format() const;

    const AudioObjectID fDeviceID;
    io_service_t fService;
    AudioServerPlugInHostRef fHost;
    Workers *fWorkers;
    std::atomic<TapClient *> fTap{ nullptr };            // replaced when the engine is re-published; old ones kept 2 s
    std::vector<RetiredTap> fRetiredTaps;                // monitor queue only
    UnitInfo fInfo;
    Published fPub;
    std::atomic<bool> fPublished{ false };
    std::atomic<bool> fAlive{ true };
    std::atomic<bool> fConfigPending{ false };
    uint32_t fSeenGeneration = 0;

    // IO state (IO thread only, except where atomic)
    std::atomic<int> fIORefs{ 0 };
    std::atomic<bool> fResetDSP{ true };
    bool fRealTimeline = false;
    uint64_t fLastWrap = 0;
    int64_t fTapeShift = 0;                              // this unit's sample time -> the tape's, which every unit shares
    uint64_t fTapeWrap = 0;
    UInt64 fSeed = 1;
    UInt64 fSynthAnchor = 0;
    double fHostTicksPerFrame = 0;
    glue::Strip fChain[kGlueTapMaxChannels];
    glue::StripSettings fStripSet[kGlueTapMaxChannels];
    const glue::ProtoPresets *fPresets = nullptr;
    // The stereo mix: this unit's half of it (GlueMixPlist.h). Always running, so its tape, compressor and meters are warm when it is recorded.
    struct MixMeters { glue::MeterReading r; float compGr, variMuGr, limiterGr; };
    std::unique_ptr<glue::MixBus> fMix;
    float *fMixOut = nullptr;                            // 2 x kGlueTapRingFrames
    MixState fMixApplied;                                // IO thread
    float fMixGain[glue::kMixTracksPerUnit] = {}, fMixFxGain[glue::kFxCount] = {};     // for the strips' meters
    Box<MixState> fMixBox;
    std::atomic<uint32_t> fMixVersion{ 0 };
    uint32_t fMixAppliedVersion = 0xffffffff;
    bool fMixFresh = true;                               // IO thread
    MixState fMixState;                                  // fSetLock
    CFPropertyListRef fMixPlist = nullptr;               // fSetLock: as the app sent it
    Box<MixMeters> fMixMeters;
    mutable std::atomic<bool> fMixMetersRead{ true };    // the peaks are held until someone has read them
    std::atomic<bool> fMixRestart{ false };
    mutable std::atomic<float> fMixTrackPeak[glue::kMixTracksPerUnit], fMixFxPeak[glue::kFxCount];     // linear, the highest since the last read
    float *fScratch = nullptr;                           // kGlueTapMaxChannels x kGlueTapRingFrames
    // FX buses. The sends are taken after each channel's chain and before the Output, so the effects work at the analog level; the Output
    // then applies to the returns as to every channel. Gains ramp over a block.
    // The Echo has two send paths (user, 2026-12-18): lo-fi (through 4 kHz, the default) and full range, chosen per channel; both then through 80 Hz,
    // 24 dB/octave. One filter per path instead of one per channel: the same result, the sum being linear.
    static const int kEchoBright = glue::kFxCount, kSendPaths = glue::kFxCount + 1;
    glue::Cut24 fEchoLofi[2], fEchoLow[2];
    std::unique_ptr<glue::FxBus> fFx[glue::kFxCount];
    float *fFxMem = nullptr;                             // the buses' inputs and outputs (kFxCount x 4), then the Echo's full-range input (2), x kGlueTapRingFrames
    float *sendIn(int path, int side) const { return path < glue::kFxCount ? fxIn(path, side) : fFxMem + (size_t)(glue::kFxCount * 4 + side) * kGlueTapRingFrames; }
    void echoSends(UInt32 frames);                       // the Echo's two paths -> its input
    float *fxIn(int bus, int side) const { return fFxMem + (size_t)(bus * 4 + side) * kGlueTapRingFrames; }
    float *fxOut(int bus, int side) const { return fFxMem + (size_t)(bus * 4 + 2 + side) * kGlueTapRingFrames; }
    float fSendGain[kGlueTapMaxChannels][kSendPaths][2] = {};          // where the ramps are
    float fSendTarget[kGlueTapMaxChannels][kSendPaths][2] = {};
    float fReturnGain = 1, fReturnTarget = 1;
    // Phase align: how many frames back each channel is read, and its sign. A change crossfades over a block.
    struct Read { uint32_t back; float sign; };
    Read fRead[kGlueTapMaxChannels] = {}, fReadTarget[kGlueTapMaxChannels] = {};
    AlignRun fAlign;
    UnitSettings fApplied;                               // what the chains run with
    bool fLinked[kGlueTapMaxChannels] = {};               // channel c (even) and c + 1 run as a stereo-linked pair
    uint32_t fAppliedVersion = 0xffffffff;
    std::atomic<float> fGr[kGlueTapMaxChannels];
    std::atomic<float> fHit[kGlueTapMaxChannels], fVari[kGlueTapMaxChannels];
    std::atomic<float> fFxPeak[glue::kFxCount];

    // settings (property threads)
    std::recursive_mutex fMonLock;                       // poll() vs performConfigurationChange() (the host may call it from anywhere)
    mutable std::mutex fSetLock;
    UnitSettings fSettings;
    SettingsBox fBox;
    std::atomic<uint32_t> fSettingsVersion{ 0 };
};

} // namespace gluedrv
