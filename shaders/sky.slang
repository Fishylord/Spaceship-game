// Stars fixed in the star system, a faint galaxy band and the sun.
import common;

[[vk::push_constant]] ConstantBuffer<ViewConstants> view : register(b0);

[shader("vertex")]
FullScreen vs_main(uint i : SV_VertexID) { return full_screen(view, i); }

float3 stars(float3 d, float cells, float share, float pixel)
{
    float3 p = d * cells, cell = floor(p);
    float3 r = hash33(cell);
    if (r.x > share) return 0;
    float3 star = normalize(cell + 0.2 + 0.6 * hash33(cell + 17.0)) * cells;
    float size = max(0.045, pixel * cells * 0.9);
    float light = smoothstep(size, 0, length(p - star)) * (0.15 + 0.85 * r.y * r.y);
    return light * lerp(float3(0.65, 0.78, 1.0), float3(1.0, 0.85, 0.65), r.z);
}

float smooth_noise(float3 p)
{
    float3 i = floor(p), f = frac(p);
    f = f * f * (3 - 2 * f);
    float n[8];
    for (int k = 0; k < 8; ++k) n[k] = hash33(i + float3(k & 1, (k >> 1) & 1, k >> 2)).x;
    return lerp(lerp(lerp(n[0], n[1], f.x), lerp(n[2], n[3], f.x), f.y), lerp(lerp(n[4], n[5], f.x), lerp(n[6], n[7], f.x), f.y), f.z);
}
float gas(float3 p)
{
    float sum = 0, size = 0.5;
    for (int i = 0; i < 5; ++i, p = p * 2.07 + 5.3, size *= 0.5) sum += smooth_noise(p) * size;
    return sum;
}

[shader("fragment")]
float4 ps_main(FullScreen p) : SV_Target
{
    float3 d = normalize(p.ray);
    float pixel = 2 * view.up.w / view.size_px.y;
    float band = exp(-9 * pow(dot(d, galaxy_pole), 2));
    float thick = gas(d * 2.6 + 3), fine = gas(d * 6 + 11 + thick * 2), dust = smoothstep(0.42, 0.68, gas(d * 4.3 + 27));
    float3 colour = space_light(d) * (0.10 + 0.95 * smoothstep(0.30, 0.75, thick) * (0.35 + 1.1 * fine)) * (1 - 0.65 * band * dust);
    colour += stars(d, 38, 0.16, pixel);
    colour += stars(d, 90, 0.10 + 0.14 * band, pixel) * 0.55;
    float sun = saturate(dot(d, sun_direction));
    colour += sun_colour * (smoothstep(0.99992, 0.99997, sun) * 60 + pow(sun, 900) * 0.5 + pow(sun, 40) * 0.02);
    return float4(colour * 1.3, 1);
}
