// OpenAudio Glue - the triode (see GlueTriode.h).
#include "GlueStages.h"
#include <vector>
#include <cmath>

namespace glue {

static inline double Softplus(double z) { return (z > 0 ? z : 0) + log1p(exp(-fabs(z))); }

double Triode::Plate(double v)
{
    const double grid = -Softplus(-kGridSoft * v) / kGridSoft;          // follows v below 0, stops near 0
    const double u = Softplus(kCutoffSoft * (grid + 1.0)) / kCutoffSoft; // follows v + 1 above cutoff, goes to 0 below it
    return u * sqrt(u);
}

namespace {
struct PlateTable {
    static constexpr double kFrom = -12.0, kTo = 12.0;
    static const int kN = 8192;
    double y[kN + 3], d[kN + 3];                                 // value and slope per point (one guard point each side)
    double step, inv;
    PlateTable()
    {
        step = (kTo - kFrom) / kN; inv = 1.0 / step;
        for (int i = 0; i < kN + 3; i++) {
            const double v = kFrom + (i - 1) * step, h = 1e-5;
            y[i] = Triode::Plate(v);
            d[i] = (Triode::Plate(v + h) - Triode::Plate(v - h)) / (2 * h) * step;
        }
    }
};
const PlateTable &Table() { static const PlateTable t; return t; }       // built once, on first use (reset(), not the audio thread)
}

double Triode::PlateFast(double v)
{
    const PlateTable &t = Table();
    double p = (v - PlateTable::kFrom) * t.inv;
    if (p <= 0) return t.y[1];
    if (p >= PlateTable::kN) return t.y[PlateTable::kN + 1];
    const int i = (int)p;
    const double f = p - i, f2 = f * f, f3 = f2 * f;
    const double y0 = t.y[i + 1], y1 = t.y[i + 2], d0 = t.d[i + 1], d1 = t.d[i + 2];
    return (2 * f3 - 3 * f2 + 1) * y0 + (f3 - 2 * f2 + f) * d0 + (-2 * f3 + 3 * f2) * y1 + (f3 - f2) * d1;
}

const double *Triode::sPieces = nullptr;
static const double *Pieces()
{
    static const std::vector<double> c = [] {
        const PlateTable &t = Table();
        std::vector<double> v(4 * PlateTable::kN);
        for (int i = 0; i < PlateTable::kN; i++) {
            const double y0 = t.y[i + 1], y1 = t.y[i + 2], d0 = t.d[i + 1], d1 = t.d[i + 2];
            v[4 * i] = y0; v[4 * i + 1] = d0; v[4 * i + 2] = 3 * (y1 - y0) - 2 * d0 - d1; v[4 * i + 3] = 2 * (y0 - y1) + d0 + d1;
        }
        return v;
    }();
    return c.data();
}

void Triode::reset(double rate)
{
    static_assert(kPieces == PlateTable::kN, "the pieces are the table's intervals");
    sPieces = Pieces();
    fRest = PlateFast(kBias);
    const double h = 1e-6;
    fSlope = (PlateFast(kBias + h) - PlateFast(kBias - h)) / (2 * h);
    fInv = 1.0 / fSlope;
    fDcA = 1.0 - exp(-2.0 * 3.14159265358979323846 * kCouplingHz / rate);
    fDc = 0;
}

double Triode::process(double x) { return Step(*this, *this, V1(x)).v; }

} // namespace glue
