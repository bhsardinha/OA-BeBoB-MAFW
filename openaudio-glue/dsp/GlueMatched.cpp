// OpenAudio Glue - matched sections and loudness compensation (see GlueMatched.h).
#include "GlueMatched.h"
#include <cmath>
#include <complex>

namespace glue {

static const double kPi = 3.14159265358979323846;
typedef std::complex<double> cd;

static double ShelfQ(double A) { return 1.0 / sqrt((A + 1.0 / A) * (1.0 / 1.0 - 1.0) + 2.0); }        // slope S = 1

static cd Analog(int kind, double f0, double db, double q, double hz)
{
    const double A = pow(10.0, db / 40.0);
    const cd s(0.0, hz / f0);
    if (kind == kSectionPeak) return (s * s + s * (A / q) + 1.0) / (s * s + s / (A * q) + 1.0);
    const double Q = ShelfQ(A), r = sqrt(A) / Q;
    if (kind == kSectionLowShelf) return A * (s * s + r * s + A) / (A * s * s + r * s + 1.0);
    return A * (A * s * s + r * s + 1.0) / (s * s + r * s + A);
}

double AnalogSectionDb(int kind, double f0, double db, double q, double hz) { return 20.0 * log10(std::abs(Analog(kind, f0, db, q, hz))); }

static void Poles(int kind, double f0, double db, double q, double &fp, double &qp)
{
    const double A = pow(10.0, db / 40.0);
    if (kind == kSectionPeak) { fp = f0; qp = A * q; return; }
    qp = ShelfQ(A);
    fp = kind == kSectionLowShelf ? f0 / sqrt(A) : f0 * sqrt(A);
}

double SectionDb(const BiquadCoeffs &c, double rate, double hz)
{
    const cd z = std::exp(cd(0.0, -2.0 * kPi * hz / rate));
    return 20.0 * log10(std::abs((c.b0 + c.b1 * z + c.b2 * z * z) / (1.0 + c.a1 * z + c.a2 * z * z)));
}

BiquadCoeffs MatchedSection(int kind, double f0, double db, double q, double rate)
{
    double fp, qp;
    Poles(kind, f0, db, q, fp, qp);
    if (kind == kSectionHighShelf && db > 0 && fp >= 0.45 * rate) {               // the inverse of the cut, whose poles sit at f0 / sqrt(A)
        const BiquadCoeffs c = MatchedSection(kind, f0, -db, q, rate);
        BiquadCoeffs r;
        r.b0 = 1.0 / c.b0; r.b1 = c.a1 / c.b0; r.b2 = c.a2 / c.b0;
        r.a1 = c.b1 / c.b0; r.a2 = c.b2 / c.b0;
        return r;
    }
    if (fp > 0.45 * rate) fp = 0.45 * rate;
    // poles: z = e^{sT}
    const double w0 = 2 * kPi * fp / rate, zeta = 1.0 / (2.0 * qp);
    const double a1 = zeta <= 1.0 ? -2.0 * exp(-zeta * w0) * cos(w0 * sqrt(1.0 - zeta * zeta)) : -2.0 * exp(-zeta * w0) * cosh(w0 * sqrt(zeta * zeta - 1.0));
    const double a2 = exp(-2.0 * zeta * w0);
    const double A0 = (1 + a1 + a2) * (1 + a1 + a2), A1 = (1 - a1 + a2) * (1 - a1 + a2), A2 = -4 * a2;
    // numerator: least squares of the relative error of |B|^2 against |H|^2 |A|^2 on a log grid, 10 Hz ... Nyquist
    double M[3][3] = {}, v[3] = {};
    const int n = 48;
    for (int i = 0; i < n; i++) {
        const double hz = 10.0 * pow(0.4995 * rate / 10.0, i / (n - 1.0)), w = 2 * kPi * hz / rate;
        const double p1 = sin(w / 2) * sin(w / 2), p0 = 1 - p1, p2 = 4 * p0 * p1, phi[3] = { p0, p1, p2 };
        const double h = std::norm(Analog(kind, f0, db, q, hz)), t = h * (A0 * p0 + A1 * p1 + A2 * p2), wt = 1.0 / (t * t);
        for (int r = 0; r < 3; r++) { v[r] += wt * phi[r] * t; for (int c = 0; c < 3; c++) M[r][c] += wt * phi[r] * phi[c]; }
    }
    // 3 x 3 by Cramer's rule
    auto det = [](double m[3][3]) { return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]); };
    const double d = det(M);
    double B[3];
    for (int k = 0; k < 3; k++) {
        double m[3][3];
        for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) m[r][c] = c == k ? v[r] : M[r][c];
        B[k] = det(m) / d;
    }
    const double s0 = sqrt(B[0] > 0 ? B[0] : 0), s1 = sqrt(B[1] > 0 ? B[1] : 0), W = 0.5 * (s0 + s1), e = W * W + B[2];
    BiquadCoeffs c;
    c.b0 = 0.5 * (W + sqrt(e > 0 ? e : 0));
    c.b1 = 0.5 * (s0 - s1);
    c.b2 = -B[2] / (4 * c.b0);
    c.a1 = a1; c.a2 = a2;
    return c;
}

// ITU-R BS.1770-4 K-weighting as analog sections: the head's high shelf (+4.0 dB, 1681.97 Hz, Q 0.7072) and the RLB high-pass (38.135 Hz,
// Q 0.5003), the values the standard's 48 kHz coefficients come from.
double KWeightingDb(double hz)
{
    const double A = pow(10.0, 3.99984 / 40.0);
    const cd s(0.0, hz / 1681.974450955533), shelf = A * (A * s * s + (sqrt(A) / 0.7071752369554196) * s + 1.0) / (s * s + (sqrt(A) / 0.7071752369554196) * s + A);
    const cd t(0.0, hz / 38.13547087602444), hp = t * t / (t * t + t / 0.5003270373238773 + 1.0);
    return 20.0 * log10(std::abs(shelf) * std::abs(hp));
}

} // namespace glue
