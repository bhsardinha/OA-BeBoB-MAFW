// OpenAudio Glue driver - what one IO cycle costs, against a simulated tap, paced like the real thing on a real-time thread (make -C driver timing).
// Every channel with everything on, the FX fed, the mix with Desk, Vari-mu, Tape, compressor and limiter. usage: driver-timing [seconds per case]
#include "GlueDevice.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <mach/mach_time.h>
#include <mach/thread_policy.h>
#include <pthread.h>
#include <sys/sysctl.h>
#include <vector>
using namespace gluedrv;
static OSStatus P(AudioServerPlugInHostRef, AudioObjectID, UInt32, const AudioObjectPropertyAddress *) { return noErr; }
static OSStatus C(AudioServerPlugInHostRef, CFStringRef, CFPropertyListRef *o) { *o = nullptr; return noErr; }
static OSStatus W(AudioServerPlugInHostRef, CFStringRef, CFPropertyListRef) { return noErr; }
static OSStatus D(AudioServerPlugInHostRef, CFStringRef) { return noErr; }
static OSStatus R(AudioServerPlugInHostRef, AudioObjectID, UInt64, void *) { return noErr; }
static AudioServerPlugInHostInterface gHost = { P, C, W, D, R };
static const uint32_t kCh = 16, kFQ = 17;
static double gSeconds = 4;
static bool gDual = false;             // "dual": two units, larger buffers, and what leaving a stage out gives

struct Unit {
    GlueTapPage page; std::vector<uint32_t> ring; Device *dev;
    Unit(AudioObjectID id, Workers *w, int quality, bool all, int without = 0)      // without: 1 Tape, 2 Vari-mu, 4 FX sends, 8 channels 9-16 (off)
    {
        memset(&page, 0, sizeof page);
        page.magic = kGlueTapMagic; page.version = kGlueTapVersion; page.generation = 1; page.state = kGlueTapRunning; page.rateHz = 48000;
        page.inChannels = page.wireQuadlets = kCh; page.frameQuads = kFQ; page.ringFrames = kGlueTapRingFrames; page.ringBytes = kFQ * 4 * kGlueTapRingFrames;
        for (uint32_t c = 0; c < kGlueTapMaxChannels; c++) page.map[c].slot = (uint16_t)c;
        page.wrapCount = 5; page.wrapHostTime = mach_absolute_time();
        ring.resize((size_t)kFQ * kGlueTapRingFrames); uint32_t r = id * 7919 + 1;
        for (auto &q : ring) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; const uint32_t v = (uint32_t)((int32_t)r >> 11) & 0xffffff; q = 0x40u | ((v >> 16) & 0xff) << 8 | ((v >> 8) & 0xff) << 16 | (v & 0xff) << 24; }   // noise, -18 dBFS peaks
        dev = new Device(id, IO_OBJECT_NULL, &gHost, w);
        TapClient *t = new TapClient(); t->attachForTest(&page, ring.data(), (uint32_t)(ring.size() * 4));
        UnitInfo i; i.guid = id; i.guidHex = "0x1"; i.name = "t"; i.clockDomain = 1; i.inputLatency = 113; i.inputSafetyOffset = 48;
        dev->attachForTest(t, i);
        UnitSettings s; s.quality = quality;
        if (all) {
            s.variMu = 2;
            if (without & 8) for (uint32_t c = 8; c < kCh; c++) s.channel[c].on = false;
            for (int k = 0; k < glue::kStageCount; k++) s.global.level[k] = 2;
            if (without & 1) s.global.level[glue::kStageTape] = 0;
            if (without & 2) s.variMu = 0;
            for (uint32_t c = 0; c < kCh; c++) { s.channel[c].thresholdDb = -24; s.channel[c].source = (uint8_t)(c % glue::kSourceCount); s.channel[c].highpass = s.channel[c].lowpass = 1; s.channel[c].sendOn = without & 4 ? 0 : 7; for (auto &b : s.channel[c].band) b.gainDb = 3; }
        }
        CFPropertyListRef p = SettingsToPlist(s, kGlueTapMaxChannels); set(kGluePropertySettings, p); CFRelease(p);
        dev->performConfigurationChange();
        if (all) {
            CFMutableDictionaryRef m = CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks), d = CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
            auto put = [&](CFStringRef k, double v) { CFNumberRef n = CFNumberCreate(nullptr, kCFNumberDoubleType, &v); CFDictionarySetValue(m, k, n); CFRelease(n); };
            put(CFSTR("desk"), 2); put(CFSTR("variMu"), 2); put(CFSTR("tape"), 2); put(CFSTR("threshold"), -20); put(CFSTR("limiter"), 1); put(CFSTR("limitThreshold"), -6);
            CFDictionarySetValue(d, CFSTR("master"), m); set(kGluePropertyMix, d); CFRelease(m); CFRelease(d);
        }
        dev->startIO(); Float64 st; UInt64 h, z; dev->zeroTimeStamp(st, h, z);
    }
    void set(AudioObjectPropertySelector sel, CFPropertyListRef p) { AudioObjectPropertyAddress a = { sel, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster }; if (dev->set(dev->deviceID(), a, 0, nullptr, sizeof p, &p) != noErr) printf("set refused\n"); }
};

static void *Main(void *)
{
    mach_timebase_info_data_t tb; mach_timebase_info(&tb);
    const double ns = (double)tb.numer / tb.denom;
    int logical = 1; size_t len = sizeof logical; sysctlbyname("hw.logicalcpu", &logical, &len, nullptr, 0);
    Workers w; w.start(std::min(3, std::max(0, logical - 1)));
    printf("%d logical processors, %d workers; us per cycle: median, 99 %%, most; share of the cycle at 99 %%; cycles over their time\n", logical, w.threads());
    std::vector<float> out(2048 * 40);
    const char *left[3] = { "all, 8 ch each", "everything on", "everything on" }; const int skip[3] = { 8, 0, 0 };
    for (int cas = 0; cas < (gDual ? 3 : 4); cas++) {
        const int quality = cas == (gDual ? 2 : 0) ? glue::kQualityLive : glue::kQualityStudio, units = gDual || cas == 3 ? 2 : 1; const bool all = gDual || cas != 1;
        std::vector<Unit *> u; for (int i = 0; i < units; i++) u.push_back(new Unit((AudioObjectID)(100 + 10 * cas + 4 * i), &w, quality, all, gDual ? skip[cas] : 0));
        for (uint32_t frames : gDual ? std::vector<uint32_t>{ 32, 64, 128, 512 } : std::vector<uint32_t>{ 32, 64, 128 }) {
            const double periodNs = frames / 48000.0 * 1e9;
            thread_time_constraint_policy_data_t p; p.period = (uint32_t)(periodNs / ns); p.computation = (uint32_t)(periodNs * 0.5 / ns); p.constraint = (uint32_t)(periodNs / ns); p.preemptible = 1;
            thread_policy_set(pthread_mach_thread_np(pthread_self()), THREAD_TIME_CONSTRAINT_POLICY, (thread_policy_t)&p, THREAD_TIME_CONSTRAINT_POLICY_COUNT);
            const int cycles = (int)(gSeconds * 48000 / frames); std::vector<double> t; t.reserve((size_t)cycles);
            const uint64_t start = mach_absolute_time();
            for (int k = 0; k < cycles; k++) {
                mach_wait_until(start + (uint64_t)(k * periodNs / ns));
                const int64_t at = 5ll * kGlueTapRingFrames + (int64_t)k * frames;
                for (Unit *x : u) x->page.writeOff = (uint32_t)((at + frames + 60) % kGlueTapRingFrames) * kFQ * 4;
                const uint64_t a = mach_absolute_time();
                for (Unit *x : u) x->dev->readInput((Float64)at, frames, out.data());
                if (k > 20) t.push_back((mach_absolute_time() - a) * ns / 1000);
            }
            std::sort(t.begin(), t.end());
            const double us = periodNs / 1000, p99 = t[(size_t)(t.size() * 0.99)]; long over = 0; for (double x : t) over += x > us;
            printf("%-6s %d unit%s %-14s %3u samples (%4.0f us): %5.0f %5.0f %5.0f   %3.0f %%   %ld of %zu\n", glue::QualityName(quality), units, units > 1 ? "s" : " ", gDual ? left[cas] : (all ? "everything on" : "nothing on"), frames, us, t[t.size() / 2], p99, t.back(), 100 * p99 / us, over, t.size());
            fflush(stdout);
        }
        for (Unit *x : u) { delete x->dev; delete x; }
    }
    w.stop();
    return nullptr;
}
int main(int argc, char **argv)
{
    if (argc > 1) gSeconds = atof(argv[1]);
    gDual = argc > 2;
    pthread_t t; pthread_create(&t, nullptr, &Main, nullptr); pthread_join(t, nullptr);
    return 0;
}
