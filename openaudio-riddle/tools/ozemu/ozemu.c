/* OzonicEmu -- an emulated M-Audio Ozonic on the MIDI level: a CoreMIDI driver plug-in (MIDIServer loads it) that creates the device the
 * way M-Audio's FireWire MIDI plug-in does for a real Ozonic (A3-M2: device "Ozonic", manufacturer "M-Audio", one entity, sources and
 * destinations "Keyboard" / "External"; kext port names, Q-OZ-0 §5), so Enigma 1.2.2 and OpenAudio Riddle see a keyboard.
 *
 * On "Keyboard" it answers as the Ozonic does in Enigma's protocol (A7 E1 §3-§5b): the identity reply (VID 1891 / PID 278), the bank on the
 * download request (one data frame at a time, the next after the host's ACK 7F, the same again on 7E, stop on 7D), and stores uploaded
 * frames (ACK 7F, or 7E on a bad checksum). Its 20 memories are a file (the frames as sent: ~/Library/Application Support/OzonicEmu/
 * memory.syx), read at start and rewritten after every stored frame, like the keyboard's flash. Every message both ways is logged with a
 * millisecond time to ~/Library/Logs/OzonicEmu.log.
 *
 * Built only from the decoded protocol: the real keyboard's identity digits, timing and its own frame layout (E1 §5d) are not known.
 * Builds as a universal i386 + x86_64 bundle for 10.6 (SL rig) and runs on later systems; plain C, no C++ runtime.
 */
#include <CoreFoundation/CoreFoundation.h>
#include <CoreFoundation/CFPlugInCOM.h>
#include <CoreMIDI/CoreMIDI.h>
#include <CoreMIDI/MIDIDriver.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>

/* our factory: 7A1F3C52-4E2B-4D8A-9C61-0D5E8B2A7F10 (Info.plist CFPlugInFactories) */
#define kOzEmuFactoryUUID CFUUIDGetConstantUUIDWithBytes(NULL, 0x7A, 0x1F, 0x3C, 0x52, 0x4E, 0x2B, 0x4D, 0x8A, 0x9C, 0x61, 0x0D, 0x5E, 0x8B, 0x2A, 0x7F, 0x10)
#define kOzEmuMarker CFSTR("com.openaudio.ozemu")

enum { kGroup = 0x11, kDev = 0x7F, kPresets = 20, kIDs = 20, kMaxFrame = 160, kQueue = kPresets * kIDs };

typedef struct {
    MIDIDriverInterface *iface;          /* COM: the first field points at the function table */
    UInt32 refCount;
    MIDIDeviceRef device;
    MIDIEndpointRef src[2], dst[2];
    pthread_mutex_t lock;
    /* memory: the last frame stored per (preset 1-20, data ID 0-19) */
    UInt8 mem[kPresets + 1][kIDs][kMaxFrame];
    int memLen[kPresets + 1][kIDs];
    /* SysEx assembly per destination */
    UInt8 in[2][1024];
    int inLen[2];
    /* download in progress */
    int queue[kQueue], qLen, qPos, sending;
    FILE *log;
    char memPath[1024];
} OzEmu;

static OzEmu *gEmu;

/* ---------------------------------------------------------------- log, memory */

static void logLine(OzEmu *e, const char *dir, const UInt8 *b, int n, const char *note) {
    if (!e->log) return;
    struct timeval tv; gettimeofday(&tv, NULL);
    struct tm tm; localtime_r(&tv.tv_sec, &tm);
    fprintf(e->log, "%02d:%02d:%02d.%03d %s", tm.tm_hour, tm.tm_min, tm.tm_sec, (int)(tv.tv_usec / 1000), dir);
    for (int i = 0; i < n; i++) fprintf(e->log, " %02X", b[i]);
    if (note) fprintf(e->log, "%s%s", n ? "  " : " ", note);
    fputc('\n', e->log);
    fflush(e->log);
}

static void home(char *out, size_t n, const char *rel) {
    const char *h = getenv("HOME");
    snprintf(out, n, "%s/%s", h ? h : "/tmp", rel);
}

static int isDataFrame(const UInt8 *m, int n) {
    return n >= 11 && m[0] == 0xF0 && m[1] == 0x00 && m[2] == 0x20 && m[3] == 0x08 && m[4] == kGroup && m[6] >= 2 && m[6] < kIDs
        && m[7] >= 1 && m[7] <= kPresets && m[n - 1] == 0xF7;
}

/* checksum = -(sum of bytes from the ID to the last data byte) & 0x7F (E1 §4) */
static int checksumOK(const UInt8 *m, int n) {
    unsigned sum = 0;
    for (int i = 6; i < n - 2; i++) sum += m[i];
    return ((-(int)sum) & 0x7F) == m[n - 2];
}

static void store(OzEmu *e, const UInt8 *m, int n) {
    if (n > kMaxFrame) return;
    memcpy(e->mem[m[7]][m[6]], m, n);
    e->mem[m[7]][m[6]][5] = kDev;
    e->memLen[m[7]][m[6]] = n;
}

static int loadMemory(OzEmu *e) {
    FILE *f = fopen(e->memPath, "rb");
    if (!f) return 0;
    UInt8 buf[65536]; int n = (int)fread(buf, 1, sizeof buf, f), count = 0;
    fclose(f);
    for (int i = 0; i < n; i++) {
        if (buf[i] != 0xF0) continue;
        int j = i; while (j < n && buf[j] != 0xF7) j++;
        if (j < n && isDataFrame(buf + i, j - i + 1)) { store(e, buf + i, j - i + 1); count++; }
        i = j;
    }
    return count;
}

static void saveMemory(OzEmu *e) {
    char tmp[1100]; snprintf(tmp, sizeof tmp, "%s.tmp", e->memPath);
    FILE *f = fopen(tmp, "wb");
    if (!f) return;
    for (int p = 1; p <= kPresets; p++) for (int id = 0; id < kIDs; id++) if (e->memLen[p][id]) fwrite(e->mem[p][id], 1, e->memLen[p][id], f);
    fclose(f);
    rename(tmp, e->memPath);
}

/* ---------------------------------------------------------------- output */

static void emit(OzEmu *e, const UInt8 *b, int n, const char *note) {
    UInt8 buf[1024];
    MIDIPacketList *pl = (MIDIPacketList *)buf;
    MIDIPacket *p = MIDIPacketListInit(pl);
    p = MIDIPacketListAdd(pl, sizeof buf, p, 0, n, b);
    logLine(e, ">", b, n, note);
    if (p) MIDIReceived(e->src[0], pl);
}

static void shortFrame(OzEmu *e, UInt8 code, UInt8 arg, const char *note) {
    UInt8 f[9] = { 0xF0, 0x00, 0x20, 0x08, kGroup, kDev, code, arg, 0xF7 };
    emit(e, f, 9, note);
}

/* What the keyboard sends per ID is not known (E1 §5d). Enigma 1.2.2 uploads 33 elements for zones (IDs 12-19) and variables (ID 11), but
 * its receive loop (FUN_00009ac8 @0x9ac8-0xa2a0) indexes the preset's own arrays without a NULL check: a zone frame with more than the
 * preset's 3 zones crashes it (SL rig, 2026-12-15, crash report in A7 E4). A real Ozonic therefore sends at most 3 zone elements; the
 * emulator serves zones as 3 and variables as the definition's 8 (assumption), other IDs as stored. Nibble IDs: 2 bytes per element. */
static int isNibble(int id) { return id == 3 || id == 7 || id == 11 || id == 18 || id == 19; }

static void sendCurrent(OzEmu *e) {
    if (e->qPos >= e->qLen) { e->sending = 0; logLine(e, "=", NULL, 0, "download: all frames sent"); return; }
    int k = e->queue[e->qPos], p = k / kIDs, id = k % kIDs;
    const UInt8 *m = e->mem[p][id];
    int n = e->memLen[p][id], count = m[8];
    int maxElems = id == 11 ? 8 : (id >= 12 ? 3 : 1000), bpe = isNibble(id) ? 2 : 1;
    int keep = count < maxElems * bpe ? count : maxElems * bpe;
    UInt8 f[kMaxFrame];
    memcpy(f, m, 9); memcpy(f + 9, m + 9, keep); f[8] = (UInt8)keep;
    unsigned sum = 0; for (int i = 6; i < 9 + keep; i++) sum += f[i];
    f[9 + keep] = (UInt8)((-(int)sum) & 0x7F); f[10 + keep] = 0xF7;
    char note[96]; snprintf(note, sizeof note, "frame %d/%d (preset %d, ID %d%s)", e->qPos + 1, e->qLen, p, id, keep < count ? ", trimmed" : "");
    (void)n;
    emit(e, f, 11 + keep, note);
}

/* ---------------------------------------------------------------- the keyboard */

static void handle(OzEmu *e, const UInt8 *m, int n) {
    static const UInt8 identityRequest[6] = { 0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7 };
    /* identity reply: F0 7E dev 06 02, manufacturer 00 20 08, family VID 1891 = 63 0E, member PID 278 = 16 02, version "0100" (guess, E1 §3) */
    static const UInt8 identityReply[17] = { 0xF0, 0x7E, kDev, 0x06, 0x02, 0x00, 0x20, 0x08, 0x63, 0x0E, 0x16, 0x02, 0x30, 0x31, 0x30, 0x30, 0xF7 };
    if (n == 6 && (memcmp(m, identityRequest, 6) == 0 || (m[1] == 0x7E && m[3] == 0x06 && m[4] == 0x01))) {
        logLine(e, "<", m, n, "identity request");
        emit(e, identityReply, 17, "identity reply");
        return;
    }
    if (n == 9 && m[0] == 0xF0 && m[1] == 0x00 && m[2] == 0x20 && m[3] == 0x08 && m[4] == kGroup) {
        UInt8 code = m[6], arg = m[7];
        if (code == 0x00 && arg == 0x01) {
            logLine(e, "<", m, n, "download request");
            e->qLen = 0; e->qPos = 0;
            for (int p = 1; p <= kPresets; p++) for (int id = 0; id < kIDs; id++) if (e->memLen[p][id]) e->queue[e->qLen++] = p * kIDs + id;
            e->sending = e->qLen > 0;
            if (e->sending) sendCurrent(e); else logLine(e, "=", NULL, 0, "download: memory empty");
            return;
        }
        if (code == 0x7F) { logLine(e, "<", m, n, "ACK"); if (e->sending) { e->qPos++; sendCurrent(e); } return; }
        if (code == 0x7E) { logLine(e, "<", m, n, "resend"); if (e->sending) sendCurrent(e); return; }
        if (code == 0x7D) { logLine(e, "<", m, n, "abort"); e->sending = 0; return; }
        logLine(e, "<", m, n, "short frame (unknown code)");
        return;
    }
    if (isDataFrame(m, n)) {
        int ok = checksumOK(m, n);
        char note[80]; snprintf(note, sizeof note, "upload preset %d ID %d, %d data bytes%s", m[7], m[6], n - 11, ok ? "" : ", BAD CHECKSUM");
        logLine(e, "<", m, n, note);
        if (ok) { store(e, m, n); saveMemory(e); }
        shortFrame(e, ok ? 0x7F : 0x7E, m[7], ok ? "ACK" : "resend");
        return;
    }
    logLine(e, "<", m, n, m[0] == 0xF0 ? "sysex (other)" : "message");
}

/* bytes from the host to a destination: SysEx is assembled across packets; other messages are logged as they come */
static void input(OzEmu *e, int dest, const UInt8 *b, int n) {
    for (int i = 0; i < n; i++) {
        UInt8 c = b[i];
        if (c == 0xF0) e->inLen[dest] = 0;
        if (e->inLen[dest] > 0 || c == 0xF0) {
            if (e->inLen[dest] < (int)sizeof e->in[dest]) e->in[dest][e->inLen[dest]++] = c;
            if (c == 0xF7) {
                if (dest == 0) handle(e, e->in[dest], e->inLen[dest]);
                else logLine(e, "<ext", e->in[dest], e->inLen[dest], "External (MIDI out jack)");
                e->inLen[dest] = 0;
            }
            continue;
        }
        if (c >= 0xF8) continue;                              /* real-time (clock) */
        int len = (c & 0xF0) == 0xC0 || (c & 0xF0) == 0xD0 ? 2 : (c >= 0x80 ? 3 : 1);
        logLine(e, dest == 0 ? "<" : "<ext", b + i, (i + len <= n) ? len : n - i, "channel message");
        i += len - 1;
    }
}

/* ---------------------------------------------------------------- the driver interface */

static ULONG AddRef(void *self) { return ++((OzEmu *)self)->refCount; }
static ULONG Release(void *self) {
    OzEmu *e = (OzEmu *)self;
    if (--e->refCount == 0) { if (e->log) fclose(e->log); pthread_mutex_destroy(&e->lock); free(e->iface); free(e); gEmu = NULL; return 0; }
    return e->refCount;
}
static HRESULT QueryInterface(void *self, REFIID iid, LPVOID *ppv) {
    CFUUIDRef want = CFUUIDCreateFromUUIDBytes(kCFAllocatorDefault, iid);
    HRESULT r = E_NOINTERFACE;
    if (CFEqual(want, kMIDIDriverInterface2ID) || CFEqual(want, kMIDIDriverInterfaceID) || CFEqual(want, IUnknownUUID)) {
        AddRef(self); *ppv = self; r = S_OK;
    } else *ppv = NULL;
    CFRelease(want);
    return r;
}

static void setNames(OzEmu *e, MIDIEntityRef ent) {
    const CFStringRef names[2] = { CFSTR("Keyboard"), CFSTR("External") };
    for (ItemCount i = 0; i < 2 && i < MIDIEntityGetNumberOfSources(ent); i++) {
        e->src[i] = MIDIEntityGetSource(ent, i); MIDIObjectSetStringProperty(e->src[i], kMIDIPropertyName, names[i]);
    }
    for (ItemCount i = 0; i < 2 && i < MIDIEntityGetNumberOfDestinations(ent); i++) {
        e->dst[i] = MIDIEntityGetDestination(ent, i); MIDIObjectSetStringProperty(e->dst[i], kMIDIPropertyName, names[i]);
        MIDIEndpointSetRefCons(e->dst[i], (void *)(intptr_t)(i + 1), NULL);
    }
}

static OSStatus FindDevices(MIDIDriverRef self, MIDIDeviceListRef devList) { (void)self; (void)devList; return noErr; }

static OSStatus Start(MIDIDriverRef self, MIDIDeviceListRef devList) {
    OzEmu *e = (OzEmu *)self;
    char logPath[1024], dir[1024];
    home(logPath, sizeof logPath, "Library/Logs/OzonicEmu.log");
    e->log = fopen(logPath, "a");
    home(dir, sizeof dir, "Library/Application Support/OzonicEmu");
    mkdir(dir, 0755);
    snprintf(e->memPath, sizeof e->memPath, "%s/memory.syx", dir);
    int frames = loadMemory(e);
    char note[160]; snprintf(note, sizeof note, "start: %d frames in memory (%s)", frames, e->memPath);
    logLine(e, "=", NULL, 0, note);

    /* the device from the saved MIDI setup (ours by the marker), else a new one */
    e->device = 0;
    for (ItemCount i = 0; i < MIDIDeviceListGetNumberOfDevices(devList); i++) {
        MIDIDeviceRef d = MIDIDeviceListGetDevice(devList, i);
        SInt32 mark = 0;
        if (MIDIObjectGetIntegerProperty(d, kOzEmuMarker, &mark) == noErr && mark == 1) { e->device = d; break; }
    }
    if (!e->device) {
        MIDIEntityRef ent;
        if (MIDIDeviceCreate(self, CFSTR("Ozonic"), CFSTR("M-Audio"), CFSTR("Ozonic"), &e->device) != noErr) return -1;
        MIDIObjectSetIntegerProperty(e->device, kOzEmuMarker, 1);
        MIDIObjectSetStringProperty(e->device, CFSTR("com.m-audio.FW.GUID"), CFSTR("D6C0400EEEEEE"));   /* emulated, not a real GUID */
        MIDIDeviceAddEntity(e->device, CFSTR("Ozonic"), false, 2, 2, &ent);
        MIDISetupAddDevice(e->device);
        logLine(e, "=", NULL, 0, "device created: Ozonic (M-Audio), one entity, Keyboard + External");
    }
    MIDIObjectSetIntegerProperty(e->device, kMIDIPropertyOffline, 0);
    if (MIDIDeviceGetNumberOfEntities(e->device) > 0) setNames(e, MIDIDeviceGetEntity(e->device, 0));
    return noErr;
}

static OSStatus Stop(MIDIDriverRef self) { logLine((OzEmu *)self, "=", NULL, 0, "stop"); return noErr; }
static OSStatus Configure(MIDIDriverRef self, MIDIDeviceRef device) { (void)self; (void)device; return noErr; }

static OSStatus Send(MIDIDriverRef self, const MIDIPacketList *pl, void *ref1, void *ref2) {
    OzEmu *e = (OzEmu *)self; (void)ref2;
    int dest = (int)(intptr_t)ref1 - 1;
    if (dest < 0 || dest > 1) return noErr;
    pthread_mutex_lock(&e->lock);
    const MIDIPacket *p = &pl->packet[0];
    for (UInt32 i = 0; i < pl->numPackets; i++) { input(e, dest, p->data, p->length); p = MIDIPacketNext(p); }
    pthread_mutex_unlock(&e->lock);
    return noErr;
}

static OSStatus EnableSource(MIDIDriverRef self, MIDIEndpointRef src, Boolean enabled) { (void)self; (void)src; (void)enabled; return noErr; }
static OSStatus Flush(MIDIDriverRef self, MIDIEndpointRef dest, void *a, void *b) { (void)self; (void)dest; (void)a; (void)b; return noErr; }
static OSStatus Monitor(MIDIDriverRef self, MIDIEndpointRef dest, const MIDIPacketList *pl) { (void)self; (void)dest; (void)pl; return noErr; }

static MIDIDriverInterface gTable = {
    NULL, QueryInterface, AddRef, Release,
    FindDevices, Start, Stop, Configure, Send, EnableSource, Flush, Monitor
};

/* factory (Info.plist CFPlugInFactories) */
void *NewOzonicEmuDriver(CFAllocatorRef allocator, CFUUIDRef typeID) {
    (void)allocator;
    if (!CFEqual(typeID, kMIDIDriverTypeID)) return NULL;
    if (gEmu) { AddRef(gEmu); return gEmu; }
    OzEmu *e = (OzEmu *)calloc(1, sizeof(OzEmu));
    e->iface = (MIDIDriverInterface *)malloc(sizeof(MIDIDriverInterface));
    *e->iface = gTable;
    e->refCount = 1;
    pthread_mutex_init(&e->lock, NULL);
    gEmu = e;
    return e;
}
