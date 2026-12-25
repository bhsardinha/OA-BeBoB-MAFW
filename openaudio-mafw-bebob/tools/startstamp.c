// Bench tool (R166): recording offset per stream start, by Core Audio's own time stamps (what a DAW places a take by) and by plain frame counting
// (looplat's way), in the same run. One click a second on one output; loopback cable OUT n -> any IN.
//   startstamp OUT [STARTS [SECONDS]]     defaults 10 starts of 4 s. Refuses to run while the interface is in use.
// Columns per click: input channel, offset by time stamps, offset by counting, jumps seen so far in the input / output time stamps (frames).
// Build: cc -o startstamp startstamp.c -framework CoreAudio -framework CoreFoundation
#include <CoreAudio/CoreAudio.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
typedef struct { int ch; double stamp, count, jumpIn, jumpOut, rate; } Hit;
static Hit gHit[256]; static volatile int gHits;
static int gOut; static double gRate; static double gOutN, gInN, gClickN, gClickT, gNextIn, gNextOut, gJumpIn, gJumpOut; static int gArmed, gSeen[64];
static OSStatus io(AudioObjectID d, const AudioTimeStamp *now, const AudioBufferList *in, const AudioTimeStamp *it, AudioBufferList *out, const AudioTimeStamp *ot, void *c) {
    (void)d; (void)now; (void)c;
    if (out && out->mNumberBuffers) {
        float *o = out->mBuffers[0].mData; UInt32 ch = out->mBuffers[0].mNumberChannels, n = out->mBuffers[0].mDataByteSize / (ch * 4);
        memset(o, 0, out->mBuffers[0].mDataByteSize);
        if (gOutN > 0) gJumpOut += ot->mSampleTime - gNextOut;
        gNextOut = ot->mSampleTime + n;
        for (UInt32 i = 0; i < n; i++) if (fmod(gOutN + i, gRate) == 24000) { o[i * ch + gOut - 1] = 0.9f; gClickN = gOutN + i; gClickT = ot->mSampleTime + i; gArmed = 1; memset(gSeen, 0, sizeof gSeen); }
        gOutN += n;
    }
    if (in && in->mNumberBuffers) {
        const float *x = in->mBuffers[0].mData; UInt32 ch = in->mBuffers[0].mNumberChannels, n = in->mBuffers[0].mDataByteSize / (ch * 4);
        if (gInN > 0) gJumpIn += it->mSampleTime - gNextIn;
        gNextIn = it->mSampleTime + n;
        if (gArmed) for (UInt32 i = 0; i < n; i++) for (UInt32 k = 0; k < ch && k < 64; k++)
            if (!gSeen[k] && gInN + i > gClickN && fabsf(x[i * ch + k]) > 0.03f && gHits < 256) {
                gSeen[k] = 1; Hit *h = &gHit[gHits]; h->ch = k + 1; h->stamp = it->mSampleTime + i - gClickT; h->count = gInN + i - gClickN; h->jumpIn = gJumpIn; h->jumpOut = gJumpOut; gHits++;
            }
        gInN += n;
    }
    return 0;
}
int main(int argc, char **argv) {
    if (argc < 2) { puts("usage: startstamp OUT [STARTS [SECONDS]]"); return 2; }
    gOut = atoi(argv[1]); int starts = argc > 2 ? atoi(argv[2]) : 10, secs = argc > 3 ? atoi(argv[3]) : 4;
    AudioObjectPropertyAddress a = { kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, 0 }; UInt32 sz = 0; AudioObjectID dev = 0;
    AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &a, 0, NULL, &sz); AudioObjectID *ids = malloc(sz); AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, &sz, ids);
    for (UInt32 i = 0; i < sz / sizeof *ids; i++) {
        CFStringRef u = NULL; UInt32 n = sizeof u; char b[256] = ""; AudioObjectPropertyAddress ua = { kAudioDevicePropertyDeviceUID, kAudioObjectPropertyScopeGlobal, 0 };
        AudioObjectGetPropertyData(ids[i], &ua, 0, NULL, &n, &u); if (u) CFStringGetCString(u, b, sizeof b, kCFStringEncodingUTF8);
        if (strncmp(b, "com_m_audio_FWEngine2", 21) == 0) dev = ids[i];
    }
    if (!dev) { puts("no interface"); return 1; }
    UInt32 run = 0, n = sizeof run; AudioObjectPropertyAddress ra = { kAudioDevicePropertyDeviceIsRunningSomewhere, kAudioObjectPropertyScopeGlobal, 0 };
    AudioObjectGetPropertyData(dev, &ra, 0, NULL, &n, &run); if (run) { puts("the interface is in use: stop audio first"); return 1; }
    AudioObjectPropertyAddress sr = { kAudioDevicePropertyNominalSampleRate, kAudioObjectPropertyScopeGlobal, 0 }; n = sizeof gRate; AudioObjectGetPropertyData(dev, &sr, 0, NULL, &n, &gRate);
    AudioDeviceIOProcID p; AudioDeviceCreateIOProcID(dev, io, NULL, &p); double lo = 1e9, hi = -1e9;
    for (int s = 1; s <= starts; s++) {
        gHits = 0; gOutN = gInN = gJumpIn = gJumpOut = 0; gArmed = 0; gClickN = 1e18;
        AudioDeviceStart(dev, p); sleep(secs); AudioDeviceStop(dev, p); usleep(700000);
        printf("start %2d:", s);
        for (int i = 0; i < gHits; i++) { Hit *h = &gHit[i]; printf("  in%d %.0f/%.0f (%.0f/%.0f)", h->ch, h->stamp, h->count, h->jumpIn, h->jumpOut); if (h->stamp < lo) lo = h->stamp; if (h->stamp > hi) hi = h->stamp; }
        puts(gHits ? "" : "  no click came back"); fflush(stdout);
    }
    if (hi >= lo) printf("by time stamps: %.0f to %.0f frames, spread %.0f\n", lo, hi, hi - lo);
    AudioDeviceDestroyIOProcID(dev, p); return 0;
}
