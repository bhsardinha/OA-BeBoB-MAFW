// OzonicDevice module (models/Ozonic) -- see OzonicDevice.h.
#include "OzonicDevice.h"
#include "FWEngine2.h"
#include "FWBaseEngine.h"
#include "FWSettings.h"

#define super com_openaudio_FWRev2AudioDevice
OSDefineMetaClassAndAbstractStructors(com_m_audio_FWOzonicDevice, com_openaudio_FWRev2AudioDevice)
#undef super
#define super com_m_audio_FWOzonicDevice
OSDefineMetaClassAndStructors(com_openaudio_FWOzonicDevice, com_m_audio_FWOzonicDevice)
#undef super

void com_openaudio_FWOzonicDevice::free()
{
    if (fLevels) { fLevels->release(); fLevels = 0; }
    com_openaudio_FWRev2AudioDevice::free();
}

bool com_openaudio_FWOzonicDevice::initHardware(IOService *provider)
{
    if (!com_openaudio_FWRev2AudioDevice::initHardware(provider)) return false;
    fSWReturn.SendLevelsToDevice(0);                                            // ref BaseChannelGroup::SendLevelsToDevice(+0xdf8)
    return true;
}

void com_openaudio_FWOzonicDevice::SetupAudioEngine(com_openaudio_FWBaseEngine *engine)
{
    com_openaudio_FWEngine2 *e2 = OSDynamicCast(com_openaudio_FWEngine2, engine);
    if (!e2) return;
    e2->SetMIDIInputPorts(this, 2, const_cast<const char **>(kOzonicPortNames));   // ref SetMIDIInputPorts(dev, 2, kPortNames)
    e2->SetMIDIOutputPorts(this, 2, const_cast<const char **>(kOzonicPortNames));  // ref SetMIDIOutputPorts(dev, 2, kPortNames)
    e2->SetupFromDevice(kOzonicChannels.out, kOzonicChannels.in, 1, false, false, false);   // [+0x2e0]=4 [+0x2e4]=4 [+0x2e8]=1
    e2->SetChannelMaps(kOzonicChannelMap, kOzonicChannelMap, 0);               // [+0x320] = [+0x328] = kInputChannelMap (asm 0x16ff0-0x16ffe)
}

void com_openaudio_FWOzonicDevice::ReadHSCIData(const UInt32 *packet)
{
    UpdatePeakMeters(packet, GetControlPacketSize() >> 2);                      // ref UpdatePeakMeters(packet, vt[0xba0]() >> 2) = 12
}

IOReturn com_openaudio_FWOzonicDevice::InitializeUserSettableProperties()
{
    (void)com_openaudio_FWRev2AudioDevice::InitializeUserSettableProperties();   // ref: FWRev2AudioDevice vt 0xb38, result not checked
    fLevels = OSTypeAlloc(com_openaudio_FWSettingsLevels);
    if (!fLevels) return (IOReturn)0xE00002C2;
    return fLevels->Init(this, &fSWReturn, 0, &fInput, 0, 0);                  // ref FWSettingsLevels vt 0x38 (Init), returned as is
}

void com_openaudio_FWOzonicDevice::ResendCurrentMixerSettings()
{
    com_openaudio_FWRev2AudioDevice::ResendCurrentMixerSettings();
    if (fLevels) fLevels->SendToDevice();
}

void com_openaudio_FWOzonicDevice::ResetToFactorySettings()
{
    com_openaudio_FWRev2AudioDevice::ResetToFactorySettings();
    if (!fLevels) return;
    fLevels->ResetToFactorySettings();
    // ref @0x16e3a: input group channels 0 and 1 -> link (+0x18) = 0; MAInputPan2 [0] = [1] = 0; MAInputRoutingV2 [0] = [1] = 1
    if (FWChannel *c = fInput.ChannelAtIndex(0)) c->link = 0;
    if (FWChannel *c = fInput.ChannelAtIndex(1)) c->link = 0;
    fLevels->SetInputPanValue(0, 0);
    fLevels->SetInputPanValue(1, 0);
    fLevels->SetInputRoutingValue(0, 1);
    fLevels->SetInputRoutingValue(1, 1);
}
