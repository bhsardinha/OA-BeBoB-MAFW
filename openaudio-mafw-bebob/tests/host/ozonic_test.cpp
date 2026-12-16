// Host test of the Ozonic module's kernel-free parts (plan BUILD_OZONIC_PLAN_v3 K-2 / K-4): tables, MapChannelAndFunctionBlock per kind,
// MapRoutingParameters per row, the AV/C frames the generic setters then send, and the channel map through the base converters.
// Expected values from A1 Q-OZ-0 (and its update block; R146, R149), written by hand. When the private reference slice is present
// (../_extracted/kext/M-AudioFireWireBeBoB.x86_64-slice, private repo only) the tables are also compared byte for byte with the official kext.
// Build + run (from openaudio-mafw-bebob/): tests/host/run.sh
#include "OzonicTables.h"
#include "OzonicMixerMap.h"
#include "FWAvcFrames.h"
#include "FWSamples.h"
#include <stdio.h>
#include <string.h>
#include <vector>

static int fails = 0;
static void ok(bool c, const char *what) { printf("%s %s\n", c ? "OK  " : "FAIL", what); if (!c) fails++; }
static void map(uint32_t kind, uint8_t ch, uint32_t wantRet, uint8_t wantFb, uint8_t wantCh, const char *what)
{
    FWFunctionBlockMapping m = { kind, 0x77, ch, 0 };
    uint32_t r = OzonicMapChannel(m);
    char b[160]; snprintf(b, sizeof b, "kind %u ch %u -> ret %x fb %02x ch %u   (%s)", kind, ch, r, m.fb, m.ch, what);
    ok(r == wantRet && (r != 0 || (m.fb == wantFb && m.ch == wantCh)), b);
}
static void route(uint32_t kind, uint32_t pair, uint32_t mixer, uint32_t wantRet, uint8_t wantFb, uint8_t wantPlug, const char *what)
{
    FWRouting r = { kind, pair, mixer, 0xEE, 0xEE };
    uint32_t ret = OzonicMapRouting(r);
    char b[160]; snprintf(b, sizeof b, "route kind %u pair %u mixer %u -> ret %x fb %u plug %u   (%s)", kind, pair, mixer, ret, r.fb, r.plug, what);
    ok(ret == wantRet && (wantRet != 0 || wantFb == 0xEE || (r.fb == wantFb && r.plug == wantPlug && r.srcPair == 1 && r.dstMixer == 1)), b);
}

// optional: compare with the official kext (private repo)
static std::vector<unsigned char> slice()
{
    std::vector<unsigned char> v;
    FILE *f = fopen("../_extracted/kext/M-AudioFireWireBeBoB.x86_64-slice", "rb");
    if (!f) return v;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    v.resize(n); if (fread(&v[0], 1, n, f) != (size_t)n) v.clear(); fclose(f);
    return v;
}
static uint32_t u32(const std::vector<unsigned char> &k, size_t a) { uint32_t x; memcpy(&x, &k[a], 4); return x; }
static uint64_t u64(const std::vector<unsigned char> &k, size_t a) { uint64_t x; memcpy(&x, &k[a], 8); return x; }

int main()
{
    // ---- tables (Q-OZ-0 §2) ----
    ok(kOzonicChannels.in == 4 && kOzonicChannels.inStream == 4 && kOzonicChannels.out == 4 && kOzonicChannels.outStream == 4 && kOzonicChannels.midi == 1,
       "sDeviceChannels: 4 / 4 / 4 / 4 / MIDI 1");
    ok(kOzonicChannels.channelMap[0] == kOzonicChannelMap && kOzonicChannels.channelMap[1] == kOzonicChannelMap && kOzonicChannels.channelMap[2] == 0,
       "channel maps: +0x18 = +0x20 = kInputChannelMap, +0x28 = 0");
    ok(kOzonicRates[0].whole == 44100 && kOzonicRates[1].whole == 48000 && kOzonicRates[2].whole == 88200 && kOzonicRates[3].whole == 96000 && kOzonicRates[4].whole == 0,
       "rates 44.1 / 48 / 88.2 / 96 kHz, zero-terminated");
    ok(!strcmp(kOzonicPortNames[0], "Keyboard") && !strcmp(kOzonicPortNames[1], "External"), "MIDI ports: Keyboard, External");
    ok(OzonicRoundTripLatencyForFDF(2) == 0xd0 && OzonicRoundTripLatencyForFDF(3) == 0x156 && OzonicRoundTripLatencyForFDF(4) == 0x172 &&
       OzonicRoundTripLatencyForFDF(1) == 0xc2, "latency by FDF");

    std::vector<unsigned char> k = slice();
    if (k.empty()) printf("SKIP slice comparison (private ../_extracted not present)\n");
    else {
        bool t = true;
        const uint32_t want[6] = { 4, 4, 4, 4, 1, 0 };
        for (int i = 0; i < 6; i++) t = t && u32(k, 0x4af00 + 4 * i) == want[i];
        t = t && u64(k, 0x4af18) == 0x2fa90 && u64(k, 0x4af20) == 0x2fa90 && u64(k, 0x4af28) == 0 && u64(k, 0x4af30) == 0x2faa0 && u64(k, 0x4af38) == 0x2faa0;
        for (int g = 0; g < 5; g++) for (int j = 0; j < 4; j++) t = t && u32(k, 0x4af40 + 16 * g + 4 * j) == kOzonicChannels.group[g][j];
        ok(t, "slice: sDeviceChannels @0x4af00 equals kOzonicChannels");
        bool m = true; for (int i = 0; i < 4; i++) m = m && u32(k, 0x2fa90 + 4 * i) == kOzonicChannelMap[i];
        ok(m, "slice: kInputChannelMap @0x2fa90 = {0,2,1,3}");
        bool r = true; for (int i = 0; i < 5; i++) r = r && u64(k, 0x2faa0 + 8 * i) == kOzonicRates[i].whole;
        ok(r, "slice: rates @0x2faa0");
        bool rt = true;
        for (int i = 0; i < 8; i++) {
            const size_t a = 0x2fad0 + 16 * i;
            rt = rt && u32(k, a) == kOzonicRouteTable[i].kind && u32(k, a + 4) == kOzonicRouteTable[i].srcPair && u32(k, a + 8) == kOzonicRouteTable[i].dstMixer
                    && k[a + 12] == kOzonicRouteTable[i].fb && k[a + 13] == kOzonicRouteTable[i].plug;
        }
        ok(rt, "slice: _kRouteTable.34909 @0x2fad0 equals kOzonicRouteTable");
        const uint64_t p0 = u64(k, 0x4afe0), p1 = u64(k, 0x4afe8);
        ok(!strcmp((const char *)&k[p0], "Keyboard") && !strcmp((const char *)&k[p1], "External"), "slice: kPortNames @0x4afe0");
    }

    // ---- MapChannelAndFunctionBlock @0x16b28 ----
    for (uint32_t kind : { 0u, 1u, 2u, 4u, 5u, 7u, 8u, 9u }) map(kind, 1, 0xE00002C2, 0, 0, "refused kind");
    map(3, 1, 0, 1, 1, "SW return 1 -> fb 1 ch 1"); map(3, 2, 0, 1, 2, "SW return 2 -> fb 1 ch 2");
    map(3, 3, 0, 2, 1, "SW return 3 -> fb 2 ch 1"); map(3, 4, 0, 2, 2, "SW return 4 -> fb 2 ch 2");
    map(3, 5, 0xE00002C2, 0, 0, "SW return 5: bad argument");
    map(6, 1, 0, 3, 1, "input 1 -> fb 3 ch 1"); map(6, 2, 0, 3, 2, "input 2 -> fb 3 ch 2");
    map(6, 3, 0, 4, 1, "input 3 -> fb 4 ch 1"); map(6, 4, 0, 4, 2, "input 4 -> fb 4 ch 2");
    map(6, 0, 0xE00002C2, 0, 0, "input 0: bad argument");
    map(10, 7, 0, 0x77, 7, "kind 10: success, fb/ch unchanged");

    // ---- MapRoutingParameters @0x16f28 ----
    route(1, 1, 1, 0, 1, 0, "sw 1/2 -> out 1/2"); route(1, 1, 2, 0, 2, 0, "sw 1/2 -> out 3/4");
    route(1, 2, 1, 0, 1, 1, "sw 3/4 -> out 1/2"); route(1, 2, 2, 0, 2, 1, "sw 3/4 -> out 3/4");
    route(0, 1, 1, 0, 1, 2, "in 1/2 -> out 1/2"); route(0, 1, 2, 0, 2, 2, "in 1/2 -> out 3/4");
    route(0, 2, 1, 0, 1, 3, "in 3/4 -> out 1/2"); route(0, 2, 2, 0, 2, 3, "in 3/4 -> out 3/4");
    route(1, 3, 1, 0xE00002C2, 0, 0, "pair 3: bad argument"); route(1, 1, 3, 0xE00002C2, 0, 0, "mixer 3: bad argument");
    route(2, 1, 1, 0, 0xEE, 0xEE, "kind 2: no row, still success (unlike the Audiophile)");

    // ---- frames (Q-AP0-avc-mixer §1 formats) ----
    FWFunctionBlockMapping m = { 3, 0, 3, 0 }; OzonicMapChannel(m);
    uint8_t f[12]; FWAvcFeatureFrame(f, m.fb, 2, m.ch, (uint16_t)(-12 << 7));
    const uint8_t f1[12] = { 0x00, 0x08, 0xB8, 0x81, 0x02, 0x10, 0x02, 0x01, 0x02, 0x02, 0xFA, 0x00 };
    ok(!memcmp(f, f1, 12), "frame: SW return 3 = -6 dB -> 00 08 B8 81 02 10 02 01 02 02 FA 00");
    FWFunctionBlockMapping p = { 6, 0, 2, 0 }; OzonicMapChannel(p);
    FWAvcFeatureFrame(f, p.fb, 3, p.ch, (uint16_t)(-(-255) << 7));
    const uint8_t f2[12] = { 0x00, 0x08, 0xB8, 0x81, 0x03, 0x10, 0x02, 0x02, 0x03, 0x02, 0x7F, 0x80 };
    ok(!memcmp(f, f2, 12), "frame: input 2 pan -255 (generic SetInputPan sends -v) -> 00 08 B8 81 03 10 02 02 03 02 7F 80");
    FWRouting r = { 0, 2, 1, 0, 0 }; OzonicMapRouting(r);
    uint8_t c[16]; FWAvcMixerConnectFrame(c, true, r.fb, r.plug, 1, 1);
    const uint8_t f3[16] = { 0x00, 0x08, 0xB8, 0x82, 0x01, 0x10, 0x04, 0x03, 0x01, 0x01, 0x03, 0x02, 0x00, 0x00, 0x00, 0x00 };
    ok(!memcmp(c, f3, 16), "frame: in 3/4 -> out 1/2 connect, first channel -> 00 08 B8 82 01 10 04 03 01 01 03 02 00 00 00 00");

    // ---- channel map through the base converters: wire order 1, 3, 2, 4 both ways ----
    // input: two frames of 4 wire slots + 1 MIDI quadlet; samples are AM824 big-endian-on-the-wire values whose payload = slot number
    UInt32 wire[10]; SInt32 host[8];
    for (int fr = 0; fr < 2; fr++) { for (int s = 0; s < 4; s++) { UInt32 v = (UInt32)(0x400000 + 0x100 * fr + s) & 0xFFFFFF; UInt32 q = 0x40000000u | v;
        wire[fr * 5 + s] = ((q & 0xFF) << 24) | ((q & 0xFF00) << 8) | ((q >> 8) & 0xFF00) | (q >> 24); } wire[fr * 5 + 4] = 0x80000000u; }
    FWConvertSampleFramesFromInput(wire, host, 4, 4, 2, kOzonicChannelMap, true);
    bool in = true;
    for (int fr = 0; fr < 2; fr++) for (int s = 0; s < 4; s++) in = in && (host[fr * 4 + kOzonicChannelMap[s]] & 0xFFFFFF) == (UInt32)((0x400000 + 0x100 * fr + s) & 0xFFFFFF);
    ok(in, "input: wire slot k -> host map[k] (wire 1,3,2,4 -> host 1,2,3,4), MIDI quadlet skipped");
    SInt32 src[4] = { 0x100, 0x200, 0x300, 0x400 }; UInt32 out[5] = { 0, 0, 0, 0, 0 };
    FWRemapSampleFramesForOutput(src, out, 4, 4, 1, kOzonicChannelMap, 0, true);
    bool o = true; for (int h = 0; h < 4; h++) o = o && out[kOzonicChannelMap[h]] != 0 && (out[kOzonicChannelMap[h]] & 0xFF) == 0x40;
    ok(o && out[1] != out[2], "output: host k -> wire map[k] (AM824 label 0x40), slots 1 and 2 swapped");

    printf("%s\n", fails ? "SOME CHECKS FAILED" : "ALL OK");
    return fails ? 1 : 0;
}
