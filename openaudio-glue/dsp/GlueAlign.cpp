// OpenAudio Glue - the drum phase align (see GlueAlign.h).
#include "GlueAlign.h"
#include "GlueFilters.h"
#include <algorithm>
#include <cmath>

namespace glue {

// Two looks at each hit. The sharp one (700 Hz - 7 kHz: stick and wires, which never repeat) gives the time; the body (120 Hz - 3 kHz) gives the
// polarity and the match, because that is where a wrong polarity empties the sound. The body alone would be half a cycle out now and then: the
// drum's tone repeats.
static const double kBeforeMs = 12.0;                                   // of a hit, in the reference (and fAfterMs after it)
static const double kEarlyMs = 4.0;                                     // a mic may hear the snare this much before the reference
static const double kGapMs = 250.0;                                     // hits closer than this are one

// The kick: the beater's click (1.5 - 8 kHz) gives the time, the low end (40 - 250 Hz, a longer piece: its cycle is 20 ms) the polarity.
void AlignMeter::start(double rate, const std::vector<Role> &roles, Pass pass, int hitsWanted)
{
    fRate = rate;
    fPass = pass;
    fAfterMs = pass == kKickPass ? 45 : 30;
    fFlatMs = pass == kKickPass ? 20 : 5;
    fMaxLate = pass == kKickPass ? kMaxKickMs : kMaxLateMs;
    fLo[0] = pass == kKickPass ? 1500 : 700; fHi[0] = pass == kKickPass ? 8000 : 7000;
    fLo[1] = pass == kKickPass ? 40 : 120;   fHi[1] = pass == kKickPass ? 250 : 3000;
    fRoles = roles;
    fRef = -1;
    for (size_t c = 0; c < roles.size(); c++) if (roles[c] == kReference && fRef < 0) fRef = (int)c;
    fWanted = hitsWanted;
    fHits = 0;
    fDone = fRef < 0;
    fLevel = 0;
    size_t n = 1;
    while (n < (size_t)(rate * (kBeforeMs + kEarlyMs + 45.0 + kMaxLateMs + 40.0) / 1000.0)) n <<= 1;
    fMask = n - 1;
    fRing.assign(roles.size(), std::vector<float>(n, 0.0f));
    fNow = 0;
    fOnset = -1;
    fFast = fSlow = fHp = fLoudest = 0;
    fQuiet = -kGapMs;
    fTaken.clear();
    fResults.assign(roles.size(), Result());
    fWaitMs = 0;
}

void AlignMeter::feed(const float *const *ch, int frames)
{
    if (fDone) return;
    const double aFast = 1 - exp(-1 / (0.0004 * fRate)), aSlow = 1 - exp(-1 / (0.060 * fRate)), aHp = 1 - exp(-2 * 3.14159265358979 * 150 / fRate);
    const int64_t need = (int64_t)(fRate * (fAfterMs + fMaxLate + 2.0) / 1000.0);
    for (int i = 0; i < frames; i++) {
        for (size_t c = 0; c < fRing.size(); c++) fRing[c][(size_t)fNow & fMask] = ch[c][i];
        const double x = ch[(size_t)fRef][i];
        fLevel = std::max((float)fabs(x), fLevel * (float)(1 - 6.0 / fRate));
        // a hit: the level jumps 14 dB over what the last 60 ms held, above -42 dBFS, and it has been a while since the last one
        fHp += (x - fHp) * aHp;
        const double e = fabs(x - fHp);
        fFast += (e - fFast) * aFast;
        const bool jump = fFast > 0.008 && fFast > 5.0 * fSlow;
        fSlow += (fFast - fSlow) * aSlow;
        if (fOnset < 0 && jump && (double)(fNow - (int64_t)fQuiet) > kGapMs * fRate / 1000.0 && fNow > (int64_t)(fRate * 0.05)) fOnset = fNow;
        fNow++;
        if (fOnset >= 0 && fNow - fOnset >= need) {
            fQuiet = (double)fOnset;
            takeHit();
            fOnset = -1;
            if (fHits >= fWanted) { finish(); return; }
        }
    }
}

// One hit: every channel's normalised correlation with the reference, against the lag, in both bands.
void AlignMeter::takeHit()
{
    const int before = (int)(fRate * kBeforeMs / 1000), after = (int)(fRate * fAfterMs / 1000), early = (int)(fRate * kEarlyMs / 1000), late = (int)(fRate * fMaxLate / 1000);
    const int warm = (int)(fRate * 0.010), len = before + after, total = warm + early + len + late;
    const int64_t from = fOnset - before - early - warm;
    if (from < 0 || fNow - from > (int64_t)fMask) return;
    double peak = 0;
    for (int64_t t = fOnset; t < fOnset + after; t++) peak = std::max(peak, (double)fabs(fRing[(size_t)fRef][(size_t)t & fMask]));
    // a mistaken touch or a far softer stroke doesn't count; a much louder one makes the earlier ones count for nothing
    if (peak < fLoudest * 0.25) return;
    if (peak > fLoudest * 4.0) { fTaken.clear(); fHits = 0; }
    fLoudest = std::max(fLoudest, peak);

    Hit hit; hit.peak = peak;
    hit.sharp.resize(fRing.size()); hit.body.resize(fRing.size());
    const double *lo = fLo, *hi = fHi;
    for (int band = 0; band < 2; band++) {
        auto filtered = [&](size_t c) {
            Biquad h, l; h.highpass(lo[band], fRate); l.lowpass(std::min(hi[band], 0.4 * fRate), fRate);
            std::vector<double> y((size_t)total);
            for (int i = 0; i < total; i++) y[(size_t)i] = l.process(h.process(fRing[c][(size_t)(from + i) & fMask]));
            return y;
        };
        const std::vector<double> ref = filtered((size_t)fRef);
        // the reference's piece: the start of the hit, faded in and out
        std::vector<double> r((size_t)len); double er = 0;
        for (int i = 0; i < len; i++) {
            const double t = (i - before) / fRate * 1000;                      // ms from the onset
            const double w = t < -2 ? 0 : (t < 0 ? 0.5 - 0.5 * cos(3.14159265 * (t + 2) / 2) : (t < fFlatMs ? 1 : 0.5 + 0.5 * cos(3.14159265 * (t - fFlatMs) / (fAfterMs - fFlatMs))));
            r[(size_t)i] = ref[(size_t)(warm + early + i)] * w; er += r[(size_t)i] * r[(size_t)i];
        }
        int i0 = 0; while (i0 < len && r[(size_t)i0] == 0) i0++;
        for (size_t c = 0; c < fRing.size(); c++) {
            if (fRoles[c] == kOut) continue;
            const std::vector<double> x = filtered(c);
            std::vector<double> sum((size_t)total + 1, 0.0);
            for (int i = 0; i < total; i++) sum[(size_t)i + 1] = sum[(size_t)i] + x[(size_t)i] * x[(size_t)i];
            std::vector<float> k((size_t)(early + late + 1));
            for (int lag = 0; lag <= early + late; lag++) {                          // lag 0 = `early` before the reference
                const double *px = &x[(size_t)(warm + lag)];
                double d = 0; for (int i = i0; i < len; i++) d += r[(size_t)i] * px[i];
                const double ex = sum[(size_t)(warm + lag + len)] - sum[(size_t)(warm + lag + i0)];
                k[(size_t)lag] = (float)(d / sqrt(er * ex + 1e-20));
            }
            (band == 0 ? hit.sharp : hit.body)[c] = std::move(k);
        }
    }
    fTaken.push_back(std::move(hit));
    fHits++;
}

void AlignMeter::finish()
{
    fDone = true;
    const int early = (int)(fRate * kEarlyMs / 1000);
    for (size_t c = 0; c < fRoles.size(); c++) {
        Result &q = fResults[c];
        if (fRoles[c] == kOut) continue;
        if (fRoles[c] == kReference) { q.match = 1; q.verdict = kGood; continue; }
        const size_t lags = fTaken[0].sharp[c].size();
        std::vector<double> sharp(lags, 0.0), body(lags, 0.0);
        for (const Hit &h : fTaken) for (size_t i = 0; i < lags; i++) { sharp[i] += h.sharp[c][i] / (double)fTaken.size(); body[i] += h.body[c][i] / (double)fTaken.size(); }
        // The time: the first strong arrival (a reflection can be as strong as the direct sound, but never earlier).
        double top = 0; for (double v : sharp) top = std::max(top, fabs(v));
        size_t at = 0; while (at < lags && fabs(sharp[at]) < 0.75 * top) at++;
        const size_t reach = (size_t)(fRate * 0.00020);
        for (size_t i = at; i < std::min(lags, at + reach); i++) if (fabs(sharp[i]) > fabs(sharp[at])) at = i;
        // The polarity: the body at that time, give or take 0.1 ms. The bottom mic is the other side of the drum by definition.
        const size_t w = std::max<size_t>(1, (size_t)(fRate * 0.0001));
        double sum = 0, best = 0;
        for (size_t i = at > w ? at - w : 0; i <= std::min(lags - 1, at + w); i++) { sum += body[i]; best = std::max(best, fabs(body[i])); }
        q.invert = fRoles[c] == kBottom || sum < 0;
        q.match = (float)best;
        q.lateMs = ((double)at - early) / fRate * 1000;
        // Believed if the single hits agree on the time.
        int agree = 0;
        for (const Hit &h : fTaken) {
            size_t m = 0; for (size_t i = 0; i < lags; i++) if (fabsf(h.sharp[c][i]) > fabsf(h.sharp[c][m])) m = i;
            if (fabs((double)m - (double)at) <= fRate * 0.0003) agree++;
        }
        double noise = 0; for (double v : sharp) noise += v * v;
        noise = sqrt(noise / (double)lags);
        const bool clear = top > 4.0 * noise || agree * 2 >= (int)fTaken.size();
        q.verdict = q.match < 0.15 || !clear ? kWeak : (fRoles[c] != kRoom && q.lateMs > kMaxWaitMs ? kTooFar : kGood);
        if (q.verdict == kWeak) { q.invert = fRoles[c] == kBottom; q.lateMs = 0; }
    }
    // One pass alone: the kit mics as one group, the rooms as another (Combine gives the final answer).
    double first[2] = { 0, 1e9 }, wait = 0;
    for (size_t c = 0; c < fRoles.size(); c++) if (fResults[c].verdict == kGood) { const int g = fRoles[c] == kRoom; first[g] = std::min(first[g], fResults[c].lateMs); }
    for (size_t c = 0; c < fRoles.size(); c++) if (fResults[c].verdict == kGood) wait = std::max(wait, fResults[c].lateMs - first[fRoles[c] == kRoom]);
    fWaitMs = std::min(wait, kMaxWaitMs);
    for (size_t c = 0; c < fRoles.size(); c++) {
        Result &q = fResults[c];
        q.delayMs = fWaitMs;
        if (q.verdict == kGood) q.delayMs = fWaitMs - (q.lateMs - first[fRoles[c] == kRoom]);
    }
    fTaken.clear();
}

bool AlignMeter::RolesFor(Pass pass, const std::vector<Part> &parts, std::vector<Role> &roles)
{
    roles.assign(parts.size(), kOut);
    bool ref = false, others = false;
    for (size_t c = 0; c < parts.size(); c++) {
        const Part p = parts[c];
        if (pass == kSnarePass) {
            if (p == kPartSnareTop && !ref) { roles[c] = kReference; ref = true; }
            else if (p == kPartSnareBottom) roles[c] = kBottom;
            else if (p == kPartBleed) roles[c] = kMic;
            else if (p == kPartRoom) roles[c] = kRoom;
        } else if (p == kPartKick) {
            roles[c] = ref ? kMic : kReference;
            others = others || ref;
            ref = true;
        }
        others = others || (roles[c] != kOut && roles[c] != kReference);
    }
    return ref && (pass == kSnarePass || others);
}

// User, 2026-12-18: "every piece needs to be compensated to the original distance ... that way we have the performance almost untouched but with the
// relative phases aligned". Every channel waits the same time: the largest spread inside a group (at most kMaxWaitMs). In each group the microphone that
// hears its drum first keeps exactly that wait, so the close mics keep the timing of the performance; the later ones are read that much sooner, to meet
// it. Groups: the snare (top, bottom, hi-hat, overheads), the kick (from its own hits), the rooms. The rest only waits.
std::vector<AlignMeter::Result> AlignMeter::Combine(const std::vector<Part> &parts, const std::vector<Result> &snare, const std::vector<Result> &kick, double &waitMs)
{
    std::vector<Result> r(parts.size());
    auto group = [](Part p) { return p == kPartSnareTop || p == kPartSnareBottom || p == kPartBleed ? 0 : (p == kPartKick ? 1 : (p == kPartRoom ? 2 : -1)); };
    double first[3] = { 1e9, 1e9, 1e9 }, spread = 0;
    for (size_t c = 0; c < parts.size(); c++) {
        if (c < snare.size() && snare[c].verdict != kNotUsed) r[c] = snare[c];
        if (parts[c] == kPartKick && c < kick.size()) r[c] = kick[c];
        const int g = group(parts[c]);
        if (g >= 0 && r[c].verdict == kGood) first[g] = std::min(first[g], r[c].lateMs);
    }
    for (size_t c = 0; c < parts.size(); c++) {
        const int g = group(parts[c]);
        if (g < 0 || r[c].verdict != kGood) continue;
        if (r[c].lateMs - first[g] > kMaxWaitMs) { r[c].verdict = kTooFar; continue; }
        spread = std::max(spread, r[c].lateMs - first[g]);
    }
    waitMs = spread;
    for (size_t c = 0; c < parts.size(); c++) {
        Result &q = r[c];
        const int g = group(parts[c]);
        q.delayMs = waitMs;
        if (parts[c] == kPartSnareBottom) q.invert = true;                 // the other side of the drum, whatever was heard
        if (g < 0) { q.invert = false; continue; }
        if (q.verdict != kGood) { q.invert = parts[c] == kPartSnareBottom; continue; }
        q.delayMs = waitMs - (q.lateMs - first[g]);
    }
    return r;
}

} // namespace glue
