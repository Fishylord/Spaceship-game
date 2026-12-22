// Ships: one sun with ray-traced soft shadows, shaded corners, a pattern of fine plates that appears as you get closer, and what hits have done.
import common;
import hull;

RaytracingAccelerationStructure world : register(t0);
Texture2D<float4> marks : register(t2);    // burnt black, bare metal, hole, glow
Texture2D<float4> dents : register(t4);    // which way the surface is bent; w: how large the mark is
Texture2D<float4> metals : register(t5);   // colour of the bare metal, times how bare it is; w: soot from all hits together

[shader("vertex")]
Pixel vs_main(Vertex v) { return hull_vertex(v); }

bool blocked(float3 from, float3 way, float reach)
{
    RayDesc r;
    r.Origin = from;
    r.Direction = way;
    r.TMin = 0;
    r.TMax = reach;
    RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(world, RAY_FLAG_NONE, 0xff, r);
    q.Proceed();
    return q.CommittedStatus() != COMMITTED_NOTHING;
}

// Rows of plates of uneven length in four sizes, each fading in once a plate covers a few pixels.
void plates(float3 at, float3 n, float unit, float pixel, inout float tone, inout float rough)
{
    float3 a = abs(n);
    float2 uv = a.x > a.y && a.x > a.z ? at.zy : a.y > a.z ? at.xz : at.xy;
    float cell = unit;
    for (int i = 0; i < 4; ++i, cell *= 0.29)
    {
        float seen = saturate(cell / pixel / 5 - 1);
        if (seen <= 0) break;
        float2 q = uv / cell + i * 7.31;
        float row = floor(q.y), wide = 0.45 + hash21(float2(row, i + 3.0)) * 0.9;
        q.x = q.x * wide + hash21(float2(row, i + 11.0)) * 5;
        float2 id = floor(q), f = frac(q);
        float edge = min(min(f.x, 1 - f.x) / wide, min(f.y, 1 - f.y)) * cell, gap = cell * 0.011, width = max(gap, pixel * 0.6);
        float seam = (1 - smoothstep(width * 0.5, width * 1.5, edge)) * (gap / width);
        float r = hash21(id + i * 17.0);
        tone *= 1 + ((r - 0.5) * 0.13 - seam * 0.55) * seen;
        rough += (hash21(id + 5.0) - 0.5) * 0.12 * seen;
        // Some plates carry a small vent or hatch.
        if (r > 0.9)
        {
            float2 c = abs(f - 0.5) * 2;
            float hatch = step(max(c.x, c.y), 0.55) * step(0.42, max(c.x, c.y)) + step(max(c.x, c.y), 0.42) * step(0.5, frac(f.y * 9)) * 0.7;
            tone *= 1 - hatch * 0.35 * saturate(seen * 2 - 1);
        }
    }
}

// The colour of the part a point belongs to: an engine or gun if it is inside its box, else the zone its triangle belongs to.
// A triangle that lies in several zones changes colour where their boxes meet.
float4 part_colour(float3 at, float pixel, int zone, bool whole, float3 n)
{
    int first = int(view.parts.x), end = int(view.parts.y);
    for (int i = 0; i < first; ++i)
        if (all(at >= parts[i].low.xyz) && all(at <= parts[i].high.xyz) && parts[i].colour.w > 0) return parts[i].colour;
    int mine = min(first + zone, end - 1);
    float best = to_box(parts[mine], at), second = 1e30;
    bool settled = whole || best <= 0;
    for (int k = first; k < end; ++k)
    {
        if (k == mine) continue;
        float far = to_box(parts[k], at);
        if (!settled && max(far, 0) < max(best, 0) - pixel * 0.1) { second = best; best = far; mine = k; } else second = min(second, far);
    }
    float4 colour = parts[mine].colour;
    float3 side = max(parts[mine].low.xyz - at, at - parts[mine].high.xyz) - step(0.8, abs(n)) * 1e6;  // a surface that lies along a side of its box is no border
    best = max(side.x, max(side.y, side.z));
    if (colour.w > 0.75 && best > -pixel * 1.5 && second < pixel * 1.5 && second > -pixel * 1.5) colour.rgb *= 0.25;  // a dark line along the border
    return colour;
}

// Hot metal: dark red, orange, yellow, nearly white.
float3 ember(float heat) { return float3(1, 0.32, 0.07) * pow(max(heat, 0), 1.8) * 1.3 + float3(0.6, 0.55, 0.35) * pow(max(heat - 1.2, 0), 2); }

// What is seen through a hole: decks and walls behind it, found by following the line of sight into a grid of rooms.
float3 insides(float3 at, float3 way, float room, float pixel, out float3 light)
{
    float3 size = float3(2.3, 1, 3.1) * room, q = at / size, d = way / size;
    d = select(abs(d) < 1e-4, 1e-4, d);
    float3 colour = 0;
    light = 0;
    float gone = 0, t = 0;
    for (int i = 0; i < 4; ++i)
    {
        float3 to = (select(d > 0, floor(q) + 1, ceil(q) - 1) - q) / d;
        float step_ = max(min(to.x, min(to.y, to.z)), 1e-4);
        int side = to.y <= to.x && to.y <= to.z ? 1 : to.x <= to.z ? 0 : 2;
        t += step_;
        q += d * step_;
        float3 id = floor(q + 0.5 * float3(side == 0, side == 1, side == 2));
        float2 uv = side == 1 ? frac(q.xz) : side == 0 ? frac(q.zy) : frac(q.xy);
        float die = hash33(id + side * 7.7 + 0.3).x, ragged = noise(q * 3.1 + 5);
        bool open = die + (ragged - 0.5) * 0.9 < (side == 1 ? 0.30 : 0.55);  // walls and decks that were blown out
        float near = exp(-t * (side == 1 ? 1.0 : 1.0) / 2.2);
        if (!open)
        {
            float beam = max(step(0.86, frac(uv.x * 4)), step(0.9, uv.y)) , shade = side == 1 ? 0.15 : 0.10;
            colour = float3(1, 0.96, 0.9) * shade * (0.55 + 0.9 * beam) * (0.6 + 0.8 * ragged) * near;
            float fire = smoothstep(0.72, 0.95, noise(q * 1.1 + 19)) * near;
            light = float3(1, 0.36, 0.09) * fire * 1.6 + float3(1, 0.42, 0.12) * 0.035 * near;
            break;
        }
        q += d * 1e-3;
    }
    return colour;
}

[shader("fragment")]
float4 ps_main(Pixel p) : SV_Target
{
    if (broken_off(p)) discard;
    float far = length(p.place);
    float3 to_eye = -p.place / far, n = dot(p.normal, p.normal) > 1e-8 ? normalize(p.normal) : to_eye;
    bool within = dot(n, to_eye) < 0;  // looking at the inside of the shell: only possible where the ship is torn open
    if (within) n = -n;
    float pixel = far * 2 * view.up.w / view.size_px.y / max(0.2, dot(n, to_eye));
    float tone = 1, rough = p.surface.x, metal = p.surface.y;
    if (p.surface.w > 0.01) plates(p.local, p.local_normal, p.surface.w * 8, pixel, tone, rough);
    float unit = max(p.surface.w * 8, 0.4);
    // Soot and wear: broad patches, streaks along the ship, and scuffs that show the metal under the paint.
    float dirt = noise(p.local / unit * 0.35) * 0.6 + noise(p.local / unit * float3(1.3, 0.5, 0.4)) * 0.4;
    float streaks = noise(p.local / unit * float3(5, 5, 0.6) + 40);
    tone *= 0.62 + 0.42 * dirt + 0.14 * streaks;
    float scuff = smoothstep(0.80, 0.90, noise(p.local / unit * 3.1 + 9) * 0.6 + noise(p.local / unit * 9 + 3) * 0.4) * saturate(unit / pixel / 30 - 0.3) * (p.surface.w > 0.01 ? 1 : 0);
    tone *= 1 - 0.45 * scuff;
    rough = clamp(rough + (dirt - 0.5) * 0.15, 0.05, 1);
    float3 paint = p.colour.rgb * tone * p.look.x;
    float plain = 0;
    if (p.look.w > 0)
    {
        float4 c = p.look.w >= 10 ? parts[int(p.look.w) - 10].colour : part_colour(p.local, pixel, p.zone, abs(p.zone_mix - p.zone) < 0.01, p.local_normal);
        plain = c.w;
        paint = lerp(paint, c.rgb * c.rgb * lerp(0.55, 1.1, saturate(dot(paint, 0.7))), c.w);
        metal *= 1 - c.w;
    }

    // What hits have done to it.
    float3 inner_glow = 0;
    float lamps = 1;
    if (p.look.w == 0)
    {
        int3 spot = int3(int2(p.position.xy), 0);
        float4 mark = marks.Load(spot), dent = dents.Load(spot), bare = metals.Load(spot);
        float hot = mark.w * 3;
        mark.x = max(mark.x, smoothstep(0.03, 1.0, bare.a) * (1 - 0.7 * mark.y));
        if (mark.x + mark.y + mark.z > 0.004)
        {
            n = normalize(n + dent.xyz * 1.6);
            if (dot(n, to_eye) < 0.02) n = normalize(n + to_eye * (0.05 - dot(n, to_eye)));
            float3 metal_colour = pow(bare.rgb / max(mark.y, 0.01), 2.2);
            paint = lerp(paint, metal_colour * (0.75 + 0.5 * noise(p.local / unit * 7)), mark.y);
            metal = lerp(metal, 0.9, mark.y);
            rough = lerp(rough, 0.38, mark.y);
            paint *= lerp(1, 0.035, mark.x);
            metal *= 1 - 0.8 * mark.x;
            rough = lerp(rough, 0.95, mark.x);
            lamps = saturate(1 - 1.6 * max(mark.x, mark.y));
        }
        inner_glow = ember(hot) * (0.6 + 0.8 * noise(p.local / unit * 5 + 11));
        float hole = max(mark.z, within && p.state.x != 0 ? 1 : 0);
        if (hole > 0.5)
        {
            float room = within ? p.look.z * 0.11 : max(exp2(dent.w * 16 - 4) * 0.17, 0.02);
            float3 light = 0;
            paint = insides(p.local, normalize(p.from_eye), room, pixel, light) * p.look.x;
            inner_glow = inner_glow * 0.25 + light * (within ? 0.3 : 0.35 + hot);
            n = normalize(n + to_eye * 0.5);
            metal = 0;
            rough = 0.9;
            lamps = 0;
        }
    }

    // Random but fixed for each pixel, so that a still picture stays still.
    float turn = frac(52.9829189 * frac(dot(floor(p.position.xy), float2(0.06711056, 0.00583715)))) * 6.2831853;
    float3 from = p.place + n * (p.look.z * 0.002 + far * 0.0004);
    float facing = dot(n, sun_direction), sun = 0;
    if (facing > 0)
    {
        float3 s = normalize(cross(sun_direction, float3(0.3, 0.1, 0.9))), t = cross(sun_direction, s);
        for (int i = 0; i < 4; ++i)
        {
            float a = turn + i * 2.399963, r = sqrt((i + 0.5) / 4) * 0.0047;  // the sun is half a degree wide
            if (!blocked(from, normalize(sun_direction + (s * cos(a) + t * sin(a)) * r), 60000)) sun += 0.25;
        }
    }
    float open = 0;
    {
        float3 s = normalize(cross(n, abs(n.y) < 0.9 ? float3(0, 1, 0) : float3(1, 0, 0))), t = cross(n, s);
        for (int i = 0; i < 4; ++i)
        {
            float a = turn + i * 2.399963, r = sqrt((i + 0.5) / 4);
            if (!blocked(from, normalize((s * cos(a) + t * sin(a)) * r + n * sqrt(1 - r * r)), p.look.z)) open += 0.25;
        }
    }
    open *= p.colour.a;

    float3 dark = lerp(0.04, paint, metal), matt = paint * (1 - metal);
    float3 half_ = normalize(sun_direction + to_eye);
    float nh = saturate(dot(n, half_)), nv = clamp(dot(n, to_eye), 0.05, 1), nl = saturate(facing), a2 = pow(max(0.08, rough), 4);
    float spread = a2 / (3.14159 * pow(nh * nh * (a2 - 1) + 1, 2)), k = pow(rough + 1, 2) / 8;
    float3 shine = spread * (dark + (1 - dark) * pow(1 - saturate(dot(half_, to_eye)), 5)) / (4 * (nl * (1 - k) + k) * (nv * (1 - k) + k));
    float3 light = (matt + min(shine, 12)) * nl * sun * sun_colour * 1.75;
    // What little light space gives: the sky, light thrown back by the hull itself, and a weak rim so that shapes stay readable.
    float3 rest = float3(0.065, 0.078, 0.108) * (0.8 + 0.2 * n.y) + sun_colour * 0.08 * saturate(0.4 - 0.6 * facing);
    light += (matt + dark * 0.6) * rest * open;
    light += paint * plain * 0.35 * (0.35 + 0.65 * open) * (0.75 + 0.25 * dot(n, to_eye));  // coloured parts stay readable in the shade
    light += dark * pow(1 - nv, 4) * 0.05 * open;
    light += p.colour.rgb * p.surface.z * 9 * p.look.y * lamps * saturate(p.look.z * 0.035 / pixel);  // lamps far smaller than a pixel would only sparkle
    light += inner_glow;
    return float4(all(isfinite(light)) ? clamp(light, 0, 40) : 0, 1);
}
