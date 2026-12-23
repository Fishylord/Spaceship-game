// Ships: painted and bare metal plates under one sun with ray-traced soft shadows, lit by flames and blasts near them, mirroring space and
// each other; and what hits have done. See docs/01-engine/rendering/materials.md.
import common;
import hull;

RaytracingAccelerationStructure world : register(t0);
Texture2D<float4> marks : register(t2);    // burnt black, bare metal, hole, glow
Texture2D<float4> dents : register(t4);    // which way the surface is bent; w: how large the mark is
Texture2D<float4> metals : register(t5);   // colour of the bare metal, times how bare it is; w: soot from all hits together
Texture2D<float4> metal_skin : register(t6);  // how the surface leans (xy), where paint is worn through (z), grime (w): see engine/surfaces.h
struct Lamp { float4 at, colour; };        // at.w: how far it reaches; colour.w: its size, below zero for a lamp of a ship, which casts shadows. The first one holds their number
StructuredBuffer<Lamp> lamps_near : register(t7);
SamplerState tiled : register(s0);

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

// What a look along a ray meets: how far, and roughly how bright it is. Its paint comes with the ray; which way it faces is not known.
bool mirrored(float3 from, float3 way, float reach, out float far, out float3 light)
{
    RayDesc r;
    r.Origin = from;
    r.Direction = way;
    r.TMin = 0;
    r.TMax = reach;
    RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(world, RAY_FLAG_NONE, 0xff, r);
    q.Proceed();
    far = reach;
    light = 0;
    if (q.CommittedStatus() == COMMITTED_NOTHING) return false;
    far = q.CommittedRayT();
    uint c = q.CommittedInstanceID();
    float3 paint = pow(float3(c & 255, c >> 8 & 255, c >> 16 & 255) / 255, 2.2);
    float3 place = from + way * far;
    float lit = blocked(place - way * (far * 0.001 + 0.01) + sun_direction * (far * 0.001 + 0.01), sun_direction, 60000) ? 0 : 0.55;
    light = paint * (lit * sun_colour * 1.75 + 0.05);
    return true;
}

struct Skin { float tone, rough, worn, metal; float2 lean; };

// Rows of plates of uneven length in four sizes, each fading in once a plate covers a few pixels. No two lie quite alike: each has its own
// tone and polish and leans a little, so that light runs over them unevenly. Their edges are bevelled, and worn first.
void plates(float2 uv, float unit, float pixel, inout Skin s)
{
    float cell = unit;
    for (int i = 0; i < 4; ++i, cell *= 0.29)
    {
        float seen = saturate(cell / pixel / 5 - 1);
        if (seen <= 0) break;
        float2 q = uv / cell + i * 7.31;
        float row = floor(q.y), wide = 0.45 + hash21(float2(row, i + 3.0)) * 0.9;
        q.x = q.x * wide + hash21(float2(row, i + 11.0)) * 5;
        float2 id = floor(q), f = frac(q), side = float2(min(f.x, 1 - f.x) / wide, min(f.y, 1 - f.y)) * cell;
        float edge = min(side.x, side.y), gap = cell * 0.011, width = max(gap, pixel * 0.6);
        float seam = (1 - smoothstep(width * 0.5, width * 1.5, edge)) * (gap / width);
        float r = hash21(id + i * 17.0), r2 = hash21(id + 5.0), r3 = hash21(id * 1.7 + 9.0);
        s.tone *= 1 + ((r - 0.5) * 0.16 - seam * 0.6) * seen;
        s.rough += (r2 - 0.5) * 0.28 * seen;
        if (i == 1 || i == 2)  // here and there one that was replaced, or never painted
        {
            s.tone *= 1 - 0.15 * step(r3, 0.09) * seen;
            float bare = step(0.965, r3) * seen * 0.65;
            s.metal = max(s.metal, bare);
            s.tone *= 1 - 0.22 * bare;
            s.rough -= 0.12 * bare;
        }
        s.lean += (float2(r3, r2) - 0.5) * (i == 0 ? 0.030 : 0.022) * seen;
        float bevel = max(gap * 2.2, pixel * 0.8);
        float2 outward = side.x < side.y ? float2(f.x < 0.5 ? -1 : 1, 0) : float2(0, f.y < 0.5 ? -1 : 1);
        s.lean += outward * saturate(1 - abs(edge - gap * 1.6) / bevel) * saturate(gap * 2.2 / bevel) * 0.45 * seen;
        s.worn += (1 - smoothstep(gap, gap * 7, edge)) * 0.30 * seen * saturate(gap * 7 / pixel - 0.5);
        // Some plates carry a small vent or hatch.
        if (r > 0.9)
        {
            float2 c = abs(f - 0.5) * 2;
            float near = max(c.x, c.y), rim = step(near, 0.55) * step(0.42, near), slats = step(near, 0.42);
            float strong = saturate(seen * 2 - 1);
            s.tone *= 1 - (rim * 0.3 + slats * step(0.5, frac(f.y * 9)) * 0.4) * 0.6 * strong;
            s.lean += float2(0, (frac(f.y * 9) - 0.5) * 0.5) * slats * strong * saturate(cell / pixel / 60);
        }
    }
}

// The metal itself, laid on from three sides and blended, in two sizes so that it does not repeat to the eye.
float4 skin_at(float3 at, float3 n, float size, out float3 lean)
{
    float3 w = pow(abs(n), 6);
    w /= w.x + w.y + w.z;
    float4 sum = 0;
    lean = 0;
    float2 u = at.zy / size, v = at.xz / size, t = at.xy / size;
    float4 a = metal_skin.Sample(tiled, u), b = metal_skin.Sample(tiled, v), c = metal_skin.Sample(tiled, t);
    lean = float3(0, a.y - 0.5, a.x - 0.5) * w.x + float3(b.x - 0.5, 0, b.y - 0.5) * w.y + float3(c.x - 0.5, c.y - 0.5, 0) * w.z;
    return a * w.x + b * w.y + c * w.z;
}

// Light thrown back by a rough mirror (GGX), without the colour and strength of what shines on it.
float3 glint(float3 n, float3 to_eye, float3 to_light, float rough, float3 dark)
{
    float3 h = normalize(to_eye + to_light);
    float nh = saturate(dot(n, h)), nl = saturate(dot(n, to_light)), nv = clamp(dot(n, to_eye), 0.05, 1), a = rough * rough, a2 = a * a;
    float d = a2 / (3.14159 * pow(nh * nh * (a2 - 1) + 1, 2)), see = 0.5 / max(lerp(2 * nl * nv, nl + nv, a), 1e-3);
    return d * see * (dark + (1 - dark) * pow(1 - saturate(dot(h, to_eye)), 5)) * nl;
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
    float rough = p.surface.x, metal = p.surface.y, unit = max(p.surface.w * 8, 0.4);
    bool plated = p.surface.w > 0.01;
    float3 ln = normalize(dot(p.local_normal, p.local_normal) > 1e-8 ? p.local_normal : float3(0, 1, 0)), a = abs(ln), lean = 0;
    Skin skin = { 1, rough, 0, 0, float2(0, 0) };
    if (plated)
    {
        float2 uv = a.x > a.y && a.x > a.z ? p.local.zy : a.y > a.z ? p.local.xz : p.local.xy;
        plates(uv, unit, pixel, skin);
        lean = a.x > a.y && a.x > a.z ? float3(0, skin.lean.y, skin.lean.x) : a.y > a.z ? float3(skin.lean.x, 0, skin.lean.y) : float3(skin.lean, 0);
    }
    // The metal under the paint: fine grain close by, dents and stains over whole plates.
    float3 fine_lean, wide_lean;
    float4 fine = skin_at(p.local, ln, unit * 0.45, fine_lean), broad = skin_at(p.local + 13.7, ln, unit * 5.3, wide_lean), far_off = skin_at(p.local + 71, ln, unit * 31, wide_lean);
    wide_lean = 0;
    lean += fine_lean * (plated ? 0.42 : 0.10);
    float grime = broad.w * 0.55 + far_off.w * 0.45;
    skin.tone *= lerp(1.08, 0.60, smoothstep(0.22, 0.80, grime)) * (0.93 + 0.14 * fine.w);
    skin.rough += (grime - 0.45) * 0.30 + (fine.w - 0.5) * 0.12;
    float worn = plated ? smoothstep(0.42, 0.75, skin.worn * (0.5 + 1.2 * broad.z + 0.5 * far_off.z) * (0.35 + 0.9 * fine.z) + fine.z * 0.40 * (0.55 + 0.45 * broad.z)) : 0;
    rough = clamp(skin.rough, 0.12, 1);
    float3 paint = p.colour.rgb * skin.tone * p.look.x;
    if (plated)
    {
        metal = max(max(metal, 0.55), skin.metal * 0.92);  // paint on these hulls is thin, with metal in it
        paint *= 0.88 - 0.20 * smoothstep(0.35, 0.8, dot(p.colour.rgb, 0.3333));  // white hulls are light grey: only the sun makes them white
        paint = lerp(paint, lerp(float3(0.42, 0.42, 0.43), p.colour.rgb, 0.35) * (0.8 + 0.3 * fine.w) * p.look.x, worn);
        metal = lerp(metal, 0.95, worn);
        rough = lerp(rough, 0.30 + 0.15 * fine.w, worn);
    }
    {
        float3 back = cross(p.right, p.up);
        float size = max(length(p.right), 1e-6);
        float3 turned = (p.right * lean.x + p.up * lean.y) / size + back * (lean.z / (size * size));
        n = normalize(n + (within ? -turned : turned));
        if (dot(n, to_eye) < 0.02) n = normalize(n + to_eye * (0.03 - dot(n, to_eye)));
    }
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
            rough = lerp(rough, 0.30, mark.y);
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

    // Where the surface bends within a pixel it cannot mirror sharply; without this, far hulls would sparkle.
    float3 dx = ddx(n), dy = ddy(n);
    float a2 = min(1, rough * rough + min(0.25, 0.6 * (dot(dx, dx) + dot(dy, dy))));
    rough = sqrt(a2);
    float3 dark = lerp(0.04, paint, metal), matt = paint * (1 - metal);
    float nv = clamp(dot(n, to_eye), 0.05, 1);
    float3 light = 0;
    if (sun > 0) light = (matt * saturate(facing) + min(glint(n, to_eye, sun_direction, max(rough, 0.16), dark) * 3.14159, 14)) * sun * sun_colour * 1.9;

    // Flames, bolts and blasts close by, which cast no shadows, and the lamps of ships, which do: else they would shine through hulls.
    int count = int(lamps_near[0].at.x);
    for (int k = 1; k <= count; ++k)
    {
        Lamp one = lamps_near[k];
        float3 d = one.at.xyz - p.place;
        float d2 = dot(d, d), edge = saturate(1 - d2 / (one.at.w * one.at.w));
        if (edge <= 0) continue;
        float3 way = d / sqrt(max(d2, 1e-6));
        float amount = edge * edge / (d2 + one.colour.w * one.colour.w);
        float nl = saturate(dot(n, way) * 0.85 + 0.15);
        float3 gives = one.colour.rgb * amount * (matt * nl + min(glint(n, to_eye, way, max(rough, 0.3), dark) * 3.14159, 6));
        if (one.colour.w < 0 && (max(gives.r, max(gives.g, gives.b)) < 0.004 || blocked(from, way, max(0, sqrt(d2) + one.colour.w * 0.5)))) continue;
        light += gives;
    }

    // Space all round: matt light from everywhere, and what the metal mirrors: hulls close by, and beyond them the sky.
    float3 round = space_light(n) * 3.5 + float3(0.020, 0.025, 0.036) + sun_colour * 0.045 * saturate(0.4 - 0.6 * facing);
    light += matt * round * open;
    {
        float3 mirror = reflect(-to_eye, n), sky = lerp(space_light(mirror) * 5.5, round, rough * 0.8) + float3(0.012, 0.015, 0.022);
        float3 tint = dark + (max(1 - rough, dark) - dark) * pow(1 - nv, 5);
        float2 fit = float2(-1.04, 1.04) * (min(pow(1 - rough, 2), exp2(-9.28 * nv)) * (1 - rough) + rough * -0.0275 + 0.0425) + float2(rough * -0.572 + 1.04, rough * 0.022 - 0.04);
        tint = max(tint * 0.5 + (dark * fit.x + fit.y) * 0.5, 0);
        float far;
        float3 other;
        float sharp = 1 - smoothstep(0.35, 0.75, rough), seen = open;
        if (sharp > 0.02 && dot(mirror, n) > 0)
        {
            float2 r = float2(frac(turn * 3.7), frac(turn * 9.1)) - 0.5;
            float3 s = normalize(cross(mirror, abs(mirror.y) < 0.9 ? float3(0, 1, 0) : float3(1, 0, 0)));
            float3 way = normalize(mirror + (s * r.x + cross(mirror, s) * r.y) * rough * rough * 0.7);
            bool met = mirrored(from, way, p.look.z * 60, far, other);
            float clear = met ? 1 / (1 + far * rough * rough / (p.look.z * 2)) : 1;  // the farther, the more it blurs into the sky
            sky = lerp(sky * lerp(open, 1, sharp * 0.7), met ? lerp(sky * 0.35 + other * 0.5, other, clear) : sky, sharp);
            seen = 1;
        }
        light += sky * tint * seen;
    }
    light += paint * plain * 0.35 * (0.35 + 0.65 * open) * (0.75 + 0.25 * dot(n, to_eye));  // coloured parts stay readable in the shade
    light += p.colour.rgb * p.surface.z * 9 * p.look.y * lamps * saturate(p.look.z * 0.035 / pixel);  // lamps far smaller than a pixel would only sparkle
    light += inner_glow;
    return float4(all(isfinite(light)) ? clamp(light, 0, 40) : 0, 1);
}
