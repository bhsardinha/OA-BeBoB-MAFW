// OpenAudio Glue - glue-aggregate: the aggregate devices Glue makes, for the installer and the uninstaller (user, 2026-12-25).
//   glue-aggregate ensure [seconds]   one FireWire 1814: make "FireWire 1814 + Glue" (Glue, then the unit; the unit is the clock) if it is not
//                                     there. Waits up to `seconds` (default 15) for the devices, as Core Audio has just been restarted. With no unit
//                                     or two units it makes nothing: the app does it when a unit appears, or by its button.
//                                     Also removes "Dual FireWire 1814 Glue" (Glue 1.x): 2.0 is for one unit and its channels are numbered anew.
//   glue-aggregate remove             remove every aggregate Glue made (single and Dual), also with the interfaces off
//   glue-aggregate list               print them
// Only the UIDs below are touched, never an aggregate the user built or the main panel's Dual. The same UIDs, name and preference are in the app
// (panel/Sources/GlueBackend.swift, GlueIDs). The UID must not END with the unit's GUID: panel 2.3 took any such device for the unit (main R167).
// clang -O2 -Wall -mmacosx-version-min=10.13 -framework CoreAudio -framework CoreFoundation
#include <CoreAudio/CoreAudio.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef OA_AGG_PREFIX
#define OA_AGG_PREFIX "com.openaudio.glue."                 // a test build uses its own, to leave real aggregates alone
#endif
#define DUAL_UID   OA_AGG_PREFIX "dual"
#define SINGLE_PRE OA_AGG_PREFIX "single."                  // + GUID + ".io"
#define SINGLE_NAME "FireWire 1814 + Glue"
#define GLUE_PRE "com.openaudio.glue:"
#define UNIT_PRE "com_m_audio_FWEngine2:"
#define PANEL_DUAL_UID "com.openaudio.bebobmafw.dual1814"
#define APP_DOMAIN CFSTR("com.openaudio.glue.app")
#define MADE_KEY "aggregateMade."                           // + GUID: made once; the app does not make again what the user removed
#define MAXDEV 256

static int has(const char *s, const char *prefix) { return strncmp(s, prefix, strlen(prefix)) == 0; }
static int isOurs(const char *uid) { return strcmp(uid, DUAL_UID) == 0 || has(uid, SINGLE_PRE); }

static int devices(AudioObjectID *ids)
{
    AudioObjectPropertyAddress a = { kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
    UInt32 size = MAXDEV * sizeof *ids;
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, &size, ids) != noErr) return 0;
    return (int)(size / sizeof *ids);
}

static int str(AudioObjectID id, AudioObjectPropertySelector sel, char *out, size_t n)
{
    AudioObjectPropertyAddress a = { sel, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
    CFStringRef s = NULL; UInt32 size = sizeof s;
    out[0] = 0;
    if (AudioObjectGetPropertyData(id, &a, 0, NULL, &size, &s) != noErr || !s) return 0;
    const int ok = CFStringGetCString(s, out, (CFIndex)n, kCFStringEncodingUTF8);
    CFRelease(s);
    return ok;
}

static AudioObjectID find(const char *uid)
{
    AudioObjectID ids[MAXDEV]; char u[256];
    for (int i = 0, n = devices(ids); i < n; i++) if (str(ids[i], kAudioDevicePropertyDeviceUID, u, sizeof u) && strcmp(u, uid) == 0) return ids[i];
    return 0;
}

// the Glue devices whose unit is there too; the first one's GUID
static int units(char *guid, size_t n)
{
    AudioObjectID ids[MAXDEV]; char u[256], unit[256]; int found = 0;
    for (int i = 0, k = devices(ids); i < k; i++) {
        if (!str(ids[i], kAudioDevicePropertyDeviceUID, u, sizeof u) || !has(u, GLUE_PRE)) continue;
        snprintf(unit, sizeof unit, UNIT_PRE "%s", u + strlen(GLUE_PRE));
        if (!find(unit)) continue;
        if (found++ == 0) snprintf(guid, n, "%s", u + strlen(GLUE_PRE));
    }
    return found;
}

static CFStringRef cf(const char *s) { return CFStringCreateWithCString(NULL, s, kCFStringEncodingUTF8); }

static CFDictionaryRef sub(const char *uid)
{
    int zero = 0;
    CFStringRef u = cf(uid); CFNumberRef z = CFNumberCreate(NULL, kCFNumberIntType, &zero);
    const void *k[] = { CFSTR(kAudioSubDeviceUIDKey), CFSTR(kAudioSubDeviceDriftCompensationKey) }, *v[] = { u, z };
    CFDictionaryRef d = CFDictionaryCreate(NULL, k, v, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFRelease(u); CFRelease(z);
    return d;
}

static OSStatus create(const char *guid)
{
    char glue[256], unit[256], uid[256]; int zero = 0;
    snprintf(glue, sizeof glue, GLUE_PRE "%s", guid);
    snprintf(unit, sizeof unit, UNIT_PRE "%s", guid);
    snprintf(uid, sizeof uid, SINGLE_PRE "%s.io", guid);
    const void *subs[] = { sub(glue), sub(unit) };
    CFArrayRef list = CFArrayCreate(NULL, subs, 2, &kCFTypeArrayCallBacks);
    CFStringRef u = cf(uid), m = cf(unit); CFNumberRef z = CFNumberCreate(NULL, kCFNumberIntType, &zero);
    const void *k[] = { CFSTR(kAudioAggregateDeviceUIDKey), CFSTR(kAudioAggregateDeviceNameKey), CFSTR(kAudioAggregateDeviceSubDeviceListKey),
                        CFSTR(kAudioAggregateDeviceMasterSubDeviceKey), CFSTR(kAudioAggregateDeviceIsPrivateKey) };
    const void *v[] = { u, CFSTR(SINGLE_NAME), list, m, z };
    CFDictionaryRef d = CFDictionaryCreate(NULL, k, v, 5, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    AudioObjectID out = 0;
    const OSStatus r = AudioHardwareCreateAggregateDevice(d, &out);
    CFRelease(d); CFRelease(z); CFRelease(m); CFRelease(u); CFRelease(list); CFRelease(subs[0]); CFRelease(subs[1]);
    return r;
}

static int ensure(int seconds)
{
    char guid[256] = "", uid[256], key[256]; int n = 0;
    AudioObjectID old = 0;
    for (int t = 0; t < seconds * 2 && !(n = units(guid, sizeof guid)); t++) usleep(500000);
    if (n == 1) { sleep(3); n = units(guid, sizeof guid); }                  // a second unit may come a moment later
    if ((old = find(DUAL_UID))) printf("Dual Glue aggregate of Glue 1.x: %s\n", AudioHardwareDestroyAggregateDevice(old) == noErr ? "removed" : "could not remove it");
    if (n != 1) { printf("%d unit(s): nothing made\n", n); return 0; }
    if (find(PANEL_DUAL_UID)) { printf("the panel's Dual setup is there: nothing made\n"); return 0; }
    snprintf(uid, sizeof uid, SINGLE_PRE "%s.io", guid);
    if (!find(uid)) {
        const OSStatus r = create(guid);
        if (r != noErr) { fprintf(stderr, "could not make the aggregate: error %d\n", (int)r); return 1; }
        printf("made %s\n", uid);
    } else printf("already there: %s\n", uid);
    snprintf(key, sizeof key, MADE_KEY "%s", guid);
    CFStringRef k = cf(key);
    CFPreferencesSetAppValue(k, kCFBooleanTrue, APP_DOMAIN); CFPreferencesAppSynchronize(APP_DOMAIN);
    CFRelease(k);
    return 0;
}

static int each(int removing)
{
    AudioObjectID ids[MAXDEV]; char u[256], name[256]; int left = 0;
    for (int i = 0, n = devices(ids); i < n; i++) {
        if (!str(ids[i], kAudioDevicePropertyDeviceUID, u, sizeof u) || !isOurs(u)) continue;
        str(ids[i], kAudioObjectPropertyName, name, sizeof name);
        if (!removing) { printf("%s  %s\n", u, name); left++; continue; }
        const OSStatus r = AudioHardwareDestroyAggregateDevice(ids[i]);
        for (int t = 0; t < 30 && find(u); t++) usleep(100000);               // it goes a moment after the call
        if (find(u)) { left++; fprintf(stderr, "could not remove %s (%s): error %d\n", name, u, (int)r); }
        else printf("removed %s (%s)\n", name, u);
    }
    return left;
}

// forget what was made, so that a later install starts afresh (the user's own preferences: run as that user)
static void forget(void)
{
    CFArrayRef keys = CFPreferencesCopyKeyList(APP_DOMAIN, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    if (!keys) return;
    for (CFIndex i = 0; i < CFArrayGetCount(keys); i++) {
        CFStringRef k = (CFStringRef)CFArrayGetValueAtIndex(keys, i);
        if (CFStringHasPrefix(k, CFSTR(MADE_KEY))) CFPreferencesSetAppValue(k, NULL, APP_DOMAIN);
    }
    CFPreferencesAppSynchronize(APP_DOMAIN);
    CFRelease(keys);
}

int main(int argc, char **argv)
{
    const char *cmd = argc > 1 ? argv[1] : "";
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (strcmp(cmd, "ensure") == 0) {
        const int s = argc > 2 ? atoi(argv[2]) : 15;
        alarm((unsigned)s + 20);                                               // a Core Audio that does not answer must not hold the installer
        return ensure(s);
    }
    alarm(30);
    if (strcmp(cmd, "remove") == 0) { const int left = each(1); forget(); return left ? 1 : 0; }
    if (strcmp(cmd, "list") == 0) { each(0); return 0; }
    fprintf(stderr, "usage: glue-aggregate ensure [seconds] | remove | list\n");
    return 2;
}
