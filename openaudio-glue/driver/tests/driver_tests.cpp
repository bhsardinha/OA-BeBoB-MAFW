// OpenAudio Glue driver - host tests of the device's IO path against a simulated Glue tap (make -C driver test). No kext, no
// Core Audio daemon: a page and an AM824 ring in memory, laid out as an FW1814 in ADAT mode (16 inputs + 1 MIDI quadlet), and a fake
// host for storage and notifications.
#include "GlueDevice.h"
#include <mach/mach_time.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <vector>

using namespace gluedrv;

static int gFailures = 0;
static void check(bool cond, const char *msg) { if (!cond) { gFailures++; printf("FAIL: %s\n", msg); } }

// ---- fake host ----
static CFMutableDictionaryRef gStore;
static int gChanged = 0;
static OSStatus HPropertiesChanged(AudioServerPlugInHostRef, AudioObjectID, UInt32, const AudioObjectPropertyAddress *) { gChanged++; return noErr; }
static OSStatus HCopy(AudioServerPlugInHostRef, CFStringRef key, CFPropertyListRef *out)
{
    CFTypeRef v = CFDictionaryGetValue(gStore, key);
    *out = v ? CFRetain(v) : nullptr;
    return noErr;
}
static OSStatus HWrite(AudioServerPlugInHostRef, CFStringRef key, CFPropertyListRef v) { CFDictionarySetValue(gStore, key, v); return noErr; }
static OSStatus HDelete(AudioServerPlugInHostRef, CFStringRef key) { CFDictionaryRemoveValue(gStore, key); return noErr; }
static OSStatus HRequest(AudioServerPlugInHostRef, AudioObjectID, UInt64, void *) { return noErr; }
static AudioServerPlugInHostInterface gHostIf = { HPropertiesChanged, HCopy, HWrite, HDelete, HRequest };

// ---- the simulated unit: FW1814, ADAT mode, 48 kHz ----
static const uint32_t kCh = 16, kFQ = 17;                  // 16 audio quadlets + 1 MIDI per wire frame
static const uint32_t kFxEnd = kCh + 6, kOut = kFxEnd + 2; // the device's channels: the inputs, then Plate, Echo and Room returns (L, R), then Mix L, R
struct Sim {
    GlueTapPage page;
    std::vector<uint32_t> ring;
    Sim()
    {
        memset(&page, 0, sizeof page);
        page.magic = kGlueTapMagic; page.version = kGlueTapVersion; page.generation = 3; page.state = kGlueTapRunning;
        page.rateHz = 48000; page.inChannels = kCh; page.wireQuadlets = kCh; page.frameQuads = kFQ;
        page.ringFrames = kGlueTapRingFrames; page.ringBytes = kFQ * 4 * kGlueTapRingFrames;
        // FW1814Device::GetGlueInputMap (kext): host 0 <- 0, 1 <- 4, 2..7 <- 1, 5, 2, 6, 3, 7 delayed 16, 8.. <- same slot
        static const uint16_t wire[8] = { 0, 4, 1, 5, 2, 6, 3, 7 }, delay[8] = { 0, 0, 16, 16, 16, 16, 16, 16 };
        for (uint32_t c = 0; c < kGlueTapMaxChannels; c++) { page.map[c].slot = (uint16_t)c; page.map[c].delay = 0; }
        for (uint32_t c = 0; c < 8; c++) { page.map[c].slot = wire[c]; page.map[c].delay = delay[c]; }
        ring.resize((size_t)kFQ * kGlueTapRingFrames);
        uint32_t r = 0x9e3779b9u;
        for (auto &q : ring) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; q = (r & 0xffffff00u) | 0x40u; }   // label byte 0 = 0x40
        page.wrapCount = 5;
        page.wrapHostTime = mach_absolute_time();
        page.writeOff = 1600 * kFQ * 4;                    // frames up to 1599 of this lap have arrived. The kext's rule accepts a
                                                           // block only if it ends within 2048 frames behind this position.
    }
};

static UnitInfo Info()
{
    UnitInfo i;
    i.guid = 0xD6C040012337FULL; i.guidHex = "0xD6C040012337F"; i.name = "FireWire 1814 Glue";
    i.clockDomain = 210538784; i.inputLatency = 113; i.inputSafetyOffset = 48;
    return i;
}

static inline int32_t Unpack(uint32_t x) { return (int32_t)(((x & 0xff00u) << 16) | (x & 0xff0000u) | ((x >> 24) << 8)) >> 8; }

// The kext's own conversion for frames [0, frames): com_openaudio_FW1814Device::WorkaroundFor1814InputDelay (history of 16 frames,
// zero-initialised) followed by FWInt24ScaledToFloat32. Copied from the kext source, frame by frame.
static std::vector<float> KextReference(const Sim &s, uint32_t frames)
{
    std::vector<float> out((size_t)frames * kCh);
    uint32_t hist[16 * 6] = {}; uint32_t counter = 0;
    for (uint32_t f = 0; f < frames; f++) {
        const uint32_t *src = &s.ring[(size_t)f * kFQ];
        uint32_t *h = &hist[((++counter) & 0xf) * 6];
        const uint32_t o0 = h[0], o1 = h[1], o2 = h[2], o3 = h[3], o4 = h[4], o5 = h[5];
        h[0] = src[1]; h[1] = src[2]; h[2] = src[3]; h[3] = src[5]; h[4] = src[6]; h[5] = src[7];
        int32_t d[16];
        d[0] = Unpack(src[0]); d[1] = Unpack(src[4]);
        d[2] = Unpack(o0); d[3] = Unpack(o3); d[4] = Unpack(o1); d[5] = Unpack(o4); d[6] = Unpack(o2); d[7] = Unpack(o5);
        for (int i = 8; i < 16; i++) d[i] = Unpack(src[i]);
        for (uint32_t c = 0; c < kCh; c++) out[(size_t)f * kCh + c] = (float)d[c] * 1.1920928955078125e-07f;
    }
    return out;
}

static void SetSettings(Device *d, CFDictionaryRef plist)
{
    AudioObjectPropertyAddress a = { kGluePropertySettings, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
    CFPropertyListRef p = plist;
    check(d->set(d->deviceID(), a, 0, nullptr, sizeof p, &p) == noErr, "settings: set accepted");
}

static void SetNumber(Device *d, CFStringRef key, double v)
{
    CFNumberRef n = CFNumberCreate(kCFAllocatorDefault, kCFNumberDoubleType, &v);
    CFDictionaryRef p = CFDictionaryCreate(kCFAllocatorDefault, (const void **)&key, (const void **)&n, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    SetSettings(d, p);
    CFRelease(p); CFRelease(n);
}

static Device *NewDevice(Sim &s, Workers *w, AudioObjectID id)
{
    Device *d = new Device(id, IO_OBJECT_NULL, &gHostIf, w);
    TapClient *t = new TapClient();
    t->attachForTest(&s.page, s.ring.data(), (uint32_t)(s.ring.size() * 4));
    d->attachForTest(t, Info());
    SetNumber(d, CFSTR("out"), 0);                         // Output at 0 dB, the default: these tests compare bits
    return d;
}

static CFDictionaryRef AllFull()
{
    UnitSettings s;
    s.global.outputDb = 0;
    for (int k = 0; k < glue::kStageCount; k++) s.global.level[k] = (uint8_t)(glue::StageOptionCount(k) - 1);
    for (uint32_t c = 0; c < kGlueTapMaxChannels; c++) { s.channel[c].thresholdDb = -20; s.channel[c].source = (uint8_t)(c % glue::kSourceCount); s.channel[c].band[1].gainDb = 4; }
    s.channel[3].on = false;
    return SettingsToPlist(s, kGlueTapMaxChannels);
}

int main()
{
    gStore = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    Workers none; none.start(0);
    Workers three; three.start(3);
    Sim sim;

    // 1. Timeline and bit-exact bypass against the kext's conversion.
    Device *d = NewDevice(sim, &none, 16);
    check(d->startIO() == noErr, "io: start");
    Float64 st = 0; UInt64 ht = 0, seed = 0;
    d->zeroTimeStamp(st, ht, seed);
    check(st == 5.0 * kGlueTapRingFrames && ht == sim.page.wrapHostTime, "timeline: zero time stamp = wrap count x 8192 at the wrap's host time");
    const std::vector<float> ref = KextReference(sim, 2048);
    AudioObjectPropertyAddress lat = { kAudioDevicePropertyLatency, kAudioObjectPropertyScopeInput, kAudioObjectPropertyElementMaster };
    UInt32 latency = 0, lsz = 0;
    d->get(d->deviceID(), lat, 0, nullptr, sizeof latency, lsz, &latency);
    const uint32_t L = latency - 113;                      // Glue's fixed delay compensation at this rate
    check(L == 52, "latency: the unit's 113 plus the fixed compensation");
    std::vector<float> out(512 * kOut);
    d->readInput(st + 1000 - L, L, out.data());            // prime the compensation delay with the frames before 1000
    d->readInput(st + 1000, 512, out.data());
    bool exact = true;
    for (uint32_t i = 0; i < 512; i++) for (uint32_t c = 0; c < kCh; c++) {
        const float got = out[(size_t)i * kOut + c], want = ref[(size_t)(1000 - L + i) * kCh + c];
        if (memcmp(&got, &want, 4) != 0) { if (exact) printf("first mismatch: frame %u channel %u: got %.9g want %.9g\n", 1000 + i, c, got, want); exact = false; }
    }
    bool returnsSilent = true;
    for (uint32_t i = 0; i < 512; i++) for (uint32_t c = kCh; c < kFxEnd; c++) if (out[(size_t)i * kOut + c] != 0.0f) returnsSilent = false;
    check(returnsSilent, "fx: with no sends the returns are exact silence");
    check(exact, "bypass: bit-identical to the kext's WorkaroundFor1814InputDelay + FWInt24ScaledToFloat32, delayed by the fixed latency");

    // 2. Underrun: frames not written yet come out as silence (FWBaseEngine::ConvertInputSamplesCore rule).
    d->readInput(st + 1590, 512, out.data());
    bool silent = true;
    for (float v : out) if (v != 0.0f) silent = false;
    check(silent, "underrun: a block reaching past the write position is silent");

    // 3. A block across the ring's end is split, and both halves are read.
    sim.page.writeOff = 400 * kFQ * 4;                     // the next lap has reached frame 400
    d->readInput(st + 8000, 512, out.data());
    bool across = true;
    for (uint32_t i = L; i < 512; i++)                     // output i = input frame i - L (the first L continue the previous call)
        for (uint32_t c = 8; c < kCh; c++) {               // channels without delay: wire slot = channel
            const uint32_t f = (8000 + i - L) & 8191;
            const float want = (float)Unpack(sim.ring[(size_t)f * kFQ + c]) * 1.1920928955078125e-07f;
            if (out[(size_t)i * kOut + c] != want) across = false;
        }
    check(across, "wrap: a block from frame 8000 to 319 of the next lap reads both segments");
    sim.page.writeOff = 1600 * kFQ * 4;

    // 4. Settings: set, read back, persisted, and they change the sound; a channel switched off stays bit-exact.
    CFDictionaryRef full = AllFull();
    SetSettings(d, full);
    AudioObjectPropertyAddress a = { kGluePropertySettings, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
    CFPropertyListRef back = nullptr; UInt32 sz = 0;
    d->get(d->deviceID(), a, 0, nullptr, sizeof back, sz, &back);
    UnitSettings parsed;
    check(back && SettingsFromPlist(back, parsed) && parsed.global.level[glue::kStageDesk] == glue::kDeskSSLHigh && !parsed.channel[3].on &&
          parsed.channel[2].source == 2, "settings: read back what was set");
    if (back) CFRelease(back);
    check(CFDictionaryGetCount(gStore) == 1, "settings: persisted through the host's storage");
    d->readInput(st + 1000, 512, out.data());
    bool changed = false, offExact = true;
    for (uint32_t i = 0; i < 512; i++) {
        if (out[(size_t)i * kOut + 0] != ref[(size_t)(1000 - L + i) * kCh + 0]) changed = true;
        if (i >= L && memcmp(&out[(size_t)i * kOut + 3], &ref[(size_t)(1000 - L + i) * kCh + 3], 4) != 0) offExact = false;
    }
    check(changed, "settings: a processed channel differs from the input");
    check(offExact, "settings: the channel switched off is bit-exact");

    // 5. Worker threads: the same output as one thread, block after block.
    Sim simB;
    Device *one = NewDevice(simB, &none, 20), *many = NewDevice(simB, &three, 24);
    SetSettings(one, full); SetSettings(many, full);
    one->startIO(); many->startIO();
    Float64 s1, s2; UInt64 h1, h2, z1, z2;
    one->zeroTimeStamp(s1, h1, z1); many->zeroTimeStamp(s2, h2, z2);
    std::vector<float> o1(256 * kOut), o2(256 * kOut);
    bool same = true;
    for (int b = 0; b < 16; b++) {
        simB.page.writeOff = (uint32_t)(((b + 1) * 256 + 60) % kGlueTapRingFrames) * kFQ * 4;   // just past this block, as in real IO
        one->readInput(s1 + b * 256, 256, o1.data());
        many->readInput(s2 + b * 256, 256, o2.data());
        if (memcmp(o1.data(), o2.data(), o1.size() * 4) != 0) same = false;
        bool any = false;
        for (float x : o1) if (x != 0.0f) any = true;
        if (!any) same = false;                            // silence on both sides would match trivially
    }
    check(same, "workers: 3 worker threads give the same output as 1 thread over 16 blocks");

    // 6. Not locked yet: silence on the host clock, then a new seed when the real timeline appears.
    Sim simC;
    simC.page.wrapCount = 0;
    Device *e = NewDevice(simC, &none, 28);
    e->startIO();
    Float64 sa; UInt64 ha, za, zb;
    e->zeroTimeStamp(sa, ha, za);
    e->readInput(sa, 256, out.data());
    bool quiet = true;
    for (uint32_t i = 0; i < 256 * kOut; i++) if (out[i] != 0.0f) quiet = false;
    check(quiet, "locking: silence before the first wrap time stamp");
    simC.page.wrapCount = 3;
    e->zeroTimeStamp(sa, ha, zb);
    check(zb != za && sa == 3.0 * kGlueTapRingFrames, "locking: the real timeline comes with a new seed");

    // 6b. Stereo link through the device: channel 2 follows channel 1 (same settings, same gain reduction).
    {
        Sim simL;
        Device *lk = NewDevice(simL, &three, 32);
        UnitSettings ls;
        ls.global.outputDb = 0;
        ls.channel[0].thresholdDb = -30; ls.channel[0].linkNext = true; ls.channel[0].band[2].gainDb = 5;
        ls.channel[1].thresholdDb = 0;                     // ignored: the follower takes the leader's settings
        CFDictionaryRef lp = SettingsToPlist(ls, kGlueTapMaxChannels);
        SetSettings(lk, lp);
        CFRelease(lp);
        lk->startIO();
        Float64 ls0; UInt64 lh, lz;
        lk->zeroTimeStamp(ls0, lh, lz);
        std::vector<float> lo(256 * kOut);
        for (int b = 0; b < 8; b++) {
            simL.page.writeOff = (uint32_t)(((b + 1) * 256 + 60) % kGlueTapRingFrames) * kFQ * 4;
            lk->readInput(ls0 + b * 256, 256, lo.data());
        }
        AudioObjectPropertyAddress ma = { kGluePropertyMeters, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
        CFPropertyListRef mp = nullptr; UInt32 msz = 0;
        lk->get(lk->deviceID(), ma, 0, nullptr, sizeof mp, msz, &mp);
        bool sameGr = false;
        if (mp) {
            CFArrayRef gr = (CFArrayRef)CFDictionaryGetValue((CFDictionaryRef)mp, CFSTR("gr"));
            float g0 = 0, g1 = 1;
            CFNumberGetValue((CFNumberRef)CFArrayGetValueAtIndex(gr, 0), kCFNumberFloatType, &g0);
            CFNumberGetValue((CFNumberRef)CFArrayGetValueAtIndex(gr, 1), kCFNumberFloatType, &g1);
            sameGr = g0 < 0 && g1 < 0;                     // both compress (the follower got the leader's threshold)
            CFRelease(mp);
        }
        check(sameGr, "link: the follower compresses with the leader's settings");
        delete lk;
    }

    // 6c. The global colour stages are in every channel's path: stages only (compressor off, EQ flat), each stage alone and all four.
    {
        const char *what[5] = { "Transformer", "Tube", "Desk", "Tape", "all four" };
        for (int k = 0; k < 5; k++) {
            Sim simS;
            for (auto &q : simS.ring) q = (q & 0x00ffff00u) | 0x40u;          // quieter: top byte 0 -> about -48 dBFS at most per sample
            for (size_t i = 0; i < simS.ring.size(); i += 3) simS.ring[i] |= 0x08000000u;   // and some samples near -18 dBFS
            Device *sd = NewDevice(simS, &none, 36 + 4 * k);
            UnitSettings ss;
            ss.global.outputDb = 0;
            for (int st = 0; st < glue::kStageCount; st++)
                if (k == 4 || k == st) ss.global.level[st] = (uint8_t)(glue::StageOptionCount(st) - 1);
            CFDictionaryRef sp = SettingsToPlist(ss, kGlueTapMaxChannels);
            SetSettings(sd, sp); CFRelease(sp);
            sd->startIO();
            Float64 s0; UInt64 h0, z0; sd->zeroTimeStamp(s0, h0, z0);
            const std::vector<float> rref = KextReference(simS, 8192);
            std::vector<float> so(256 * kOut);
            int changedChannels = 0;
            bool changed[16] = {};
            for (int b = 0; b < 6; b++) {
                simS.page.writeOff = (uint32_t)(((b + 1) * 256 + 60) % kGlueTapRingFrames) * kFQ * 4;
                sd->readInput(s0 + b * 256, 256, so.data());
                if (b < 2) continue;
                for (uint32_t i = 0; i < 256; i++) for (uint32_t c = 0; c < kCh; c++)
                    if (so[(size_t)i * kOut + c] != rref[(size_t)(b * 256 + i - L) * kCh + c]) changed[c] = true;
            }
            for (uint32_t c = 0; c < kCh; c++) changedChannels += changed[c];
            char msg[96]; snprintf(msg, sizeof msg, "colour: %s changes every channel (%d of 16)", what[k], changedChannels);
            check(changedChannels == 16, msg);
            delete sd;
        }
    }

    // 6d. FX buses: each send reaches its own return, centre or left/right, at the send's level; bypass stops the sends; the Output applies.
    {
        Sim simF;
        for (uint32_t f = 0; f < kGlueTapRingFrames; f++) for (uint32_t q = 0; q < kFQ; q++) simF.ring[(size_t)f * kFQ + q] = 0x40u;        // silence ...
        for (uint32_t f = 0; f < kGlueTapRingFrames; f++) {                                                                               // ... but 9 and 11
            const int32_t v = (int32_t)(0.1 * 8388607.0 * sin(2 * 3.14159265358979 * 1500.0 * f / 48000.0));
            const uint32_t be = (uint32_t)v & 0xffffffu, wire = 0x40u | ((be >> 16) & 0xff) << 8 | ((be >> 8) & 0xff) << 16 | (be & 0xff) << 24;
            simF.ring[(size_t)f * kFQ + 8] = wire; simF.ring[(size_t)f * kFQ + 10] = wire;
        }
        auto energies = [&](const UnitSettings &us, double e[6], double *dry) {                        // the last 4096 of 24576 frames
            Device *fd = NewDevice(simF, &three, 60);
            CFDictionaryRef fp = SettingsToPlist(us, kGlueTapMaxChannels); SetSettings(fd, fp); CFRelease(fp);
            fd->startIO();
            Float64 f0; UInt64 fh, fz; fd->zeroTimeStamp(f0, fh, fz);
            std::vector<float> fo(256 * kOut);
            for (int k = 0; k < 6; k++) e[k] = 0;
            if (dry) *dry = 0;
            for (int b = 0; b < 96; b++) {
                simF.page.writeOff = (uint32_t)(((b + 1) * 256 + 60) % kGlueTapRingFrames) * kFQ * 4;
                fd->readInput(f0 + b * 256, 256, fo.data());
                if (b >= 80) for (uint32_t i = 0; i < 256; i++) { for (int k = 0; k < 6; k++) e[k] += pow(fo[(size_t)i * kOut + kCh + (size_t)k], 2); if (dry) *dry += pow(fo[(size_t)i * kOut + 8], 2); }
            }
            delete fd;
        };
        UnitSettings u; u.global.outputDb = 0;
        double e[6], dry = 0;
        for (int bus = 0; bus < glue::kFxCount; bus++) {
            UnitSettings v = u; v.channel[8].sendDb[bus] = 0; v.channel[8].sendOn = (uint8_t)(1 << bus);
            energies(v, e, &dry);
            bool own = e[2 * bus] > 1e-3 * dry && e[2 * bus + 1] > 1e-3 * dry, others = true;
            for (int k = 0; k < 6; k++) if (k / 2 != bus && e[k] != 0) others = false;
            char msg[96]; snprintf(msg, sizeof msg, "fx: a send to %s comes back on its own two channels, the others stay silent", glue::FxName(bus));
            check(own && others, msg);
        }
        UnitSettings v = u; v.fx.value[glue::kFxEcho][1] = 0; v.fx.value[glue::kFxEcho][2] = 100; v.fx.value[glue::kFxEcho][3] = 0;    // a clean, single echo
        v.channel[8].sendDb[glue::kFxEcho] = 0; v.channel[8].sendOn = 1 << glue::kFxEcho;
        double full[6], lower[6], linked[6], out6[6], off[6];
        energies(v, full, &dry);
        check(fabs(10 * log10(full[2] / dry) + 3.0) < 0.5, "fx: a channel on its own sends to the middle, -3 dB each side");
        v.channel[8].sendDb[glue::kFxEcho] = -20; energies(v, lower, nullptr);
        check(fabs(10 * log10(lower[2] / full[2]) + 20) < 0.5, "fx: the send knob sets the level");
        v.channel[8].sendDb[glue::kFxEcho] = 0; v.channel[8].linkNext = true; energies(v, linked, &dry);
        check(fabs(10 * log10(linked[2] / dry)) < 0.5 && linked[3] < 1e-9 * linked[2], "fx: a linked pair sends left and right (the right input is silent here)");
        {   // two sends of one channel at their own levels; a send that is off is silent whatever its level
            UnitSettings w = v; w.channel[8].linkNext = false; w.channel[8].sendDb[glue::kFxEcho] = -10; w.channel[8].sendDb[glue::kFxRoom] = 0; double two[6], one[6];
            w.channel[8].sendOn = (1 << glue::kFxEcho) | (1 << glue::kFxRoom); energies(w, two, nullptr);
            check(fabs(10 * log10(two[2] / full[2]) + 10) < 0.5 && two[4] > 0 && two[0] == 0, "fx: every send has its own level");
            w.channel[8].sendOn = 1 << glue::kFxEcho; energies(w, one, nullptr);
            check(one[4] == 0 && fabs(10 * log10(one[2] / two[2])) < 0.1, "fx: a send that is off is silent, the others don't move");
        }
        {   // the Echo send: lo-fi (4 kHz) by default, full range when switched; 80 Hz always
            auto echoAt = [&](double hz, bool lofi) {
                Sim t;
                for (uint32_t f = 0; f < kGlueTapRingFrames; f++) for (uint32_t q = 0; q < kFQ; q++) t.ring[(size_t)f * kFQ + q] = 0x40u;
                for (uint32_t f = 0; f < kGlueTapRingFrames; f++) {
                    const int32_t v = (int32_t)(0.1 * 8388607.0 * sin(2 * 3.14159265358979 * hz * f / 48000.0));
                    const uint32_t be = (uint32_t)v & 0xffffffu;
                    t.ring[(size_t)f * kFQ + 8] = 0x40u | ((be >> 16) & 0xff) << 8 | ((be >> 8) & 0xff) << 16 | (be & 0xff) << 24;
                }
                UnitSettings e; e.global.outputDb = 0; e.fx.value[glue::kFxEcho][1] = 0; e.fx.value[glue::kFxEcho][2] = 100; e.fx.value[glue::kFxEcho][3] = 0;
                e.channel[8].sendDb[glue::kFxEcho] = 0; e.channel[8].sendOn = 1 << glue::kFxEcho; e.channel[8].echoLofi = lofi;
                Device *ed = NewDevice(t, &three, 64);
                CFDictionaryRef ep = SettingsToPlist(e, kGlueTapMaxChannels); SetSettings(ed, ep); CFRelease(ep);
                ed->startIO(); Float64 e0; UInt64 eh, ez; ed->zeroTimeStamp(e0, eh, ez);
                std::vector<float> eo(256 * kOut); double en = 0;
                for (int b = 0; b < 96; b++) {
                    t.page.writeOff = (uint32_t)(((b + 1) * 256 + 60) % kGlueTapRingFrames) * kFQ * 4;
                    ed->readInput(e0 + b * 256, 256, eo.data());
                    if (b >= 80) for (uint32_t i = 0; i < 256; i++) en += pow(eo[(size_t)i * kOut + kCh + 2], 2);
                }
                delete ed;
                return 10 * log10(en + 1e-30);
            };
            const double mid = echoAt(1500, true), loHigh = echoAt(6000, true), hiHigh = echoAt(6000, false), low = echoAt(40, false);
            char msg[128]; snprintf(msg, sizeof msg, "fx: the Echo send is lo-fi by default (6 kHz %.1f dB under full range)", hiHigh - loHigh);
            check(hiHigh - loHigh > 8, msg);
            snprintf(msg, sizeof msg, "fx: and cut under 80 Hz (40 Hz %.1f dB under 1.5 kHz)", mid - low);
            check(mid - low > 25, msg);
        }
        v.channel[8].linkNext = false; v.global.outputDb = -6; energies(v, out6, nullptr);
        check(fabs(10 * log10(out6[2] / full[2]) + 6) < 0.1, "fx: the Output lowers the returns by the same amount, the effect hears the same level");
        v.global.outputDb = 0; v.bypass = true; energies(v, off, nullptr);
        check(off[2] == 0 && off[3] == 0, "fx: the unit's bypass stops the sends");
    }

    // 6e. Phase align: each channel read its own time back, polarity, the common wait while it is off or the unit is bypassed, and in the latency.
    {
        Sim simA;
        Device *ad = NewDevice(simA, &three, 80);
        UnitSettings as; as.global.outputDb = 0; as.waitMs = 3.0f; as.alignOn = true;                          // 144 frames at 48 kHz
        as.align[8].delayMs = 1.0f; as.align[9].delayMs = 0.0f; as.align[9].invert = true; as.align[10].delayMs = 5.0f;      // 48, 0, 240 frames; 11 (index) waits 144
        as.channel[8].linkNext = true;                                                                           // a link doesn't share delay or polarity
        CFDictionaryRef ap = SettingsToPlist(as, kGlueTapMaxChannels); SetSettings(ad, ap); CFRelease(ap);
        ad->performConfigurationChange();                                                                        // as the host does when the wait changes
        UInt32 al = 0; AudioObjectPropertyAddress la = { kAudioDevicePropertyLatency, kAudioObjectPropertyScopeInput, kAudioObjectPropertyElementMaster };
        ad->get(ad->deviceID(), la, 0, nullptr, sizeof al, sz, &al);
        check(al == 113 + L + 144, "align: the wait is part of the latency the DAW is told");
        ad->startIO();
        Float64 a0; UInt64 ah, az; ad->zeroTimeStamp(a0, ah, az);
        const std::vector<float> aref = KextReference(simA, 2048);
        std::vector<float> ao(512 * kOut);
        auto matches = [&](uint32_t ch, uint32_t back, float sign) {
            for (uint32_t i = 64; i < 512; i++) if (ao[(size_t)i * kOut + ch] != sign * aref[(size_t)(1000 + i - L - back) * kCh + ch]) return false;
            return true;
        };
        ad->readInput(a0 + 1000, 512, ao.data());
        check(matches(8, 48, 1) && matches(9, 0, -1) && matches(10, 240, 1), "align: every channel is read its own time back, with its polarity, to the sample");
        check(matches(11, 144, 1), "align: a channel outside the align waits like the rest");
        SetNumber(ad, CFSTR("align"), 0);
        ad->readInput(a0 + 1000, 512, ao.data());                                                                // crossfades
        ad->readInput(a0 + 1000, 512, ao.data());
        check(matches(8, 144, 1) && matches(9, 144, -1) && matches(10, 144, 1), "align: off, every channel waits the same; the polarity stays");
        SetNumber(ad, CFSTR("bypass"), 1);
        ad->readInput(a0 + 1000, 512, ao.data()); ad->readInput(a0 + 1000, 512, ao.data());
        check(matches(9, 144, 1), "align: the unit's bypass gives the raw polarity too");
        delete ad;
    }

    // 6f. A measuring run reads the raw inputs from the ring: a click train on two channels, the second 25 frames later and upside down.
    {
        Sim simM;
        for (auto &q : simM.ring) q = 0x40u;
        auto put = [&](uint32_t frame, uint32_t ch, double v) {
            const uint32_t be = (uint32_t)(int32_t)(v * 8388607.0) & 0xffffffu;
            simM.ring[(size_t)(frame & 8191) * kFQ + ch] = 0x40u | ((be >> 16) & 0xff) << 8 | ((be >> 8) & 0xff) << 16 | (be & 0xff) << 24;
        };
        int roles[16] = {}; roles[8] = glue::AlignMeter::kPartSnareTop; roles[9] = glue::AlignMeter::kPartBleed;
        CFMutableArrayRef ra = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
        for (int r : roles) { CFNumberRef n = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &r); CFArrayAppendValue(ra, n); CFRelease(n); }
        const void *rk = CFSTR("parts"), *rv = ra;
        CFDictionaryRef rq = CFDictionaryCreate(kCFAllocatorDefault, &rk, &rv, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        simM.page.writeOff = 0;
        AlignRun run;
        check(run.startForTest(&simM.page, simM.ring.data(), rq), "align run: starts with a reference");
        uint32_t seed = 99; std::vector<double> hist(64, 0.0);
        for (uint32_t t = 0; t < 48000 * 7; t++) {                                                              // a burst of noise every 0.6 s
            seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
            const double u = fmod(t / 48000.0, 0.6) - 0.3, v = u >= 0 && u < 0.15 ? 0.4 * exp(-u / 0.03) * (seed / 4294967295.0 * 2 - 1) : 0;
            hist[t & 63] = v;
            put(t, 8, v); put(t, 9, -0.5 * hist[(t - 25) & 63]);
            if (t % 384 == 383) { simM.page.writeOff = ((t + 1) & 8191) * kFQ * 4; run.step(); }
        }
        CFDictionaryRef st = run.copyStatus();
        auto num = [](CFDictionaryRef d, CFStringRef k) { double x = -99; CFTypeRef n = CFDictionaryGetValue(d, k); if (n) CFNumberGetValue((CFNumberRef)n, kCFNumberDoubleType, &x); return x; };
        check(num(st, CFSTR("state")) == AlignRun::kDone && num(st, CFSTR("hits")) == 8, "align run: eight hits heard through the ring");
        CFArrayRef list = (CFArrayRef)CFDictionaryGetValue(st, CFSTR("channels"));
        CFDictionaryRef nine = (CFDictionaryRef)CFArrayGetValueAtIndex(list, 9);
        check(fabs(num(nine, CFSTR("late")) * 48 - 25) < 0.6 && num(nine, CFSTR("inv")) == 1, "align run: 25 frames late and upside down, as it was played");
        CFRelease(st); CFRelease(rq); CFRelease(ra);
    }

    // 6g. The stereo mix: Mix L and R after the FX returns. A 1.5 kHz sine at -20 dBFS on channel 9; levels in dB over that channel's own.
    {
        Sim t;
        for (auto &q : t.ring) q = 0x40u;
        for (uint32_t f = 0; f < kGlueTapRingFrames; f++) {
            const int32_t v = (int32_t)(0.1 * 8388607.0 * sin(2 * 3.14159265358979 * 1500.0 * f / 48000.0));
            const uint32_t be = (uint32_t)v & 0xffffffu;
            t.ring[(size_t)f * kFQ + 8] = 0x40u | ((be >> 16) & 0xff) << 8 | ((be >> 8) & 0xff) << 16 | (be & 0xff) << 24;
        }
        struct M { double l, r; CFDictionaryRef meters; };
        auto prop = [](AudioObjectPropertySelector sel) { return AudioObjectPropertyAddress{ sel, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster }; };
        auto num = [](double v) { return CFNumberCreate(kCFAllocatorDefault, kCFNumberDoubleType, &v); };
        // the mix as the app sends it: every track at 0 dB in the middle but `at`, the limiter off
        auto plist = [&](int at, double db, double pan, double mute, double solo, int soloOther, bool unitB) {
            CFMutableDictionaryRef d = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
            CFMutableArrayRef tr = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
            for (int i = 0; i < 32; i++) {
                const double v[4] = { i == at ? db : 0, i == at ? pan : 0, i == at ? mute : 0, i == at ? solo : (i == soloOther ? 1.0 : 0.0) };
                CFMutableArrayRef a = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
                for (double x : v) { CFNumberRef n = num(x); CFArrayAppendValue(a, n); CFRelease(n); }
                CFArrayAppendValue(tr, a); CFRelease(a);
            }
            CFDictionarySetValue(d, CFSTR("track"), tr); CFRelease(tr);
            const void *u[2] = { unitB ? CFSTR("0xOTHER") : CFSTR("0xD6C040012337F"), unitB ? CFSTR("0xD6C040012337F") : CFSTR("0xOTHER") };
            CFArrayRef us = CFArrayCreate(kCFAllocatorDefault, u, 2, &kCFTypeArrayCallBacks); CFDictionarySetValue(d, CFSTR("units"), us); CFRelease(us);
            CFMutableDictionaryRef m = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
            CFNumberRef z = num(0); CFDictionarySetValue(m, CFSTR("limiter"), z); CFRelease(z);
            CFDictionarySetValue(d, CFSTR("master"), m); CFRelease(m);
            return (CFDictionaryRef)d;
        };
        auto at = [](CFDictionaryRef d, CFStringRef k, CFIndex i) { float x = -999; CFArrayRef a = d ? (CFArrayRef)CFDictionaryGetValue(d, k) : nullptr; if (a && i < CFArrayGetCount(a)) CFNumberGetValue((CFNumberRef)CFArrayGetValueAtIndex(a, i), kCFNumberFloatType, &x); return x; };
        auto run = [&](CFDictionaryRef mix, double outDb, std::vector<float> *keep) {
            Device *md = NewDevice(t, &three, 90);
            SetNumber(md, CFSTR("out"), outDb);
            if (mix) { CFPropertyListRef p = mix; check(md->set(md->deviceID(), prop(kGluePropertyMix), 0, nullptr, sizeof p, &p) == noErr, "mix: set accepted"); }
            md->startIO(); Float64 m0; UInt64 mh, mz; md->zeroTimeStamp(m0, mh, mz);
            std::vector<float> o(256 * kOut); M res = { 0, 0, nullptr }; double dry = 0;
            for (int b = 0; b < 64; b++) {
                t.page.writeOff = (uint32_t)(((b + 1) * 256 + 60) % kGlueTapRingFrames) * kFQ * 4;
                md->readInput(m0 + b * 256, 256, o.data());
                if (b == 40) { CFPropertyListRef first = nullptr; md->get(md->deviceID(), prop(kGluePropertyMixMeters), 0, nullptr, sizeof first, sz, &first); if (first) CFRelease(first); }   // like the app: each read asks for the next
                if (keep) keep->insert(keep->end(), o.begin(), o.end());
                if (b >= 48) for (uint32_t i = 0; i < 256; i++) { const float *x = &o[(size_t)i * kOut]; dry += x[8] * x[8]; res.l += x[kFxEnd] * x[kFxEnd]; res.r += x[kFxEnd + 1] * x[kFxEnd + 1]; }
            }
            res.l = 10 * log10(res.l / dry + 1e-20) + outDb; res.r = 10 * log10(res.r / dry + 1e-20) + outDb;          // over the channel before the Output
            CFPropertyListRef mp = nullptr; md->get(md->deviceID(), prop(kGluePropertyMixMeters), 0, nullptr, sizeof mp, sz, &mp);
            res.meters = (CFDictionaryRef)mp;
            // the audio stops: the bars empty, the loudness and the true peak stay until Reset
            md->stopIO(); CFPropertyListRef idle = nullptr, cleared = nullptr, one = kCFBooleanTrue;
            md->get(md->deviceID(), prop(kGluePropertyMixMeters), 0, nullptr, sizeof idle, sz, &idle);
            check(at((CFDictionaryRef)idle, CFSTR("rms"), 0) == -120 && at((CFDictionaryRef)idle, CFSTR("k12"), 0) == -120 && at((CFDictionaryRef)idle, CFSTR("lufs"), 0) == -120 && at((CFDictionaryRef)idle, CFSTR("gr"), 0) == 0, "mix meters: empty when nothing plays");
            check(at((CFDictionaryRef)idle, CFSTR("tp"), 0) == at(res.meters, CFSTR("tp"), 0) && at((CFDictionaryRef)idle, CFSTR("lufs"), 2) == at(res.meters, CFSTR("lufs"), 2), "mix meters: the results stay when nothing plays");
            md->set(md->deviceID(), prop(kGluePropertyMixMeters), 0, nullptr, sizeof one, &one);
            md->get(md->deviceID(), prop(kGluePropertyMixMeters), 0, nullptr, sizeof cleared, sz, &cleared);
            check(at((CFDictionaryRef)cleared, CFSTR("tp"), 0) == -120 && at((CFDictionaryRef)cleared, CFSTR("lufs"), 2) == -120, "mix meters: Reset works when nothing plays");
            if (idle) CFRelease(idle);
            if (cleared) CFRelease(cleared);
            delete md;
            return res;
        };
        auto go = [&](int i, double db, double pan, double mute, double solo, int other, bool b, double outDb) {
            CFDictionaryRef p = plist(i, db, pan, mute, solo, other, b); M m = run(p, outDb, nullptr); CFRelease(p); if (m.meters) CFRelease(m.meters); m.meters = nullptr; return m;
        };
        M m = go(8, 0, 0, 0, 0, -1, false, 0);
        printf("mix: a centred track %.2f / %.2f dB\n", m.l, m.r);
        check(fabs(m.l + 3) < 0.15 && fabs(m.r + 3) < 0.15, "mix: a track in the middle is 3 dB down on each side");
        m = go(8, 6, -100, 0, 0, -1, false, 0);  check(fabs(m.l - 6) < 0.3 && m.r < -90, "mix: the fader goes to +6 dB, hard left is only left");
        m = go(8, -20, 100, 0, 0, -1, false, 0); check(fabs(m.r + 20) < 0.15 && m.l < -90, "mix: -20 dB, hard right");
        m = go(8, 0, 0, 1, 0, -1, false, 0);     check(m.l < -90 && m.r < -90, "mix: mute");
        m = go(8, -64.5, 0, 0, 0, -1, false, 0); check(m.l < -90, "mix: a fader at the bottom is silent");
        m = go(8, 0, 0, 0, 0, 3, false, 0);      check(m.l < -90, "mix: another track's solo silences it");
        m = go(8, 0, 0, 0, 0, 20, false, 0);     check(m.l < -90, "mix: a solo on the other unit silences it too");
        m = go(24, -10, 0, 0, 0, -1, true, 0);   check(fabs(m.l + 13) < 0.15, "mix: unit B takes tracks 17-32");
        m = go(8, 0, 0, 0, 0, -1, false, -12);   check(fabs(m.l + 3) < 0.15, "mix: the Output is the level into the DAW, the mix doesn't move with it");

        for (int api = 1; api >= 0; api--) {   // the bus compressor's API mode by its keys: infinite over -40 dBFS brings any level to 0 VU, 2 dB over this tone. Then back to SSL
            CFDictionaryRef one = plist(8, 0, 0, 0, 0, -1, false); CFMutableDictionaryRef two = CFDictionaryCreateMutableCopy(kCFAllocatorDefault, 0, one);
            CFMutableDictionaryRef ms = CFDictionaryCreateMutableCopy(kCFAllocatorDefault, 0, (CFDictionaryRef)CFDictionaryGetValue(one, CFSTR("master")));
            const struct { CFStringRef k; double v; } set[4] = { { CFSTR("compMode"), (double)api }, { CFSTR("apiThreshold"), -40 }, { CFSTR("apiRatio"), 6 }, { CFSTR("apiDrive"), 0 } };
            for (auto &x : set) { CFNumberRef n = num(x.v); CFDictionarySetValue(ms, x.k, n); CFRelease(n); }
            CFDictionarySetValue(two, CFSTR("master"), ms); CFRelease(ms); CFRelease(one);
            const M a = run(two, 0, nullptr); CFRelease(two);
            printf("mix: %s mode: %+.2f / %+.2f dB\n", api ? "API" : "SSL", a.l, a.r);
            check(fabs(a.l - (api ? 2 : -3)) < 0.4 && fabs(a.r - (api ? 2 : -3)) < 0.4, "mix: the API mode's settings arrive, and SSL is back after it"); if (a.meters) CFRelease(a.meters);
        }

        CFDictionaryRef p = plist(8, 0, -100, 0, 0, -1, false); std::vector<float> all; M k = run(p, 0, &all);
        glue::ProtoPresets pre; pre.build(48000, glue::kQualityStudio); glue::MixBus bus; bus.reset(&pre, 1); const int late = bus.latency();
        double best = -1; int bestAt = -1;
        const size_t frames = all.size() / kOut;
        for (int lag = late - 15; lag <= late + 15; lag++) { double c = 0; for (size_t i = 8000; i + 64 < frames; i++) c += all[i * kOut + kFxEnd] * all[(i - (size_t)lag) * kOut + 8]; if (c > best) { best = c; bestAt = lag; } }   // under one period of 32 samples
        printf("mix: comes %d samples after the channels (told: %d)\n", bestAt, late);
        check(bestAt == late, "mix: arrives its told latency after the channels");
        check(fabs(at(k.meters, CFSTR("track"), 8) + 20) < 0.2 && at(k.meters, CFSTR("track"), 7) < -100, "mix meters: the track's peak");
        printf("mix meters: peak %.2f / %.2f, true peak %.2f, rms %.2f, k12 %.2f\n", at(k.meters, CFSTR("peak"), 0), at(k.meters, CFSTR("peak"), 1), at(k.meters, CFSTR("tp"), 0), at(k.meters, CFSTR("rms"), 0), at(k.meters, CFSTR("k12"), 0));
        check(fabs(at(k.meters, CFSTR("peak"), 0) + 20) < 0.3 && at(k.meters, CFSTR("peak"), 1) < -90, "mix meters: left and right");
        CFRelease(k.meters);

        // read back, stored, and loaded again by the next device; the settings of 1.2
        Device *st = NewDevice(t, &none, 94); CFPropertyListRef sp = p, back = nullptr;
        st->set(st->deviceID(), prop(kGluePropertyMix), 0, nullptr, sizeof sp, &sp);
        st->get(st->deviceID(), prop(kGluePropertyMix), 0, nullptr, sizeof back, sz, &back);
        check(back && CFEqual(back, p), "mix: reads back as it was sent"); if (back) CFRelease(back);
        check(CFDictionaryContainsKey(gStore, CFSTR("mix-0xD6C040012337F")), "mix: stored for its unit");
        CFStringRef junk = CFSTR("junk"); sp = junk;
        check(st->set(st->deviceID(), prop(kGluePropertyMix), 0, nullptr, sizeof sp, &sp) != noErr, "mix: something else is refused");
        AudioObjectPropertyAddress la = { kAudioDevicePropertyLatency, kAudioObjectPropertyScopeInput, kAudioObjectPropertyElementMaster };
        UInt32 l0 = 0, l1 = 0; st->get(st->deviceID(), la, 0, nullptr, sizeof l0, sz, &l0);
        SetNumber(st, CFSTR("quality"), glue::kQualityLive); st->performConfigurationChange();
        st->get(st->deviceID(), la, 0, nullptr, sizeof l1, sz, &l1);
        printf("quality: latency Studio %u, Live %u samples (the unit's 113 included)\n", l0, l1);
        check(l1 < l0, "quality: Live is shorter, and the DAW is told");
        delete st; CFRelease(p);
        CFDictionaryRemoveValue(gStore, CFSTR("mix-0xD6C040012337F"));
        UnitSettings a12, b12; a12.quality = 2; a12.variMu = 3; a12.ips = 15;
        CFDictionaryRef q = SettingsToPlist(a12, kCh); SettingsFromPlist(q, b12); CFRelease(q);
        check(b12.quality == 2 && b12.variMu == 3 && b12.ips == 15, "settings: Quality, Vari-mu and ips round-trip");
    }

    // 6g. Two units, each with its own sample count from its own start: what enters both at the same time leaves both at the same time, tape on.
    {
        Sim sa, sb; sb.page.wrapCount = 1234; sb.page.wrapHostTime = sa.page.wrapHostTime;
        for (uint32_t f = 0; f < kGlueTapRingFrames; f++) for (uint32_t c = 0; c < kCh; c++) {           // quiet: the tape's clip noise is each channel's own
            const uint32_t v = (uint32_t)(int32_t)(200000 * sin(2 * 3.14159265358979 * (f % 64) * (c % 4 + 1) / 64.0)); uint32_t q = 0x40u | ((v >> 16) & 0xffu) << 8 | ((v >> 8) & 0xffu) << 16 | (v & 0xffu) << 24;
            sa.ring[(size_t)f * kFQ + c] = sb.ring[(size_t)f * kFQ + c] = q;
        }
        Device *a = NewDevice(sa, &none, 100), *b = NewDevice(sb, &three, 104); UnitSettings ts; ts.global.outputDb = 0; ts.global.level[glue::kStageTape] = 2; ts.variMu = 1;
        CFDictionaryRef tp = SettingsToPlist(ts, kCh); std::vector<float> oa(1024 * kOut), ob(1024 * kOut); double worst = 0, moved = 0; std::vector<float> still(1024);
        Float64 za = 0, zb = 0; UInt64 h = 0, sd = 0;
        for (Device *x : { a, b }) { SetSettings(x, tp); x->startIO(); }
        a->zeroTimeStamp(za, h, sd); b->zeroTimeStamp(zb, h, sd);
        for (int k = 0; k < 60; k++) {
            for (Sim *x : { &sa, &sb }) x->page.writeOff = ((((uint32_t)k + 1) * 1024 + 64) % kGlueTapRingFrames) * kFQ * 4;
            a->readInput(za + k * 1024.0, 1024, oa.data()); b->readInput(zb + k * 1024.0, 1024, ob.data());
            if (k < 20) continue;
            for (uint32_t i = 0; i < 1024; i++) for (uint32_t c = 0; c < kCh; c++) worst = fmax(worst, fabs(oa[i * kOut + c] - ob[i * kOut + c]));
            if (k == 20) for (uint32_t i = 0; i < 1024; i++) still[i] = oa[i * kOut + 3];
            else for (uint32_t i = 0; i < 1024; i++) moved = fmax(moved, fabs(oa[i * kOut + 3] - still[i]));
        }
        printf("two units, one tape: they differ by %.1e; the tape itself moves the sound by %.1e\n", worst, moved);
        check(moved > 1e-4 && worst < moved / 50, "two units: one tape clock, the same moment on both");
        CFRelease(tp); delete a; delete b;
    }

    // 7. Properties Core Audio needs.
    AudioObjectPropertyAddress p = { kAudioDevicePropertyLatency, kAudioObjectPropertyScopeInput, kAudioObjectPropertyElementMaster };
    UInt32 v = 0;
    d->get(d->deviceID(), p, 0, nullptr, sizeof v, sz, &v);
    check(v == 113 + L, "properties: input latency = the unit's + the fixed compensation");
    p.mSelector = kAudioDevicePropertySafetyOffset; d->get(d->deviceID(), p, 0, nullptr, sizeof v, sz, &v);
    check(v == 48, "properties: input safety offset = the unit's");
    p.mSelector = kAudioDevicePropertyClockDomain; p.mScope = kAudioObjectPropertyScopeGlobal; d->get(d->deviceID(), p, 0, nullptr, sizeof v, sz, &v);
    check(v == 210538784, "properties: clock domain = the unit's");
    AudioStreamBasicDescription f = {};
    p.mSelector = kAudioStreamPropertyVirtualFormat; d->get(d->streamID(), p, 0, nullptr, sizeof f, sz, &f);
    check(f.mChannelsPerFrame == kOut && f.mSampleRate == 48000 && f.mBitsPerChannel == 32, "properties: 16 inputs + 6 FX returns + the mix, float32 at 48 kHz");
    for (uint32_t c = 0; c < 8; c++) {
        static const char *want[8] = { "Plate L", "Plate R", "Echo L", "Echo R", "Room L", "Room R", "Mix L", "Mix R" };
        AudioObjectPropertyAddress na = { kAudioObjectPropertyElementName, kAudioObjectPropertyScopeInput, kCh + 1 + c };
        CFStringRef n = nullptr; char b[64] = {};
        if (d->hasProperty(d->deviceID(), na) && d->get(d->deviceID(), na, 0, nullptr, sizeof n, sz, &n) == noErr && n) { CFStringGetCString(n, b, sizeof b, kCFStringEncodingUTF8); CFRelease(n); }
        check(strcmp(b, want[c]) == 0, "properties: the FX returns and the mix are named");
    }
    UnitSettings fresh, round;
    CFDictionaryRef empty = CFDictionaryCreate(kCFAllocatorDefault, nullptr, nullptr, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    check(SettingsFromPlist(empty, fresh) && fresh.global.outputDb == 0 && fresh.channel[0].sendOn == 0 && fresh.channel[0].sendDb[1] == -12, "settings: saved before 1.1: Output 0 dB, sends off, -12 dB when switched on");
    CFRelease(empty);
    fresh.global.outputDb = -9; fresh.channel[5].sendDb[0] = 3; fresh.channel[5].sendDb[2] = -20; fresh.channel[5].sendOn = 5; fresh.channel[5].echoLofi = false; fresh.channel[4].highpass = 2; fresh.channel[4].lowpass = 3; fresh.fx.value[glue::kFxRoom][1] = 1.25f;
    CFDictionaryRef rp = SettingsToPlist(fresh, kCh); SettingsFromPlist(rp, round); CFRelease(rp);
    check(round.global.outputDb == -9 && round.channel[5].sendDb[0] == 3 && round.channel[5].sendDb[1] == -12 && round.channel[5].sendDb[2] == -20 && round.channel[5].sendOn == 5 && !round.channel[5].echoLofi && round.channel[4].echoLofi && round.channel[4].highpass == 2 && round.channel[4].lowpass == 3 && round.fx.value[glue::kFxRoom][1] == 1.25f, "settings: Output, filters, sends and FX round-trip");
    CFStringRef uid = nullptr;
    p.mSelector = kAudioDevicePropertyDeviceUID; d->get(d->deviceID(), p, 0, nullptr, sizeof uid, sz, &uid);
    char ub[128] = {}; if (uid) { CFStringGetCString(uid, ub, sizeof ub, kCFStringEncodingUTF8); CFRelease(uid); }
    check(strcmp(ub, "com.openaudio.glue:0xD6C040012337F") == 0, "properties: UID com.openaudio.glue:<GUID>");

    CFRelease(full);
    three.stop(); none.stop();
    if (gFailures) { printf("%d FAILURE(S)\n", gFailures); return 1; }
    printf("ALL PASS\n");
    return 0;
}
