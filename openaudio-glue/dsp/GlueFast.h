// OpenAudio Glue - the audio thread's arithmetic: one channel (V1) or two channels side by side (V2, one SSE2 register), from one source. Every
// stage of the 1.2 chain is written once for both (GlueStages.h), so a channel sounds the same alone and in a pair. A recursive filter or a compressor
// cannot be split along time (each sample needs the one before), two channels can run in step: that is where the processor's idle half goes.
// Exp, Log, Tanh and Sin: polynomials after a range reduction, better than 1e-9 (tests/strip_tests.cpp), no library calls. SSE2 only (Penryn).
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <emmintrin.h>

namespace glue {

struct V1 {
    double v;
    V1() {}
    V1(double x) : v(x) {}
    static V1 get(const double &a, const double &) { return V1(a); }
    static V1 of(double a, double) { return V1(a); }
    void put(double &a, double &) const { a = v; }
    double first() const { return v; }
    double second() const { return v; }
    static const bool kPair = false;
};
struct V2 {
    __m128d v;
    V2() {}
    V2(double x) : v(_mm_set1_pd(x)) {}
    V2(__m128d x) : v(x) {}
    static V2 get(const double &a, const double &b) { return V2(_mm_loadh_pd(_mm_load_sd(&a), &b)); }
    static V2 of(double a, double b) { return V2(_mm_set_pd(b, a)); }
    void put(double &a, double &b) const { _mm_storel_pd(&a, v); _mm_storeh_pd(&b, v); }
    double lo() const { return _mm_cvtsd_f64(v); }
    double hi() const { return _mm_cvtsd_f64(_mm_unpackhi_pd(v, v)); }
    double first() const { return lo(); }
    double second() const { return hi(); }
    static const bool kPair = true;
};
struct M2 { __m128d m; };

inline V1 operator+(V1 a, V1 b) { return a.v + b.v; }
inline V1 operator-(V1 a, V1 b) { return a.v - b.v; }
inline V1 operator*(V1 a, V1 b) { return a.v * b.v; }
inline V1 operator/(V1 a, V1 b) { return a.v / b.v; }
inline bool operator>(V1 a, V1 b) { return a.v > b.v; }
inline V1 Sel(bool m, V1 a, V1 b) { return m ? a : b; }
inline bool Any(bool m) { return m; }
inline bool Both(bool a, bool b) { return a && b; }
inline V1 Abs(V1 a) { return fabs(a.v); }
inline V1 Min(V1 a, V1 b) { return a.v < b.v ? a : b; }
inline V1 Max(V1 a, V1 b) { return a.v > b.v ? a : b; }
inline V1 Sqrt(V1 a) { return sqrt(a.v); }
inline V1 Swap(V1 a) { return a; }

inline V2 operator+(V2 a, V2 b) { return _mm_add_pd(a.v, b.v); }
inline V2 operator-(V2 a, V2 b) { return _mm_sub_pd(a.v, b.v); }
inline V2 operator*(V2 a, V2 b) { return _mm_mul_pd(a.v, b.v); }
inline V2 operator/(V2 a, V2 b) { return _mm_div_pd(a.v, b.v); }
inline M2 operator>(V2 a, V2 b) { return M2{ _mm_cmpgt_pd(a.v, b.v) }; }
inline M2 Both(M2 a, M2 b) { return M2{ _mm_and_pd(a.m, b.m) }; }
inline V2 Sel(M2 m, V2 a, V2 b) { return _mm_or_pd(_mm_and_pd(m.m, a.v), _mm_andnot_pd(m.m, b.v)); }
inline bool Any(M2 m) { return _mm_movemask_pd(m.m) != 0; }
inline V2 Abs(V2 a) { return _mm_andnot_pd(_mm_set1_pd(-0.0), a.v); }
inline V2 Min(V2 a, V2 b) { return _mm_min_pd(a.v, b.v); }
inline V2 Max(V2 a, V2 b) { return _mm_max_pd(a.v, b.v); }
inline V2 Sqrt(V2 a) { return _mm_sqrt_pd(a.v); }
inline V2 Swap(V2 a) { return _mm_shuffle_pd(a.v, a.v, 1); }                 // the other channel

namespace fast {
// n: x rounded to a whole number; returns 2^n. The number sits in the low bits of x + 1.5 * 2^52.
inline V1 PowerOfTwo(V1 x, V1 &n) { const double t = x.v + 6755399441055744.0; n = t - 6755399441055744.0; uint64_t b; memcpy(&b, &t, 8); b = (b + 1023) << 52; double s; memcpy(&s, &b, 8); return s; }
inline V2 PowerOfTwo(V2 x, V2 &n)
{
    const __m128d k = _mm_set1_pd(6755399441055744.0), t = _mm_add_pd(x.v, k);
    n = _mm_sub_pd(t, k);
    return _mm_castsi128_pd(_mm_slli_epi64(_mm_add_epi64(_mm_castpd_si128(t), _mm_set1_epi64x(1023)), 52));
}
// x = m 2^e, m in [1, 2)
inline V1 Split(V1 x, V1 &e) { uint64_t b; memcpy(&b, &x.v, 8); e = (double)((int)(b >> 52) - 1023); b = (b & 0xfffffffffffffull) | 0x3ff0000000000000ull; double m; memcpy(&m, &b, 8); return m; }
inline V2 Split(V2 x, V2 &e)
{
    const __m128i b = _mm_castpd_si128(x.v);
    e = _mm_sub_pd(_mm_castsi128_pd(_mm_or_si128(_mm_srli_epi64(b, 52), _mm_set1_epi64x(0x4330000000000000ll))), _mm_set1_pd(4503599627370496.0 + 1023.0));
    return _mm_castsi128_pd(_mm_or_si128(_mm_and_si128(b, _mm_set1_epi64x(0xfffffffffffffll)), _mm_set1_epi64x(0x3ff0000000000000ll)));
}
}

template <class V> inline V Exp(V x)                                         // -700 ... 700, held there
{
    x = Max(Min(x, V(700.0)), V(-700.0));
    V n;
    const V s = fast::PowerOfTwo(x * V(1.4426950408889634074), n), y = (x - n * V(0.693147180369123816490)) - n * V(1.90821492927058770002e-10);
    const V y2 = y * y, y4 = y2 * y2;                                         // the series to y^8, |y| <= 0.3466: 2e-10
    return (((V(1.0) + y) + y2 * (V(0.5) + y * V(1.0 / 6))) + y4 * ((V(1.0 / 24) + y * V(1.0 / 120)) + y2 * (V(1.0 / 720) + y * V(1.0 / 5040))) + y4 * y4 * V(1.0 / 40320)) * s;
}
template <class V> inline V Log(V x)                                         // x > 0
{
    V e, m = fast::Split(x, e);
    const auto high = m > V(1.4142135623730951);
    m = Sel(high, m * V(0.5), m); e = Sel(high, e + V(1.0), e);
    const V s = (m - V(1.0)) / (m + V(1.0)), z = s * s, z2 = z * z;           // 2 atanh(s), |s| <= 0.1716, to s^11: 2e-11
    return V(2.0) * s * ((V(1.0) + z * V(1.0 / 3)) + z2 * ((V(1.0 / 5) + z * V(1.0 / 7)) + z2 * (V(1.0 / 9) + z * V(1.0 / 11)))) + e * V(0.69314718055994530942);
}
template <class V> inline V Db(V x) { return V(8.6858896380650365530) * Log(x); }             // 20 log10
template <class V> inline V Gain(V db) { return Exp(db * V(0.11512925464970228420)); }        // 10^(dB / 20)
template <class V> inline V Tanh(V x)
{
    const V a = Abs(x), z = x * x;                                            // near 0 its series, so quiet sounds keep their precision
    const V low = x * (V(1.0) + z * (V(-1.0 / 3) + z * (V(2.0 / 15) + z * (V(-17.0 / 315) + z * V(62.0 / 2835)))));
    const auto high = a > V(0.1);
    if (!Any(high)) return low;
    const V t = V(1.0) - V(2.0) / (Exp(V(2.0) * Min(a, V(20.0))) + V(1.0));
    return Sel(high, Sel(x > V(0.0), t, V(0.0) - t), low);
}
// sin(x) / x as a function of x^2, |x| <= pi / 2 and a little over: 6e-12
template <class V> inline V SinOver(V z)
{
    const V z2 = z * z;
    return (V(1.0) + z * V(-1.0 / 6)) + z2 * ((V(1.0 / 120) + z * V(-1.0 / 5040)) + z2 * ((V(1.0 / 362880) + z * V(-1.0 / 39916800)) + z2 * (V(1.0 / 6227020800.0) + z * V(-1.0 / 1307674368000.0))));
}

// Very small numbers slow the processor down a hundredfold (a filter ringing out after the music stops); nothing audible is that small.
struct NoDenormals {
    const unsigned saved = _mm_getcsr();
    NoDenormals() { _mm_setcsr(saved | 0x8040); }
    ~NoDenormals() { _mm_setcsr(saved); }
};

} // namespace glue
