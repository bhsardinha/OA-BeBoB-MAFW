# PNOZ — official panel ↔ kext key map for the Ozonic (desk, 2026-12-14)

> **Correction (2026-12-14, simulator, capture 109, R148):** §2's hypothesis was wrong — the mixer panes are, left to right, **1/2 sw rtn, 3/4 sw rtn, 1/2 in, 3/4 in** (SW returns first). The control → key table of §3 is confirmed by the panel's own `setProperties` (capture 109 `run4-controls/decoded.txt`): `MASWReturn*` / `MAInput*` Levels, Link, Solo, Mute (per channel), `MAInputPan2` (per channel, inputs only), `MA<bus>RoutingV2` (bit 0 = out 1/2, bit 1 = out 3/4), `MAEnableStereoPairEngines`, reset = `MAMetaResetToFactorySettings = 1` after a confirmation sheet. Screens of the three tabs and the compact meter window are in capture 109. Seen on panel 1.4 (v1.9); panel 1.5.2 not run yet.

Companion of `PN2-control-key-map.md` (FW1814), `PNAP-control-key-map.md` (Audiophile) and `PN410-control-key-map.md` (FW410). Sources: panel decompiles `ghidra-exports/decomp/cfwoz-2026-12-14.txt` (all 88 functions of `CXOzonicDevice`, `CFWOz*`, `FWOzonicConstructor`, `TRegistrar<CFWOz*>`; v1.5.2 panel from `_extracted/panel`, Ghidra 12.1.4 headless on a copy of `ghidra-project/panel-app`, `A1-ghidra/scripts/DecompList.java`); discovery path decompiled the same day (`CDeviceList::InitDeviceList`/`AddDevice`, `CFWUniDeviceList::CreateNewDevice`, `CXDevice::FetchDeviceForService`, `MAIOKitService`, `MAServiceNotification`); the shared translator (`P7-fup-translator.md`, `P13-translator-index-map.md`); kext side `A1-ghidra/Q-OZ-0-reference-map.md`. **No live capture**: there is no Ozonic; screens and the live key sweep come from the simulator run (§6). The SL rig's panel 1.4 (i386 + ppc) contains the same Ozonic classes (10 string hits, checked 2026-12-14).

## 1. Which panel code is the Ozonic
* `CXOzonicDevice::GetDeviceType` = **`'FWOz'`** (`0x46574f7a`) → `CFWUniDeviceList::CreateNewDevice` builds `CFWOzDeviceSettings` (`0x13c` bytes).
* `FWOzonicConstructor` (`0x72c53`): `CXDevice::CXDevice(service, mapMIDI = true)`, vtables `0x164a88` / `0x164b08`. So the panel opens the user client and maps memory type 1 (the peak page) as for every model.
* Counts (`CXOzonicDevice`): outputs **4**, mixer channels **8**, inputs **4**, headphone **2**, aux-monitor switches = outputs − headphone (vt `0x18` − vt `0x60`) = 2 (unused: no aux UI). `ReceiveHeadphoneSourceValueChange` is empty.
* UI classes: `CFWOzDeviceSettings`, `CFWOzMixerView` / `CFWOzMixerChannelPairView`, `CFWOzHardwareView`, `CFWOzMiniMetersView`. **No** output view, global-settings (level controller) view or phones view.
* `GetTabInfo` → **3 tabs**, base resource `0x7d2` (mixer / hardware / about per the manual p.12-14). `GetViewMenuID` `0xe9`; strings resource `0x46a` (product name 1/2, manual name 3); open-file types `0x46a`.

## 2. Mixer
* 4 pairs (`MapMixerChannelPairToChannelIDs`: 1 → 1/2, 2 → 3/4, 3 → 5/6, 4 → 7/8; reverse in `MapMixerChannelIDToChannelPair`). Pair widgets: `CFWOzMixerChannelPairView::HasChannelAuxControls` 0, `HasAssignPairControl` 0, `HasChannelVUMeters` = `[+0xf4]`, `HasPairLinkControl` = `[+0xf5]` (per-pane flags from the resource). `MapMessageToHWPairID(msg)` = 2 if msg = `0x84`, else 1 — the two routing buttons (out 1/2, out 3/4).
* `CFWOzMixerView::LoadUIElements` adds four pair panes in the order `0xcf1, 0xcf2, 0xcef, 0xcf0` and four output meters `0xcf9-0xcfc`. Which pane is inputs and which is SW returns: ~~hypothesis pairs 1-2 = inputs~~ **settled by the simulator (capture 109): 1/2 sw rtn, 3/4 sw rtn, 1/2 in, 3/4 in.**
* `MapOutputChannelPairToChannelIDs`: pair 1 → 1/2, pair 2 → 3/4; `MapOutputPairToControlGroup` / `MapMixerPairToControlGroup` = 0 (no level-controller groups).

## 3. Cookies → keys (`CFWOzDeviceSettings::ReadSettingsFromHardware` `0x83876`)
Device-level reads (vt `0x24`): `0x5e9`, `0x5eb`, `0x5ec`, `0x5f3` (whole arrays into `+0xe8`, `+0xf4`, `+0x100`, `+0x10c`). Indexed reads (vt `0x30`), with the fallback used when the read fails:

| Cookie | Index | Width | Kext key (translator, P7-fup §… / P13) | Fallback on read failure |
|---|---|---|---|---|
| `0x5eb` | 1-4 | 4 | `MAInputPan2[n]` | ch 1-2 = 0 (centre); ch 3 = −64, ch 4 = +64 |
| `0x5ec` | 1-8 | 4 | `MAInputLevels` / `MASWReturnLevels` (bus chosen by `ChooseMixerBusAndChannelIndex`) | 0 |
| `0x5ee` | pairs 1-4 | 1 | `MA<bus>Link` | off for pair 1, on for pairs 2-4 |
| `0x5ef` | pairs 1-4 | 1 | `MA<bus>Solo` | off |
| `0x5f0` | pairs 1-4 | 1 | `MA<bus>Mute` | off |
| `0x5f1` | pairs 1-4 | 2 | `MA<bus>RoutingV2` (bit 0 = out 1/2, bit 1 = out 3/4) | odd pairs → out 1/2, even pairs → out 3/4 |
| `0x5e9` / `0x5f3` | — | — | peak page (mixer / output meters), P9 | — |
| `0x5fe` | — | 1 | status flag (meaning unverified, PNAP) | 1 |
| `0x601` | — | 4 | `MASampleRate` (1 s deferred on write) | 44100 |
| `0x602` | — | 2 | not decoded here | 1 |
| `0x613` | — | 1 | ASIO-DM (Windows-only cookie, present) | 0 |
| `0x614` | — | 1 | `MAEnableStereoPairEngines` | 0 |

Defaults before any read (ctor `0x82ada`): levels −64 (`0xffffffc0`) ×8, pans 0, link/solo/mute off, `[+0xd8]` = 1, rate 0, `[+0xe0]` = 1, meter ranges −64..0 dB.

## 4. Hardware tab
`CFWOzHardwareView`: sample-rate display, bit depth, buffer size, sync-source buttons and ASIO-DM loaders/listeners/adapters are all empty (5-byte functions); only the base view's elements remain. Matches the kext (internal clock only, Q-OZ-0 §3) and the manual (rate detected; buffer size Windows-only).

## 5. Discovery path (what a simulated Ozonic must answer)
* `MAServiceNotification initWithDictionary:…` stores the matching dictionary's **`IOProviderClass`**, calls `IOServiceAddMatchingNotification(port, "IOServiceMatched", dict, ServiceDispatchCallback, self, &iter)` and drains the iterator immediately (`ServiceDispatchCallback(self, iter)`).
* `ServiceDispatchCallback` → `MAIOKitService initWithService:` (`IOObjectRetain`) → `CDeviceList::AddDevice` → `CXDevice::FetchDeviceForService` (dup check on property **`GUID`**) → model constructor (`FWOzonicConstructor`) → `CXDevice::CXDevice`: `IOServiceOpen(service, task, 0, &conn)`, `IOConnectMapMemory(conn, 1, …)`, reads `MAMetaAllProperties` and `MAFirmwareInfo` (80 bytes), `IOConnectSetNotificationPort(conn, 0, port, 0)` (P1, P2), then the per-key reads above.
* `MAIOKitService parent` → `IORegistryEntryGetParentEntry(service, "IOService")` (the nub).
* Panel IOKit imports (26): `IOConnectMapMemory`, `IOConnectMethodScalarIScalarO`, `IOConnectSetNotificationPort`, `IOConnectUnmapMemory`, `IOIteratorNext`, `IOMasterPort`, `IONotificationPortCreate`, `IONotificationPortGetMachPort`, `IONotificationPortGetRunLoopSource`, `IOObjectConformsTo`, `IOObjectGetClass`, `IOObjectRelease`, `IOObjectRetain`, `IORegistryEntryCreateCFProperties`, `IORegistryEntryCreateCFProperty`, `IORegistryEntryGetChildIterator`, `IORegistryEntryGetName`, `IORegistryEntryGetParentEntry`, `IORegistryEntrySetCFProperties`, `IORegistryEntrySetCFProperty`, `IORegistryGetRootEntry`, `IOServiceAddMatchingNotification`, `IOServiceClose`, `IOServiceGetMatchingServices`, `IOServiceMatching`, `IOServiceOpen` (`nm -u`, v1.5.2 panel).

## 6. Open
1. ~~Screens~~ done (capture 109). 2. ~~Pane order and buses~~ done. 3. ~~`setProperties` per control~~ done (two drags missed: sw rtn 1/2 right fader, in 3/4 pan L — same keys as their neighbours).
4. ~~1.4 vs 1.5.2~~ 1.5.2 runs on 10.6.8 under the simulator (capture 109 run 5): same mixer screen; start-up differs only in the user-client selector (506 vs 4). Its control sweep not run yet.
5. Meters under simulation: frozen in both 1.4 and 1.5.2 (capture 109); `GetHWSetting(0x5e9/0x5f3)` returns values not taken from the simulated type-1 page — decode where `CXDevice::GetHWSetting` reads them.
6. Sample rate shows 0 Hz under simulation (not from `MASampleRate`; presumably CoreAudio).
