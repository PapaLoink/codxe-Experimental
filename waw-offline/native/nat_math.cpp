#include "nat_math.h"

float fabsf(float x)
{
    return x < 0.0f ? -x : x;
}

float floorf(float x)
{
    if (x >= 8388608.0f || x <= -8388608.0f)
        return x;
    float t = (float)(int)x;
    return (t > x) ? t - 1.0f : t;
}

float sqrtf(float x)
{
    if (x <= 0.0f)
        return 0.0f;
    // initial guess from the exponent, then Newton steps in double precision
    double d = (double)x;
    double g = d > 1.0 ? d * 0.5 : 1.0;
    for (int i = 0; i < 24; ++i)
        g = 0.5 * (g + d / g);
    return (float)g;
}

static const float PI = 3.14159265358979f;

static float sin_poly(float x) // x in [-pi/2, pi/2]
{
    const float x2 = x * x;
    return x * (1.0f + x2 * (-1.0f / 6.0f + x2 * (1.0f / 120.0f + x2 * (-1.0f / 5040.0f + x2 * (1.0f / 362880.0f +
                                                                                                  x2 * (-1.0f / 39916800.0f))))));
}

float sinf(float x)
{
    // reduce to [-pi, pi]
    x = x - 2.0f * PI * floorf(x / (2.0f * PI) + 0.5f);
    if (x > PI * 0.5f)
        x = PI - x;
    else if (x < -PI * 0.5f)
        x = -PI - x;
    return sin_poly(x);
}

float cosf(float x)
{
    return sinf(x + PI * 0.5f);
}

static float atan_poly(float z) // z in [-1, 1]
{
    const float z2 = z * z;
    return z * (0.9998660f + z2 * (-0.3302995f + z2 * (0.1801410f + z2 * (-0.0851330f + z2 * 0.0208351f))));
}

float atan2f(float y, float x)
{
    if (x == 0.0f && y == 0.0f)
        return 0.0f;
    const float ax = fabsf(x), ay = fabsf(y);
    float a;
    if (ax >= ay)
        a = atan_poly(ay / ax);
    else
        a = PI * 0.5f - atan_poly(ax / ay);
    if (x < 0.0f)
        a = PI - a;
    return y < 0.0f ? -a : a;
}
