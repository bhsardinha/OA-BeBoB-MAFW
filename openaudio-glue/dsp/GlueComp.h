// OpenAudio Glue - per-channel compressor (docs/DSP_v1.md "Compressor v2"). Two controls: the threshold, and the source the channel carries,
// which picks one of eight settings of five classic compressors (user, 2026-12-17: "SSL, Distressor, Fairchild, LA-2a, 1176 and the most
// suitable settings"). Modelled on how those units behave (their published times, ratios and release characters), not on their circuits.
//
// No latency (user, 2026-12-17: "to be able to use for recording live"): no look-ahead, no oversampling; a sample goes in and the same sample
// comes out. Three of the settings add an expander: it lifts the hits and, between them, lowers what is left.
#pragma once
#include "GlueFast.h"

namespace glue {

// The indices are stored in the settings (plist version 2; version 1's 5 was Synth, now General: driver/src/GlueSettings.cpp).
enum CompSource { kSourceGeneral, kSourceKick, kSourceVocals, kSourceGuitar, kSourceBass, kSourceSnare, kSourceOverheads, kSourceRooms, kSourceCount };
const char *CompSourceName(int source);

struct CompCellVoicing {               // one gain cell
    double ratio, kneeDb;              // ratio 0: vari-mu, soft and firmer the harder it is pushed, up to kneeDb over the threshold
    double attackMs, slewMs;           // slewMs: the attack goes no faster than 20 dB in this time (0 = no limit)
    double releaseMs;
    enum Slow { kAuto, kOpto } slowMode;    // kAuto: the slow memory holds `slowShare` of the reduction. kOpto: half the reduction is fast, half slow,
    double slowShare, slowAttackMs, slowReleaseMs, slowestReleaseMs;      // and the slow half gets slower the longer the cell has worked
    double detectorMs;                 // how long a peak is held: longer than half a cycle of the lowest note, or the lows distort
};
struct CompVoicing {
    const char *model;                 // what it follows
    CompCellVoicing cell;
    bool opto;                         // an LA-2A after it (Vocals)
    double cellOffsetDb;               // the first cell's threshold over the knob's (Vocals: the 1176 only catches the peaks)
    double liftDb, hitMs;              // expander: the most a hit is lifted, and how long a hit lasts
    double gapDb;                      // expander: the most the gaps between hits are lowered
    double clipShare;                  // clipper: the top of a lifted hit is cut by this much of the lift (0: no clipper)
    double grit;                       // harmonics from the gain cell: tanh(grit * level over threshold)
    double makeupShare;                // of what a 0 VU signal loses
};
const CompVoicing &GetCompVoicing(int source);

struct CompDesign {
    static constexpr double kMakeupRefDb = -18.0;      // 0 VU
    static constexpr double kMinThresholdDb = -40.0;   // 0 dB = off
    static constexpr double kCeilingDb = -0.5;         // makeup and lift never take a peak over this (a recording must not clip on them)
    static constexpr double kGapUnderDb = 10.0;        // the gaps start this far under the threshold
};

// Static gain reduction (dB, <= 0) of a setting at input level `levelDb` for `thresholdDb`, grit and expander excluded.
double CompStaticGainReductionDb(double levelDb, double thresholdDb, int source = kSourceGeneral);
// Makeup (dB, >= 0) used for `thresholdDb`.
double CompMakeupDb(double thresholdDb, int source = kSourceGeneral);
// The same for any voicing (the Vari-mu stage's own, GlueVariMu.h).
double CompStaticGainReductionDb(double levelDb, double thresholdDb, const CompVoicing &v);
double CompMakeupDb(double thresholdDb, const CompVoicing &v);

class Comp {
public:
    void reset(double sampleRate);
    void setThreshold(double thresholdDb);       // >= 0 dB turns the compressor off (exact bypass)
    void setSource(int source);
    void setVoicing(const CompVoicing &v);       // a voicing of its own (kept alive by the caller), instead of a source's
    double process(double x);
    // Stereo link: one side-chain for the pair, driven by the louder side, so both get the same gain at every instant and the image stays.
    static void processLinked(Comp &a, Comp &b, double &xa, double &xb);
    static void processLinked(Comp &a, Comp &b, double &xa, double &xb, double key);      // key: |side-chain|, e.g. filtered (the mix bus)
    // GlueStages.h: one channel or two, both on
    template <class V> static V Step(Comp &a, Comp &b, V x);
    static V2 StepLinked(Comp &a, Comp &b, V2 x, double key);
    static bool Alike(const Comp &a, const Comp &b) { return a.fVoicing == b.fVoicing; }
    bool active() const { return fOn; }
    float gainReductionDb() const { return (float)fGrDb; }   // latest reduction, <= 0 (makeup and expander excluded)
    float hitLiftDb() const { return (float)fLiftDb; }       // the expander: > 0 lifting a hit, < 0 lowering a gap
private:
    friend class VariMu;
    struct Cell {
        double cA = 0, cR = 0, slew = 0, cSA = 0, cSR = 0, cSRslow = 0, cDet = 0;
        double slope = 0, knee = 1, invKnee = 1, bend = 0, isVari = 0, share = 0;     // the curve and the slow memory's share
        bool vari = false;
        double peak = 0, fast = 0, slow = 0, worked = 0;
        void clear() { peak = fast = slow = worked = 0; }
        void coefs(const CompCellVoicing &v, double rate);
        double level = -200;           // the held peak in dB
        double target = 0;             // where the reduction is heading: what the hit calls for
    };
    void updateCoefs();
    template <class V> static V CurveOf(const Cell &a, const Cell &b, V over);
    template <class V> static V DetectStep(Cell &a, Cell &b, V x, V thresholdDb);
    template <class V> static V FastStep(Cell &a, Cell &b, V target);
    template <class V> static V CellStep(Cell &a, Cell &b, V x, V thresholdDb);
    template <class V> static V OptoStep(Cell &a, Cell &b, V x, V thresholdDb, V cWork, V cRest);
    template <class V> static void LiftStep(Comp &a, Comp &b, V x);
    void gapStep();
    template <class V> static V Control(Comp &a, Comp &b, V x);       // |x| -> the total gain in dB; updates fGrDb, fLiftDb
    template <class V> static V Shape(Comp &a, Comp &b, V y, V gain); // the clipper and the grit
    double fRate = 48000, fThresh = 0, fMakeupDb = 0;
    int fSource = kSourceGeneral;                // -1: a voicing of its own
    const CompVoicing *fVoicing = nullptr;       // what control() and setThreshold() use
    Cell fCell, fOpto;
    double cWork = 0, cRest = 0;
    double cHitFast = 0, cHitSlow = 0, cHitR = 0, cGapOpen = 0, cGapClose = 0;
    double fHitFast = 0, fHitSlow = 0, fGap = 0;
    int fGapHold = 0, fGapHoldLen = 0;
    double fGrDb = 0, fLiftDb = 0, fRef = 1, fDrive = 0, fCutDb = 0;
    double fCellT = 0, fLiftMost = 0, fClipShare = 0, fGapRange = 0, fGritTop = 1, fGritInv = 1;     // from the voicing and the threshold
    bool fOptoOn = false;
    bool fOn = false;
};

} // namespace glue
