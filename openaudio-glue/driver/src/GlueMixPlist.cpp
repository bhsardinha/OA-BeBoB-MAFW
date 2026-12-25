// OpenAudio Glue driver - the stereo mix's settings (see GlueMixPlist.h).
#include "GlueMixPlist.h"

namespace gluedrv {

static bool Num(CFTypeRef v, double &out) { return v && CFGetTypeID(v) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)v, kCFNumberDoubleType, &out) && out == out; }
static bool Num(CFDictionaryRef d, CFStringRef k, double lo, double hi, double &out)
{
    double x;
    if (!d || !Num(CFDictionaryGetValue(d, k), x)) return false;
    out = x < lo ? lo : (x > hi ? hi : x);
    return true;
}
static double At(CFArrayRef a, CFIndex i, double lo, double hi, double fallback)
{
    double x;
    if (i >= CFArrayGetCount(a) || !Num(CFArrayGetValueAtIndex(a, i), x)) return fallback;
    return x < lo ? lo : (x > hi ? hi : x);
}
static CFArrayRef Array(CFDictionaryRef d, CFStringRef k) { CFTypeRef v = CFDictionaryGetValue(d, k); return v && CFGetTypeID(v) == CFArrayGetTypeID() ? (CFArrayRef)v : nullptr; }

static void Strips(CFArrayRef list, glue::MixStrip *out, int count)
{
    for (int i = 0; list && i < count && i < CFArrayGetCount(list); i++) {
        CFTypeRef v = CFArrayGetValueAtIndex(list, i);
        if (!v || CFGetTypeID(v) != CFArrayGetTypeID()) continue;
        CFArrayRef a = (CFArrayRef)v;
        out[i].levelDb = (float)At(a, 0, -64.5, 6, 0);
        out[i].pan = (float)(At(a, 1, -100, 100, 0) / 100.0);
        out[i].mute = At(a, 2, 0, 1, 0) != 0 || out[i].levelDb <= -64.5f;
        out[i].solo = At(a, 3, 0, 1, 0) != 0;
    }
}

bool MixFromPlist(CFPropertyListRef plist, const std::string &guid, MixState &s)
{
    if (!plist || CFGetTypeID(plist) != CFDictionaryGetTypeID()) return false;
    CFDictionaryRef d = (CFDictionaryRef)plist;
    glue::MixSettings &m = s.mix;
    double x;
    if (CFArrayRef u = Array(d, CFSTR("units"))) {
        s.unit = 0;
        CFStringRef me = CFStringCreateWithCString(kCFAllocatorDefault, guid.c_str(), kCFStringEncodingUTF8);
        for (CFIndex i = 0; me && i < CFArrayGetCount(u) && i < 2; i++) if (CFEqual(CFArrayGetValueAtIndex(u, i), me)) s.unit = (int)i;
        if (me) CFRelease(me);
    }
    Strips(Array(d, CFSTR("track")), m.track, glue::kMixTracks);
    Strips(Array(d, CFSTR("fx")), m.fx, glue::kMixReturns);
    if (CFArrayRef eq = Array(d, CFSTR("eq"))) for (int b = 0; b < glue::kBandCount; b++) {
        m.band[b].freqHz = (float)At(eq, 2 * b, glue::kEQBandRanges[b].minHz, glue::kEQBandRanges[b].maxHz, m.band[b].freqHz);
        m.band[b].gainDb = (float)At(eq, 2 * b + 1, -12, 12, m.band[b].gainDb);
    }
    if (Num(d, CFSTR("hp"), 0, glue::kFilterPositions - 1, x)) m.highpass = (int)x;
    if (Num(d, CFSTR("lp"), 0, glue::kFilterPositions - 1, x)) m.lowpass = (int)x;
    CFTypeRef mv = CFDictionaryGetValue(d, CFSTR("master"));
    CFDictionaryRef k = mv && CFGetTypeID(mv) == CFDictionaryGetTypeID() ? (CFDictionaryRef)mv : nullptr;
    if (Num(k, CFSTR("input"), -12, 12, x)) m.inputDb = (float)x;
    if (Num(k, CFSTR("output"), -18, 6, x)) m.outputDb = (float)x;
    if (Num(k, CFSTR("width"), 0, 150, x)) m.width = (float)(x / 100);
    if (Num(k, CFSTR("blend"), 0, 100, x)) m.compMix = (float)(x / 100);
    if (Num(k, CFSTR("mono"), 0, 1, x)) m.mono = x != 0;
    if (Num(k, CFSTR("desk"), 0, glue::kDeskOptionCount - 1, x)) m.desk = (int)x;
    if (Num(k, CFSTR("variMu"), 0, glue::kLevelCount - 1, x)) m.variMu = (int)x;
    if (Num(k, CFSTR("tape"), 0, glue::kLevelCount - 1, x)) m.tape = (int)x;
    if (Num(k, CFSTR("ips"), 15, 30, x)) m.ips = x < 22 ? 15 : 30;
    if (Num(k, CFSTR("threshold"), -40, 0, x)) m.compThresholdDb = (float)x;
    if (Num(k, CFSTR("ratio"), 0, 2, x)) m.compRatio = (int)x;
    if (Num(k, CFSTR("attack"), 0, 5, x)) m.compAttack = (int)x;
    if (Num(k, CFSTR("release"), 0, 4, x)) m.compRelease = (int)x;
    if (Num(k, CFSTR("keyFilter"), 0, 4, x)) m.compKeyHz = (int)x;
    if (Num(k, CFSTR("compMode"), 0, 1, x)) m.compMode = (int)x;
    if (Num(k, CFSTR("apiThreshold"), -40, 0, x)) m.api.thresholdDb = (float)x;
    if (Num(k, CFSTR("apiRatio"), 0, glue::kApiRatios - 1, x)) m.api.ratio = (int)x;
    if (Num(k, CFSTR("apiAttack"), 0, glue::kApiAttacks - 1, x)) m.api.attack = (int)x;
    if (Num(k, CFSTR("apiRelease"), 0, glue::kApiReleases - 1, x)) m.api.release = (int)x;
    if (Num(k, CFSTR("apiKnee"), 0, 2, x)) m.api.knee = (int)x;
    if (Num(k, CFSTR("apiTilt"), 0, 2, x)) m.api.tilt = (int)x;
    if (Num(k, CFSTR("apiType"), 0, 1, x)) m.api.old = (int)x;
    if (Num(k, CFSTR("apiLink"), 0, glue::kApiLinks - 1, x)) m.api.link = (int)x;
    if (Num(k, CFSTR("apiDrive"), 0, glue::kApiMaxDriveDb, x)) m.api.driveDb = (float)x;
    if (Num(k, CFSTR("limiter"), 0, 1, x)) m.limiterOut.on = x != 0;
    if (Num(k, CFSTR("limitThreshold"), -20, 0, x)) m.limiterOut.thresholdDb = (float)x;
    if (Num(k, CFSTR("ceiling"), -3, -0.1, x)) m.limiterOut.ceilingDb = (float)x;
    if (Num(k, CFSTR("limitRelease"), 0, 1000, x)) m.limiterOut.releaseMs = (float)x;
    return true;
}

} // namespace gluedrv
