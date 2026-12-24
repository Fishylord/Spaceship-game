// Everything that glows: engine flames, bolts, flashes, sparks, shields and hot metal. along.w says which kind.
import common;

[[vk::push_constant]] ConstantBuffer<ViewConstants> view : register(b0);

static const int kFlame = 0, kRound = 1, kBolt = 2, kDisc = 3, kFire = 4, kNet = 5, kTrail = 6;

struct Pixel
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    nointerpolation float4 colour : COLOR0;
    nointerpolation int kind : TEXCOORD1;
    float4 trail : TEXCOORD2;  // only for trails: where this is, seen from the eye, and half the width there
};

[shader("vertex")]
Pixel vs_main(uint i : SV_VertexID, float4 place : POSITION, float4 along : TEXCOORD, float4 colour : COLOR)  // place.w: radius
{
    float2 uv = float2(i & 1, i >> 1), c = uv * 2 - 1;
    int kind = int(along.w + 0.5);
    float far = max(length(place.xyz), 0.01), thin = far * 2 * view.up.w / view.size_px.y;  // one pixel, in metres there
    float3 to_eye = -place.xyz / far, p;
    float light = 1, half_width = 0;
    if (kind == kRound || kind == kFire) p = place.xyz + (view.right.xyz * c.x + view.up.xyz * c.y) * place.w + to_eye * place.w * 0.4;
    else if (kind == kDisc)
    {
        float3 n = normalize(along.xyz), s = normalize(cross(n, abs(n.y) < 0.9 ? float3(0, 1, 0) : float3(1, 0, 0)));
        p = place.xyz + (s * c.x + cross(n, s) * c.y) * place.w + n * place.w * 0.06 + to_eye * place.w * 0.05;
    }
    else if (kind == kNet)  // colour.rgb: the direction of its first neighbour, times its glow
    {
        float3 n = normalize(along.xyz), s = normalize(colour.rgb - n * dot(n, colour.rgb));
        p = place.xyz + (s * c.x + cross(n, s) * c.y) * place.w * 1.16 + to_eye * place.w * 0.1;
    }
    else
    {
        float3 side = cross(along.xyz, to_eye);
        side = length(side) > 1e-4 ? normalize(side) : view.right.xyz;
        float w = place.w;
        if (kind == kBolt) { w = max(w, thin * 1.6); light = max(0.25, place.w / w); }  // never thinner than a pixel, only fainter
        if (kind == kTrail) { w = max(w, thin * 1.4); light = max(0.55, place.w / w); }  // a line one can still follow from far away
        half_width = w;
        p = place.xyz + along.xyz * (kind == kFlame ? uv.x : c.x) + side * c.y * w;
    }
    Pixel o;
    o.position = project(view, p);
    o.uv = uv;
    o.colour = float4(colour.rgb * light, colour.w);
    o.kind = kind;
    o.trail = float4(p, half_width);
    return o;
}

float cloud(float2 p)
{
    float sum = 0, size = 0.5;
    for (int i = 0; i < 4; ++i, p = p * 2.03 + 3.1, size *= 0.5)
    {
        float2 a = floor(p), f = frac(p);
        f = f * f * (3 - 2 * f);
        float4 h = float4(hash33(float3(a, 1)).x, hash33(float3(a + float2(1, 0), 1)).x, hash33(float3(a + float2(0, 1), 1)).x, hash33(float3(a + 1, 1)).x);
        sum += size * lerp(lerp(h.x, h.y, f.x), lerp(h.z, h.w, f.x), f.y);
    }
    return sum;
}

[shader("fragment")]
float4 ps_main(Pixel p) : SV_Target
{
    float2 c = p.uv * 2 - 1;
    float r = length(c), light = 0;
    float3 colour = p.colour.rgb;
    if (p.kind == kRound) light = pow(saturate(1 - r), 2);
    else if (p.kind == kFlame)
    {
        float across = abs(c.y), width = lerp(1.0, 0.25, saturate(p.uv.x));
        light = pow(saturate(1 - across / width), 1.5) * pow(saturate(1 - p.uv.x), 1.6);
        colour = lerp(colour, dot(colour, 0.5).xxx, light * light * 0.6);  // white where it is hottest
    }
    else if (p.kind == kBolt)
    {
        float a = abs(c.y), e = abs(c.x), core = smoothstep(0.55, 0.15, a) * smoothstep(1, 0.75, e);
        light = pow(saturate(1 - a), 2) * smoothstep(1, 0.5, e) + core;
        colour = lerp(colour, max(colour.r, max(colour.g, colour.b)) * float3(1, 0.96, 0.9), core * 0.75);
    }
    else if (p.kind == kTrail)
    {
        light = smoothstep(1, 0, abs(c.y)) * lerp(1, p.colour.w, p.uv.x);  // colour.w: how bright the far end is against this one
        float wide = p.trail.w / max(1e-4, length(p.trail.xyz) * 2 * view.up.w / view.size_px.y);  // in pixels
        light *= pow(min(1, 3 / wide), 1.6);  // close by it thins out, or whoever flies along his own trail sees a beam
    }
    else if (p.kind == kDisc)
    {
        float ring = exp(-pow((r - p.colour.w) * 9, 2)), web = 0.5 + 0.5 * step(0.8, max(frac(c.x * 6), frac(c.y * 6 + 0.5 * step(0.5, frac(c.x * 3)))));
        light = saturate(1 - r) * (ring * 1.4 + saturate(1 - r / max(0.1, p.colour.w)) * 0.35 * web);
    }
    else if (p.kind == kNet)  // one patch of the shield net. colour.w: how whole it is, plus which neighbours are holes and a number of its own
    {
        float whole = frac(p.colour.w) / 0.98, glow = length(p.colour.rgb);
        int bits = int(p.colour.w), torn = bits & 63, seed = bits >> 6 & 31;
        bool forming = (bits & 2048) != 0;  // not a patch yet: threads creep in from its corners
        float2 h = c * 1.16;  // the border is at 1
        float border = 1 - max(abs(h.x), dot(abs(h), float2(0.5, 0.8660254))), wide = max(fwidth(h.x), 1e-4);
        float inside = smoothstep(-wide, 0, border), line = smoothstep(0.07 + wide * 1.5, 0.01, border) * saturate(0.16 / wide + 0.15);
        float turn = atan2(h.y, h.x) / 6.2831853 * 6;
        int edge = int(floor(turn + 0.5) + 6) % 6;
        // Threads snap one by one as the patch wears down, always the same ones first.
        float snapped = step(hash33(float3(edge, seed, 3)).x * 0.9 + 0.05, 1 - whole);
        float fray = 0;
        if ((torn >> edge & 1) != 0)
        {
            float along_edge = frac(turn + 0.5), strand = hash33(float3(floor(along_edge * 9), edge, seed)).x;
            float bite = 0.10 + 0.38 * strand * (1 - 0.4 * whole);
            fray = smoothstep(bite + 0.10 + wide, bite, border) * smoothstep(bite - 0.14 - wide, bite, border) * 1.6 + smoothstep(bite, bite + 0.5, border) * 0.12;
            line = 0;
            if (border < bite - 0.12) { fray = 0; }
        }
        // The innermost layer is blue; those further out turn to green, so that they can be told apart.
        float3 blue = lerp(float3(0.12, 0.42, 1.0), float3(0.10, 0.85, 0.62), saturate(float(bits >> 12) * 0.45)), hot = float3(1.5, 0.62, 0.22);
        if (forming)
        {
            float corner = abs(frac(turn) - 0.5) * 2;  // 1 at the corners
            line *= step(1 - whole, corner) * (0.5 + 0.5 * whole);
            snapped = fray = 0;
        }
        light = inside * glow;
        colour = blue * (line * (1 - 0.75 * snapped) * 1.5 + (forming ? 0 : 0.10 * whole)) + lerp(blue * 1.5, hot, saturate(glow)) * fray;
    }
    else  // fire: a ball that boils and breaks up as colour.w goes from 0 to 1
    {
        float age = frac(p.colour.w), seed = floor(p.colour.w);
        float n = cloud(c * 2.2 + seed * 7.7 + age * 0.8);
        float ball = saturate((1 - r) * 1.7 - age * 1.1 + (n - 0.5) * 1.5);
        light = ball * ball * (1 - age) * smoothstep(1, 0.72, r);
        colour *= lerp(float3(1, 1, 1), float3(1, 0.32, 0.10), saturate(age * 1.3 + (1 - ball) * 0.5));
    }
    return float4(all(isfinite(colour * light)) ? max(colour * light, 0) : 0, 0);
}
