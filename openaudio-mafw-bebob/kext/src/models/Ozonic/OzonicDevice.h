// OzonicDevice module (models/Ozonic) -- reference com_m_audio_FWOzonicDevice : FWRev2AudioDevice (v1.11.2; A1 Q-OZ-0 and its update
// block, R146-R149; plan docs/BUILD_OZONIC_PLAN_v3.md K-1..K-4). The smallest model: 24 methods, everything else from base/
// (FWRev2AudioDevice: 0x2F stream format, control-packet poll, hardware peaks; FWAVCAudioDevice: AV/C function-block mixer, routing).
// The Ozonic has no output / headphone / aux groups (output levels, phones level and phones source are hardware sliders and knobs), no
// digital I/O, no clock choice, no AC-3, no level controller, no A/B switch.
// The com_m_audio_FWOzonicDevice alias keeps the reference MIDI plug-in / panel matching (as the other models' aliases).
#ifndef OA_OZONICDEVICE_H
#define OA_OZONICDEVICE_H

#include "FWRev2AudioDevice.h"
#include "FWChannelGroup.h"
#include "OzonicTables.h"
#include "OzonicMixerMap.h"

class com_openaudio_FWSettingsLevels;

// Reference-name alias: abstract, no behaviour (see com_m_audio_FW1814Device).
class com_m_audio_FWOzonicDevice : public com_openaudio_FWRev2AudioDevice
{
    OSDeclareAbstractStructors(com_m_audio_FWOzonicDevice)
};

class com_openaudio_FWOzonicDevice : public com_m_audio_FWOzonicDevice
{
    OSDeclareDefaultStructors(com_openaudio_FWOzonicDevice)
public:
    virtual void free() APPLE_KEXT_OVERRIDE;
    virtual const char *GetIconName() const APPLE_KEXT_OVERRIDE { return "Ozonic-top-1t.tif"; }      // decomp GetIconName
    virtual const char *GetDescriptionString() const APPLE_KEXT_OVERRIDE { return "Ozonic"; }        // decomp GetDescriptionString
    // decomp GetShortDescriptionString: tail-jumps to vt[0xa50] = GetDescriptionString
    virtual const char *GetShortDescriptionString() const APPLE_KEXT_OVERRIDE { return GetDescriptionString(); }
    virtual void GetDeviceChannelsForSampleRate(UInt32 rateHz, FWDeviceChannels &out) const APPLE_KEXT_OVERRIDE   // @0x16ace: one table
        { (void)rateHz; out = kOzonicChannels; }
    virtual UInt32 GetRoundTripLatencyForFDF(UInt32 fdf) const APPLE_KEXT_OVERRIDE { return OzonicRoundTripLatencyForFDF(fdf); }   // @0x16af8
    virtual bool SupportsAC3() const APPLE_KEXT_OVERRIDE { return false; }                            // decomp SupportsAC3 = 0
    virtual UInt32 GetFirstSWReturnPeakMeterIndex() const APPLE_KEXT_OVERRIDE { return 4; }         // @0x1694c
    virtual UInt32 GetControlPacketSize() const APPLE_KEXT_OVERRIDE { return 0x30; }                // @0x16a98: 48-byte status packet
    // decomp SetBlankSlateClockSource = return 0: the Ozonic keeps its internal clock; no SIGNAL SOURCE command is sent (the base would set
    // internal through SetClockSourceInternal). The reference's SetHeadphoneSource override (kIOReturnUnsupported) has no counterpart here:
    // in the clone the headphone source lives in FWSettingsABSwitch, which the Ozonic does not have.
    virtual IOReturn SetBlankSlateClockSource() APPLE_KEXT_OVERRIDE { return kIOReturnSuccess; }
    // ref initHardware @0x16a5c: base initHardware (vt 0x960), then BaseChannelGroup::SendLevelsToDevice on the SW-return group (+0xdf8)
    virtual bool initHardware(IOService *provider) APPLE_KEXT_OVERRIDE;
    // ref SetupAudioEngine @0x16f7e: MIDI 2 in / 2 out named kPortNames, in 4 / out 4 / MIDI 1 / stream 4/4, [+0x320] = [+0x328] = the channel
    // map; no converter, rearrangement or peak procs (with a map the base converts through it; no host SW-return peaks)
    virtual void SetupAudioEngine(com_openaudio_FWBaseEngine *engine) APPLE_KEXT_OVERRIDE;
    // ref ReadHSCIData @0x16efa: UpdatePeakMeters(packet, GetControlPacketSize() >> 2) = 12 peaks (slots 0-3 in, 4-7 SW returns as received,
    // 8-11 out); no status quadlet, encoder or sync bits
    virtual void ReadHSCIData(const UInt32 *packet) APPLE_KEXT_OVERRIDE;
    virtual IOReturn MapChannelAndFunctionBlock(FunctionBlockMapping &m) APPLE_KEXT_OVERRIDE { return (IOReturn)OzonicMapChannel(m); }   // @0x16b28
    virtual IOReturn MapRoutingParameters(Routing &r) APPLE_KEXT_OVERRIDE { return (IOReturn)OzonicMapRouting(r); }                   // @0x16f28
    // ref InitializeUserSettableProperties @0x16c12 (raw asm 0x16c1e-0x16c5a): base (result not checked), then FWSettingsLevels::Init(this,
    // swReturn +0xdf8, output 0, input +0xd30, headphone 0, auxOut 0); returns Init's result
    virtual IOReturn InitializeUserSettableProperties() APPLE_KEXT_OVERRIDE;
    // ref ResendCurrentMixerSettings @0x16bdc: base, then the Levels resend inlined (union levels, pans 1-4, input and SW-return routing) =
    // FWSettingsLevels::SendToDevice
    virtual void ResendCurrentMixerSettings() APPLE_KEXT_OVERRIDE;
    // ref ResetToFactorySettings @0x16e3a: base, FWSettingsLevels::ResetToFactorySettings, then input channels 1-2 unlinked, MAInputPan2[0..1] = 0
    // (in 1/2 centred), MAInputRoutingV2 = [1, 1] (both input pairs -> out 1/2) -- the manual's defaults table (p.14)
    virtual void ResetToFactorySettings() APPLE_KEXT_OVERRIDE;
private:
    com_openaudio_FWSettingsLevels *fLevels;    // ref +0x2d0 (embedded FWSettingsLevels)
    FWConcreteChannelGroup<4> fInput;           // ref +0xd30
    FWConcreteChannelGroup<4> fSWReturn;        // ref +0xdf8
};

#endif
