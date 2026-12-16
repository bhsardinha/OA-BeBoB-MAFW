// Bench tool (R161): stresses the kext's property queue the way the boot panic of 2026-12-15 (R159) needed it -- settings written from user
// space while the driver's work loop applies earlier ones -- and opens/closes user clients at the same time (their stop path).
// What it writes is the unit's own saved settings (the helper's replay dictionary: preferences com.m-audio.device-settings.firewire, key = the
// unit's GUID as the helper stores it), with the same values, so nothing audible changes; MASampleRate, MAClockSource and the engine keys (MAEnableStereoPairEngines,
// MAEnableAggregateEngine, MABytesPerCycle, MARateLocked) are left out. With no saved settings it uses the device's MAMetaAllProperties instead, with the same exclusions.
//   propstress [SECONDS [WRITER_THREADS]]     defaults 60 s, 4 writers + 1 user-client opener; run as the logged-in user
// Build: cc -O -o build/propstress tools/propstress.c -framework IOKit -framework CoreFoundation -lpthread
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static io_service_t gDevice;
static CFDictionaryRef gSettings;
static volatile int gStop;
static volatile long gWrites, gWriteErrors, gOpens, gOpenErrors;

static io_service_t findDevice(void)
{
    // every OpenAudio audio device publishes MAMetaAllProperties; the first one found is used
    io_iterator_t it = 0;
    if (IOServiceGetMatchingServices(0 /* default port, any macOS */, IOServiceMatching("IOAudioDevice"), &it) != KERN_SUCCESS) return 0;
    io_service_t s, found = 0;
    while (!found && (s = IOIteratorNext(it))) {
        CFTypeRef all = IORegistryEntryCreateCFProperty(s, CFSTR("MAMetaAllProperties"), NULL, 0);
        if (all) { CFRelease(all); found = s; } else IOObjectRelease(s);
    }
    IOObjectRelease(it);
    return found;
}

static CFDictionaryRef loadSettings(io_service_t dev)
{
    CFMutableDictionaryRef out = NULL;
    CFTypeRef guid = IORegistryEntryCreateCFProperty(dev, CFSTR("GUID"), NULL, 0);
    if (guid && CFGetTypeID(guid) == CFNumberGetTypeID()) {
        // the helper keys its saved dictionary by the GUID in hex (Settings.c guidKey); decimal as a fallback
        long long g = 0; CFNumberGetValue(guid, kCFNumberLongLongType, &g);
        char k1[40], k2[40];
        snprintf(k1, sizeof k1, "%llX", g); snprintf(k2, sizeof k2, "%lld", g);   // the helper's key is "%llX" (Settings.c guidKey)
        const char *keys[] = { k1, k2 };
        for (int i = 0; i < 2 && !out; i++) {
            CFStringRef k = CFStringCreateWithCString(NULL, keys[i], kCFStringEncodingUTF8);
            CFPropertyListRef v = CFPreferencesCopyAppValue(k, CFSTR("com.m-audio.device-settings.firewire"));
            CFRelease(k);
            if (v && CFGetTypeID(v) == CFDictionaryGetTypeID()) { out = CFDictionaryCreateMutableCopy(NULL, 0, v); printf("settings: saved dictionary %s\n", keys[i]); }
            if (v) CFRelease(v);
        }
    }
    if (guid) CFRelease(guid);
    if (!out) {
        CFTypeRef all = IORegistryEntryCreateCFProperty(dev, CFSTR("MAMetaAllProperties"), NULL, 0);
        if (all && CFGetTypeID(all) == CFDictionaryGetTypeID()) { out = CFDictionaryCreateMutableCopy(NULL, 0, all); printf("settings: MAMetaAllProperties\n"); }
        if (all) CFRelease(all);
    }
    if (!out) return NULL;
    // left out: a rate or clock change interrupts audio; the engine keys rebuild or describe engines rather than set the mixer
    const CFStringRef skip[] = { CFSTR("MASampleRate"), CFSTR("MAClockSource"), CFSTR("MAEnableStereoPairEngines"), CFSTR("MAEnableAggregateEngine"),
                                 CFSTR("MABytesPerCycle"), CFSTR("MARateLocked") };
    for (unsigned i = 0; i < sizeof skip / sizeof skip[0]; i++) CFDictionaryRemoveValue(out, skip[i]);
    printf("settings: %ld keys per write (rate, clock and engine keys left out)\n", (long)CFDictionaryGetCount(out));
    return out;
}

static void *writer(void *arg)
{
    (void)arg;
    while (!gStop) {
        kern_return_t kr = IORegistryEntrySetCFProperties(gDevice, gSettings);
        __sync_fetch_and_add(kr == KERN_SUCCESS ? &gWrites : &gWriteErrors, 1);
    }
    return NULL;
}

static void *opener(void *arg)
{
    (void)arg;
    while (!gStop) {
        io_connect_t c = 0;
        kern_return_t kr = IOServiceOpen(gDevice, mach_task_self(), 0, &c);   // type 0 = the property-notification client the panel and helper use
        if (kr == KERN_SUCCESS) { __sync_fetch_and_add(&gOpens, 1); usleep(2000); IOServiceClose(c); }
        else { __sync_fetch_and_add(&gOpenErrors, 1); usleep(20000); }
    }
    return NULL;
}

int main(int argc, char **argv)
{
    int seconds = argc > 1 ? atoi(argv[1]) : 60, writers = argc > 2 ? atoi(argv[2]) : 4;
    if (seconds <= 0) seconds = 60;
    if (writers <= 0 || writers > 16) writers = 4;
    gDevice = findDevice();
    if (!gDevice) { fprintf(stderr, "no OpenAudio device found\n"); return 1; }
    gSettings = loadSettings(gDevice);
    if (!gSettings || CFDictionaryGetCount(gSettings) == 0) { fprintf(stderr, "no settings to write\n"); return 1; }
    pthread_t t[17];
    for (int i = 0; i < writers; i++) pthread_create(&t[i], NULL, writer, NULL);
    pthread_create(&t[writers], NULL, opener, NULL);
    for (int s = 1; s <= seconds; s++) {
        sleep(1);
        if (s % 5 == 0 || s == seconds) printf("t=%3ds writes %ld (errors %ld)  client opens %ld (errors %ld)\n", s, gWrites, gWriteErrors, gOpens, gOpenErrors);
        fflush(stdout);
    }
    gStop = 1;
    for (int i = 0; i <= writers; i++) pthread_join(t[i], NULL);
    printf("done\n");
    return 0;
}
