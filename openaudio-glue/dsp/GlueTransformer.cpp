// OpenAudio Glue - the transformer stage (see GlueTransformer.h).
#include "GlueTransformer.h"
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
}

// Slope 1 around zero: tanh'(kRemanence) = 1 - offset^2 is divided out.
double Transformer::core(double f) const
{
    return kSaturatedSlope * f + (1.0 - kSaturatedSlope) * (tanh(f + kRemanence) - offset) / (1.0 - offset * offset);
}

double Transformer::process(double x)
{
    flux += a * (x - flux);
    const double c = core(flux);
    const double y = (c - (1.0 - a) * last) / a;
    last = c;
    return y;
}

} // namespace glue
