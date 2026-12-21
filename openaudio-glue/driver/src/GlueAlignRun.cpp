// OpenAudio Glue driver - one run of the drum phase align (see GlueAlignRun.h).
#include "GlueAlignRun.h"
#include <chrono>

namespace gluedrv {

typedef glue::AlignMeter Meter;

bool AlignRun::PartsFrom(CFDictionaryRef d, std::vector<Meter::Part> &parts)
{
    CFTypeRef v = CFDictionaryGetValue(d, CFSTR("parts"));
    if (!v || CFGetTypeID(v) != CFArrayGetTypeID()) return false;
    for (CFIndex i = 0; i < CFArrayGetCount((CFArrayRef)v) && i < (CFIndex)kGlueTapMaxChannels; i++) {
        CFTypeRef n = CFArrayGetValueAtIndex((CFArrayRef)v, i);
        int p = 0;
        if (n && CFGetTypeID(n) == CFNumberGetTypeID()) CFNumberGetValue((CFNumberRef)n, kCFNumberIntType, &p);
        parts.push_back((Meter::Part)(p >= Meter::kPartNone && p <= Meter::kPartKick ? p : Meter::kPartNone));
    }
    std::vector<Meter::Role> roles;
    return Meter::RolesFor(Meter::kSnarePass, parts, roles);
}

void AlignRun::beginPass(Meter::Pass pass)
{
    std::vector<Meter::Role> roles;
    Meter::RolesFor(pass, fParts, roles);
    fPass = pass;
    fMeter.start(fRate, roles, pass);
    fState = fMeter.done() ? kFailed : kListening;
}

void AlignRun::begin(const GlueTapPage *page, const uint32_t *ring, const std::vector<Meter::Part> &wanted)
{
    std::lock_guard<std::mutex> g(fLock);
    fPage = page; fRing = ring;
    fRate = page->rateHz; fChannels = page->inChannels;
    fParts.assign(fChannels, Meter::kPartNone);
    for (size_t c = 0; c < fParts.size() && c < wanted.size(); c++) fParts[c] = wanted[c];
    fBlock.assign(fChannels, std::vector<float>(kGlueTapRingFrames));
    fSnare.clear(); fResults.clear(); fWaitMs = 0;
    beginPass(Meter::kSnarePass);
    fNext = page->frameQuads ? page->writeOff / (page->frameQuads * 4) : 0;
}

bool AlignRun::start(io_service_t service, CFDictionaryRef request)
{
    std::vector<Meter::Part> parts;
    if (!PartsFrom(request, parts)) return false;
    stop();
    { std::lock_guard<std::mutex> g(fLock); fState = kListening; fMeter = Meter(); }
    fQuit.store(false);
    fService = service;
    fThread = std::thread([this, parts] { main(parts); });
    return true;
}

void AlignRun::stop()
{
    fQuit.store(true);
    if (fThread.joinable()) fThread.join();
    std::lock_guard<std::mutex> g(fLock);
    if (fState == kListening) fState = kIdle;
}

void AlignRun::main(std::vector<Meter::Part> parts)
{
    auto fail = [this] { std::lock_guard<std::mutex> g(fLock); if (fState == kListening) fState = kFailed; };
    TapClient tap;
    if (!tap.open(fService)) { fail(); return; }
    tap.start();                                                    // the streams run while we listen, with or without a DAW
    const auto begun = std::chrono::steady_clock::now();
    auto elapsed = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count(); };
    while (!fQuit.load() && (tap.page()->state != kGlueTapRunning || tap.page()->wrapCount < 3 || tap.page()->rateHz == 0 || !tap.ring())) {
        tap.remapRingIfNew();
        if (elapsed() > 10) { fail(); tap.stop(); return; }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    if (!fQuit.load()) begin(tap.page(), tap.ring()->base, parts);
    const uint32_t generation = tap.page()->generation;
    while (!fQuit.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(8));  // the ring holds 42 ms at 192 kHz
        if (tap.page()->generation != generation || tap.page()->state != kGlueTapRunning || elapsed() > 180) { fail(); break; }
        step();
        std::lock_guard<std::mutex> g(fLock);
        if (fState != kListening) break;
    }
    tap.stop();
}

bool AlignRun::startForTest(const GlueTapPage *page, const uint32_t *ring, CFDictionaryRef request)
{
    std::vector<Meter::Part> parts;
    if (!PartsFrom(request, parts)) return false;
    begin(page, ring, parts);
    return true;
}

void AlignRun::step()
{
    std::lock_guard<std::mutex> g(fLock);
    if (fState != kListening || !fPage || fPage->frameQuads == 0) return;
    const uint32_t fq = fPage->frameQuads, mask = kGlueTapRingFrames - 1;
    const uint32_t written = (fPage->writeOff / (fq * 4)) & mask, n = (written - fNext) & mask;
    if (n == 0) return;
    for (uint32_t c = 0; c < fChannels; c++) {
        const GlueTapChannel m = fPage->map[c];
        for (uint32_t i = 0; i < n; i++) {
            const uint32_t x = fRing[(size_t)((fNext + i - m.delay) & mask) * fq + m.slot];                    // as GlueDevice's unpack
            fBlock[c][i] = (float)((int32_t)(((x & 0xff00u) << 16) | (x & 0xff0000u) | ((x >> 24) << 8)) >> 8) * 1.1920928955078125e-07f;
        }
    }
    fNext = written;
    std::vector<const float *> p(fChannels);
    for (uint32_t c = 0; c < fChannels; c++) p[c] = fBlock[c].data();
    fMeter.feed(p.data(), (int)n);
    if (!fMeter.done()) return;
    std::vector<Meter::Role> roles;
    if (fPass == Meter::kSnarePass) {
        fSnare = fMeter.results();
        if (Meter::RolesFor(Meter::kKickPass, fParts, roles)) { beginPass(Meter::kKickPass); return; }      // now the kick hits
        fResults = Meter::Combine(fParts, fSnare, {}, fWaitMs);
    } else {
        fResults = Meter::Combine(fParts, fSnare, fMeter.results(), fWaitMs);
    }
    fState = kDone;
}

static void Put(CFMutableDictionaryRef d, CFStringRef k, double v)
{
    CFNumberRef n = CFNumberCreate(kCFAllocatorDefault, kCFNumberDoubleType, &v);
    CFDictionarySetValue(d, k, n);
    CFRelease(n);
}

CFDictionaryRef AlignRun::copyStatus() const
{
    std::lock_guard<std::mutex> g(fLock);
    CFMutableDictionaryRef d = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    Put(d, CFSTR("state"), fState);
    Put(d, CFSTR("hits"), fMeter.hits());
    Put(d, CFSTR("of"), fMeter.hitsWanted());
    Put(d, CFSTR("level"), fMeter.level());
    Put(d, CFSTR("pass"), fPass);
    Put(d, CFSTR("wait"), fWaitMs);
    CFMutableArrayRef list = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
    for (const Meter::Result &r : fState == kDone ? fResults : std::vector<Meter::Result>()) {
        CFMutableDictionaryRef e = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        Put(e, CFSTR("late"), r.lateMs); Put(e, CFSTR("inv"), r.invert ? 1 : 0); Put(e, CFSTR("match"), r.match);
        Put(e, CFSTR("verdict"), r.verdict); Put(e, CFSTR("delay"), r.delayMs);
        CFArrayAppendValue(list, e); CFRelease(e);
    }
    CFDictionarySetValue(d, CFSTR("channels"), list);
    CFRelease(list);
    return d;
}

} // namespace gluedrv
