// OpenAudio Glue - the transformer stage (see GlueTransformer.h).
#include "GlueStages.h"
#include <cmath>

namespace glue {

static const double kSaturatedSlope = 0.12;      // design values
static const double kRemanence = 0.12;

void Transformer::reset(double sampleRate)
{
    rate = sampleRate;
    flux = last = 0.0;
    prepare(200.0);
}

void Transformer::prepare(double cornerHz)
{
    a = 1.0 - exp(-2.0 * 3.14159265358979323846 * cornerHz / rate);
    offset = tanh(kRemanence);
    slope = kSaturatedSlope; remanence = kRemanence; scale = (1.0 - kSaturatedSlope) / (1.0 - offset * offset); invA = 1.0 / a; keep = (1.0 - a) / a;
}

// Slope 1 around zero: tanh'(kRemanence) = 1 - offset^2 is divided out.
double Transformer::process(double x) { return Step(*this, *this, V1(x)).v; }

} // namespace glue
