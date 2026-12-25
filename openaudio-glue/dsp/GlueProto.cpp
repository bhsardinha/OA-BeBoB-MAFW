// OpenAudio Glue - the 1.2 chain, prototype (see GlueProto.h).
#include "GlueProto.h"
#include <atomic>
#include <cmath>
#include <functional>
#include <thread>
#include <vector>

namespace glue {

// Found by tools/glue-quality (and the numpy prototype, 2026-12-22): THD of a 0 dBFS 1 kHz sine 3 / 8 / 15 / 25 %.
const double ProtoPresets::kTriodeDrive[4] = { 0.148, 0.379, 0.663, 1.175 };

static double ToDb(double g) { return 20.0 * log10(g); }
static double FromDb(double db) { return pow(10.0, db / 20.0); }
static Biquad Of(const BiquadCoeffs &c) { Biquad f; f.b0 = c.b0; f.b1 = c.b1; f.b2 = c.b2; f.a1 = c.a1; f.a2 = c.a2; return f; }
ToTape9::Params ProtoTapeParams(int level, bool ownFlutter)
{
    ToTape9::Params p = GetStagePreset(kStageTape, level).tape;
    p.G = 0.0;
    if (!ownFlutter) p.D = 0.0;
    return p;
}

void MatchedEQ::set(const EQBandSetting *band, int hp, int lp, double rate)
{
    const bool all = fSnap || rate != fRate;
    const int glide = all ? 0 : (int)(kGlideMs * 0.001 * rate);
    fSnap = false;
    fRate = rate;
    for (int b = 0; b < kBandCount; b++) {
        if (!all && band[b].freqHz == fIs[b].freqHz && band[b].gainDb == fIs[b].gainDb) continue;
        const bool flat = band[b].gainDb == 0.0f && (all || fIs[b].gainDb == 0.0f);
        fIs[b] = band[b];
        if (flat && !all) continue;
        const int kind = b == kBandLowShelf ? kSectionLowShelf : (b == kBandHighShelf ? kSectionHighShelf : kSectionPeak);
        double f = band[b].freqHz < kEQBandRanges[b].minHz ? kEQBandRanges[b].minHz : (band[b].freqHz > kEQBandRanges[b].maxHz ? kEQBandRanges[b].maxHz : band[b].freqHz);
        if (f > 0.45 * rate) f = 0.45 * rate;
        fS[kBand + b].to(band[b].gainDb == 0.0f ? Biquad() : Of(MatchedSection(kind, f, band[b].gainDb, kind == kSectionPeak ? EQProportionalQ(band[b].gainDb) : 0.7071, rate)), glide);
    }
    if (hp < 0 || hp >= kFilterPositions) hp = 0;
    if (lp < 0 || lp >= kFilterPositions) lp = 0;
    auto cut = [&](int at, int filter, int position, bool high) {
        Cut24 c;
        if (position > 0) c.set(kEQFilterHz[filter][position], rate, high);
        for (int i = 0; i < 2; i++) fS[at + i].to(c.s[i], glide);
    };
    if (all || hp != fIsHp) cut(kHp, kFilterHighpass, hp, true);
    if (all || lp != fIsLp) cut(kLp, kFilterLowpass, lp, false);
    fIsHp = hp; fIsLp = lp;
}

void ProtoPresets::build(double base, int quality)
{
    fBase = base;
    fQuality = quality;
    fFactor = OversampleFactor(quality, base);
    fOs.setup(base, fFactor);
    fOsLatency = fOs.latency();
    const double inner = base * fFactor;
    // Up to 20 kHz the delay line needs an inner rate of 88.2 kHz: Live at 44.1 and 48 kHz goes without (the desk is under 0.1 sample late there).
    double lag[kDeskOptionCount] = {}, most = 0;
    for (int o2 = 1; o2 < kDeskOptionCount; o2++) {
        const StagePreset de = GetStagePreset(kStageDesk, o2);
        Channel9 d; d.reset(inner); d.prepare(de.deskType, de.deskDrive, 1.0);
        lag[o2] = d.lag();
        if (lag[o2] > most) most = lag[o2];
    }
    const int wait = inner > 80000 ? (int)ceil((4.5 + most) / fFactor) : 0;
    fLagWhole = wait * fFactor;
    for (int o2 = 1; o2 < kDeskOptionCount; o2++) fLagOn[o2] = wait > 0 && fLag[o2].design(fLagWhole - lag[o2]);
    fLatency = fOsLatency + wait + ToTape9::kLag + TransportReader::Latency(base);
    std::vector<std::function<void()>> jobs;                           // one curve each, on every core: 1.7 s of work on the dev Mac
    for (int l = 1; l < kLevelCount; l++) {
        const StagePreset tr = GetStagePreset(kStageTransformer, l);
        jobs.push_back([=] { fCurve[kStageTransformer][l].measure(base, [&] { Transformer t; t.reset(base); t.prepare(tr.cornerHz); return t; },
                                             [](Transformer &t, double x) { return t.process(x); }); });
        jobs.push_back([=] { fCurve[kStageTube][l].measure(inner, [&] { Triode t; t.reset(inner); return t; }, [](Triode &t, double x) { return t.process(x); }); });
        const ToTape9::Params tp = ProtoTapeParams(l, false);
        jobs.push_back([=] { fCurve[kStageTape][l].measure(base, [&] { ToTape9 t; t.reset(base); t.prepare(tp); return t; }, [](ToTape9 &t, double x) { return ToTape9::Step(t, t, V1(x)).v; }); });
    }
    for (int o2 = 1; o2 < kDeskOptionCount; o2++) {
        const StagePreset de = GetStagePreset(kStageDesk, o2);
        jobs.push_back([=] { fCurve[kStageDesk][o2].measure(inner, [&] { Channel9 d; d.reset(inner); d.prepare(de.deskType, de.deskDrive, 1.0); return d; },
                                       [](Channel9 &d, double x) { return Channel9::Step(d, d, V1(x)).v; }); });
    }
    std::atomic<size_t> next{ 0 };
    auto work = [&] { for (size_t i; (i = next.fetch_add(1)) < jobs.size();) jobs[i](); };
    std::vector<std::thread> others;
    for (unsigned n = std::thread::hardware_concurrency(); n > 1 && others.size() < 15; n--) { try { others.emplace_back(work); } catch (...) { break; } }
    work();
    for (std::thread &t : others) t.join();
}

void ProtoChain::reset(const ProtoPresets *p, uint32_t seed, const ProtoSettings &s)
{
    fP = p;
    fSeed = seed ? seed : 1;
    const double base = p->baseRate(), inner = base * p->factor();
    fOs = p->oversampler();                                           // same sizes after the first time: no allocation
    fOs.reset();
    fTr.reset(base);
    fTube.reset(inner);
    fVariMu.reset(inner);
    fDesk.reset(inner, fSeed * 4 + 2);
    fTape.reset(base, fSeed * 4 + 3);
    fContour.reset(base);
    fReader.reset(base);
    fLag.clear(); fHeld = 0;
    fContourIps = 0;                                                  // set() sets the speed up
    fComp.reset(inner);
    fStTr.match.reset(base); fStTube.match.reset(inner); fStDesk.match.reset(inner); fStTape.match.reset(base);
    fEq.clear();
    fSnap = true;
    set(s);
}

void ProtoChain::stageSetup(ColourStage &st, int stage, int option, double presetDrive)
{
    const bool was = st.on;
    st.on = option > 0;
    if (!st.on) return;
    if (!was) {                                                       // coming on: from a clean state
        const double base = fP->baseRate(), inner = base * fP->factor();
        switch (stage) {
        case kStageTransformer: fTr.reset(base); st.match.reset(base); break;
        case kStageTube: fTube.reset(inner); st.match.reset(inner); break;
        case kStageDesk: fDesk.reset(inner, fSeed * 4 + 2); st.match.reset(inner); break;
        default: fTape.reset(base, fSeed * 4 + 3); st.match.reset(base); break;
        }
    }
    fPresetDrive[stage] = presetDrive;
    st.dynamic = fS.match;
    if (fS.match) {
        st.match.setCurve(&fP->curve(stage, option));
    } else {
        st.fixed = FromDb(-fP->curve(stage, option).at(-18.0 + ToDb(presetDrive)));   // 1.1: matched at 0 VU without Drive
    }
}

// Every stage's drive (its preset's and Drive) is taken back after it, and Drive is put back once after the chain (fPost).
void ProtoChain::stageGains()
{
    ColourStage *const st[kStageCount] = { &fStTr, &fStTube, &fStDesk, &fStTape };
    bool any = false;
    for (int s = 0; s < kStageCount; s++) if (st[s]->on) { any = true; st[s]->in = fPresetDrive[s] * fDrive; st[s]->out = 1.0 / st[s]->in; }
    fPost = any ? fDrive : 1.0;
}

void ProtoChain::driveStep()                                          // every sample, or the steps are heard: 18 dB in 50 ms at 48 kHz
{
    static const double kStep = pow(10.0, 0.0075 / 20.0);
    if (fDriveTo > fDrive) { fDrive *= kStep; if (fDrive > fDriveTo) fDrive = fDriveTo; }
    else { fDrive /= kStep; if (fDrive < fDriveTo) fDrive = fDriveTo; }
    stageGains();
}

bool ProtoChain::Idle(const ProtoSettings &s)
{
    if (s.transformer || s.tube || s.desk || s.tape || s.variMu || s.channel.thresholdDb < 0) return false;
    for (const EQBandSetting &b : s.channel.band) if (b.gainDb != 0.0f) return false;
    return s.channel.highpass == 0 && s.channel.lowpass == 0;
}

void ProtoChain::set(const ProtoSettings &s)
{
    fS = s;
    if (!fP) return;
    const double base = fP->baseRate(), inner = base * fP->factor();
    const bool tape = fStTape.on;
    fDriveTo = FromDb(s.driveDb);
    if (fSnap) fDrive = fDriveTo;
    stageSetup(fStTr, kStageTransformer, s.transformer, GetStagePreset(kStageTransformer, s.transformer).drive);
    if (fStTr.on) fTr.prepare(GetStagePreset(kStageTransformer, s.transformer).cornerHz);
    stageSetup(fStTube, kStageTube, s.tube, s.tube > 0 ? ProtoPresets::kTriodeDrive[s.tube - 1] : 1.0);
    const StagePreset de = GetStagePreset(kStageDesk, s.desk);
    stageSetup(fStDesk, kStageDesk, s.desk, de.drive);
    if (fStDesk.on) fDesk.prepare(de.deskType, de.deskDrive, 1.0);
    fLag.set(fP->lagWhole(), fP->lagTaps(s.desk));
    stageSetup(fStTape, kStageTape, s.tape, GetStagePreset(kStageTape, s.tape).drive);
    if (fStTape.on) fTape.prepare(ProtoTapeParams(s.tape, !s.match));
    fVariMu.setLevel(s.variMu);
    fComp.setSource(s.channel.source);
    fComp.setThreshold(s.channel.thresholdDb);

    fEq.set(s.channel.band, s.channel.highpass, s.channel.lowpass, inner);
    if (s.ips != fContourIps || tape != fStTape.on || fSnap) {        // only then: it is a long sum
        if (s.ips != fContourIps) { fContour.setSpeed(s.ips); fTransport.setup(base, s.ips, kTransportMultitrack); }
        fContourIps = s.ips;
        fContourGainDb = s.match && fStTape.on ? LoudnessCompensationDb([&](double hz) { return fContour.responseDb(hz); }) : 0.0;
        fContourGain = FromDb(fContourGainDb);
    }
    fSnap = false;
    stageGains();
}

inline double ProtoChain::inner(double x)
{
    x = ColourStage::One(fStTube, fTube, V1(x)).v;
    x = fComp.process(fEq.process(fVariMu.process(x)));
    const V1 y = ColourStage::One(fStDesk, fDesk, V1(x));
    return LagLine::Step(fLag, fLag, y).v;
}

inline double ProtoChain::tail(double x)
{
    const int64_t t = fClock++;
    if (!fStTape.on) { const double y = fHeld; fHeld = x; return fReader.process(y); }
    fHeld = x;
    x = ColourStage::One(fStTape, fTape, V1(x)).v;
    x = TapeContour::Step(fContour, fContour, V1(x)).v * fContourGain;
    return fS.match ? fReader.process(x, fTransport.offset(t)) : fReader.process(x);
}

double ProtoChain::process(double x)
{
    glide();
    x = ColourStage::One(fStTr, fTr, V1(x)).v;
    x = fOs.process(x, [this](double v) { return inner(v); });
    return tail(x) * fPost;
}

void ProtoChain::processPair(ProtoChain &a, ProtoChain &b, double &xa, double &xb, bool linked)
{
    a.glide(); b.glide();
    ColourStage::Two(a.fStTr, b.fStTr, a.fTr, b.fTr, V2::of(xa, xb)).put(xa, xb);
    Oversampler::processPair(a.fOs, b.fOs, xa, xb, [&a, &b, linked](double &va, double &vb) {
        V2 x = ColourStage::Two(a.fStTube, b.fStTube, a.fTube, b.fTube, V2::of(va, vb));
        if (a.fVariMu.level() || b.fVariMu.level()) {
            if (a.fVariMu.level() == b.fVariMu.level()) x = linked ? VariMu::StepLinked(a.fVariMu, b.fVariMu, x) : VariMu::Step(a.fVariMu, b.fVariMu, x);
            else x = V2::of(a.fVariMu.process(x.lo()), b.fVariMu.process(x.hi()));
        }
        x = MatchedEQ::Two(a.fEq, b.fEq, x);
        if (a.fComp.active() || b.fComp.active()) {
            if (linked && a.fComp.active() && b.fComp.active() && Comp::Alike(a.fComp, b.fComp)) { const V2 m = Abs(x); x = Comp::StepLinked(a.fComp, b.fComp, x, m.lo() > m.hi() ? m.lo() : m.hi()); }
            else if (a.fComp.active() && b.fComp.active()) x = Comp::Step(a.fComp, b.fComp, x);
            else x = V2::of(a.fComp.process(x.lo()), b.fComp.process(x.hi()));
        }
        x = ColourStage::Two(a.fStDesk, b.fStDesk, a.fDesk, b.fDesk, x);
        LagLine::Step(a.fLag, b.fLag, x).put(va, vb);
    });
    if (a.fStTape.on && b.fStTape.on) {
        const int64_t ta = a.fClock++, tb = b.fClock++;
        a.fHeld = xa; b.fHeld = xb;
        const V2 y = TapeContour::Step(a.fContour, b.fContour, ColourStage::Two(a.fStTape, b.fStTape, a.fTape, b.fTape, V2::of(xa, xb))) * V2::get(a.fContourGain, b.fContourGain);
        xa = a.fS.match ? a.fReader.process(y.lo(), a.fTransport.offset(ta)) : a.fReader.process(y.lo());
        xb = b.fS.match ? b.fReader.process(y.hi(), b.fTransport.offset(tb)) : b.fReader.process(y.hi());
    } else { xa = a.tail(xa); xb = b.tail(xb); }
    xa *= a.fPost; xb *= b.fPost;
}

} // namespace glue
