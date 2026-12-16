#!/usr/bin/env python3
"""Writes ozonic.plist, the simulated Ozonic that ozsim.dylib shows to the official panel.

Every value cites its origin; values marked GUESS only need to be plausible for the panel (they are what a real
unit would report, not something the panel computes with). Sources: A1-ghidra/Q-OZ-0-reference-map.md,
A2-panel/PNOZ-control-key-map.md, captures 102 (FW410 registry, SL v1.9) and 96 (Audiophile MAMetaAllProperties,
clone), ctl-services normal.rs (Ozonic firmware header), docs/ozonic-manual-reference.md §7 (defaults).
Usage: make-ozonic-plist.py [out.plist]   (2026-12-14, Ozonic phase 0)
"""
import plistlib, struct, sys

GUID = 0x000D6C0A00000001          # GUID GUESS: M-Audio OUI 0x000D6C + model 0x0A + serial 1 (clearly fake)

def firmware_info():
    """80-byte MAFirmwareInfo, layout read from the FW410's bytes (capture 102): "bridgeCo", protocol, bootloader
    version, GUID (hi u32, lo u32), hardware model, hardware version, sw date/time ASCII, sw ID, sw version,
    base address, max image length, bootloader date/time ASCII. Values: the Ozonic unit in ctl-services normal.rs
    (bootloader 2004-09-15 05:56:44, hardware model 1 rev 0.0.1, software 2005-09-05 09:10:22 ID 0x0a rev 0.0.20,
    base 0x20080000, max 0x180000) = the bundled Ozonic.bcd date."""
    b = b"bridgeCo" + struct.pack("<II", 1, 0) + struct.pack("<II", GUID >> 32, GUID & 0xffffffff)
    b += struct.pack("<II", 1, 1)
    b += b"20050905" + b"091022\0\0"
    b += struct.pack("<IIII", 0x0000000a, 0x00000014, 0x20080000, 0x00180000)
    b += b"20040915" + b"055644\0\0"
    assert len(b) == 80, len(b)
    return b

ENGINE_UID = "com_m_audio_FWEngine2:0x%X" % GUID   # GUESS: engine class name of a 4/4 Rev2 device (410 uses FWEngine1 by its flag)

device_props = {
    "IOClass": "com_m_audio_FWOzonicDevice",
    "IOProviderClass": "com_m_audio_FWMetaNub",
    "IOUserClientClass": "com_m_audio_FWUserClient",
    "IOMatchCategory": "IODefaultMatchCategory",
    "IOProbeScore": 0x7FFFFF,                       # FWAVCAudioDevice::probe score (Q-AP0 §1.3)
    "MAIconName": "Ozonic",                         # the 410 publishes its product name here ("FW 410", capture 102)
    "GUID": GUID,
    "MAFirmwareInfo": firmware_info(),
    "MAMIDIInputPorts": ["Keyboard", "External"],   # kPortNames @0x4afe0 (Q-OZ-0 §2); array shape as capture 102 ("1")
    "MAMIDIOutputPorts": ["Keyboard", "External"],
    "MAMainEngineUniqueID": ENGINE_UID,
    "MASampleRate": 48000,
    "MARateLocked": 1,
    "MABytesPerCycle": 240,                         # GUESS: 48 kHz, 6 frames/cycle x (4 audio + 1 MIDI) x 4 bytes x 2 directions
    "MAMaxBytesPerCycle": True,
    # personality and IOAudioDevice keys a real device carries (capture 102, FW410), with the Ozonic's strings
    # (GetDescriptionString "Ozonic", Q-OZ-0 §1; personality "FireWire Product Name" = "Ozonic", Q-AP0 §1.3)
    "FireWire Product Name": "Ozonic",
    "CFBundleIdentifier": "com.m-audio.driver.firewire",
    "IOAudioDeviceName": "Ozonic",
    "IOAudioDeviceShortName": "Ozonic",
    "IOAudioDeviceModelID": "com_m_audio_FWOzonicDevice:Ozonic",
    "IOAudioDeviceManufacturerName": "M-Audio",
    "IOAudioDeviceTransportType": 825440564,        # '1394'
    "IOAudioDeviceConfigurationApplication": "com.m-audio.appc.MAfw",
    "IOAudioDeviceCanBeDefaults": 7,
    "IOPowerManagement": {"DriverPowerState": 1, "CurrentPowerState": 1},
}

# MAMetaAllProperties: the base keys of a Rev2 device + FWSettingsLevels(swReturn 4, input 4) (Q-OZ-0 §4),
# shapes from capture 96; defaults from the manual's table (p.14) where the kext factory values are not decoded yet.
meta = {
    "MAClockSource": 0x40000000,                    # capture 96 value (internal; the Ozonic has no other source)
    "MAEnableAggregateEngine": 0,
    "MAEnableStereoPairEngines": 0,
    "MADirectMonitoringActive": 1,                  # FWSettingsLevels::Init sets 1 (clone FWSettings.cpp)
    "MASampleRate": 48000,
    "MASWReturnLevels": [0, 0, 0, 0],               # 0 dB (manual p.14)
    "MASWReturnMute": [0, 0, 0, 0],
    "MASWReturnSolo": [0, 0, 0, 0],
    "MASWReturnLink": [1, 1, 1, 1],                 # manual: link on for both return pairs
    "MASWReturnRoutingV2": [1, 2],                  # return 1/2 -> out 1/2 (bit 0), 3/4 -> out 3/4 (bit 1)
    "MAInputLevels": [0, 0, 0, 0],
    "MAInputMute": [0, 0, 0, 0],
    "MAInputSolo": [0, 0, 0, 0],
    "MAInputLink": [0, 0, 1, 1],                    # manual: in 1/2 link off, in 3/4 on
    "MAInputPan2": [0, 0, -255, 255],               # manual: in 1/2 centre, 3 left, 4 right (pan range +-255, capture 96)
    "MAInputRoutingV2": [1, 1],                     # manual: both input pairs -> out 1/2
}

parent_props = {
    "IOClass": "com_m_audio_FWMetaNub",
    "FireWire Product Name": "Ozonic",              # kDeviceSpecs row 5 / plist personality (Q-AP0 §1)
    "FireWire Vendor Name": "M-AUDIO",              # as the 410 (capture 102)
    "Vendor_ID": 0xD6C,
    "Model_ID": 0x0000000A,                         # snd-bebob bebob.c:454
    "GUID": GUID,
}

# engine: the FW410 engine's property set (capture 102) with the Ozonic's 4 in / 4 out analog channels (Q-OZ-0 §2);
# latencies and offsets are the 410's values (GUESS for the Ozonic; the panel only displays them)
chan = {}
for d, n in (("Input", 4), ("Output", 4)):
    for i in range(1, n + 1):
        chan[f"{d}Channel{i}"] = (f"{d} Analog {i}", f"{d} Analog", str(i))
engine_props = {
    "IOClass": "com_m_audio_FWEngine2",             # GUESS (see ENGINE_UID)
    "IOAudioEngineGlobalUniqueID": ENGINE_UID,
    "IOAudioEngineState": 0,
    "IOAudioEngineDescription": "Ozonic Multichannel",   # 410: "FireWire 410 Multichannel" = description + " Multichannel"
    "IOAudioSampleRate": {"IOAudioSampleRateWholeNumber": 48000, "IOAudioSampleRateFraction": 0},
    "IOAudioEngineNumSampleFramesPerBuffer": 8192,
    "IOAudioEngineInputSampleLatency": 64,
    "IOAudioEngineOutputSampleLatency": 385,
    "IOAudioEngineSampleOffset": 96,
    "IOAudioEngineFlavor": 1,
    "IOAudioEngineClockDomain": 585554944,
    "IOAudioEngineChannelNames": {k: v[0] for k, v in chan.items()},
    "IOAudioEngineChannelCategoryNames": {k: v[1] for k, v in chan.items()},
    "IOAudioEngineChannelNumberNames": {k: v[2] for k, v in chan.items()},
}

cfg = {
    "comment": "Simulated M-Audio Ozonic for ozsim.dylib (generated by make-ozonic-plist.py; see its docstring for sources)",
    "matchClasses": ["com_m_audio_FWOzonicDevice"],
    "hideOthers": True,                              # every other com_m_audio_* class gets an empty iterator
    "conformsTo": ["com_m_audio_FWOzonicDevice", "FWRev2AudioDevice", "m_audio_b_FWAVCAudioDevice",
                   "m_audio_b_FWAudioDevice", "IOAudioDevice", "IOService", "IORegistryEntry", "OSObject"],
    "device": {"class": "com_m_audio_FWOzonicDevice", "name": "com_m_audio_FWOzonicDevice",
               "properties": device_props, "meta": meta},
    "parent": {"class": "com_m_audio_FWMetaNub", "properties": parent_props},
    "children": [{"class": "com_m_audio_FWEngine2", "properties": engine_props,
                  "conformsTo": ["m_audio_b_FWBaseEngine", "IOAudioEngine", "IOService", "IORegistryEntry", "OSObject"]}],
}

out = sys.argv[1] if len(sys.argv) > 1 else "ozonic.plist"
with open(out, "wb") as f:
    plistlib.dump(cfg, f, fmt=plistlib.FMT_XML)
print("wrote", out)
