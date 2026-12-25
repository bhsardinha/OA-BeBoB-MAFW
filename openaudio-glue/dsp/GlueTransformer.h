// OpenAudio Glue - the transformer stage (colour v3, docs/DSP_v1.md). Own code, from how a transformer core works: the core's flux follows
// the integral of the voltage, the flux is what saturates, and the output is its derivative. So the lows saturate first, the highs stay
// clean unless the lows are already saturating the core (then they are modulated with them), and a small signal comes out exactly flat
// with no delay.
//   flux     = one-pole low-pass of the input (corner = the winding's L/R corner: below it the flux stops growing)
//   core     = slope * flux + (1 - slope) * tanh, slightly off centre (remanence: a little second harmonic); slope = what is left of the
//              coupling once the core is saturated
//   output   = the exact inverse of that low-pass, applied to the core's flux
#pragma once

namespace glue {

struct Transformer {
    void reset(double sampleRate);
    void prepare(double cornerHz);
    double process(double x);
    template <class V> static V Step(Transformer &a, Transformer &b, V x);     // GlueStages.h
    static bool Same(const Transformer &, const Transformer &) { return true; }
private:
    double rate = 48000, a = 0.03, offset = 0.0;
    double slope = 0.12, scale = 1, remanence = 0.12, invA = 1, keep = 0;     // from the corner, for Step()
    double flux = 0, last = 0;
};

} // namespace glue
