// OpenAudio Glue driver - one run of the drum phase align (glue::AlignMeter): reads the unit's raw inputs from the Glue tap on a thread of its own,
// with its own user client and isoch reference, so it needs no audio client and never touches the IO thread. The app starts it and reads its
// progress through the device's property 'glal'; what it finds is applied by the app as settings (GlueSettings.h).
//
// Set:  { "parts": [ glue::AlignMeter::Part per input channel ] } starts a run (snare hits, then kick hits if there are kick mics), { "stop": 1 } ends it.
// Get:  { "state": 0 idle | 1 listening | 2 done | 3 failed, "pass": 0 snare | 1 kick, "hits": n, "of": n, "level": reference peak, "wait": ms,
//         "channels": [ { "late": ms, "inv": 0|1, "match": 0...1, "verdict": glue::AlignMeter::Verdict, "delay": ms }, ... ] }
#pragma once
#include <CoreFoundation/CoreFoundation.h>
#include <atomic>
#include <mutex>
#include <thread>
#include <vector>
#include "GlueAlign.h"
#include "GlueTapClient.h"

namespace gluedrv {

class AlignRun {
public:
    enum State { kIdle, kListening, kDone, kFailed };
    ~AlignRun() { stop(); }
    bool start(io_service_t service, CFDictionaryRef request);     // false: no roles, or no reference among them
    void stop();
    CFDictionaryRef copyStatus() const;                            // retained
    // Host tests: a run over a test tap, stepped by hand.
    bool startForTest(const GlueTapPage *page, const uint32_t *ring, CFDictionaryRef request);
    void step();                                                   // takes what has arrived since the last step

private:
    static bool PartsFrom(CFDictionaryRef request, std::vector<glue::AlignMeter::Part> &parts);
    void begin(const GlueTapPage *page, const uint32_t *ring, const std::vector<glue::AlignMeter::Part> &parts);
    void beginPass(glue::AlignMeter::Pass pass);         // fLock held
    void main(std::vector<glue::AlignMeter::Part> parts);
    std::thread fThread;
    std::atomic<bool> fQuit{ false };
    io_service_t fService = IO_OBJECT_NULL;
    const GlueTapPage *fPage = nullptr;
    const uint32_t *fRing = nullptr;
    uint32_t fNext = 0, fRate = 0, fChannels = 0;                   // ring frame to read next
    std::vector<std::vector<float>> fBlock;
    mutable std::mutex fLock;                                      // the meter and the state
    glue::AlignMeter fMeter;
    std::vector<glue::AlignMeter::Part> fParts;
    glue::AlignMeter::Pass fPass = glue::AlignMeter::kSnarePass;
    std::vector<glue::AlignMeter::Result> fSnare, fResults;      // the snare pass's results; everything, combined
    double fWaitMs = 0;
    State fState = kIdle;
};

} // namespace gluedrv
