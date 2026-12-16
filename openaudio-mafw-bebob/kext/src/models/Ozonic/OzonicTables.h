// OzonicTables -- the M-Audio Ozonic's per-rate data (module models/Ozonic). Reference: com_m_audio_FWOzonicDevice (v1.11.2 x86_64 slice):
// GetDeviceChannelsForSampleRate @0x16ace (one table for every rate: sDeviceChannels @0x4af00), GetSupportedInput/OutputSampleRates
// (kSupportedInputRatesArray @0x2faa0, both), GetRoundTripLatencyForFDF @0x16af8, kInputChannelMap @0x2fa90, SetupAudioEngine kPortNames
// @0x4afe0. Bytes read from the slice 2026-12-14 (A1 Q-OZ-0 §2 and its update block; R146, R149). Row layout: FWDeviceChannels in base/FWRates.h.
#ifndef OA_OZONICTABLES_H
#define OA_OZONICTABLES_H

#include "FWRates.h"

// @0x2faa0: 44.1, 48, 88.2, 96 kHz, zero-terminated (no 32 kHz, no 176.4/192 kHz)
static const FWSampleRateEntry kOzonicRates[5] = { { 44100, 0 }, { 48000, 0 }, { 88200, 0 }, { 96000, 0 }, { 0, 0 } };

// @0x2fa90: kInputChannelMap = {0, 2, 1, 3} (u32). Used both ways: wire slot k -> host map[k] (ConvertSampleFramesFromInput @0x27bb6) and
// host k -> wire map[k] (RemapSampleFramesForOutput @0x27aa6) -> wire order 1, 3, 2, 4 (Q-OZ-0 update 1)
static const UInt32 kOzonicChannelMap[4] = { 0, 2, 1, 3 };

// @0x4af00: in 4 / inStream 4 / out 4 / outStream 4 / MIDI 1; +0x18 = +0x20 = kInputChannelMap, +0x28 = 0 (no copy list); rates @0x2faa0 both
// ways; groups {isInput, first pair, last pair, signal type 0 analog / 3 end}: input pairs 1-2 analog, output pairs 1-2 analog.
static const FWDeviceChannels kOzonicChannels = {
    4, 4, 4, 4, 1, 0, { kOzonicChannelMap, kOzonicChannelMap, 0 }, kOzonicRates, kOzonicRates,
    { { 1, 1, 2, 0 }, { 0, 1, 2, 0 }, { 0, 0, 0, 3 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } }
};

// @0x4afe0: SetMIDIInputPorts / SetMIDIOutputPorts(engine, dev, 2, kPortNames) -- the same array both ways. Port n = AM824 MIDI data block n.
static const char *const kOzonicPortNames[2] = { "Keyboard", "External" };

// GetRoundTripLatencyForFDF (frames): FDF 2 -> 0xd0, 3 -> 0x156, 4 -> 0x172, anything else -> 0xc2
static inline UInt32 OzonicRoundTripLatencyForFDF(UInt32 fdf)
{
    switch (fdf) { case 2: return 0xd0; case 3: return 0x156; case 4: return 0x172; default: return 0xc2; }
}

#endif
