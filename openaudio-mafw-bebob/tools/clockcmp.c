// Bench tool: do two units run on one clock? Opens every FWEngine2 device (silent output, no setting is changed) and compares their sample
// counts against the host clock: rate of each, and how far the second moves away from the first. Synchronised units stay within a fraction of a
// frame for as long as it runs; two free-running ones drift by several frames a minute.
//   clockcmp [seconds]      (default 40)
// Build: cc -O2 -o clockcmp clockcmp.c -framework CoreAudio -framework CoreFoundation
#include <CoreAudio/CoreAudio.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach_time.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MAX 200000
typedef struct { AudioDeviceID id; char uid[128]; double *h, *s; volatile int n; volatile int xrun; double last; } Dev;
static double gTick;
static OSStatus proc(AudioObjectID d, const AudioTimeStamp *now, const AudioBufferList *in, const AudioTimeStamp *t, AudioBufferList *out, const AudioTimeStamp *ot, void *c)
{
    (void)d; (void)now; (void)ot; Dev *v = c;
    for (UInt32 i = 0; out && i < out->mNumberBuffers; i++) memset(out->mBuffers[i].mData, 0, out->mBuffers[i].mDataByteSize);
    const UInt32 frames = in && in->mNumberBuffers ? in->mBuffers[0].mDataByteSize / (4 * in->mBuffers[0].mNumberChannels) : 0;
    if (v->n < MAX) { if (v->n && fabs(t->mSampleTime - v->last - frames) > 0.5) v->xrun++; v->last = t->mSampleTime; v->h[v->n] = (double)t->mHostTime * gTick; v->s[v->n] = t->mSampleTime; v->n++; }
    return noErr;
}
static double at(const Dev *v, double h, double win, double *rate)     // the line through the samples around h
{
    double n = 0, sx = 0, sy = 0, sxx = 0, sxy = 0; const double s0 = v->s[0];
    for (int i = 0; i < v->n; i++) { const double x = v->h[i] - h; if (fabs(x) > win) continue; const double y = v->s[i] - s0; n++; sx += x; sy += y; sxx += x * x; sxy += x * y; }
    const double b = (n * sxy - sx * sy) / (n * sxx - sx * sx); if (rate) *rate = b; return (sy - b * sx) / n + s0;
}
int main(int argc, char **argv)
{
    const int secs = argc > 1 ? atoi(argv[1]) : 40; mach_timebase_info_data_t tb; mach_timebase_info(&tb); gTick = (double)tb.numer / tb.denom * 1e-9;
    AudioObjectPropertyAddress a = { kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, 0 }; UInt32 size = 0;
    AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &a, 0, NULL, &size); AudioObjectID *ids = malloc(size); AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, &size, ids);
    Dev d[2]; memset(d, 0, sizeof d); int n = 0; AudioDeviceIOProcID p[2];
    for (UInt32 i = 0; i < size / sizeof *ids && n < 2; i++) {
        CFStringRef u = NULL; UInt32 z = sizeof u; AudioObjectPropertyAddress ua = { kAudioDevicePropertyDeviceUID, kAudioObjectPropertyScopeGlobal, 0 }; AudioObjectGetPropertyData(ids[i], &ua, 0, NULL, &z, &u);
        if (u) CFStringGetCString(u, d[n].uid, sizeof d[n].uid, kCFStringEncodingUTF8);
        if (!strstr(d[n].uid, "FWEngine2")) continue;
        d[n].id = ids[i]; d[n].h = malloc(MAX * sizeof(double)); d[n].s = malloc(MAX * sizeof(double)); n++;
    }
    if (n < 2) { printf("two units needed, found %d\n", n); return 1; }
    for (int k = 0; k < 2; k++) { AudioDeviceCreateIOProcID(d[k].id, proc, &d[k], &p[k]); const OSStatus e = AudioDeviceStart(d[k].id, p[k]); if (e) printf("start %s: %d\n", d[k].uid, (int)e); }
    sleep((unsigned)secs);
    for (int k = 0; k < 2; k++) { AudioDeviceStop(d[k].id, p[k]); AudioDeviceDestroyIOProcID(d[k].id, p[k]); }
    for (int k = 0; k < 2; k++) printf("%s: %d blocks, %d breaks\n", d[k].uid, d[k].n, d[k].xrun);
    if (d[0].n < 100 || d[1].n < 100) return 1;
    const double from = fmax(d[0].h[0], d[1].h[0]) + 6, to = fmin(d[0].h[d[0].n - 1], d[1].h[d[1].n - 1]) - 2; double r0, r1, base = 0, last = 0;
    at(&d[0], (from + to) / 2, (to - from) / 2, &r0); at(&d[1], (from + to) / 2, (to - from) / 2, &r1);
    printf("rate: %.4f and %.4f Hz, %.3f ppm apart\n", r0, r1, (r1 / r0 - 1) * 1e6);
    for (double h = from + 1; h <= to - 1; h += 4) { const double m = at(&d[1], h, 1, NULL) - at(&d[0], h, 1, NULL); if (h == from + 1) base = m; last = m - base; printf("  +%2.0f s: the second is %+.2f frames from where it was\n", h - from - 1, last); }
    return 0;
}
