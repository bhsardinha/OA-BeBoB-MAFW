// OpenAudio Glue - glue-dualcheck: streams the inputs of the "Dual FireWire 1814 Glue" aggregate (nothing is played, no setting is changed) and
// reports breaks in the stream, coreaudiod's share of the CPU and, per unit, how many samples each Glue channel comes after its raw copy: both
// units must show the same number. With a channel off (or everything Off) the two are also bit-identical.
//   cc -O2 -mmacosx-version-min=10.13 glue_dualcheck.c -framework CoreAudio -framework CoreFoundation -o glue-dualcheck
//   ./glue-dualcheck [seconds, 20] [buffer, 128]
#include <CoreAudio/CoreAudio.h>
#include <CoreFoundation/CoreFoundation.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define MAXCH 96
#define KEEP (48000 * 4)
static float *gRec[MAXCH]; static volatile int gN, gCh, gBreaks, gBlocks; static double gLast; static int gFr; static volatile int gOver;
static OSStatus proc(AudioObjectID d, const AudioTimeStamp *now, const AudioBufferList *in, const AudioTimeStamp *t, AudioBufferList *out, const AudioTimeStamp *ot, void *c)
{
    (void)d; (void)now; (void)ot; (void)c; int base = 0, fr = 0;
    for (UInt32 b = 0; out && b < out->mNumberBuffers; b++) memset(out->mBuffers[b].mData, 0, out->mBuffers[b].mDataByteSize);
    for (UInt32 b = 0; in && b < in->mNumberBuffers; b++) {
        const int ch = (int)in->mBuffers[b].mNumberChannels; const float *s = in->mBuffers[b].mData; fr = (int)(in->mBuffers[b].mDataByteSize / (4 * ch));
        for (int k = 0; k < ch && base + k < MAXCH; k++) if (gBlocks > 200 && gN + fr <= KEEP) for (int f = 0; f < fr; f++) gRec[base + k][gN + f] = s[f * ch + k];
        base += ch;
    }
    if (gBlocks > 200 && gN + fr <= KEEP) gN += fr;
    if (gBlocks > 200 && fabs(t->mSampleTime - gLast - gFr) > 0.5) gBreaks++;
    gLast = t->mSampleTime; gFr = fr; gCh = base; gBlocks++; return noErr;
}
static OSStatus over(AudioObjectID o, UInt32 n, const AudioObjectPropertyAddress *a, void *c) { (void)o; (void)n; (void)a; (void)c; gOver++; return noErr; }
int main(int argc, char **argv)
{
    const int secs = argc > 1 ? atoi(argv[1]) : 20; UInt32 buf = argc > 2 ? (UInt32)atoi(argv[2]) : 128;
    AudioObjectPropertyAddress a = { kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, 0 }; UInt32 size = 0; AudioDeviceID dev = 0;
    AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &a, 0, NULL, &size); AudioObjectID *ids = malloc(size); AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, &size, ids);
    for (UInt32 i = 0; i < size / sizeof *ids; i++) {
        CFStringRef u = NULL; UInt32 z = sizeof u; char s[256] = ""; AudioObjectPropertyAddress na = { kAudioObjectPropertyName, kAudioObjectPropertyScopeGlobal, 0 }; AudioObjectGetPropertyData(ids[i], &na, 0, NULL, &z, &u);
        if (u) { CFStringGetCString(u, s, sizeof s, kCFStringEncodingUTF8); CFRelease(u); } if (!strcmp(s, "Dual FireWire 1814 Glue")) dev = ids[i];
    }
    if (!dev) { puts("no \"Dual FireWire 1814 Glue\""); return 1; }
    for (int k = 0; k < MAXCH; k++) gRec[k] = calloc(KEEP, 4);
    AudioObjectPropertyAddress fa = { kAudioDevicePropertyBufferFrameSize, kAudioObjectPropertyScopeGlobal, 0 }, oa = { kAudioDeviceProcessorOverload, kAudioObjectPropertyScopeGlobal, 0 };
    AudioObjectSetPropertyData(dev, &fa, 0, NULL, sizeof buf, &buf); AudioObjectAddPropertyListener(dev, &oa, over, NULL);
    AudioDeviceIOProcID p; AudioDeviceCreateIOProcID(dev, proc, NULL, &p); const OSStatus e = AudioDeviceStart(dev, p); if (e) { printf("start: %d\n", (int)e); return 1; }
    sleep((unsigned)secs / 2); printf("coreaudiod while streaming (%% of one core): "); fflush(stdout); system("top -l 2 -s 3 -stats command,cpu | grep coreaudiod | tail -1"); sleep((unsigned)(secs - secs / 2));
    AudioDeviceStop(dev, p); AudioDeviceDestroyIOProcID(dev, p);
    printf("%d inputs, buffer %d, %d blocks: %d breaks, %d overloads\n", gCh, gFr, gBlocks, gBreaks, gOver);
    const int raw = 48;                                     // Glue A 1-24, Glue B 25-48, unit A 49-64, unit B 65-80
    for (int k = 0; gCh == 80 && k < 32; k++) {
        const int g = k < 16 ? k : k + 8, r = raw + k; const float *x = gRec[r], *y = gRec[g]; double best = -2, pk = 0; int at = 0, same = 0;
        for (int i = 0; i < gN; i++) if (fabs(x[i]) > pk) pk = fabs(x[i]);
        if (pk < 1e-7) continue;                            // digital silence: nothing to compare
        for (int lag = -400; lag <= 400; lag++) { double xy = 0, xx = 0, yy = 0; for (int i = 1000; i < 49000; i++) { const double u = x[i], v = y[i + lag]; xy += u * v; xx += u * u; yy += v * v; } const double q = xy / sqrt(xx * yy + 1e-30); if (q > best) { best = q; at = lag; } }
        for (int i = 1000; i < gN - 1000; i++) same += x[i] == y[i + at];
        printf("  unit %c ch %2d: peak %6.1f dBFS, Glue %+4d samples after its raw copy, match %.6f, identical %.2f %%\n", k < 16 ? 'A' : 'B', k % 16 + 1, 20 * log10(pk), at, best, 100.0 * same / (gN - 2000));
    }
    return 0;
}
