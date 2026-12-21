// OpenAudio Glue - the drum phase align (docs/DSP_v1.md "Phase align"; user, 2026-12-17/18). Listens to single hits and finds how late, and with
// which polarity, each microphone hears them. Measures only; the driver applies the result. Not for an audio thread: it allocates and takes its time.
// The parts of the kit, aligned in groups ("the snare sound must be huge"; "kick must align kick in and kick out transient and body phase between
// them"; "the toms no need to be touched"; rooms: "only polarity and alignment between themselves"):
//   snare        Snare Top is the reference; Snare Bottom (always inverted), the hi-hat and the overheads are lined up with it, in time and polarity
//   kick         from kick hits: Kick In and Kick Out with each other; the time from the beater's click, the polarity from the low end
//   rooms        polarity from the snare, and lined up with each other only
//   not touched  toms and the rest: they only wait with the kit
// Every channel waits the largest spread inside a group; in each group the first to hear its drum keeps that wait and the later ones are read sooner
// ("compensated to the original distance", user 2026-12-18), so the close mics keep the performance's timing.
#pragma once
#include <cstdint>
#include <vector>

namespace glue {

class AlignMeter {
public:
    enum Role : uint8_t { kOut, kMic, kReference, kBottom, kRoom };
    enum Part : uint8_t { kPartNone, kPartBleed, kPartSnareTop, kPartSnareBottom, kPartRoom, kPartKick };     // the app's choice per channel
    enum Pass : uint8_t { kSnarePass, kKickPass };
    enum Verdict : uint8_t { kNotUsed, kGood, kWeak, kTooFar };         // kWeak: hardly hears the snare; kTooFar: later than kMaxWaitMs
    static constexpr double kMaxWaitMs = 10.0;                          // an overhead at 3.4 m
    static constexpr double kMaxLateMs = 35.0;                          // looked for up to here (a room mic at 12 m)
    static constexpr double kMaxKickMs = 10.0;                          // Kick Out after Kick In, at most

    struct Result {
        double lateMs = 0;             // the snare arrives this much after it reaches the reference (< 0: before)
        bool invert = false;
        float match = 0;               // 0...1: how alike the two are once aligned
        Verdict verdict = kNotUsed;
        double delayMs = 0;            // what to apply (Combine): how far back the channel is read
    };

    // The roles one pass gives the parts; false if the pass has nothing to do (no kick mic, or no snare top).
    static bool RolesFor(Pass pass, const std::vector<Part> &parts, std::vector<Role> &roles);
    // The two passes' results -> what every channel waits (`wait`), and each channel's delay and polarity. `kick` may be empty.
    static std::vector<Result> Combine(const std::vector<Part> &parts, const std::vector<Result> &snare, const std::vector<Result> &kick, double &waitMs);

    void start(double sampleRate, const std::vector<Role> &roles, Pass pass = kSnarePass, int hitsWanted = 8);
    void feed(const float *const *channels, int frames);                // every channel, the same frames
    int hits() const { return fHits; }
    int hitsWanted() const { return fWanted; }
    bool done() const { return fDone; }
    float level() const { return fLevel; }                              // the reference's recent peak, linear (for the meter)
    double waitMs() const { return fWaitMs; }                           // what every channel of the unit has to wait
    const std::vector<Result> &results() const { return fResults; }

private:
    struct Biquad2 { double b0, b1, b2, a1, a2, z1 = 0, z2 = 0; };
    void takeHit();
    void finish();
    double fRate = 48000;
    std::vector<Role> fRoles;
    Pass fPass = kSnarePass;
    double fAfterMs = 30, fFlatMs = 5, fMaxLate = kMaxLateMs, fLo[2] = { 700, 120 }, fHi[2] = { 7000, 3000 };
    int fRef = -1, fWanted = 8, fHits = 0;
    bool fDone = false;
    float fLevel = 0;
    std::vector<std::vector<float>> fRing;                              // the recent past of every channel
    int64_t fNow = 0, fOnset = -1;
    size_t fMask = 0;
    double fFast = 0, fSlow = 0, fHp = 0, fQuiet = 0, fLoudest = 0;
    struct Hit { double peak; std::vector<std::vector<float>> sharp, body; };  // per channel: correlation with the reference against lag
    std::vector<Hit> fTaken;
    std::vector<Result> fResults;
    double fWaitMs = 0;
};

} // namespace glue
