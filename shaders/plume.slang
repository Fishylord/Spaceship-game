// Everything that glows: engine flames, bolts, flashes, sparks, shields and hot metal. along.w says which kind.
import common;

[[vk::push_constant]] ConstantBuffer<ViewConstants> view : register(b0);

static const int kFlame = 0, kRound = 1, kBolt = 2, kDisc = 3, kFire = 4, kTear = 5;

struct Pixel
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    nointerpolation float4 colour : COLOR0;
    nointerpolation int kind : TEXCOORD1;
};

[shader("vertex")]
Pixel vs_main(uint i : SV_VertexID, float4 place : POSITION, float4 along : TEXCOORD, float4 colour : COLOR)  // place.w: radius
{
    float2 uv = float2(i & 1, i >> 1), c = uv * 2 - 1;
    int kind = int(along.w + 0.5);
    float far = max(length(place.xyz), 0.01), thin = far * 2 * view.up.w / view.size_px.y;  // one pixel, in metres there
    float3 to_eye = -place.xyz / far, p;
    float light = 1;
    if (kind == kRound || kind == kFire) p = place.xyz + (view.right.xyz * c.x + view.up.xyz * c.y) * place.w + to_eye * place.w * 0.4;
    else if (kind == kDisc || kind == kTear)
    {
        float3 n = normalize(along.xyz), s = normalize(cross(n, abs(n.y) < 0.9 ? float3(0, 1, 0) : float3(1, 0, 0)));
        p = place.xyz + (s * c.x + cross(n, s) * c.y) * place.w + n * place.w * 0.06 + to_eye * place.w * 0.05;
    }
    else
    {
        float3 side = cross(along.xyz, to_eye);
        side = length(side) > 1e-4 ? normalize(side) : view.right.xyz;
        float w = place.w;
        if (kind == kBolt) { w = max(w, thin * 1.6); light = max(0.25, place.w / w); }  // never thinner than a pixel, only fainter
        p = place.xyz + along.xyz * (kind == kBolt ? c.x : uv.x) + side * c.y * w;
    }
    Pixel o;
    o.position = project(view, p);
    o.uv = uv;
    o.colour = float4(colour.rgb * light, colour.w);
    o.kind = kind;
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
    else if (p.kind == kDisc)
    {
        float ring = exp(-pow((r - p.colour.w) * 9, 2)), web = 0.5 + 0.5 * step(0.8, max(frac(c.x * 6), frac(c.y * 6 + 0.5 * step(0.5, frac(c.x * 3)))));
        light = saturate(1 - r) * (ring * 1.4 + saturate(1 - r / max(0.1, p.colour.w)) * 0.35 * web);
    }
    else if (p.kind == kTear)  // the shield net round a weak spot. colour.w: how far it is open, 0 to 1, plus a number that makes each one different
    {
        float open = frac(p.colour.w), seed = floor(p.colour.w), a = atan2(c.y, c.x);
        float2 g = c * 7;
        float2 h0 = g - float2(1, 1.732) * round(g / float2(1, 1.732)), g1 = g - float2(0.5, 0.866), h1 = g1 - float2(1, 1.732) * round(g1 / float2(1, 1.732));
        float2 h = dot(h0, h0) < dot(h1, h1) ? h0 : h1;
        float cell = 0.5 - max(abs(h.x), dot(abs(h), float2(0.5, 0.866))), wide = fwidth(cell);  // hexagons
        float net = smoothstep(0.05 + wide, 0.02, cell) * saturate(0.09 / max(wide, 0.001));
        float torn = 0.53 * sqrt(open) * (1 + 0.16 * sin(a * 5 + seed) + 0.10 * sin(a * 11 + seed * 2.3) + 0.06 * sin(a * 23 + seed));  // a ragged hole
        float past = r - torn, fade = pow(saturate(1 - r), 1.2);
        float rim = open > 0.01 ? exp(-abs(past) * 26) : 0;
        light = (past > 0 ? fade * (net * 1.6 + 0.10) : 0) + rim * 2.2;
        colour = lerp(colour, dot(colour, 0.6) * float3(1.6, 0.75, 0.35), rim * 0.7);  // frayed and hot at the edge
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
