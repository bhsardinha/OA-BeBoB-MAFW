// OpenAudio Glue - preset tables and level calibration (docs/DSP_v1.md "Colour stages").
// The table values are design values, to be tuned by ear with the user (tuning log in DSP_v1.md).
#include "Glue.h"
#include <cmath>

namespace glue {

static const char *kStageNames[kStageCount] = { "Transformer", "Tube", "Desk", "Tape" };
static const char *kLevelNames[kLevelCount] = { "Off", "Soft", "Medium", "High", "Full" };
static const char *kDeskNames[kDeskOptionCount] = { "Off", "Neve Medium", "Neve High", "API Medium", "API High",
                                                    "SSL Medium", "SSL High" };
const char *StageName(int s) { return (s >= 0 && s < kStageCount) ? kStageNames[s] : "?"; }
int StageOptionCount(int s) { return s == kStageDesk ? (int)kDeskOptionCount : (int)kLevelCount; }
const char *StageOptionName(int s, int o)
{
    if (o < 0 || o >= StageOptionCount(s)) return "?";
    return s == kStageDesk ? kDeskNames[o] : kLevelNames[o];
}

// ToTape9 parameters per level. B = Tilt, chosen per level (tools/glue-voice) so 10 kHz sits +0.5 dB over 1 kHz at 0 VU, the v2 voicing
// (user 2026-10-28: "a little more bright, maybe 30 ips"); H 0.63 puts the head bump at about 94 Hz ((H^2 * 175 + 25) Hz), an octave above
// the 15 ips setting - 30 ips character by ear, not measured against a machine; D flutter, G head bump as in v2. A (input), C, E, F (bias
// neutral, routine skipped) and I (unity output) at 0.5; the drive comes from StagePreset::drive.
static ToTape9::Params TapeParams(double B, double D, double G)
{
    ToTape9::Params p;
    p.A = 0.5; p.B = B; p.C = 0.5; p.D = D; p.E = 0.5; p.F = 0.5; p.G = G; p.H = 0.63; p.I = 0.5;
    return p;
}

static double FromDb(double db) { return pow(10.0, db / 20.0); }

// Colour v3 (user, 2026-12-17: "calibrate it as analog things. 0 is around -18 dBFS and saturation and compression start occurring around
// here with maximum values in 0 dBFS"). Every stage climbs steadily from 0 VU to its maximum at 0 dBFS: Soft 3 %, Medium 8 %, High 15 %,
// Full 25 % THD there (transformer and tape Full 20 %: they flatten beyond that), at 1 kHz; the transformer at 50 Hz, where a core
// saturates. The drives were found by tools/glue-voice; the measured curves are in docs/DSP_v1.md "Colour v3".
StagePreset GetStagePreset(int stage, int level)
{
    StagePreset p = { 1.0, 200.0, 1.0, 0.5, Channel9::kNeve, 0.0, ToTape9::Params() };
    if (level <= 0 || level >= StageOptionCount(stage)) return p;
    const int i = level - 1;                                     // Soft..Full, or the desk's six options
    switch (stage) {
    case kStageTransformer: {
        static const double cornerHz[4] = { 150, 200, 250, 300 };        // a higher corner: more of the low mids reach the core
        static const double driveDb[4]  = { -6.6, 0.4, 5.3, 8.7 };
        p.cornerHz = cornerHz[i]; p.drive = FromDb(driveDb[i]);
        break;
    }
    case kStageTube: {
        static const double driveDb[4] = { -13.0, -5.9, -3.6, -0.3 };
        p.tubeA = 1.0; p.tubeB = 0.85; p.drive = FromDb(driveDb[i]);
        break;
    }
    case kStageDesk: {
        // Neve, API, SSL at Medium and High. Channel9's Drive sets the knee: 1.0 starts earliest and softest, 0.6 stays clean longest and
        // then hits hardest. (The types alone measure the same on a steady tone; they differ on transients and above 20 kHz.)
        static const int type[6] = { Channel9::kNeve, Channel9::kNeve, Channel9::kAPI, Channel9::kAPI, Channel9::kSSL, Channel9::kSSL };
        static const double B[6] = { 1.0, 1.0, 0.8, 0.8, 0.6, 0.6 };
        static const double driveDb[6] = { -2.1, 0.1, -2.0, -0.2, -1.9, -0.4 };
        p.deskType = type[i]; p.deskDrive = B[i]; p.drive = FromDb(driveDb[i]);
        break;
    }
    case kStageTape: {
        static const double B[4] = { 0.70, 0.72, 0.74, 0.76 };
        static const double D[4] = { 0.15, 0.2, 0.25, 0.3 };
        static const double G[4] = { 0.3, 0.35, 0.4, 0.45 };
        static const double driveDb[4] = { -3.2, 1.2, 3.0, 4.5 };
        p.tape = TapeParams(B[i], D[i], G[i]); p.drive = FromDb(driveDb[i]);
        break;
    }
    default: break;
    }
    return p;
}

// Runs one stage alone over a 1 kHz sine at 0 VU: 0.3 s to settle, then the RMS of 0.3 s; also the output's phase delay against the
// input at 1 kHz, in samples (a DFT bin over the measured part).
static double MeasureRms(int stage, const StagePreset &p, double rate, double &phaseDelay)
{
    Transformer tr; Tube2 tu; Channel9 de; ToTape9 ta;
    tr.reset(rate); tu.reset(rate); de.reset(rate); ta.reset(rate);
    tr.prepare(p.cornerHz);
    tu.prepare(p.tubeA, p.tubeB);
    de.prepare(p.deskType, p.deskDrive, 1.0);
    ta.prepare(p.tape);
    const double amp = FromDb(kZeroVUDb), w = 2.0 * 3.14159265358979323846 * 1000.0 / rate;
    const int settle = (int)(0.3 * rate), measure = (int)(0.3 * rate);
    double sum = 0.0, yr = 0.0, yi = 0.0, xr = 0.0, xi = 0.0;
    for (int n = 0; n < settle + measure; n++) {
        const double x = amp * sin(w * n);
        double y = 0.0;
        switch (stage) {
        case kStageTransformer: y = tr.process(x * p.drive); break;
        case kStageTube:        y = tu.process(x * p.drive); break;
        case kStageDesk:        y = de.process(x * p.drive); break;
        default:                y = ta.process(x * p.drive); break;
        }
        if (n >= settle) {
            sum += y * y;
            yr += y * cos(w * n); yi += y * sin(w * n); xr += x * cos(w * n); xi += x * sin(w * n);
        }
    }
    double ph = atan2(yr, yi) - atan2(xr, xi);
    while (ph > 3.14159265358979323846) ph -= 2 * 3.14159265358979323846;
    while (ph < -3.14159265358979323846) ph += 2 * 3.14159265358979323846;
    phaseDelay = -ph / w;
    return sqrt(sum / measure);
}

void Presets::calibrate(double rate)
{
    fRate = rate;
    const double rmsIn = FromDb(kZeroVUDb) / sqrt(2.0);
    for (int s = 0; s < kStageCount; s++) {
        fNorm[s][kLevelOff] = 1.0;
        for (int l = 1; l < StageOptionCount(s); l++) {
            const double rms = MeasureRms(s, GetStagePreset(s, l), rate, fDelay[s][l]);
            fNorm[s][l] = rms > 1e-9 ? rmsIn / rms : 1.0;
        }
    }
    // The largest rounded latency over every combination of options (5 x 5 x 7 x 5 = 875).
    fMaxLatency = 0;
    uint8_t lv[kStageCount];
    for (int a = 0; a < StageOptionCount(0); a++) for (int b = 0; b < StageOptionCount(1); b++)
        for (int c = 0; c < StageOptionCount(2); c++) for (int d = 0; d < StageOptionCount(3); d++) {
            lv[0] = (uint8_t)a; lv[1] = (uint8_t)b; lv[2] = (uint8_t)c; lv[3] = (uint8_t)d;
            const int l = chainLatency(lv);
            if (l > fMaxLatency) fMaxLatency = l;
        }
}

int Presets::chainLatency(const uint8_t level[kStageCount]) const
{
    double sum = 0.0;
    for (int s = 0; s < kStageCount; s++) if (level[s] != kLevelOff) sum += fDelay[s][level[s]];
    return (int)lround(sum);                                     // may be negative: a stage can lead in phase (tape at 176.4/192 kHz)
}

} // namespace glue
