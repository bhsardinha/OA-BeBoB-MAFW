// M-Audio Ozonic profile (module Models/Ozonic; plan BUILD_OZONIC_PLAN_v3 P-1..P-5). The official panel's CXOzonicDevice counts and CFWOz* views
// (A2-PNOZ §1-§4; screens and control map: capture 109), drawn in our panel's layout. The Ozonic's driver publishes only the mixer
// (FWSettingsLevels with SW returns 4 + inputs 4, Q-OZ-0 §4): output levels, phones level and phones source are hardware sliders and knobs,
// there is no aux bus, level controller, A/B switch, digital I/O or clock choice -- so no Output tab, no aux/ctrl on the strips, no level
// controller or main mute/dim in the sidebar.
import AppKit

final class OzonicProfile: DeviceProfile {
    static let shared = OzonicProfile()

    let productName = "Ozonic"
    let windowTitle = "M-Audio Ozonic"
    let aboutPhoto = "ozonic-front"                     // Resources/ozonic-front.png: cut-out of docs/ozonic front panel.jpg (user-supplied), 118 px high like the other models
    let aboutTitle = "Ozonic"
    let aboutCaption = "M-Audio Ozonic"                 // the About banner adds the edition (PanelEdition.caption)
    let counts = TranslatorCounts(outputs: 4, mixer: 8, inputs: 4, headphone: 2)   // CXOzonicDevice @0x73032-0x73050 (PNOZ §1)
    /// kSupportedInputRatesArray @0x2faa0 (kext OzonicTables.h): 44.1-96 kHz
    let defaultRates: [UInt32] = [44100, 48000, 88200, 96000]
    /// _vendor/firmware-1.11.2 Ozonic.bcd header build 2005-09-05 09:10:22 (= ctl-services normal.rs Ozonic unit)
    let minimumFirmware = "20050905091022"
    /// cookie 0x5f1, two destination flags: bit 0 = out 1/2 (mixer fb 1), bit 1 = out 3/4 (mixer fb 2) (PNOZ §3, Q-OZ-0 update 3, capture 109)
    let routeLabels = ["1/2", "3/4"]
    let phonesSources: [PhonesSource] = []              // the phones source is the "stream select" knob on the unit (manual p.3-5)
    /// internal clock only (kext SetBlankSlateClockSource = 0; no SIGNAL SOURCE command): shown, not selectable
    let hardware = HardwarePlan(sync: [SyncOption(title: "Internal", sync: .internalUnmuted, enabled: { _ in false })],
                                digitalPorts: false, abSwitchTitle: "", abSheetName: "", abSwitch: false)
    var peakSWReturnsFirst: Bool { return true }        // meter page [inputs 0-3 | SW returns 4-7 | outputs 8-11] (kext ReadHSCIData, Q-OZ-0 update 6)
    var levelControllerTargets: [MARotaryMask.Group] { return [] }
    var hasOutputPage: Bool { return false }
    var mixerAuxSends: Bool { return false }
    var mainOutputMuteDim: Bool { return false }

    // No model card: MADirectMonitoringActive ("unmute all inputs") is redundant with the input mute buttons on the Mac; hidden (user, 2026-12-14).
    func hardwareCard(_ ctx: PanelContext) -> HardwareCard? { return nil }

    // Mixer panes as the official panel orders them (capture 109): 1/2 sw rtn, 3/4 sw rtn, 1/2 in, 3/4 in; output-bus meters 1/2, 3/4.
    func mixer(_ l: ChannelLayout) -> MixerPlan {
        let p = peaks
        return MixerPlan(pageNote: nil,
                         returns: [StripPlan(title: "Return 1/2", pair: 1, enabled: true), StripPlan(title: "Return 3/4", pair: 2, enabled: true)],
                         returnBus: nil,
                         inputs: [StripPlan(title: "Mic / Inst 1-2", pair: 1, enabled: true), StripPlan(title: "Line 3/4", pair: 2, enabled: true)],
                         inputsNote: nil,
                         bus: [MeterGroupPlan(title: "Output Bus", labels: ["1/2", "3/4"], slots: [[p.output(1), p.output(2)], [p.output(3), p.output(4)]],
                                              enabled: [true, true])])
    }

    /// No Output tab (hasOutputPage = false); kept empty for the protocol.
    func output(_ l: ChannelLayout) -> OutputPlan {
        return OutputPlan(mainTitle: "", main: [], digitalBus: nil, otherTitle: "", other: [], bus: nil)
    }

    // The official compact window: input 1-4, sw rtn 1-4, output 1-4 (capture 109 04-view-mini.png)
    func meters(_ l: ChannelLayout, narrow: Bool) -> [(String, [MeterItem])] {
        let p = peaks
        func it(_ label: String, _ slots: [Int], _ group: String) -> MeterItem { return MeterItem(label: label, slots: slots, group: group, enabled: true) }
        return [("Input", (1...4).map { it("\($0)", [p.input($0)], $0 <= 2 ? "Mic / Inst" : "Line") }),
                ("Software Return", (1...4).map { it("\($0)", [p.swReturn($0)], "") }),
                ("Output", (1...4).map { it("\($0)", [p.output($0)], "Analog") })]
    }
}
