// OpenAudio Glue - the stereo mix (see GlueMix.h).
#include "GlueMix.h"
#include <cmath>

namespace glue {

static double FromDb(double db) { return pow(10.0, db / 20.0); }
double MixSoftLimit(double x) { return x / sqrt(1.0 + 0.25 * x * x); }

void MixBus::reset(const ProtoPresets *p, uint32_t seed, const MixSettings &s)
{
    fP = p;
    const double base = p->baseRate(), inner = base * p->factor();
    if (!seed) seed = 1;
    for (int s = 0; s < 2; s++) {
        fOs[s] = p->oversampler();                                     // same sizes after the first time: no allocation
        fOs[s].reset();
        fDesk[s].reset(inner, seed * 4 + 2 + (uint32_t)s);
        fComp[s].reset(inner);
        fComp[s].setSource(kSourceGeneral);
        fVariMu[s].reset(inner);
        fTape[s].reset(base, seed * 4 + 5 + (uint32_t)s);
        fContour[s].reset(base);
        fReader[s].reset(base);
        fLag[s].clear(); fHeld[s] = 0;
        fStDesk[s].match.reset(inner);
        fStTape[s].match.reset(base);
    }
    for (int c = 0; c < 2; c++) { fEq[c].clear(); for (OnePoleHighpass &k : fKey[c]) k.clear(); }
    fApi.reset(inner);
    fLimiter.reset(base);
    fMeter.reset(base);
    fVoiceKey = fContourKey = -1;
    for (double &v : fLow) v = 0;
    fLowA = 1.0 - exp(-2.0 * 3.14159265358979323846 * kCrosstalkHz / base);
    fSnap = true;
    set(s);
}

void MixBus::set(const MixSettings &s)
{
    fS = s;
    if (!fP) return;
    const double base = fP->baseRate(), inner = base * fP->factor();
    bool solo = false;
    for (const MixStrip &t : s.track) solo = solo || t.solo;
    for (int i = 0; i < kMixTracks; i++) {
        const MixStrip &t = s.track[i];
        const double pan = t.pan < -1 ? -1 : (t.pan > 1 ? 1 : t.pan), g = t.mute || (solo && !t.solo) ? 0 : FromDb(t.levelDb), a = (pan + 1) * 0.78539816339744831;
        fTrackTo[i].l = pan >= 1 ? 0 : g * cos(a);
        fTrackTo[i].r = pan <= -1 ? 0 : g * sin(a);
    }
    for (int i = 0; i < kMixReturns; i++) {
        const MixStrip &t = s.fx[i];
        const double pan = t.pan < -1 ? -1 : (t.pan > 1 ? 1 : t.pan), g = t.mute ? 0 : FromDb(t.levelDb);
        fFxTo[i].l = g * (pan > 0 ? 1 - pan : 1);
        fFxTo[i].r = g * (pan < 0 ? 1 + pan : 1);
    }
    fOutTo = FromDb(s.outputDb);
    fInTo = FromDb(s.inputDb);
    fWidthTo = s.mono ? 0.0 : (s.width < 0 ? 0.0 : (s.width > 1.5f ? 1.5 : (double)s.width));
    fWet = s.compMix < 0 ? 0.0 : (s.compMix > 1 ? 1.0 : (double)s.compMix);
    fLimiter.set(s.limiterOut);
    const int ratio = s.compRatio < 0 || s.compRatio > 2 ? 0 : s.compRatio, attack = s.compAttack < 0 || s.compAttack > 5 ? 4 : s.compAttack,
              release = s.compRelease < 0 || s.compRelease > 4 ? 4 : s.compRelease, voice = ratio * 100 + attack * 10 + release;
    if (voice != fVoiceKey) {                                          // the General source is the SSL G; its times and ratio from the panel
        static const double knee[3] = { 6, 4, 2 };
        fVoiceKey = voice;
        fVoiceAt ^= 1;
        CompVoicing &v = fVoice[fVoiceAt] = GetCompVoicing(kSourceGeneral);
        v.cell.ratio = kMixCompRatio[ratio]; v.cell.kneeDb = knee[ratio]; v.cell.attackMs = kMixCompAttackMs[attack];
        if (kMixCompReleaseMs[release] > 0) { v.cell.releaseMs = kMixCompReleaseMs[release]; v.cell.slowShare = 0; }
    }
    if (s.compMode != fMode) {                                         // the one that comes on starts from rest
        fMode = s.compMode;
        if (fMode == kCompApi) fApi.reset(inner); else for (Comp &c : fComp) c.reset(inner);
    }
    fApi.set(s.api);
    if (s.compKeyHz > 0 && s.compKeyHz < 5) for (auto &side : fKey) for (OnePoleHighpass &k : side) k.corner(kMixCompKeyHz[s.compKeyHz], inner);
    const StagePreset de = GetStagePreset(kStageDesk, s.desk), ta = GetStagePreset(kStageTape, s.tape);
    for (int c = 0; c < 2; c++) {
        ColourStage &d = fStDesk[c], &t = fStTape[c];
        if (s.desk > 0 && !d.on) { fDesk[c].reset(inner, 2 + (uint32_t)c); d.match.reset(inner); }     // coming on: from a clean state
        if (s.tape > 0 && !t.on) { fTape[c].reset(base, 5 + (uint32_t)c); t.match.reset(base); }
        d.on = s.desk > 0;
        if (d.on) { d.in = de.drive; d.out = 1.0 / d.in; d.match.setCurve(&fP->curve(kStageDesk, s.desk)); fDesk[c].prepare(de.deskType, de.deskDrive, 1.0); }
        t.on = s.tape > 0;
        if (t.on) { t.in = ta.drive; t.out = 1.0 / t.in; t.match.setCurve(&fP->curve(kStageTape, s.tape)); fTape[c].prepare(ProtoTapeParams(s.tape, false)); }
        fLag[c].set(fP->lagWhole(), fP->lagTaps(s.desk));
        fComp[c].setVoicing(fVoice[fVoiceAt]);
        fComp[c].setThreshold(s.compThresholdDb);
        fEq[c].set(s.band, s.highpass, s.lowpass, inner);
        fVariMu[c].setLevel(s.variMu);
    }
    const int contour = s.ips * 2 + (s.tape > 0);
    if (contour != fContourKey) {                                      // only then: it is a long sum
        if (contour / 2 != fContourKey / 2 || fContourKey < 0) { fTransport.setup(base, s.ips, kTransportMixdown); for (TapeContour &c : fContour) c.setSpeed(s.ips); }
        fContourKey = contour;
        fContourGain = s.tape > 0 ? FromDb(LoudnessCompensationDb([&](double hz) { return fContour[0].responseDb(hz); })) : 1.0;
    }
    if (fSnap) {
        fSnap = false;
        for (int i = 0; i < kMixTracks; i++) fTrack[i] = fTrackTo[i];
        for (int i = 0; i < kMixReturns; i++) fFx[i] = fFxTo[i];
        fOut = fOutTo; fIn = fInTo; fWidth = fWidthTo;
    }
}

inline void MixBus::bus(double &l, double &r)
{
    if (fS.limiter) { l = MixSoftLimit(l); r = MixSoftLimit(r); }
    MatchedEQ::Two(fEq[0], fEq[1], V2::of(l, r)).put(l, r);
    if (fStDesk[0].on) ColourStage::Linked(fStDesk[0], fStDesk[1], fDesk[0], fDesk[1], V2::of(l, r)).put(l, r);
    LagLine::Step(fLag[0], fLag[1], V2::of(l, r)).put(l, r);
    if (fMode == kCompApi) {
        if (fApi.active()) {
            const double dl = l, dr = r;
            fApi.process(V2::of(l, r)).put(l, r);
            l = dl + (l - dl) * fWet; r = dr + (r - dr) * fWet;
        }
    } else if (fComp[0].active()) {
        const double dl = l, dr = r;
        double a = l, b = r;
        if (fS.compKeyHz > 0) { a = fKey[0][1].process(fKey[0][0].process(l)); b = fKey[1][1].process(fKey[1][0].process(r)); }
        a = fabs(a); b = fabs(b);
        Comp::processLinked(fComp[0], fComp[1], l, r, a > b ? a : b);
        l = dl + (l - dl) * fWet; r = dr + (r - dr) * fWet;
    }
    VariMu::processLinked(fVariMu[0], fVariMu[1], l, r);
}

void MixBus::process(const float *const *track, int tracks, const float *const *fx, int returns, float *left, float *right, int frames)
{
    if (!fP || frames <= 0) return;
    if (tracks > kMixTracks) tracks = kMixTracks;
    if (returns > kMixReturns) returns = kMixReturns;
    Gain2 st[kMixTracks], sf[kMixReturns];
    for (int i = 0; i < tracks; i++) st[i] = { (fTrackTo[i].l - fTrack[i].l) / frames, (fTrackTo[i].r - fTrack[i].r) / frames };
    for (int i = 0; i < returns; i++) sf[i] = { (fFxTo[i].l - fFx[i].l) / frames, (fFxTo[i].r - fFx[i].r) / frames };
    const double so = (fOutTo - fOut) / frames, si = (fInTo - fIn) / frames, sw = (fWidthTo - fWidth) / frames, lowG = kCrosstalkLow - kCrosstalkMid;
    double bleed[kMixTracks + 1] = {};
    for (int n = 0; n < frames; n++) {
        double l = 0, r = 0;
        if (fS.crosstalk) for (int i = 0; i < tracks; i++) {
            const double x = track[i] ? track[i][n] : 0.0;
            fLow[i] += fLowA * (x - fLow[i]);
            bleed[i] = kCrosstalkMid * x + lowG * fLow[i];
        }
        for (int i = 0; i < tracks; i++) {
            double x = track[i] ? track[i][n] : 0.0;
            if (fS.crosstalk) {                                        // the neighbours on the same machine
                if (i % kMixTracksPerUnit) x += bleed[i - 1];
                if (i + 1 < tracks && (i + 1) % kMixTracksPerUnit) x += bleed[i + 1];
            }
            l += x * fTrack[i].l; r += x * fTrack[i].r;
            fTrack[i].l += st[i].l; fTrack[i].r += st[i].r;
        }
        for (int i = 0; i < returns; i++) {
            if (fx[2 * i]) l += fx[2 * i][n] * fFx[i].l;
            if (fx[2 * i + 1]) r += fx[2 * i + 1][n] * fFx[i].r;
            fFx[i].l += sf[i].l; fFx[i].r += sf[i].r;
        }
        l *= fIn; r *= fIn; fIn += si;
        Oversampler::processPair(fOs[0], fOs[1], l, r, [this](double &a, double &b) { bus(a, b); });
        const int64_t t = fClock++;
        const double hl = l, hr = r;
        if (fStTape[0].on) {
            TapeContour::Step(fContour[0], fContour[1], ColourStage::Linked(fStTape[0], fStTape[1], fTape[0], fTape[1], V2::of(l, r))).put(l, r);
            const double o = fTransport.offset(t);
            l = fReader[0].process(l * fContourGain, o);
            r = fReader[1].process(r * fContourGain, o);
        } else {
            l = fReader[0].process(fHeld[0]);
            r = fReader[1].process(fHeld[1]);
        }
        fHeld[0] = hl; fHeld[1] = hr;
        if (fWidth != 1.0 || sw != 0.0) { const double m = 0.5 * (l + r), d = 0.5 * (l - r) * fWidth; l = m + d; r = m - d; }
        fWidth += sw;
        l *= fOut; r *= fOut;
        fOut += so;
        fLimiter.process(l, r);
        left[n] = (float)l; right[n] = (float)r;
        fMeter.process(l, r);
    }
    for (int i = 0; i < tracks; i++) fTrack[i] = fTrackTo[i];
    for (int i = 0; i < returns; i++) fFx[i] = fFxTo[i];
    fOut = fOutTo; fIn = fInTo; fWidth = fWidthTo;
}

} // namespace glue
