/* Loads a built OpenAudioGlue.driver the way coreaudiod does, without installing it: bundle, factory, Initialize with a stand-in host, then the
   device list for a few seconds. With no unit attached the list is empty. usage: glue_load path/OpenAudioGlue.driver [seconds]
   clang -o glue_load glue_load.c -framework CoreFoundation -framework CoreAudio */
#include <CoreAudio/AudioServerPlugIn.h>
#include <mach/mach_time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static OSStatus P(AudioServerPlugInHostRef h, AudioObjectID o, UInt32 n, const AudioObjectPropertyAddress *a) { (void)h; (void)n; (void)a; printf("host: properties changed on object %u\n", o); return 0; }
static OSStatus C(AudioServerPlugInHostRef h, CFStringRef k, CFPropertyListRef *o) { (void)h; (void)k; *o = NULL; return 0; }
static OSStatus W(AudioServerPlugInHostRef h, CFStringRef k, CFPropertyListRef v) { (void)h; (void)k; (void)v; return 0; }
static OSStatus D(AudioServerPlugInHostRef h, CFStringRef k) { (void)h; (void)k; return 0; }
static OSStatus R(AudioServerPlugInHostRef h, AudioObjectID o, UInt64 a, void *i) { (void)h; (void)o; (void)a; (void)i; printf("host: configuration change asked\n"); return 0; }
static AudioServerPlugInHostInterface gHost = { P, C, W, D, R };
int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    CFURLRef u = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)argv[1], (CFIndex)strlen(argv[1]), true);
    CFBundleRef b = CFBundleCreate(NULL, u); CFErrorRef e = NULL;
    if (!b || !CFBundleLoadExecutableAndReturnError(b, &e)) { printf("FAIL: does not load\n"); if (e) CFShow(e); return 1; }
    typedef void *(*Factory)(CFAllocatorRef, CFUUIDRef);
    Factory f = (Factory)CFBundleGetFunctionPointerForName(b, CFSTR("GlueDriverFactory"));
    AudioServerPlugInDriverRef d = f ? (AudioServerPlugInDriverRef)f(NULL, kAudioServerPlugInTypeUUID) : NULL;
    if (!d) { printf("FAIL: no factory\n"); return 1; }
    OSStatus s = (*d)->Initialize(d, &gHost);
    printf("Initialize: %d\n", (int)s);
    sleep(argc > 2 ? (unsigned)atoi(argv[2]) : 3);
    AudioObjectPropertyAddress a = { kAudioPlugInPropertyDeviceList, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
    AudioObjectID ids[16]; UInt32 got = 0;
    OSStatus l = (*d)->GetPropertyData(d, kAudioObjectPlugInObject, 0, &a, 0, NULL, sizeof ids, &got, ids);
    printf("device list: %d, %u device(s)\n", (int)l, (unsigned)(got / sizeof ids[0]));
    for (UInt32 i = 0; i < got / sizeof ids[0]; i++) {
        AudioObjectPropertyAddress r = { kAudioDevicePropertyNominalSampleRate, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster }, y = { kAudioDevicePropertyLatency, kAudioObjectPropertyScopeInput, kAudioObjectPropertyElementMaster };
        Float64 hz = 0; UInt32 n, late = 0;
        (*d)->GetPropertyData(d, ids[i], 0, &r, 0, NULL, sizeof hz, &n, &hz); (*d)->GetPropertyData(d, ids[i], 0, &y, 0, NULL, sizeof late, &n, &late);
        printf("  device %u: %.0f Hz, input latency %u\n", ids[i], hz, (unsigned)late);
    }
    printf(s == 0 && l == 0 ? "LOADS\n" : "FAIL\n");
    fflush(stdout); _exit(s == 0 && l == 0 ? 0 : 1);
}
