/*
 * ozsim.c — IOKit shim for the official M-Audio FireWire control panel (Carbon, i386).
 *
 * Injected with DYLD_INSERT_LIBRARIES into the panel on the SL rig (10.6.8). Two modes (OZSIM_MODE):
 *   sim   (default) the panel sees one simulated device described by OZSIM_PLIST (the Ozonic); every other
 *         M-Audio device class is hidden (empty iterators), so the rig's real FW1814 and its driver are
 *         never touched; every setProperties the panel sends is logged and kept in the simulated dictionary.
 *   trace everything passes through to the real IOKit; the calls the panel makes are logged (used to record
 *         the real call sequence against a real unit, e.g. on a volunteer's Mac).
 * Log: OZSIM_LOG (default ~/fw1814-captures/ozsim.log), one line per call, prefixed with wall-clock ms. Meter page pattern: OZSIM_METER_FILE (sim mode; the
 * file holds "ramp", "off" or a slot number 0-51; re-read every 100 ms).
 *
 * Why a shim and not a fake kext: the panel reaches the driver only through the userland IOKit calls below
 * (A2-panel/PNOZ-control-key-map.md §5; P1, P2), so faking them gives a complete virtual device with no
 * kernel code, no driver change and no risk to the rig. Ozonic phase 0, 2026-12-14 (BUILD plan to come).
 *
 * Build (build PC, Xcode 9.4.1; i386 because the panel is i386-only):
 *   clang -arch i386 -mmacosx-version-min=10.6 -dynamiclib -O2 -Wall -o ozsim.dylib ozsim.c \
 *         -framework IOKit -framework CoreFoundation
 */
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <sys/time.h>

/* The panel calls this deprecated i386 API; declare it in case the SDK header hides it. */
extern kern_return_t IOConnectMethodScalarIScalarO(io_connect_t connect, uint32_t index,
                                                   IOItemCount scalarInputCount, IOItemCount scalarOutputCount, ...);

#define INTERPOSE(rep, orig) \
    __attribute__((used)) static const struct { const void *r; const void *o; } _ip_##orig \
    __attribute__((section("__DATA,__interpose"))) = { (const void *)(rep), (const void *)(orig) }

/* ---------------------------------------------------------------- state */
enum { K_DEV = 1, K_PARENT, K_CHILD, K_ITER, K_CONN };
typedef struct { mach_port_t name; int kind; int idx; int n, pos; mach_port_t items[8]; } fake_t;

static fake_t gFakes[256];
static int gNFakes;
static pthread_mutex_t gLock = PTHREAD_MUTEX_INITIALIZER;
static FILE *gLog;
static int gSim = 1;
static double gT0;

static CFDictionaryRef gCfg;                 /* the whole plist */
static CFMutableDictionaryRef gDevProps, gMeta, gParentProps;
static CFArrayRef gChildCfg;
static mach_port_t gDev, gParent, gConn, gChild[8];
static int gNChild;
static char gDevClass[128] = "com_m_audio_FWOzonicDevice", gDevName[128] = "com_m_audio_FWOzonicDevice";
static char gParentClass[128] = "com_m_audio_FWMetaNub";
static vm_address_t gMeterPage;
static char gMeterFile[1024];

static double now_ms(void) { struct timeval tv; gettimeofday(&tv, 0); return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0; }

static void L(const char *fmt, ...)
{
    if (!gLog) return;
    va_list ap; va_start(ap, fmt);
    pthread_mutex_lock(&gLock);
    fprintf(gLog, "%.0f ", now_ms());              /* wall ms, the same clock as slpanel.py seq lines */
    vfprintf(gLog, fmt, ap);
    fputc('\n', gLog); fflush(gLog);
    pthread_mutex_unlock(&gLock);
    va_end(ap);
}

/* one-line description of any CF value (XML plist for collections and scalars) */
static char *desc(CFTypeRef v)
{
    if (!v) return strdup("(null)");
    CFDataRef x = CFPropertyListCreateData(kCFAllocatorDefault, v, kCFPropertyListXMLFormat_v1_0, 0, 0);   /* 10.6+ */
    if (!x) {
        CFStringRef s = CFCopyDescription(v); char buf[2048] = "";
        if (s) { CFStringGetCString(s, buf, sizeof buf, kCFStringEncodingUTF8); CFRelease(s); }
        return strdup(buf);
    }
    CFIndex n = CFDataGetLength(x); const UInt8 *p = CFDataGetBytePtr(x);
    char *o = malloc(n + 1); CFIndex j = 0; int inHeader = 1;
    for (CFIndex i = 0; i < n; i++) {
        char c = p[i];
        if (inHeader) { if (i + 6 <= n && !memcmp(p + i, "<plist", 6)) inHeader = 0; else continue; }
        if (c == '\n' || c == '\t' || c == '\r') continue;
        o[j++] = c;
    }
    o[j] = 0; CFRelease(x);
    return o;
}

static void cstr(CFStringRef s, char *buf, size_t n) { buf[0] = 0; if (s && CFGetTypeID(s) == CFStringGetTypeID()) CFStringGetCString(s, buf, n, kCFStringEncodingUTF8); }

static fake_t *find_fake(mach_port_t n)
{
    if (n == MACH_PORT_NULL) return 0;
    for (int i = 0; i < gNFakes; i++) if (gFakes[i].name == n) return &gFakes[i];
    return 0;
}

static mach_port_t new_fake(int kind, int idx)
{
    mach_port_t p = MACH_PORT_NULL;
    /* a real receive right: the name is unique in this task and harmless if it ever reaches the kernel */
    if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &p) != KERN_SUCCESS) return MACH_PORT_NULL;
    pthread_mutex_lock(&gLock);
    if (gNFakes < 256) { fake_t *f = &gFakes[gNFakes++]; memset(f, 0, sizeof *f); f->name = p; f->kind = kind; f->idx = idx; }
    pthread_mutex_unlock(&gLock);
    return p;
}

static mach_port_t new_iter(const mach_port_t *items, int n)
{
    mach_port_t it = new_fake(K_ITER, 0);
    fake_t *f = find_fake(it);
    if (f) { f->n = n > 8 ? 8 : n; for (int i = 0; i < f->n; i++) f->items[i] = items[i]; }
    return it;
}

static CFDictionaryRef props_of(fake_t *f)
{
    if (!f) return 0;
    if (f->kind == K_DEV) return gDevProps;
    if (f->kind == K_PARENT) return gParentProps;
    if (f->kind == K_CHILD && gChildCfg && f->idx < CFArrayGetCount(gChildCfg)) {
        CFDictionaryRef c = CFArrayGetValueAtIndex(gChildCfg, f->idx);
        return CFDictionaryGetValue(c, CFSTR("properties"));
    }
    return 0;
}

static int in_list(CFStringRef key, const char *s)
{
    CFArrayRef a = gCfg ? CFDictionaryGetValue(gCfg, key) : 0;
    if (!a || CFGetTypeID(a) != CFArrayGetTypeID()) return 0;
    for (CFIndex i = 0; i < CFArrayGetCount(a); i++) { char b[256]; cstr(CFArrayGetValueAtIndex(a, i), b, sizeof b); if (!strcmp(b, s)) return 1; }
    return 0;
}

/* ---------------------------------------------------------------- meters */
static void *meter_thread(void *unused)
{
    (void)unused;
    for (;;) {
        char mode[64] = "ramp";
        if (gMeterFile[0]) { FILE *f = fopen(gMeterFile, "r"); if (f) { if (!fgets(mode, sizeof mode, f)) strcpy(mode, "ramp"); fclose(f); } }
        uint32_t *pk = (uint32_t *)gMeterPage;
        if (pk) {
            if (!strncmp(mode, "off", 3)) memset(pk, 0, 52 * 4);
            else if (!strncmp(mode, "ramp", 4)) for (int i = 0; i < 52; i++) pk[i] = (uint32_t)(32767.0 * pow(10.0, -(i * 1.2) / 20.0));
            else { int s = atoi(mode); memset(pk, 0, 52 * 4); if (s >= 0 && s < 52) pk[s] = 32767; }
        }
        usleep(100000);
    }
    return 0;
}

/* ---------------------------------------------------------------- setup */
__attribute__((constructor)) static void ozsim_init(void)
{
    gT0 = now_ms();
    const char *mode = getenv("OZSIM_MODE");
    gSim = !(mode && !strcmp(mode, "trace"));
    char path[1024];
    const char *lp = getenv("OZSIM_LOG");
    if (lp) snprintf(path, sizeof path, "%s", lp); else snprintf(path, sizeof path, "%s/fw1814-captures/ozsim.log", getenv("HOME") ? getenv("HOME") : ".");
    gLog = fopen(path, "a");
    L("=== ozsim start pid %d mode %s", getpid(), gSim ? "sim" : "trace");
    const char *mf = getenv("OZSIM_METER_FILE"); if (mf) snprintf(gMeterFile, sizeof gMeterFile, "%s", mf);
    if (!gSim) return;

    const char *pp = getenv("OZSIM_PLIST");
    if (!pp) { L("sim mode without OZSIM_PLIST: nothing simulated"); gSim = 0; return; }
    FILE *f = fopen(pp, "rb");
    if (!f) { L("cannot open %s", pp); gSim = 0; return; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    UInt8 *buf = malloc(n); if (fread(buf, 1, n, f) != (size_t)n) n = 0; fclose(f);
    CFDataRef d = CFDataCreate(0, buf, n); free(buf);
    gCfg = CFPropertyListCreateWithData(0, d, kCFPropertyListImmutable, 0, 0); CFRelease(d);   /* 10.6+ */
    if (!gCfg || CFGetTypeID(gCfg) != CFDictionaryGetTypeID()) { L("bad plist %s", pp); gSim = 0; return; }

    CFDictionaryRef dev = CFDictionaryGetValue(gCfg, CFSTR("device"));
    CFDictionaryRef par = CFDictionaryGetValue(gCfg, CFSTR("parent"));
    gChildCfg = CFDictionaryGetValue(gCfg, CFSTR("children"));
    cstr(CFDictionaryGetValue(dev, CFSTR("class")), gDevClass, sizeof gDevClass);
    cstr(CFDictionaryGetValue(dev, CFSTR("name")), gDevName, sizeof gDevName);
    if (!gDevName[0]) strcpy(gDevName, gDevClass);
    if (par) cstr(CFDictionaryGetValue(par, CFSTR("class")), gParentClass, sizeof gParentClass);
    gDevProps = CFDictionaryCreateMutableCopy(0, 0, CFDictionaryGetValue(dev, CFSTR("properties")));
    gMeta = CFDictionaryCreateMutableCopy(0, 0, CFDictionaryGetValue(dev, CFSTR("meta")));
    gParentProps = par ? CFDictionaryCreateMutableCopy(0, 0, CFDictionaryGetValue(par, CFSTR("properties")))
                       : CFDictionaryCreateMutable(0, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    gDev = new_fake(K_DEV, 0);
    gParent = new_fake(K_PARENT, 0);
    if (gChildCfg) for (CFIndex i = 0; i < CFArrayGetCount(gChildCfg) && i < 8; i++) gChild[gNChild++] = new_fake(K_CHILD, (int)i);
    vm_allocate(mach_task_self(), &gMeterPage, 4096, VM_FLAGS_ANYWHERE);
    pthread_t t; pthread_create(&t, 0, meter_thread, 0);
    L("simulating %s (dev 0x%x parent 0x%x, %d children, %ld meta keys)", gDevClass, gDev, gParent, gNChild, (long)CFDictionaryGetCount(gMeta));
}

/* ---------------------------------------------------------------- matching */
static int is_matched_type(const char *t)
{ return !strcmp(t, kIOMatchedNotification) || !strcmp(t, kIOFirstMatchNotification) || !strcmp(t, kIOPublishNotification) || !strcmp(t, kIOFirstPublishNotification); }

/* returns 1 when the dictionary is ours to answer; *withDevice says whether the iterator holds the device */
static int classify(CFDictionaryRef matching, const char *type, int *withDevice, char *cls, size_t n)
{
    cls[0] = 0; *withDevice = 0;
    if (!gSim || !matching) return 0;
    cstr(CFDictionaryGetValue(matching, CFSTR(kIOProviderClassKey)), cls, n);
    if (!cls[0]) return 0;
    if (in_list(CFSTR("matchClasses"), cls)) { *withDevice = (!type || is_matched_type(type)); return 1; }
    CFBooleanRef hide = CFDictionaryGetValue(gCfg, CFSTR("hideOthers"));
    if (hide && CFBooleanGetValue(hide) && !strncmp(cls, "com_m_audio_", 12)) return 1;   /* hidden: empty iterator */
    return 0;
}

static kern_return_t my_IOServiceAddMatchingNotification(IONotificationPortRef port, const io_name_t type, CFDictionaryRef matching,
                                                         IOServiceMatchingCallback cb, void *ref, io_iterator_t *it)
{
    char cls[256]; int withDev;
    char *d = desc(matching);
    if (classify(matching, type, &withDev, cls, sizeof cls)) {
        *it = withDev ? new_iter(&gDev, 1) : new_iter(0, 0);
        L("AddMatchingNotification %s %s -> SIMULATED iterator 0x%x (%s)", type, d, *it, withDev ? "device" : "empty");
        free(d); CFRelease(matching);   /* the real call consumes one reference */
        return KERN_SUCCESS;
    }
    kern_return_t r = IOServiceAddMatchingNotification(port, type, matching, cb, ref, it);
    L("AddMatchingNotification %s %s -> real 0x%x it 0x%x", type, d, r, it ? *it : 0);
    free(d);
    return r;
}
INTERPOSE(my_IOServiceAddMatchingNotification, IOServiceAddMatchingNotification);

static kern_return_t my_IOServiceGetMatchingServices(mach_port_t master, CFDictionaryRef matching, io_iterator_t *it)
{
    char cls[256]; int withDev;
    char *d = desc(matching);
    if (classify(matching, 0, &withDev, cls, sizeof cls)) {
        *it = withDev ? new_iter(&gDev, 1) : new_iter(0, 0);
        L("GetMatchingServices %s -> SIMULATED iterator 0x%x (%s)", d, *it, withDev ? "device" : "empty");
        free(d); CFRelease(matching);
        return KERN_SUCCESS;
    }
    kern_return_t r = IOServiceGetMatchingServices(master, matching, it);
    L("GetMatchingServices %s -> real 0x%x", d, r);
    free(d);
    return r;
}
INTERPOSE(my_IOServiceGetMatchingServices, IOServiceGetMatchingServices);

static io_object_t my_IOIteratorNext(io_iterator_t it)
{
    fake_t *f = find_fake(it);
    if (f && f->kind == K_ITER) { io_object_t o = f->pos < f->n ? f->items[f->pos++] : 0; L("IteratorNext 0x%x -> 0x%x", it, o); return o; }
    return IOIteratorNext(it);
}
INTERPOSE(my_IOIteratorNext, IOIteratorNext);

static kern_return_t my_IOObjectRelease(io_object_t o) { if (find_fake(o)) return KERN_SUCCESS; return IOObjectRelease(o); }
INTERPOSE(my_IOObjectRelease, IOObjectRelease);
static kern_return_t my_IOObjectRetain(io_object_t o) { if (find_fake(o)) return KERN_SUCCESS; return IOObjectRetain(o); }
INTERPOSE(my_IOObjectRetain, IOObjectRetain);

static boolean_t my_IOObjectConformsTo(io_object_t o, const io_name_t name)
{
    fake_t *f = find_fake(o);
    if (!f) { boolean_t r = IOObjectConformsTo(o, name); if (!gSim) L("ConformsTo 0x%x %s -> %d", o, name, r); return r; }
    int r = 0;
    if (f->kind == K_DEV) r = !strcmp(name, gDevClass) || in_list(CFSTR("conformsTo"), name);
    else if (f->kind == K_PARENT) r = !strcmp(name, gParentClass);
    else if (f->kind == K_CHILD && gChildCfg && f->idx < CFArrayGetCount(gChildCfg)) {
        CFDictionaryRef c = CFArrayGetValueAtIndex(gChildCfg, f->idx);
        char cls[128]; cstr(CFDictionaryGetValue(c, CFSTR("class")), cls, sizeof cls);
        r = !strcmp(name, cls);
        CFArrayRef a = CFDictionaryGetValue(c, CFSTR("conformsTo"));
        if (!r && a) for (CFIndex i = 0; i < CFArrayGetCount(a); i++) { char b[128]; cstr(CFArrayGetValueAtIndex(a, i), b, sizeof b); if (!strcmp(b, name)) r = 1; }
    }
    L("ConformsTo 0x%x %s -> %d (sim)", o, name, r);
    return r;
}
INTERPOSE(my_IOObjectConformsTo, IOObjectConformsTo);

static void name_of(fake_t *f, char *out, int wantClass)
{
    if (f->kind == K_DEV) strcpy(out, wantClass ? gDevClass : gDevName);
    else if (f->kind == K_PARENT) strcpy(out, gParentClass);
    else if (f->kind == K_CHILD) {
        CFDictionaryRef c = CFArrayGetValueAtIndex(gChildCfg, f->idx);
        cstr(CFDictionaryGetValue(c, CFSTR("class")), out, 128);
    } else strcpy(out, wantClass ? "IOIterator" : "iterator");
}

static kern_return_t my_IOObjectGetClass(io_object_t o, io_name_t cls)
{ fake_t *f = find_fake(o); if (!f) return IOObjectGetClass(o, cls); name_of(f, cls, 1); L("GetClass 0x%x -> %s (sim)", o, cls); return KERN_SUCCESS; }
INTERPOSE(my_IOObjectGetClass, IOObjectGetClass);

static kern_return_t my_IORegistryEntryGetName(io_registry_entry_t e, io_name_t name)
{ fake_t *f = find_fake(e); if (!f) return IORegistryEntryGetName(e, name); name_of(f, name, 0); L("GetName 0x%x -> %s (sim)", e, name); return KERN_SUCCESS; }
INTERPOSE(my_IORegistryEntryGetName, IORegistryEntryGetName);

/* ---------------------------------------------------------------- registry properties */
static int gKeyCount[512]; static CFStringRef gKeySeen[512]; static int gNKeys;
static int should_log_key(CFStringRef k)
{
    pthread_mutex_lock(&gLock);
    int i; for (i = 0; i < gNKeys; i++) if (CFEqual(gKeySeen[i], k)) break;
    if (i == gNKeys && gNKeys < 512) { gKeySeen[gNKeys] = CFRetain(k); gKeyCount[gNKeys++] = 0; }
    int c = i < 512 ? ++gKeyCount[i] : 1;
    pthread_mutex_unlock(&gLock);
    return c <= 3 || c % 100 == 0;       /* polled keys: first three reads, then every 100th */
}

static CFTypeRef my_IORegistryEntryCreateCFProperty(io_registry_entry_t e, CFStringRef key, CFAllocatorRef a, IOOptionBits opt)
{
    fake_t *f = find_fake(e);
    char k[256]; cstr(key, k, sizeof k);
    if (!f) {
        CFTypeRef v = IORegistryEntryCreateCFProperty(e, key, a, opt);
        if (!gSim && should_log_key(key)) { char *d = desc(v); L("CreateCFProperty 0x%x %s -> %.600s", e, k, d); free(d); }
        return v;
    }
    CFTypeRef v = 0;
    CFDictionaryRef p = props_of(f);
    if (p) v = CFDictionaryGetValue(p, key);
    if (!v && f->kind == K_DEV) {
        if (CFEqual(key, CFSTR("MAMetaAllProperties"))) {
            v = CFDictionaryCreateCopy(0, gMeta);
            if (should_log_key(key)) { char *d = desc(v); L("CreateCFProperty DEV %s -> %.2000s (sim)", k, d); free(d); }
            return v;                                   /* already +1 */
        }
        v = CFDictionaryGetValue(gMeta, key);
    }
    if (should_log_key(key)) { char *d = desc(v); L("CreateCFProperty %s %s -> %.600s (sim%s)", f->kind == K_DEV ? "DEV" : f->kind == K_PARENT ? "PARENT" : "CHILD", k, d, v ? "" : ", MISSING"); free(d); }
    return v ? CFRetain(v) : 0;
}
INTERPOSE(my_IORegistryEntryCreateCFProperty, IORegistryEntryCreateCFProperty);

static kern_return_t my_IORegistryEntryCreateCFProperties(io_registry_entry_t e, CFMutableDictionaryRef *props, CFAllocatorRef a, IOOptionBits opt)
{
    fake_t *f = find_fake(e);
    if (!f) return IORegistryEntryCreateCFProperties(e, props, a, opt);
    CFDictionaryRef p = props_of(f);
    *props = p ? CFDictionaryCreateMutableCopy(0, 0, p) : CFDictionaryCreateMutable(0, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    L("CreateCFProperties 0x%x -> %ld keys (sim)", e, (long)CFDictionaryGetCount(*props));
    return KERN_SUCCESS;
}
INTERPOSE(my_IORegistryEntryCreateCFProperties, IORegistryEntryCreateCFProperties);

static void merge_into_meta(CFTypeRef props)
{
    if (!props || CFGetTypeID(props) != CFDictionaryGetTypeID()) return;
    CFIndex n = CFDictionaryGetCount(props);
    const void **k = malloc(n * sizeof *k), **v = malloc(n * sizeof *v);
    CFDictionaryGetKeysAndValues(props, k, v);
    for (CFIndex i = 0; i < n; i++) {
        if (CFDictionaryContainsKey(gDevProps, k[i])) CFDictionarySetValue(gDevProps, k[i], v[i]);
        else CFDictionarySetValue(gMeta, k[i], v[i]);   /* as the kext: the property table keeps the last value */
    }
    free(k); free(v);
}

static kern_return_t my_IORegistryEntrySetCFProperties(io_registry_entry_t e, CFTypeRef props)
{
    fake_t *f = find_fake(e);
    char *d = desc(props);
    if (!f) { kern_return_t r = IORegistryEntrySetCFProperties(e, props); L("SETPROPS real 0x%x %s -> 0x%x", e, d, r); free(d); return r; }
    L("SETPROPS %s %s (sim)", f->kind == K_DEV ? "DEV" : "OTHER", d);
    free(d);
    if (f->kind == K_DEV) merge_into_meta(props);
    return KERN_SUCCESS;
}
INTERPOSE(my_IORegistryEntrySetCFProperties, IORegistryEntrySetCFProperties);

static kern_return_t my_IORegistryEntrySetCFProperty(io_registry_entry_t e, CFStringRef key, CFTypeRef value)
{
    fake_t *f = find_fake(e);
    char k[256]; cstr(key, k, sizeof k);
    char *d = desc(value);
    if (!f) { kern_return_t r = IORegistryEntrySetCFProperty(e, key, value); L("SETPROP real 0x%x %s = %s -> 0x%x", e, k, d, r); free(d); return r; }
    L("SETPROP %s %s = %s (sim)", f->kind == K_DEV ? "DEV" : "OTHER", k, d);
    free(d);
    if (f->kind == K_DEV) {
        CFDictionaryRef one = CFDictionaryCreate(0, (const void **)&key, &value, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        merge_into_meta(one); CFRelease(one);
    }
    return KERN_SUCCESS;
}
INTERPOSE(my_IORegistryEntrySetCFProperty, IORegistryEntrySetCFProperty);

static kern_return_t my_IORegistryEntryGetParentEntry(io_registry_entry_t e, const io_name_t plane, io_registry_entry_t *parent)
{
    fake_t *f = find_fake(e);
    if (!f) return IORegistryEntryGetParentEntry(e, plane, parent);
    if (f->kind == K_DEV) { *parent = gParent; L("GetParentEntry DEV %s -> 0x%x (sim)", plane, gParent); return KERN_SUCCESS; }
    if (f->kind == K_CHILD) { *parent = gDev; return KERN_SUCCESS; }
    L("GetParentEntry 0x%x %s -> none (sim)", e, plane);
    *parent = 0; return kIOReturnNoDevice;
}
INTERPOSE(my_IORegistryEntryGetParentEntry, IORegistryEntryGetParentEntry);

static kern_return_t my_IORegistryEntryGetChildIterator(io_registry_entry_t e, const io_name_t plane, io_iterator_t *it)
{
    fake_t *f = find_fake(e);
    if (!f) return IORegistryEntryGetChildIterator(e, plane, it);
    if (f->kind == K_DEV) *it = new_iter(gChild, gNChild);
    else if (f->kind == K_PARENT) *it = new_iter(&gDev, 1);
    else *it = new_iter(0, 0);
    L("GetChildIterator 0x%x %s -> 0x%x (sim)", e, plane, *it);
    return KERN_SUCCESS;
}
INTERPOSE(my_IORegistryEntryGetChildIterator, IORegistryEntryGetChildIterator);

/* ---------------------------------------------------------------- user client */
static kern_return_t my_IOServiceOpen(io_service_t s, task_port_t task, uint32_t type, io_connect_t *c)
{
    fake_t *f = find_fake(s);
    if (!f) { kern_return_t r = IOServiceOpen(s, task, type, c); if (!gSim) L("ServiceOpen 0x%x type %u -> 0x%x conn 0x%x", s, type, r, c ? *c : 0); return r; }
    if (!gConn) gConn = new_fake(K_CONN, 0);
    *c = gConn;
    L("ServiceOpen DEV type %u -> conn 0x%x (sim)", type, gConn);
    return KERN_SUCCESS;
}
INTERPOSE(my_IOServiceOpen, IOServiceOpen);

static kern_return_t my_IOServiceClose(io_connect_t c) { if (find_fake(c)) { L("ServiceClose 0x%x (sim)", c); return KERN_SUCCESS; } return IOServiceClose(c); }
INTERPOSE(my_IOServiceClose, IOServiceClose);

static kern_return_t my_IOConnectSetNotificationPort(io_connect_t c, uint32_t type, mach_port_t port, uintptr_t ref)
{
    if (!find_fake(c)) return IOConnectSetNotificationPort(c, type, port, ref);
    L("SetNotificationPort conn 0x%x type %u port 0x%x (sim; no notifications are sent)", c, type, port);
    return KERN_SUCCESS;
}
INTERPOSE(my_IOConnectSetNotificationPort, IOConnectSetNotificationPort);

static kern_return_t my_IOConnectMapMemory(io_connect_t c, uint32_t type, task_port_t task, vm_address_t *addr, vm_size_t *size, IOOptionBits opt)
{
    if (!find_fake(c)) { kern_return_t r = IOConnectMapMemory(c, type, task, addr, size, opt); if (!gSim) L("MapMemory 0x%x type %u -> 0x%x size %lu", c, type, r, size ? (unsigned long)*size : 0); return r; }
    if (type != 1) { L("MapMemory conn type %u -> unsupported (sim)", type); return kIOReturnUnsupported; }
    *addr = gMeterPage; *size = 4096;
    L("MapMemory conn type 1 -> meter page 0x%lx (sim)", (unsigned long)gMeterPage);
    return KERN_SUCCESS;
}
INTERPOSE(my_IOConnectMapMemory, IOConnectMapMemory);

static kern_return_t my_IOConnectUnmapMemory(io_connect_t c, uint32_t type, task_port_t task, vm_address_t addr)
{ if (find_fake(c)) return KERN_SUCCESS; return IOConnectUnmapMemory(c, type, task, addr); }
INTERPOSE(my_IOConnectUnmapMemory, IOConnectUnmapMemory);

static kern_return_t my_IOConnectMethodScalarIScalarO(io_connect_t c, uint32_t sel, IOItemCount nin, IOItemCount nout, ...)
{
    uintptr_t a[16] = {0};
    va_list ap; va_start(ap, nout);
    for (IOItemCount i = 0; i < nin + nout && i < 16; i++) a[i] = va_arg(ap, uintptr_t);
    va_end(ap);
    if (find_fake(c)) {
        L("MethodScalarIScalarO conn sel %u in %u [%lu %lu %lu %lu] out %u (sim: outputs 0)", sel, nin, (unsigned long)a[0], (unsigned long)a[1], (unsigned long)a[2], (unsigned long)a[3], nout);
        for (IOItemCount i = nin; i < nin + nout && i < 16; i++) if (a[i]) *(int *)a[i] = 0;
        return KERN_SUCCESS;
    }
    /* extra arguments are harmless to a cdecl variadic callee */
    kern_return_t r = IOConnectMethodScalarIScalarO(c, sel, nin, nout, a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9], a[10], a[11], a[12], a[13], a[14], a[15]);
    if (!gSim) L("MethodScalarIScalarO 0x%x sel %u in %u [%lu %lu] out %u -> 0x%x", c, sel, nin, (unsigned long)a[0], (unsigned long)a[1], nout, r);
    return r;
}
INTERPOSE(my_IOConnectMethodScalarIScalarO, IOConnectMethodScalarIScalarO);
