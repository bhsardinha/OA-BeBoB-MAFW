// OpenAudio Glue - the low-pass and high-pass filters of the channel EQ and the FX buses. Biquads: R. Bristow-Johnson's Audio EQ Cookbook.
#pragma once
#include <cmath>

namespace glue {

struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void clear() { z1 = z2 = 0; }
    void lowpass(double hz, double rate, double q = 0.70710678118654752) { set(hz, rate, q, false); }       // 12 dB/octave
    void highpass(double hz, double rate, double q = 0.70710678118654752) { set(hz, rate, q, true); }
    inline double process(double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
private:
    void set(double hz, double rate, double q, bool high)
    {
        if (hz > 0.47 * rate) hz = 0.47 * rate;
        const double w = 2 * 3.14159265358979323846 * hz / rate, c = cos(w), al = sin(w) / (2 * q), a0 = 1 + al;
        const double k = high ? (1 + c) : (1 - c);
        b0 = b2 = 0.5 * k / a0; b1 = (high ? -k : k) / a0;
        a1 = -2 * c / a0; a2 = (1 - al) / a0;
    }
};

// 4th-order Butterworth (24 dB/octave, -3 dB at `hz`, no bump): two biquads with the Butterworth Qs.
struct Cut24 {
    Biquad s[2];
    void clear() { s[0].clear(); s[1].clear(); }
    void set(double hz, double rate, bool high)
    {
        static const double q[2] = { 0.54119610014619698, 1.3065629648763766 };
        for (int i = 0; i < 2; i++) { if (high) s[i].highpass(hz, rate, q[i]); else s[i].lowpass(hz, rate, q[i]); }
    }
    inline double process(double x) { return s[1].process(s[0].process(x)); }
};

struct OnePoleHighpass {
    double a = 0, lp = 0;
    void clear() { lp = 0; }
    void corner(double hz, double rate) { a = 1 - exp(-2 * 3.14159265358979323846 * hz / rate); }
    inline double process(double x) { lp += a * (x - lp); return x - lp; }
};

} // namespace glue
