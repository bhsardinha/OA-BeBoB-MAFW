// OzonicMixerMap -- the Ozonic's mixer addressing (module models/Ozonic), kernel-free for the host test.
// Reference: com_m_audio_FWOzonicDevice::MapChannelAndFunctionBlock @0x16b28 and ::MapRoutingParameters @0x16f28 (decompiles
// FWOzonicDevice__MapChannelAndFunctionBlock.c / __MapRoutingParameters.c); _kRouteTable.34909 @0x2fad0 read from the v1.11.2 slice
// (A1 Q-OZ-0 update blocks 2-3, R149). Kinds are the base level kinds (Q-AP0-avc-mixer §2): 3 = SetSWReturnLevel, 6 = SetInputChannelFeature.
#ifndef OA_OZONICMIXERMAP_H
#define OA_OZONICMIXERMAP_H

#include "FWMixerMap.h"

// @0x2fad0: {kind 1 = SW return / 0 = input, source pair, destination mixer, fb (byte 0xc), plug (byte 0xd)}. Mixer fb 1 = out 1/2, 2 = out 3/4;
// plugs 0 = SW return 1/2, 1 = SW return 3/4, 2 = input 1/2, 3 = input 3/4.
static const FWRouting kOzonicRouteTable[8] = {
    { 1, 1, 1, 1, 0 }, { 1, 1, 2, 2, 0 },
    { 1, 2, 1, 1, 1 }, { 1, 2, 2, 2, 1 },
    { 0, 1, 1, 1, 2 }, { 0, 1, 2, 2, 2 },
    { 0, 2, 1, 1, 3 }, { 0, 2, 2, 2, 3 },
};

// MapChannelAndFunctionBlock @0x16b28. Returns 0 or 0xE00002C2 (bad argument); fb/ch written back as in the decompile (the reference stores
// param[4]/param[5] on every exit, so a refused kind leaves them as they came in).
static inline uint32_t OzonicMapChannel(FWFunctionBlockMapping &m)
{
    const uint8_t ch = m.ch;
    switch (m.kind) {
    case 0: case 1: case 2: case 4: case 5: case 7: case 8: case 9:       // no aux, headphone, outputs, clock selector, monitor, aux out
        return 0xE00002C2u;
    case 3:                                                                 // SW-return level: 1-2 -> feature fb 1, 3-4 -> fb 2
        if ((uint8_t)(ch - 1) < 2) { m.fb = 1; return 0; }
        if ((uint8_t)(ch - 3) < 2) { m.fb = 2; m.ch = (uint8_t)(ch - 2); return 0; }
        return 0xE00002C2u;
    case 6:                                                                 // input level / balance: 1-2 -> feature fb 3, 3-4 -> fb 4
        if ((uint8_t)(ch - 1) < 2) { m.fb = 3; return 0; }
        if ((uint8_t)(ch - 3) < 2) { m.fb = 4; m.ch = (uint8_t)(ch - 2); return 0; }
        return 0xE00002C2u;
    default:                                                                // kinds > 9: success, fb/ch unchanged (decompile: switch falls out)
        return 0;
    }
}

// MapRoutingParameters @0x16f28: source pair and destination mixer must be 1..2 (else 0xE00002C2); FetchRoutingEntry over the 8 rows; when a
// row matches, source pair = destination mixer = 1 (the pair inside the block). Unlike the Audiophile, a missing row still returns success.
static inline uint32_t OzonicMapRouting(FWRouting &r)
{
    if (!((uint32_t)(r.srcPair - 1) < 2 && (uint32_t)(r.dstMixer - 1) < 2)) return 0xE00002C2u;
    if (FWFetchRoutingEntry(r, 8, kOzonicRouteTable)) { r.srcPair = 1; r.dstMixer = 1; }
    return 0;
}

#endif
