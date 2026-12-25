// OpenAudio Glue driver - one unit's settings: what the panel sets through the device's custom property 'glst' (a CFDictionary),
// what is persisted per unit with the host's storage, and how it reaches the IO thread (a seqlock box: no locks on the IO thread).
//
// Plist (version 3: Quality, Vari-mu and ips, all optional; version 2; in version 1, "src" 5 was the Synth voicing, read as General):
//   { "version": 2, "bypass": 0|1, "stages": [transformer, tube, desk, tape],              option indices (glue::StageOptionCount)
//     "drive": dB (0...18, the global Drive), "out": dB (-18...0, the Output; -6 when never set),
//     "quality": 0 Live, 1 Studio, 2 Max, "vari": 0...4 (Off, Soft ... Full), "ips": 15|30,
//     "align": 0|1 (the drum phase align on), "wait": ms every channel waits for it,
//     "fx": [ plate, echo, room ], each [ 4 values in the parameters' own units, glue::FxParam ],
//     "channels": [ { "on": 0|1, "thr": dB, "src": CompSource, "eq": [f1, g1, f2, g2, f3, g3, f4, g4], "link": 0|1,
//                     "inv": 0|1 (polarity), "al": ms (this channel's delay while the align is on; -1: the wait),
//                     "hp": 0...3, "lp": 0...3 (positions of glue::kEQFilterHz, 0 = Off),
//                     "send": [ plate, echo, room ] in dB (-47.5 ... 6), "on" them: "to" (bit 0 plate, 1 echo, 2 room),
//                     "lofi": 0|1 (the Echo send through 4 kHz) }, ... ] }
// "link" on channel 1, 3, 5 ... (index 0, 2, 4 ...): the next channel follows it (stereo link).
// Missing keys keep their current values, so the panel can send only what changed.
#pragma once
#include <CoreFoundation/CoreFoundation.h>
#include <atomic>
#include <cstring>
#include "GlueProto.h"
#include "GlueTap.h"

namespace gluedrv {

struct UnitSettings {
    uint32_t version = 0;                                  // bumped by every write
    bool bypass = false;
    glue::GlobalSettings global;
    int quality = glue::kQualityStudio, variMu = 0, ips = 30;
    glue::FxSettings fx;
    glue::ChannelSettings channel[kGlueTapMaxChannels];
    // Polarity and the phase align (GlueAlignRun.h). Kept apart from ChannelSettings: a stereo link doesn't share them.
    bool alignOn = false;
    float waitMs = 0;
    struct Align { bool invert = false; float delayMs = -1; } align[kGlueTapMaxChannels];
};

// Merge `plist` into `s`. False if it is not a dictionary.
bool SettingsFromPlist(CFPropertyListRef plist, UnitSettings &s);
// The settings of the first `channels` channels, as a retained CFDictionary.
CFDictionaryRef SettingsToPlist(const UnitSettings &s, uint32_t channels);

// Single writer (serialised by the caller), many readers; a reader that sees a write in progress keeps what it had.
template <class T> class Box {
public:
    void write(const T &s)
    {
        fSeq.fetch_add(1, std::memory_order_acq_rel);     // odd: writing
        std::atomic_thread_fence(std::memory_order_release);
        memcpy(&fData, &s, sizeof fData);
        std::atomic_thread_fence(std::memory_order_release);
        fSeq.fetch_add(1, std::memory_order_acq_rel);     // even: done
    }
    bool read(T &out) const
    {
        const uint32_t a = fSeq.load(std::memory_order_acquire);
        if (a & 1) return false;
        std::atomic_thread_fence(std::memory_order_acquire);
        memcpy(&out, &fData, sizeof out);
        std::atomic_thread_fence(std::memory_order_acquire);
        return fSeq.load(std::memory_order_acquire) == a;
    }
private:
    std::atomic<uint32_t> fSeq{ 0 };
    T fData;
};
typedef Box<UnitSettings> SettingsBox;

} // namespace gluedrv
