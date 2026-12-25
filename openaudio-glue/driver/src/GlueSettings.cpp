// OpenAudio Glue driver - settings <-> plist (see GlueSettings.h).
#include "GlueSettings.h"
#include "GlueAlign.h"

namespace gluedrv {

static const double kMaxWaitMs = glue::AlignMeter::kMaxWaitMs, kMaxAlignMs = glue::AlignMeter::kMaxWaitMs + glue::AlignMeter::kMaxLateMs;

static bool GetNum(CFDictionaryRef d, CFStringRef key, double &out)
{
    CFTypeRef v = CFDictionaryGetValue(d, key);
    if (!v || CFGetTypeID(v) != CFNumberGetTypeID()) return false;
    return CFNumberGetValue((CFNumberRef)v, kCFNumberDoubleType, &out);
}

static double ArrayNum(CFArrayRef a, CFIndex i, double fallback)
{
    if (i >= CFArrayGetCount(a)) return fallback;
    CFTypeRef v = CFArrayGetValueAtIndex(a, i);
    double x = fallback;
    if (v && CFGetTypeID(v) == CFNumberGetTypeID()) CFNumberGetValue((CFNumberRef)v, kCFNumberDoubleType, &x);
    return x;
}

bool SettingsFromPlist(CFPropertyListRef plist, UnitSettings &s)
{
    if (!plist || CFGetTypeID(plist) != CFDictionaryGetTypeID()) return false;
    CFDictionaryRef d = (CFDictionaryRef)plist;
    double x, version = 2;
    GetNum(d, CFSTR("version"), version);
    if (GetNum(d, CFSTR("bypass"), x)) s.bypass = (x != 0.0);
    if (GetNum(d, CFSTR("drive"), x)) s.global.driveDb = (float)(x < 0 ? 0 : (x > 18 ? 18 : x));
    if (GetNum(d, CFSTR("quality"), x)) s.quality = x >= 0 && x < glue::kQualityCount ? (int)x : glue::kQualityStudio;
    if (GetNum(d, CFSTR("vari"), x)) s.variMu = x >= 0 && x < glue::kLevelCount ? (int)x : 0;
    if (GetNum(d, CFSTR("ips"), x)) s.ips = x == 15 ? 15 : 30;
    if (GetNum(d, CFSTR("align"), x)) s.alignOn = (x != 0.0);
    if (GetNum(d, CFSTR("wait"), x)) s.waitMs = (float)(x > 0 ? (x < kMaxWaitMs ? x : kMaxWaitMs) : 0);
    if (GetNum(d, CFSTR("out"), x)) s.global.outputDb = (float)(x > 0 ? 0 : (x < glue::kOutputMinDb ? glue::kOutputMinDb : x));
    CFTypeRef fx = CFDictionaryGetValue(d, CFSTR("fx"));
    if (fx && CFGetTypeID(fx) == CFArrayGetTypeID()) {
        for (int k = 0; k < glue::kFxCount && k < CFArrayGetCount((CFArrayRef)fx); k++) {
            CFTypeRef v = CFArrayGetValueAtIndex((CFArrayRef)fx, k);
            if (!v || CFGetTypeID(v) != CFArrayGetTypeID()) continue;
            for (int i = 0; i < glue::kFxParams; i++) s.fx.value[k][i] = glue::ClampFxParam(k, i, ArrayNum((CFArrayRef)v, i, s.fx.value[k][i]));
        }
    }
    CFTypeRef st = CFDictionaryGetValue(d, CFSTR("stages"));
    if (st && CFGetTypeID(st) == CFArrayGetTypeID()) {
        for (int k = 0; k < glue::kStageCount; k++) {
            const double v = ArrayNum((CFArrayRef)st, k, s.global.level[k]);
            const int o = (int)v;
            s.global.level[k] = (uint8_t)((o >= 0 && o < glue::StageOptionCount(k)) ? o : 0);
        }
    }
    CFTypeRef ch = CFDictionaryGetValue(d, CFSTR("channels"));
    if (ch && CFGetTypeID(ch) == CFArrayGetTypeID()) {
        const CFIndex n = CFArrayGetCount((CFArrayRef)ch);
        for (CFIndex c = 0; c < n && c < (CFIndex)kGlueTapMaxChannels; c++) {
            CFTypeRef e = CFArrayGetValueAtIndex((CFArrayRef)ch, c);
            if (!e || CFGetTypeID(e) != CFDictionaryGetTypeID()) continue;
            glue::ChannelSettings &cs = s.channel[c];
            if (GetNum((CFDictionaryRef)e, CFSTR("on"), x)) cs.on = (x != 0.0);
            if (GetNum((CFDictionaryRef)e, CFSTR("link"), x)) cs.linkNext = (x != 0.0) && (c % 2 == 0);
            if (GetNum((CFDictionaryRef)e, CFSTR("thr"), x)) cs.thresholdDb = (float)(x > 0 ? 0 : x);
            if (GetNum((CFDictionaryRef)e, CFSTR("src"), x)) cs.source = (uint8_t)((x >= 0 && x < (version < 2 ? 5 : glue::kSourceCount)) ? x : 0);
            if (GetNum((CFDictionaryRef)e, CFSTR("inv"), x)) s.align[c].invert = (x != 0.0);
            if (GetNum((CFDictionaryRef)e, CFSTR("al"), x)) s.align[c].delayMs = (float)(x >= 0 ? (x < kMaxAlignMs ? x : kMaxAlignMs) : -1);
            if (GetNum((CFDictionaryRef)e, CFSTR("hp"), x)) cs.highpass = (uint8_t)((x >= 0 && x < glue::kFilterPositions) ? x : 0);
            if (GetNum((CFDictionaryRef)e, CFSTR("lp"), x)) cs.lowpass = (uint8_t)((x >= 0 && x < glue::kFilterPositions) ? x : 0);
            CFTypeRef send = CFDictionaryGetValue((CFDictionaryRef)e, CFSTR("send"));
            if (send && CFGetTypeID(send) == CFArrayGetTypeID()) {
                for (int k = 0; k < glue::kFxCount; k++) {
                    const double v = ArrayNum((CFArrayRef)send, k, cs.sendDb[k]);
                    cs.sendDb[k] = (float)(v > glue::kSendMaxDb ? glue::kSendMaxDb : (v > glue::kSendOffDb ? v : glue::kSendOffDb));
                }
            }
            if (GetNum((CFDictionaryRef)e, CFSTR("lofi"), x)) cs.echoLofi = (x != 0.0);
            if (GetNum((CFDictionaryRef)e, CFSTR("to"), x)) cs.sendOn = (uint8_t)((x >= 0 && x < (1 << glue::kFxCount)) ? x : 0);
            CFTypeRef eq = CFDictionaryGetValue((CFDictionaryRef)e, CFSTR("eq"));
            if (eq && CFGetTypeID(eq) == CFArrayGetTypeID()) {
                for (int b = 0; b < glue::kBandCount; b++) {
                    cs.band[b].freqHz = (float)ArrayNum((CFArrayRef)eq, 2 * b, cs.band[b].freqHz);
                    cs.band[b].gainDb = (float)ArrayNum((CFArrayRef)eq, 2 * b + 1, cs.band[b].gainDb);
                }
            }
        }
    }
    return true;
}

static CFNumberRef N(double v) { return CFNumberCreate(kCFAllocatorDefault, kCFNumberDoubleType, &v); }

static void Put(CFMutableDictionaryRef d, CFStringRef k, CFTypeRef v) { CFDictionarySetValue(d, k, v); CFRelease(v); }

CFDictionaryRef SettingsToPlist(const UnitSettings &s, uint32_t channels)
{
    CFMutableDictionaryRef d = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    Put(d, CFSTR("version"), N(3));
    Put(d, CFSTR("bypass"), N(s.bypass ? 1 : 0));
    Put(d, CFSTR("drive"), N(s.global.driveDb));
    Put(d, CFSTR("out"), N(s.global.outputDb));
    Put(d, CFSTR("quality"), N(s.quality));
    Put(d, CFSTR("vari"), N(s.variMu));
    Put(d, CFSTR("ips"), N(s.ips));
    Put(d, CFSTR("align"), N(s.alignOn ? 1 : 0));
    Put(d, CFSTR("wait"), N(s.waitMs));
    CFMutableArrayRef fx = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
    for (int k = 0; k < glue::kFxCount; k++) {
        CFMutableArrayRef v = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
        for (int i = 0; i < glue::kFxParams; i++) { CFNumberRef n = N(s.fx.value[k][i]); CFArrayAppendValue(v, n); CFRelease(n); }
        CFArrayAppendValue(fx, v); CFRelease(v);
    }
    Put(d, CFSTR("fx"), fx);
    CFMutableArrayRef st = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
    for (int k = 0; k < glue::kStageCount; k++) { CFNumberRef n = N(s.global.level[k]); CFArrayAppendValue(st, n); CFRelease(n); }
    Put(d, CFSTR("stages"), st);
    CFMutableArrayRef ch = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
    for (uint32_t c = 0; c < channels && c < kGlueTapMaxChannels; c++) {
        const glue::ChannelSettings &cs = s.channel[c];
        CFMutableDictionaryRef e = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        Put(e, CFSTR("on"), N(cs.on ? 1 : 0));
        Put(e, CFSTR("link"), N(cs.linkNext ? 1 : 0));
        Put(e, CFSTR("thr"), N(cs.thresholdDb));
        Put(e, CFSTR("src"), N(cs.source));
        Put(e, CFSTR("inv"), N(s.align[c].invert ? 1 : 0));
        Put(e, CFSTR("al"), N(s.align[c].delayMs));
        Put(e, CFSTR("hp"), N(cs.highpass));
        Put(e, CFSTR("lp"), N(cs.lowpass));
        CFMutableArrayRef send = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
        for (int k = 0; k < glue::kFxCount; k++) { CFNumberRef n = N(cs.sendDb[k]); CFArrayAppendValue(send, n); CFRelease(n); }
        Put(e, CFSTR("send"), send);
        Put(e, CFSTR("to"), N(cs.sendOn));
        Put(e, CFSTR("lofi"), N(cs.echoLofi ? 1 : 0));
        CFMutableArrayRef eq = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
        for (int b = 0; b < glue::kBandCount; b++) {
            CFNumberRef f = N(cs.band[b].freqHz), g = N(cs.band[b].gainDb);
            CFArrayAppendValue(eq, f); CFArrayAppendValue(eq, g); CFRelease(f); CFRelease(g);
        }
        Put(e, CFSTR("eq"), eq);
        CFArrayAppendValue(ch, e); CFRelease(e);
    }
    Put(d, CFSTR("channels"), ch);
    return d;
}

} // namespace gluedrv
