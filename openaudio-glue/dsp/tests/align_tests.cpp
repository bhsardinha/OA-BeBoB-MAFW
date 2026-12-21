// OpenAudio Glue - host tests for the drum phase align (make -C dsp test): a simulated kit. A snare with a ringing body and noisy wires is heard by
// microphones at known distances, each with its own tone, polarity, reflections and noise; other drums answer in between.
#include "../GlueAlign.h"
#include "../GlueFilters.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace glue;
typedef std::vector<float> Buf;
static int gFailures = 0;
static void check(bool c, const char *m) { if (!c) { gFailures++; printf("FAIL: %s\n", m); } }
static uint32_t gR = 4711;
static double Rnd() { gR ^= gR << 13; gR ^= gR >> 17; gR ^= gR << 5; return gR / 4294967295.0 * 2 - 1; }
static const double kPi = 3.14159265358979323846;

struct Mic { const char *name; AlignMeter::Role role; double lateMs; bool flipped; double level, hp, lp, room, noise; double kickMs = -1; bool kickFlip = false; double kickLevel = 0.05; };

static double At(const std::vector<double> &s, double pos)                            // between samples (4-point)
{
    const long i = (long)floor(pos); const double f = pos - (double)i;
    if (i < 1 || i + 2 >= (long)s.size()) return 0;
    const double a = s[(size_t)i - 1], b = s[(size_t)i], c = s[(size_t)i + 1], d = s[(size_t)i + 2];
    return b + 0.5 * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)));
}

// `hits` snare (or kick) hits, one every `every` s, each played a little differently
static std::vector<Buf> Play(const std::vector<Mic> &kit, double fs, int hits, double every, double loud, bool kickDrum = false)
{
    const size_t n = (size_t)(fs * (0.4 + hits * every + 0.3));
    std::vector<double> snare(n, 0.0);
    double lp = 0;
    for (int h = 0; h < hits; h++) {
        const double at = 0.4 + h * every + 0.013 * Rnd(), vel = loud * (0.75 + 0.25 * fabs(Rnd())), hz = 185 + 6 * Rnd();
        for (size_t i = (size_t)(at * fs); i < n; i++) {
            const double t = (double)i / fs - at; if (t < 0 || t > 0.35) continue;
            lp += 0.6 * (Rnd() - lp);
            if (kickDrum) snare[i] += vel * (exp(-t / 0.15) * sin(2 * kPi * (52 * t + 1.6 * (1 - exp(-t / 0.02)))) + 0.5 * exp(-t / 0.002) * lp);
            else snare[i] += vel * (0.8 * exp(-t / 0.05) * sin(2 * kPi * hz * t) + 0.35 * exp(-t / 0.03) * sin(2 * kPi * hz * 1.73 * t) + 0.6 * (1 - exp(-t / 0.0004)) * exp(-t / 0.07) * lp);
        }
    }
    std::vector<Buf> out;
    for (const Mic &m : kit) {
        Buf y(n); Biquad h, l; h.highpass(m.hp, fs); l.lowpass(m.lp, fs);
        const double d = (kickDrum ? (m.kickMs < 0 ? m.lateMs + 1.5 : m.kickMs) : m.lateMs) * fs / 1000, lvl = kickDrum ? (m.kickMs < 0 ? 0.05 : m.kickLevel) : m.level;
        const bool flip = kickDrum ? m.kickFlip : m.flipped;
        double refl[12][2]; for (auto &r : refl) { r[0] = (1.5 + 24 * fabs(Rnd())) * fs / 1000; r[1] = m.room * Rnd() * 0.6; }
        for (size_t i = 0; i < n; i++) {
            double v = At(snare, (double)i - d);
            if (m.room > 0) for (auto &r : refl) v += r[1] * At(snare, (double)i - d - r[0]);
            y[i] = (float)((flip ? -1 : 1) * lvl * l.process(h.process(v)) + m.noise * Rnd());
        }
        out.push_back(y);
    }
    return out;
}

static AlignMeter Measure(const std::vector<Mic> &kit, const std::vector<Buf> &x, double fs, int block, AlignMeter::Pass pass = AlignMeter::kSnarePass, const std::vector<AlignMeter::Role> *given = nullptr)
{
    AlignMeter a; std::vector<AlignMeter::Role> roles; for (auto &m : kit) roles.push_back(m.role);
    a.start(fs, given ? *given : roles, pass);
    std::vector<const float *> p(kit.size());
    for (size_t n = 0; n < x[0].size() && !a.done(); n += (size_t)block) {
        for (size_t c = 0; c < kit.size(); c++) p[c] = &x[c][n];
        a.feed(p.data(), (int)std::min((size_t)block, x[0].size() - n));
    }
    return a;
}

int main()
{
    typedef AlignMeter A;
    //                name            role         late  flip   level  hp   lp     room noise
    std::vector<Mic> kit = {
        { "Kick In",      A::kMic,       2.31, true,  0.05,  40, 2500, 0.2, 0.0006 },
        { "Kick Out",     A::kMic,       2.94, false, 0.08,  40, 4000, 0.3, 0.0006 },
        { "Snare Top",    A::kReference, 0.00, false, 1.00,  60, 12000, 0.0, 0.0005 },
        { "Snare Bottom", A::kBottom,    0.21, true,  0.80, 150, 14000, 0.0, 0.0005 },
        { "Hi-Hat",       A::kMic,       1.17, false, 0.25, 200, 14000, 0.2, 0.0005 },
        { "Tom 1",        A::kMic,       0.88, false, 0.20,  60, 6000, 0.2, 0.0005 },
        { "Overhead L",   A::kMic,       2.83, true,  0.20, 120, 15000, 0.5, 0.0006 },
        { "Overhead R",   A::kMic,       3.40, false, 0.20, 120, 15000, 0.5, 0.0006 },
        { "Room L",       A::kRoom,     11.60, true,  0.12,  80, 9000, 0.9, 0.0008 },
        { "Room R",       A::kRoom,     13.25, false, 0.12,  80, 9000, 0.9, 0.0008 },
    };
    char msg[200];
    for (double fs : { 44100.0, 48000.0, 96000.0 }) {
        const A a = Measure(kit, Play(kit, fs, 10, 0.7, 0.5), fs, fs == 48000 ? 480 : 333);
        check(a.done() && a.hits() == 8, "align: eight hits and it is done");
        if (!a.done()) continue;
        const double sample = 1000 / fs;
        printf("%.0f Hz, wait %.2f ms:", fs, a.waitMs());
        for (size_t c = 0; c < kit.size(); c++) {
            const A::Result &r = a.results()[c];
            printf(" %s %.2f%s %.0f%%", kit[c].name, r.lateMs, r.invert ? " inv" : "", 100 * r.match);
            snprintf(msg, sizeof msg, "align: %s at %.0f Hz is %.2f ms late (found %.2f)", kit[c].name, fs, kit[c].lateMs, r.lateMs);
            const double own = 1000 * 1.414 / (2 * kPi * kit[c].lp);                  // a dull mic is later by its own filter's delay, and rightly so
            check(r.lateMs - kit[c].lateMs > -1.5 * sample - 0.02 && r.lateMs - kit[c].lateMs < own + 1.5 * sample, msg);
            snprintf(msg, sizeof msg, "align: %s at %.0f Hz: the polarity is right", kit[c].name, fs);
            check(r.invert == kit[c].flipped && r.verdict == A::kGood, msg);
        }
        printf("\n");
        check(fabs(a.waitMs() - 3.40) < 0.08, "align: the kit waits for the overheads, not for the rooms");
        for (size_t c = 0; c < 8; c++) check(fabs(a.results()[c].delayMs + kit[c].lateMs - a.waitMs()) < 0.08, "align: after its delay every mic has the snare at one time");
        check(fabs(a.results()[8].delayMs - a.waitMs()) < 0.08 && fabs(a.results()[9].delayMs - (a.waitMs() - 1.65)) < 0.08, "align: the nearer room keeps the wait, the farther one meets it");
    }
    {   // a channel that doesn't hear the snare is left alone; so is an overhead that is too far to wait for
        std::vector<Mic> k2 = { kit[2], kit[3], { "DI", A::kMic, 1.0, false, 0.0, 40, 9000, 0, 0.01 }, { "Far", A::kMic, 14.0, false, 0.2, 100, 12000, 0.3, 0.0005 }, { "Unused", A::kOut, 5.0, true, 0.5, 40, 9000, 0, 0.001 } };
        const A a = Measure(k2, Play(k2, 48000, 10, 0.7, 0.5), 48000, 480);
        check(a.done() && a.results()[2].verdict == A::kWeak && !a.results()[2].invert && fabs(a.results()[2].delayMs - a.waitMs()) < 1e-9, "align: a channel without snare only waits with the rest");
        check(a.results()[3].verdict == A::kTooFar && a.waitMs() < 1.0, "align: a mic over 10 ms away doesn't hold up the kit");
        check(a.results()[4].verdict == A::kNotUsed && !a.results()[4].invert, "align: a channel taken out stays out");
    }
    {   // what counts as a hit: not a roll, not silence, not the noise floor
        std::vector<Mic> k3 = { kit[2], kit[3] };
        check(Measure(k3, Play(k3, 48000, 10, 0.7, 0.0), 48000, 480).hits() == 0, "align: the noise floor is not a hit");
        const A roll = Measure(k3, Play(k3, 48000, 40, 0.09, 0.5), 48000, 480);
        snprintf(msg, sizeof msg, "align: a roll of 40 strokes is not 40 hits (%d)", roll.hits()); check(roll.hits() < 8, msg);
        check(Measure(k3, Play(k3, 48000, 5, 0.7, 0.5), 48000, 480).hits() == 5, "align: five hits count as five");
        check(Measure(k3, Play(k3, 48000, 10, 0.7, 0.04), 48000, 480).done(), "align: soft playing works");
    }
    {   // the groups (user, 2026-12-18): the snare with its bleed in the hi-hat and overheads; the kicks with each other, from kick hits; rooms among
        // themselves; the toms untouched
        typedef AlignMeter::Part P;
        std::vector<Mic> k = kit;
        k[0].kickMs = 0.10; k[0].kickLevel = 0.9; k[1].kickMs = 1.45; k[1].kickFlip = true; k[1].kickLevel = 0.7;
        const std::vector<P> parts = { P::kPartKick, P::kPartKick, P::kPartSnareTop, P::kPartSnareBottom, P::kPartBleed, P::kPartNone, P::kPartBleed, P::kPartBleed, P::kPartRoom, P::kPartRoom };
        std::vector<A::Role> sr, kr;
        check(A::RolesFor(A::kSnarePass, parts, sr) && A::RolesFor(A::kKickPass, parts, kr), "groups: both passes have work");
        check(sr[0] == A::kOut && sr[5] == A::kOut && kr[0] == A::kReference && kr[1] == A::kMic && kr[2] == A::kOut, "groups: the kicks wait for their own pass, the toms for none");
        for (double fs : { 48000.0, 96000.0 }) {
            const A s = Measure(k, Play(k, fs, 10, 0.7, 0.5), fs, 480, A::kSnarePass, &sr);
            const A kk = Measure(k, Play(k, fs, 10, 0.7, 0.5, true), fs, 480, A::kKickPass, &kr);
            check(s.done() && kk.done(), "groups: both passes finish");
            double wait = 0;
            const std::vector<A::Result> r = A::Combine(parts, s.results(), kk.results(), wait);
            printf("groups %.0f Hz: wait %.2f ms; kick out %.2f ms after kick in, %s; delays", fs, wait, kk.results()[1].lateMs, kk.results()[1].invert ? "inverted" : "same polarity");
            for (auto &q : r) printf(" %.2f", q.delayMs);
            printf("\n");
            snprintf(msg, sizeof msg, "groups %.0f Hz: the snare waits for its latest bleed (%.2f ms)", fs, wait);
            check(fabs(wait - 3.40) < 0.08, msg);
            check(fabs(kk.results()[1].lateMs - 1.35) < 0.15 && kk.results()[1].invert, "groups: Kick Out is found after Kick In, by the click, and inverted, by the body");
            check(fabs((r[0].delayMs + 0.10) - (r[1].delayMs + 1.45)) < 0.08 && fabs(r[0].delayMs - wait) < 0.02, "groups: the two kicks meet each other; Kick In, the first to hear the kick, keeps the wait");
            check(fabs(r[2].delayMs - wait) < 0.02 && fabs(r[8].delayMs - wait) < 0.02, "groups: the snare top and the nearer room keep the wait: the performance's timing");
            check(fabs(r[9].delayMs - (wait - 1.65)) < 0.08, "groups: the farther room is read sooner, to meet the nearer one");
            for (int c : { 2, 3, 4, 6, 7 }) check(fabs(r[(size_t)c].delayMs + k[(size_t)c].lateMs - wait) < 0.08, "groups: the snare meets its bleed in the hi-hat and overheads");
            check(r[5].delayMs == wait && !r[5].invert, "groups: the tom is not touched, it only waits");
            check(r[3].invert && r[6].invert && r[8].invert && !r[9].invert && r[1].invert && !r[0].invert, "groups: every polarity from its own pass");
        }
    }
    if (gFailures) { printf("%d FAILURE(S)\n", gFailures); return 1; }
    printf("ALL PASS\n");
    return 0;
}
