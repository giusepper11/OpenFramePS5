// FP32 portability helpers for positive, normalized histogram bins.
// Keep evaluation order fixed before the shader truncates each tile score.
// The normalization divisor is positive and normal, as is x+y below.
precise float ScdReciprocal(float x)
{
    // Range reduce to [1,2), then refine a linear reciprocal estimate.
    uint bits = asuint(x);
    float m = asfloat((bits & 0x7fffffu) | 0x3f800000u);
    float scale = asfloat((254u - (bits >> 23)) << 23);
    precise float r = (24.0f - 8.0f*m) * 0.0588235294117647f;
    [unroll] for (int i = 0; i < 4; ++i)
        r = r + r * (1.0f - m*r);
    return scale*r;
}

// Compute log(a/b) without a device-dependent quotient or log intrinsic.
// Reduce the mantissa ratio to [0.5,2] and use 2*atanh(z), |z| <= 1/3.
precise float ScdLogRatio(float a, float b)
{
    float x = asfloat((asuint(a) & 0x7fffffu) | 0x3f800000u);
    float y = asfloat((asuint(b) & 0x7fffffu) | 0x3f800000u);
    int exponent = int(asuint(a) >> 23) - int(asuint(b) >> 23);
    precise float z = (x-y) * ScdReciprocal(x+y);
    precise float q = z*z;
    precise float p = 0.0588235294117647f;
    p = 0.0666666666666667f + q*p;
    p = 0.0769230769230769f + q*p;
    p = 0.0909090909090909f + q*p;
    p = 0.1111111111111111f + q*p;
    p = 0.1428571428571429f + q*p;
    p = 0.2f + q*p;
    p = 0.3333333333333333f + q*p;
    p = 1.0f + q*p;
    return exponent * 0.6931471805599453f + (2.0f*z)*p;
}

// Evaluate 1-exp(-d) directly close to zero to avoid cancellation.
// Reduce to |r| <= ln(2)/2. At d >= 18 the result rounds to one.
precise float ScdResponse(float d)
{
    if (d >= 18.0f) return 1.0f;
    int k = int(d * 1.4426950408889634f + 0.5f);
    precise float r = (d - float(k)*0.693145751953125f) - float(k)*0.00000142860682031f;
    precise float p = 0.00000275573192240f;
    p = 0.00002480158730159f - r*p;
    p = 0.00019841269841270f - r*p;
    p = 0.00138888888888889f - r*p;
    p = 0.00833333333333333f - r*p;
    p = 0.04166666666666666f - r*p;
    p = 0.16666666666666666f - r*p;
    p = 0.5f - r*p;
    float scale = asfloat(uint(127-k) << 23);
    return (1.0f-scale) + scale*(r*(1.0f-r*p));
}
