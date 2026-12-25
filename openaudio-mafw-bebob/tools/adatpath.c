// Bench tool: where does the light at each unit's optical input come from? Two FW1814s in ADAT mode at 44.1/48 kHz: every unit plays its own
// inaudible tone (-60 dBFS, 17 / 19 kHz) on its ADAT outputs (channels 5-12) and silence on the analog ones; the ADAT inputs (channels 9-16) of
// both are recorded and searched for both tones. No setting is changed.
//   adatpath [seconds]      (default 8)
// Build: cc -O2 -o adatpath adatpath.c -framework CoreAudio -framework CoreFoundation
#include <CoreAudio/CoreAudio.h>
#include <CoreFoundation/CoreFoundation.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define SECS 30
#define CH 8
typedef struct { AudioDeviceID id; char uid[128]; double hz, ph; float *rec[CH]; volatile int n; volatile int ins, outs; } Dev;
static OSStatus proc(AudioObjectID d, const AudioTimeStamp *now, const AudioBufferList *in, const AudioTimeStamp *t, AudioBufferList *out, const AudioTimeStamp *ot, void *c)
{
    (void)d; (void)now; (void)t; (void)ot; Dev *v = c; int base = 0, fr = 0; const double st = 2 * M_PI * v->hz / 48000;
    for (UInt32 b = 0; out && b < out->mNumberBuffers; b++) {
        const int ch = (int)out->mBuffers[b].mNumberChannels; float *s = out->mBuffers[b].mData; fr = (int)(out->mBuffers[b].mDataByteSize / (4 * ch));
        for (int f = 0; f < fr; f++) for (int k = 0; k < ch; k++) s[f * ch + k] = base + k >= 4 ? (float)(1e-3 * sin(v->ph + st * f)) : 0.f;
        base += ch;
    }
    v->ph = fmod(v->ph + st * fr, 2 * M_PI); v->outs = base; base = 0;
    for (UInt32 b = 0; in && b < in->mNumberBuffers; b++) {
        const int ch = (int)in->mBuffers[b].mNumberChannels; const float *s = in->mBuffers[b].mData; fr = (int)(in->mBuffers[b].mDataByteSize / (4 * ch));
        for (int k = 0; k < ch; k++) if (base + k >= 8 && base + k < 16) for (int f = 0; f < fr && v->n + f < SECS * 48000; f++) v->rec[base + k - 8][v->n + f] = s[f * ch + k];
        base += ch;
    }
    if (v->n + fr < SECS * 48000) v->n += fr;
    v->ins = base; return noErr;
}
static double tone(const float *x, int n, double hz)     // dBFS, short windows (the clocks may be apart), averaged in power
{
    const int w = 480; double p = 0; int c = 0;
    for (int i = 0; i + w <= n; i += w, c++) { double re = 0, im = 0; for (int k = 0; k < w; k++) { const double g = 1 - cos(2 * M_PI * k / w), a = 2 * M_PI * hz / 48000 * k; re += g * x[i + k] * cos(a); im += g * x[i + k] * sin(a); } p += 4 * (re * re + im * im) / ((double)w * w); }
    return c ? 10 * log10(p / c + 1e-20) : -200;
}
int main(int argc, char **argv)
{
    int secs = argc > 1 ? atoi(argv[1]) : 8; if (secs > SECS - 2) secs = SECS - 2;
    AudioObjectPropertyAddress a = { kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, 0 }; UInt32 size = 0;
    AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &a, 0, NULL, &size); AudioObjectID *ids = malloc(size); AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, &size, ids);
    Dev d[2]; memset(d, 0, sizeof d); int n = 0; AudioDeviceIOProcID p[2];
    for (UInt32 i = 0; i < size / sizeof *ids && n < 2; i++) {
        CFStringRef u = NULL; UInt32 z = sizeof u; AudioObjectPropertyAddress ua = { kAudioDevicePropertyDeviceUID, kAudioObjectPropertyScopeGlobal, 0 }; AudioObjectGetPropertyData(ids[i], &ua, 0, NULL, &z, &u);
        d[n].uid[0] = 0; if (u) CFStringGetCString(u, d[n].uid, sizeof d[n].uid, kCFStringEncodingUTF8);
        if (!strstr(d[n].uid, "FWEngine2")) continue;
        d[n].id = ids[i]; d[n].hz = n ? 19000 : 17000; for (int k = 0; k < CH; k++) d[n].rec[k] = calloc(SECS * 48000, 4); n++;
    }
    if (n < 2) { printf("two units needed, found %d\n", n); return 1; }
    for (int k = 0; k < 2; k++) { AudioDeviceCreateIOProcID(d[k].id, proc, &d[k], &p[k]); const OSStatus e = AudioDeviceStart(d[k].id, p[k]); if (e) printf("start %s: %d\n", d[k].uid, (int)e); }
    sleep((unsigned)secs);
    for (int k = 0; k < 2; k++) { AudioDeviceStop(d[k].id, p[k]); AudioDeviceDestroyIOProcID(d[k].id, p[k]); }
    for (int k = 0; k < 2; k++) {
        const int from = 48000 * 2, len = d[k].n - from; printf("%s: %d in, %d out, plays %.0f Hz\n", d[k].uid, d[k].ins, d[k].outs, d[k].hz); if (len < 4800) continue;
        for (int c = 0; c < CH; c++) {
            double s = 0, pk = 0; int nz = 0; for (int i = from; i < d[k].n; i++) { const double x = d[k].rec[c][i]; s += x * x; if (fabs(x) > pk) pk = fabs(x); nz += x != 0; }
            printf("  ADAT in %d: %5.1f%% not zero, peak %6.1f, rms %6.1f | tone of %s %6.1f, of %s %6.1f dBFS\n", c + 1, 100.0 * nz / len, 20 * log10(pk + 1e-10), 10 * log10(s / len + 1e-20),
                   d[0].uid + strlen(d[0].uid) - 4, tone(d[k].rec[c] + from, len, d[0].hz), d[1].uid + strlen(d[1].uid) - 4, tone(d[k].rec[c] + from, len, d[1].hz));
        }
    }
    return 0;
}
