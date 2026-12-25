// OpenAudio Glue driver - the stereo mix's settings, as the app sends them with the device's custom property 'glmx' and as they are stored per
// unit. One mix for both units, so the app sends the same dictionary to both; "units" tells each which half of it is its own.
//   { "version": 1, "units": [ guidHex of A, guidHex of B ],
//     "track": [ [ dB (-64.5 or less: off, up to +6), pan -100...100, mute 0|1, solo 0|1 ], ... 32: A's 16, then B's ],
//     "fx": [ the same, 6: A's Plate, Echo, Room, then B's ],
//     "eq": [ f1, g1, ... f4, g4 ], "hp": 0...3, "lp": 0...3,
//     "master": { by name, in the app's units (GlueMixModel.swift GlueMasterKey): input, output dB; width, blend %; mono, limiter 0|1; desk, variMu,
//                 tape, ratio, attack, release, keyFilter: positions; ips 15|30; threshold, limitThreshold, ceiling dB; limitRelease ms, 0 = Auto } }
// Missing keys keep their current values.
#pragma once
#include <CoreFoundation/CoreFoundation.h>
#include <string>
#include "GlueMix.h"

namespace gluedrv {

struct MixState {
    glue::MixSettings mix;                                 // off is a mute here, so a fader at the bottom is silent
    int unit = 0;                                          // 0: A, 1: B
};
bool MixFromPlist(CFPropertyListRef plist, const std::string &guidHex, MixState &s);

} // namespace gluedrv
