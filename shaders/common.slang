// Shared by every shader.

// Values every view gets. Must match ViewConstants in engine/renderer.cpp.
struct ViewConstants
{
    float2 size_px;
    float aspect;
    float unused;
};

// Turns light amounts into the values a monitor expects.
float3 to_srgb(float3 c)
{
    c = saturate(c);
    return select(c <= 0.0031308, c * 12.92, 1.055 * pow(c, 1.0 / 2.4) - 0.055);
}

float hash21(float2 p)
{
    p = frac(p * float2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return frac(p.x * p.y);
}
