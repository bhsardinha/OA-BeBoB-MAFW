// What each part of the 1.2 channel and of the mix costs on this machine, one thread, 48 kHz (make -C dsp cost). us per channel (or per mix) for a
// 32-sample block (667 us).
#include "../GlueFx.h"
#include "../GlueMix.h"
#include "../GlueStrip.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>
using namespace glue;
static double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
int main()
{
    std::vector<float> x(48000), y(48000), z(48000); uint32_t r = 1; for (float &v : x) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; v = (float)((r / 4294967296.0 - 0.5) * 0.25); }
    for (int q : { kQualityLive, kQualityStudio }) {
        std::unique_ptr<ProtoPresets> p(new ProtoPresets); p->build(48000, q);
        struct C { const char *n; std::function<void(StripSettings &)> f; } cs[] = {
            { "off", [](StripSettings &) {} }, { "EQ only", [](StripSettings &s) { for (auto &b : s.chain.channel.band) b.gainDb = 3; } }, { "Transformer", [](StripSettings &s) { s.chain.transformer = 2; } },
            { "Tube", [](StripSettings &s) { s.chain.tube = 2; } }, { "Vari-mu", [](StripSettings &s) { s.chain.variMu = 2; } }, { "Desk", [](StripSettings &s) { s.chain.desk = 2; } },
            { "Compressor", [](StripSettings &s) { s.chain.channel.thresholdDb = -24; } }, { "Tape", [](StripSettings &s) { s.chain.tape = 2; } } };
        auto run = [&](const StripSettings &s) { std::unique_ptr<Strip> c(new Strip); c->prepare(p.get(), 1); c->set(s); double best = 1; for (int k = 0; k < 3; k++) { const double t = Now(); for (int i = 0; i < 48000; i += 32) c->process(&x[i], &y[i], 32); const double d = (Now() - t) / 1500; if (d < best) best = d; } return best * 1e6; };
        printf("%-6s channel:", QualityName(q)); StripSettings all; for (auto &c : cs) { StripSettings s; c.f(s); c.f(all); printf("  %s %.1f", c.n, run(s)); } printf("  all %.1f\n", run(all));
        auto mix = [&](const MixSettings &s) { std::unique_ptr<MixBus> m(new MixBus); m->reset(p.get(), 1); m->set(s); const float *t[16], *f[12] = {}; double best = 1; for (int k = 0; k < 3; k++) { const double a = Now(); for (int i = 0; i < 48000; i += 32) { for (auto &v : t) v = &x[i]; m->process(t, 16, f, 6, &y[i], &z[i], 32); } const double d = (Now() - a) / 1500; if (d < best) best = d; } return best * 1e6; };
        struct D { const char *n; std::function<void(MixSettings &)> f; } ds[] = { { "nothing", [](MixSettings &s) { s.limiterOut.on = false; s.crosstalk = false; } }, { "crosstalk", [](MixSettings &s) { s.crosstalk = true; } }, { "limiter", [](MixSettings &s) { s.limiterOut.on = true; s.limiterOut.thresholdDb = -6; } },
            { "Desk", [](MixSettings &s) { s.desk = 2; } }, { "comp", [](MixSettings &s) { s.compThresholdDb = -20; } }, { "Vari-mu", [](MixSettings &s) { s.variMu = 2; } }, { "Tape", [](MixSettings &s) { s.tape = 2; } } };
        printf("%-6s mix, adding:", QualityName(q)); MixSettings m; for (auto &d : ds) { d.f(m); printf("  %s %.1f", d.n, mix(m)); } printf("\n");
    }
    // The 32-channel budget at Studio, 128-sample blocks: what each part adds when everything else is already on. The rest (up and down, the delay
    // lines, the reader) is shared by the saturating stages.
    {
        std::unique_ptr<ProtoPresets> p(new ProtoPresets); p->build(48000, kQualityStudio);
        StripSettings all; all.chain.transformer = all.chain.tube = all.chain.variMu = all.chain.desk = all.chain.tape = 2; all.chain.channel.highpass = all.chain.channel.lowpass = 1;
        for (auto &b : all.chain.channel.band) b.gainDb = 3;
        auto best = [&](const std::function<void()> &f) { double b = 1; for (int k = 0; k < 5; k++) { const double t = Now(); f(); b = fmin(b, Now() - t); } return b / 375 * 1e6; };
        auto kind = [&](const std::function<void(StripSettings &)> &off) {                    // the average over the eight sources
            double sum = 0;
            for (int src = 0; src < kSourceCount; src++) { StripSettings s = all; s.chain.channel.thresholdDb = -24; s.chain.channel.source = (uint8_t)src; off(s); std::unique_ptr<Strip> c(new Strip); c->prepare(p.get(), 1); c->set(s); sum += best([&] { for (int i = 0; i < 48000; i += 128) c->process(&x[i], &y[i], 128); }); }
            return sum / kSourceCount;
        };
        const double full = kind([](StripSettings &) {});
        struct R { const char *n; std::function<void(StripSettings &)> f; } rs[] = { { "Transformer", [](StripSettings &s) { s.chain.transformer = 0; } }, { "Tube", [](StripSettings &s) { s.chain.tube = 0; } }, { "Vari-mu", [](StripSettings &s) { s.chain.variMu = 0; } },
            { "Desk", [](StripSettings &s) { s.chain.desk = 0; } }, { "Compressor", [](StripSettings &s) { s.chain.channel.thresholdDb = 0; } }, { "Tape", [](StripSettings &s) { s.chain.tape = 0; } },
            { "EQ and HP/LP", [](StripSettings &s) { for (auto &b : s.chain.channel.band) b.gainDb = 0; s.chain.channel.highpass = s.chain.channel.lowpass = 0; } } };
        std::vector<std::pair<std::string, double>> part; double known = 0;
        for (auto &q : rs) { const double v = 32 * (full - kind(q.f)); part.push_back({ q.n, v }); known += v; }
        part.push_back({ "Oversampling and shared work", 32 * full - known });
        for (int k = 0; k < kFxCount; k++) { FxBus f(k); f.reset(48000); part.push_back({ std::string("FX ") + FxName(k) + " (two units)", 2 * best([&] { for (int i = 0; i < 48000; i += 128) f.process(&x[i], &x[i], &y[i], &z[i], 128); }) }); }
        MixSettings m; m.desk = m.variMu = m.tape = 2; m.compThresholdDb = -20; m.limiterOut.on = true; m.limiterOut.thresholdDb = -6;
        MixBus bus; bus.reset(p.get(), 1); bus.set(m); const float *t[16], *f[12] = {};
        part.push_back({ "Mix and master (two today)", 2 * best([&] { for (int i = 0; i < 48000; i += 128) { for (auto &v : t) v = &x[i]; bus.process(t, 16, f, 6, &y[i], &z[i], 128); } }) });
        double total = 0; for (auto &q : part) total += q.second;
        printf("\n32 channels, Studio, everything on, one thread, us per 128-sample block (2667 us): %.0f\n", total);
        for (auto &q : part) printf("  %-30s %6.0f  %5.1f %%\n", q.first.c_str(), q.second, 100 * q.second / total);
    }
    return 0;
}
