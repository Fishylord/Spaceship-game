// Marks on hulls. Each is a ball round the place that was hit; whatever surface lies in it is burnt, bent, stripped or holed.
// The result goes into three pictures that the ship shader reads. Marks that overlap keep the stronger of the two.
import common;

static const float kWide = 3;  // how far the soot reaches, in sizes of the mark

[[vk::push_constant]] ConstantBuffer<ViewConstants> view : register(b0);
Texture2DMS<float> depth : register(t0);

struct Pixel
{
    float4 position : SV_Position;
    nointerpolation float4 at : TEXCOORD0;      // from the camera; w: radius
    nointerpolation float4 normal : TEXCOORD1;  // w: kind, as in Scar::kind
    nointerpolation float4 along : TEXCOORD2;   // a direction fixed to the hull; w: a number of its own
    nointerpolation float4 look : TEXCOORD3;    // depth, glow, how black it burns
    nointerpolation float4 bare : COLOR0;
};

[shader("vertex")]
Pixel vs_main(uint i : SV_VertexID, float4 at : POSITION, float4 normal : NORMAL, float4 along : TANGENT, float4 look : TEXCOORD, float4 bare : COLOR)
{
    static const uint corners[36] = {0, 1, 3, 0, 3, 2, 4, 7, 5, 4, 6, 7, 0, 5, 1, 0, 4, 5, 2, 3, 7, 2, 7, 6, 0, 2, 6, 0, 6, 4, 1, 5, 7, 1, 7, 3};
    uint c = corners[i];
    float3 p = at.xyz + (float3(c & 1, c >> 1 & 1, c >> 2 & 1) * 2 - 1) * at.w * kWide;
    Pixel o;
    o.position = project(view, p);
    o.at = at;
    o.normal = normal;
    o.along = along;
    o.look = look;
    o.bare = bare;
    return o;
}

// Soot and scorched paint reach far beyond the mark itself and add up, so that a place hit many times burns black as a whole.
static const float kSoot[6] = {0.30, 0.05, 0.16, 0.34, 0.05, 0.5};

float noise(float2 p)
{
    float2 a = floor(p), f = frac(p);
    f = f * f * (3 - 2 * f);
    float4 h = float4(hash33(float3(a, 1)).x, hash33(float3(a + float2(1, 0), 1)).x, hash33(float3(a + float2(0, 1), 1)).x, hash33(float3(a + 1, 1)).x);
    return lerp(lerp(h.x, h.y, f.x), lerp(h.z, h.w, f.x), f.y);
}

struct Out { float4 mark : SV_Target0, dent : SV_Target1, metal : SV_Target2; };

[shader("fragment")]
Out ps_main(Pixel p)
{
    float d = depth.Load(int2(p.position.xy), 0);
    if (d <= 0) discard;
    float2 c = (p.position.xy / view.size_px * 2 - 1) * float2(1, -1);
    float3 place = (view.forward.xyz + view.right.xyz * c.x * view.right.w + view.up.xyz * c.y * view.up.w) * (view.forward.w / d);
    float3 off = (place - p.at.xyz) / p.at.w, n = p.normal.xyz, u = normalize(p.along.xyz - n * dot(n, p.along.xyz)), v = cross(n, u);
    float2 e = float2(dot(off, u), dot(off, v));
    float r = length(float3(e, dot(off, n) * (p.normal.w > 4.5 ? 0.5 : 0.8))), seed = p.along.w;
    if (r > kWide) discard;
    float2 way = e / max(length(e), 1e-3);
    float turn = atan2(e.y, e.x) / 6.2831853, wobble = noise(e * 3.5 + seed * 5.3) - 0.5, fine = noise(e * 13 + seed) - 0.5;
    float around = noise(float2(abs(turn) * 26 + 3, seed)) - 0.5, petals = noise(float2(abs(turn) * 14 + 40, seed * 3)) - 0.5;  // the same at both ends of the circle
    float deep = p.look.x, heat = p.look.y, burn = 0, bare = 0, hole = 0, glow = 0, lip = 0;
    int kind = int(p.normal.w + 0.5);
    float far = saturate(1 - r / kWide), soot = kSoot[kind] * p.look.z * far * far * (0.55 + 0.9 * noise(e * 1.3 + seed * 1.7)) * (0.7 + 1.2 * (around + 0.5));
    if (r > 1.25)
    {
        Out o;
        o.mark = o.dent = 0;
        o.metal = float4(0, 0, 0, soot);
        return o;
    }
    if (kind == 0)  // plasma: charred round a pool that has melted and run
    {
        float q = r + wobble * 0.3 + around * 0.22 * r;
        burn = smoothstep(1.0, 0.30, q) * (0.86 + 0.5 * fine);
        float edge = 0.30 + wobble * 0.10, pool = 0.24 * smoothstep(0.25, 0.75, deep);
        bare = smoothstep(edge + 0.07, edge, r) * 0.8;
        hole = step(r + wobble * 0.08, pool);
        glow = heat * (smoothstep(0.62, 0.12, q) + 0.5 * smoothstep(0.07, 0.0, abs(r - pool - 0.03)) * step(0.01, pool));
        lip = (smoothstep(0.10, 0, abs(r - edge)) * 1.0 - smoothstep(edge, 0, r) * 0.25);
        burn *= 1 - 0.75 * bare;
    }
    else if (kind == 1)  // a solid shell: a clean hole with torn, shining edges
    {
        float hollow = 0.30 * smoothstep(0.0, 0.4, deep), star = 0.42 + petals * 0.42;
        hole = step(r + fine * 0.06, hollow);
        bare = smoothstep(star + 0.05, star - 0.05, r);
        burn = smoothstep(1.0, 0.3, r + wobble * 0.4) * 0.35 * (1 - bare);
        glow = heat * 0.7 * smoothstep(0.5, 0.2, r);
        lip = smoothstep(0.16, 0, abs(r - hollow - 0.08)) * (1.1 + petals);
    }
    else if (kind == 2)  // one that goes off inside: a jagged hole, soot round it
    {
        float hollow = (0.36 + petals * 0.24) * smoothstep(0.0, 0.5, deep), torn = 0.52 + petals * 0.3 + fine * 0.1;
        hole = step(r, hollow);
        bare = smoothstep(torn + 0.06, torn - 0.04, r) * 0.95;
        burn = smoothstep(1.05, 0.35, r + around * 0.5 * r + wobble * 0.2) * (0.85 + 0.4 * fine) * (1 - 0.6 * bare);
        glow = heat * smoothstep(0.6, 0.25, r);
        lip = smoothstep(0.2, 0, abs(r - hollow - 0.08)) * (1.4 + petals);
    }
    else if (kind == 3)  // a blast on the plate: a star of soot, paint blown off, the plate dished in
    {
        float rays = r * (1 + around * 1.3) + wobble * 0.15;
        burn = smoothstep(0.95, 0.15, rays) * (0.95 + 0.3 * fine);
        bare = smoothstep(0.08, 0.2, noise(e * 6 + seed * 2.1) - 0.45 - r * 0.6) * 0.85;
        hole = step(r + wobble * 0.2, 0.22 * smoothstep(0.7, 1.0, deep));
        glow = heat * 0.6 * smoothstep(0.4, 0.05, r);
        lip = -smoothstep(0.55, 0.3, r) * r * 1.6 + smoothstep(0.1, 0, abs(r - 0.52 - wobble * 0.1)) * 0.5;
        burn *= 1 - 0.7 * bare;
    }
    else if (kind == 4)  // splinters: many small pits
    {
        float2 g = e * 5.5 + seed, id = floor(g);
        float3 die = hash33(float3(id, seed));
        float2 to = frac(g) - 0.25 - die.xy * 0.5;
        float pit = length(to) / (0.10 + 0.16 * die.z);
        if (die.z * 0.8 + 0.1 < 1 - r)
        {
            bare = smoothstep(1.0, 0.6, pit);
            burn = smoothstep(2.4, 0.9, pit) * 0.5 * (1 - bare) + step(pit, 0.4) * 0.8;
            glow = heat * 0.6 * smoothstep(0.9, 0.2, pit);
            lip = smoothstep(0.5, 0, abs(pit - 0.8)) * 0.8;
            way = to / max(length(to), 1e-3);
        }
        burn = max(burn, smoothstep(1, 0.2, r) * 0.18);
    }
    else  // a whole block of the ship that burst open
    {
        float hollow = 0.52 + petals * 0.34 + (noise(e * 5 + seed) - 0.5) * 0.22 + fine * 0.05, torn = hollow + 0.10 + around * 0.14;
        hole = step(r, hollow);
        bare = smoothstep(torn + 0.02, torn - 0.02, r) * 0.9;
        burn = smoothstep(1.2, 0.5, r + around * 0.45 + wobble * 0.3) * (0.95 + 0.3 * fine) * (1 - 0.55 * bare);
        glow = heat * (smoothstep(0.10, 0.0, abs(r - hollow)) * (0.4 + noise(e * 9 + 7)) + 0.10 * step(r, hollow));
        lip = smoothstep(0.12, 0, abs(r - hollow - 0.05)) * 1.5;
    }
    float seen = smoothstep(1.25, 1.0, r);
    Out o;
    o.mark = float4(saturate(burn) * p.look.z, saturate(bare), hole, saturate(glow / 3)) * seen;
    o.dent = float4((u * way.x + v * way.y) * lip * 0.5 * seen * (1 - hole), saturate((log2(p.at.w) + 4) / 16));
    o.metal = float4(p.bare.rgb * o.mark.y, soot);
    return o;
}
