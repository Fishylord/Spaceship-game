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

[shader("fragment")]
float4 ps_main(FullScreen p) : SV_Target
{
    float3 d = normalize(p.ray);
    float pixel = 2 * view.up.w / view.size_px.y;
    float3 colour = float3(0.0012, 0.0022, 0.005);
    float band = exp(-9 * pow(dot(d, normalize(float3(0.35, 0.8, -0.45))), 2));
    colour += band * float3(0.006, 0.0055, 0.010) * (0.6 + 0.4 * sin(d.x * 7 + d.z * 5));
    colour += stars(d, 38, 0.16, pixel);
    colour += stars(d, 90, 0.10 + 0.14 * band, pixel) * 0.55;
    float sun = saturate(dot(d, sun_direction));
    colour += sun_colour * (smoothstep(0.99992, 0.99997, sun) * 4 + pow(sun, 900) * 0.7 + pow(sun, 40) * 0.05);
    return float4(to_srgb(colour), 1);
}
