// Water on a windscreen and on side windows: src/sections/WetGlass.h. Three steps. The drops that src/sections/WetPane.h
// follows and the fine ones between them are drawn into a map of the water's height, in metres of the pane. The panes are
// then drawn over the finished picture and bend what is behind them: every drop is a small lens, a trail a smooth strip, a
// wiped place clear.
#include "quench/Bindings.hlsli"
#include "quench/Frame.hlsli"
#include "quench/Fog.hlsli"

cbuffer Wet : QUENCH_UNIFORM(1) {
    float4 place;   // of a pane in the maps: scale and offset of its metres to 0..1 across the atlas
    float4 room;    // its lowest corner and its size (m)
    float4 grid;    // cells of the pane across and up, cells of the atlas across, the first of them that is its own
    float4 more;    // mm of a sea on it where it stands highest, s, first drop, m of a texel of the height map
    float4x4 frame; // from where its nodes lie to the world
    float4 corners[2];
    float4 view;    // x: 1 over atlas height, y: broken sea, z: focal length in pixels, w: how much of it shows
    float4 sweep;   // m: the reach of the arm that swings the blade, where across the pane it swings from, how far a sea has run
    float4 sheet;   // nodes across and up, the first of them, how far the wind of a flight spreads the drops into a film
};

uint3 wetMix(uint3 v) { // pcg3d, Jarzynski and Olano 2020
    v = v * 1664525u + 1013904223u;
    v.x += v.y * v.z;
    v.y += v.z * v.x;
    v.z += v.x * v.y;
    v ^= v >> 16u;
    v.x += v.y * v.z;
    v.y += v.z * v.x;
    v.z += v.x * v.y;
    return v;
}
float3 wetRandom(int2 cell, uint n) { return float3(wetMix(uint3(asuint(cell), n)) & 0xffffffu) / 16777216.0; }

// The same water spread out by the wind of a flight stands lower, and the lower it stands the less it bends the view.
float wetFilm(float thins) { return lerp(1.0, 0.08, thins); }

// A cap of water that meets the glass at 40 degrees, over a foot of radius 1. q: from its middle.
float wetCap(float q) { return sqrt(max(2.4203 - q * q, 0.0)) - 1.19175; }

struct DropVaryings {
    float4 position : SV_Position;
    noperspective float2 at : TEXCOORD0;     // m from the head: along its way, across it
    nointerpolation float4 shape : TEXCOORD1; // m: its radius, its tail; what makes its outline its own, how the tail narrows
    nointerpolation float film : TEXCOORD2;   // the share of its height that the wind leaves it
};

#if defined(QUENCH_ENTRY_drop_vs)
struct Drop {
    float4 place; // m: across, up, the radius of its foot, its tail
    float4 way;   // the direction it runs in, seed, how much the tail narrows. Below 0: a piece of a stream, seed: its radius
                  // at the other end
};
StructuredBuffer<Drop> wetDrops : QUENCH_STORAGE(0);

DropVaryings drop_vs(uint vertex : SV_VertexID) {
    const Drop d = wetDrops[vertex / 6u + uint(more.z)];
    const uint corner = vertex % 6u;
    const float2 unit = float2(corner == 1u || corner == 2u || corner == 4u ? 1.0 : -1.0,
                               corner == 2u || corner == 4u || corner == 5u ? 1.0 : -1.0);
    const float wide = 1.25 * max(d.place.z, d.way.w < 0.0 ? d.way.z : 0.0) + more.w;
    const float2 at = float2(unit.x > 0.0 ? wide : -wide - d.place.w, unit.y * wide);
    const float2 p = d.place.xy + at.x * d.way.xy + at.y * float2(-d.way.y, d.way.x);
    DropVaryings o;
    const float2 uv = p * place.xy + place.zw;
    o.position = float4(uv.x * 2.0 - 1.0, 1.0 - 2.0 * uv.y, 0.5, 1.0);
    o.at = at;
    o.shape = float4(d.place.z, d.place.w, d.way.z, d.way.w);
    o.film = wetFilm(sheet.w);
    return o;
}
#endif

#if defined(QUENCH_ENTRY_drop_fs)
// mm of water and how much of the texel it covers. The larger of two that meet counts.
float2 drop_fs(DropVaryings v) : SV_Target0 {
    const float r = v.shape.x, back = max(-v.at.x, 0.0), tail = max(v.shape.y, 1e-5);
    if (v.shape.w < 0.0) { // a stream: flatter than a drop, its edges parallel
        const float wide = lerp(r, v.shape.z, smoothstep(0.0, 1.0, saturate(back / tail)));
        const float2 aside = float2(v.at.x > 0.0 ? v.at.x : max(back - tail, 0.0), v.at.y);
        const float q = length(aside) / wide;
        if (q >= 1.0) discard;
        const float packed_ = -v.shape.w - 1.0;
        const float high = lerp(floor(packed_ / 1000.0), fmod(packed_, 1000.0), saturate(back / tail)) / 500.0;
        return float2(0.62 * 1e3 * wide * wetCap(q) * high * v.film, smoothstep(1.0, 0.8, q));
    }
    // Behind the head it draws out into a strip that thins.
    const float thin = lerp(1.0, saturate(1.0 - 0.6 * saturate(back / (1.6 * r)) - 0.2 * back / tail), v.shape.w);
    const float beyond = max(back - v.shape.y, 0.0);
    float2 off = float2(v.at.x > 0.0 ? v.at.x : -beyond, v.at.y / max(thin, 0.2));
    // No drop on glass is round: its edge hangs on to one speck here and another there.
    const float round_ = atan2(off.y, off.x + 1e-6), s = 6.2832 * v.shape.z;
    const float bulge = 1.0 + v.shape.w * (0.11 * sin(2.0 * round_ + s) + 0.07 * sin(3.0 * round_ + 2.7 * s) + 0.04 * sin(5.0 * round_ + 5.1 * s));
    const float q = length(off) / (r * bulge);
    if (q >= 1.0) discard;
    // Its own weight keeps a large one flat.
    const float ends = saturate(1.0 - back / (tail + r) * v.shape.w);
    const float high = v.film * 1e3 * r * wetCap(q) * lerp(1.0, 0.45 * ends * ends, saturate(back / r) * v.shape.w);
    return float2(high / (1.0 + 0.2 * high), smoothstep(1.0, 0.86, q) * lerp(1.0, ends, saturate(back / r) * v.shape.w));
}
#endif

struct GlassVaryings {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0; // m on the pane
};
struct PaneVaryings {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;     // m on the pane, rolled out if it is bent
    float3 at : TEXCOORD1;     // in the world
    float3 across : TEXCOORD2; // the glass there, in the world
    float3 up : TEXCOORD3;
    float3 out_ : TEXCOORD4;
};

#if defined(QUENCH_ENTRY_fine_vs)
// The whole pane in the height map.
GlassVaryings fine_vs(uint vertex : SV_VertexID) {
    const float2 unit = float2(vertex == 1u || vertex == 2u || vertex == 4u ? 1.0 : 0.0, vertex == 2u || vertex == 4u || vertex == 5u ? 1.0 : 0.0);
    GlassVaryings o;
    o.uv = room.xy + unit * room.zw;
    const float2 uv = o.uv * place.xy + place.zw;
    o.position = float4(uv.x * 2.0 - 1.0, 1.0 - 2.0 * uv.y, 0.5, 1.0);
    return o;
}
#endif

#if defined(QUENCH_ENTRY_fine_fs)
Texture2D<float4> wetCells : QUENCH_TEXTURE(0);
SamplerState wetNear : QUENCH_SAMPLER(0);

// The finest drops: they stand where chance has put them and grow with the water of their cell.
float2 fine_fs(GlassVaryings v) : SV_Target0 {
    const float side = 0.0017;
    const float2 at = (v.uv - room.xy) / side;
    const int2 cell = int2(floor(at));
    const float3 h = wetRandom(cell, uint(grid.w) + 5u);
    const float2 middle = 0.28 + 0.44 * h.xy;
    const int2 of = clamp(int2((float2(cell) + middle) * side / 0.005), int2(0, 0), int2(grid.xy) - 1);
    const float beads = wetCells.Load(int3(of.x + int(grid.w), of.y, 0)).r * 1.5; // mm³ in 5 x 5 mm
    // A cubic millimetre stands on a radius of one.
    const float r = pow(max(beads * 0.1156 * (0.12 + 2.3 * h.z * h.z), 0.0), 0.33333) * 1e-3;
    if (r < 0.00012) discard;
    const float q = length(at - float2(cell) - middle) * side / min(r, 0.0008);
    if (q >= 1.0) discard;
    return float2(wetFilm(sheet.w) * 1e3 * r * wetCap(q), smoothstep(1.0, 0.7, q));
}
#endif

#if defined(QUENCH_ENTRY_pane_vs)
struct Node { // BentGlass::Node
    float4 at;     // w: across the chart
    float4 across; // w: up the chart
    float4 up;
    float4 out_;
};
StructuredBuffer<Node> wetNodes : QUENCH_STORAGE(0);

PaneVaryings pane_vs(uint vertex : SV_VertexID) {
    const uint wide = uint(sheet.x), quad = vertex / 6u, corner = vertex % 6u;
    const uint x = quad % (wide - 1u) + (corner == 1u || corner == 2u || corner == 4u ? 1u : 0u),
               y = quad / (wide - 1u) + (corner == 2u || corner == 4u || corner == 5u ? 1u : 0u);
    const Node n = wetNodes[uint(sheet.z) + y * wide + x];
    PaneVaryings o;
    o.uv = float2(n.at.w, n.across.w);
    o.at = mul(frame, float4(n.at.xyz + 0.0008 * n.out_.xyz, 1.0)).xyz;
    o.across = mul((float3x3)frame, n.across.xyz);
    o.up = mul((float3x3)frame, n.up.xyz);
    o.out_ = mul((float3x3)frame, n.out_.xyz);
    o.position = mul(quenchFrame.viewProjStable, float4(o.at, 1.0));
    o.position.z = 0.5 * o.position.w;
    return o;
}
#endif

#if defined(QUENCH_ENTRY_pane_fs)
Texture2D<float2> wetHeight : QUENCH_TEXTURE(0);
SamplerState wetSmooth : QUENCH_SAMPLER(0);
Texture2D<float4> wetState : QUENCH_TEXTURE(1);
SamplerState wetStateSmooth : QUENCH_SAMPLER(1);
Texture2D<float> wetDepth : QUENCH_TEXTURE(2);
SamplerState wetPoint : QUENCH_SAMPLER(2);
Texture2D<float4> wetBehind : QUENCH_TEXTURE(3); // the picture without this water, half its size, with all its levels
SamplerState wetBehindSmooth : QUENCH_SAMPLER(3);

float3 wetAround(float3 dir) {
    // Under a closed cover the sky has the grey of its light.
    const float3 sky = lerp(lerp(quenchFrame.skyHorizon.rgb, quenchFrame.skyZenith.rgb, sqrt(saturate(dir.y))),
                            quenchFrame.skyAmbient.rgb, saturate(quenchFrame.overcast.w));
    const float3 sea = quenchFrame.skyAmbient.rgb * float3(0.035, 0.085, 0.105);
    return lerp(sea, sky, smoothstep(-0.12, 0.10, dir.y));
}
float wetNoise(float2 p) {
    const float2 i = floor(p), f = p - i, u = f * f * (3.0 - 2.0 * f);
    const int2 c = int2(i);
    return lerp(lerp(wetRandom(c, 3u).x, wetRandom(c + int2(1, 0), 3u).x, u.x),
                lerp(wetRandom(c + int2(0, 1), 3u).x, wetRandom(c + int2(1, 1), 3u).x, u.x), u.y);
}
// Perlin's noise and its slope (Quilez, "Gradient noise derivatives"). wetNoise lies flat along the lines of its lattice, and
// water that bends the view by its slope then shows a grid.
float3 wetFold(float2 p) {
    const float2 i = floor(p), f = p - i;
    const float2 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0), du = 30.0 * f * f * (f * (f - 2.0) + 1.0);
    const int2 c = int2(i);
    const float2 a = 2.0 * wetRandom(c, 4u).xy - 1.0, b = 2.0 * wetRandom(c + int2(1, 0), 4u).xy - 1.0,
                 d = 2.0 * wetRandom(c + int2(0, 1), 4u).xy - 1.0, e = 2.0 * wetRandom(c + int2(1, 1), 4u).xy - 1.0;
    const float va = dot(a, f), vb = dot(b, f - float2(1.0, 0.0)), vd = dot(d, f - float2(0.0, 1.0)), ve = dot(e, f - 1.0);
    return float3(va + u.x * (vb - va) + u.y * (vd - va) + u.x * u.y * (va - vb - vd + ve),
                  a + u.x * (b - a) + u.y * (d - a) + u.x * u.y * (a - b - d + e) + du * (u.yx * (va - vb - vd + ve) + float2(vb, vd) - va));
}
// A sea that runs off in folds that slide down: mm of it, and how that changes by the metre. Each size of fold lies at an
// angle of its own.
float3 wetSheet(float2 p, float2 ran) {
    const float3 kinds[3] = {float3(1.0, 0.83, 1.0), float3(2.1, 1.10, 0.5), float3(4.3, 1.06, 0.25)}; // size, m/s, share
    const float2 turns[3] = {float2(0.92, 0.39), float2(0.80, -0.60), float2(0.55, 0.835)};
    float3 sum = float3(0.875, 0.0, 0.0);
    [unroll] for (uint i = 0u; i < 3u; ++i) {
        const float2 size = kinds[i].x * lerp(float2(24.0, 9.0), float2(10.0, 5.0), view.y), q = (p - kinds[i].y * ran) * size;
        const float2 r = turns[i];
        const float3 n = wetFold(float2(r.x * q.x - r.y * q.y, r.y * q.x + r.x * q.y) + 3.7 * float(i));
        const float detail = lerp(1.0, kinds[i].z, view.y);
        sum += 1.2 * kinds[i].z * detail * float3(n.x, size * float2(r.x * n.y + r.y * n.z, r.x * n.z - r.y * n.y));
    }
    return float3(max(sum.x, 0.0), sum.yz);
}

// Clamp each tap inside its own pane of the atlas, including at the centre of a split screen.
float4 wetCell(float2 of) {
    float2 at = clamp(of, 0.5, grid.xy - 0.5);
    return wetState.SampleLevel(wetStateSmooth, float2((at.x + grid.w) / grid.z, at.y * view.x), 0.0);
}

float2 wetScreen(float4 clip) { return float2(0.5 + 0.5 * clip.x / clip.w, 0.5 - 0.5 * clip.y / clip.w); }
// Whether a place on the pane's plane lies on the glass, clear of the seal.
bool wetOnPane(float2 p) {
    const float2 c[4] = {corners[0].xy, corners[0].zw, corners[1].xy, corners[1].zw};
    [unroll] for (uint i = 0u; i < 4u; ++i) {
        const float2 e = normalize(c[(i + 1u) & 3u] - c[i]), to = p - c[i];
        if (e.x * to.y - e.y * to.x < 0.004) return false;
    }
    return true;
}

// What one sees at a place of the pane, `at` in the world. pixel: m of the pane that it stands for.
float4 wetLook(float2 uv, float3 at, float3 across, float3 up, float3 out_, float pixel) {
    const float2 here = wetScreen(mul(quenchFrame.viewProjStable, float4(at, 1.0)));
    const float z = wetDepth.SampleLevel(wetPoint, here, 0.0);
    const float away = quenchViewDepth(at);
    if (z > 0.0 && quenchFrame.cameraFwd.w / z < away - 0.004) return 0.0; // the dash, a pillar, the wheel, a blade seen from ahead

    const float texel = more.w;
    const float level = max(log2(pixel / texel), 0.0), step_ = max(texel, 0.6 * pixel);
    const float2 map = uv * place.xy + place.zw, dx = float2(step_ * place.x, 0.0), dy = float2(0.0, step_ * place.y);
    const float2 water = wetHeight.SampleLevel(wetSmooth, map, level);
    float2 slope = float2(wetHeight.SampleLevel(wetSmooth, map + dx, level).x - wetHeight.SampleLevel(wetSmooth, map - dx, level).x,
                          wetHeight.SampleLevel(wetSmooth, map + dy, level).x - wetHeight.SampleLevel(wetSmooth, map - dy, level).x) /
                   (2e3 * step_);
    // Water stands no steeper on the glass than it meets it.
    slope *= min(1.0, 0.85 / max(length(slope), 1e-4));
    const float2 of = (uv - room.xy) / 0.005;
    const float4 state = wetCell(of);
    const float sea = more.x * state.a; // mm of it here
    float cover = water.y, blur = 0.0;
    // What a blade leaves is thinner than a hair and gone within a second. It lies in lines along its way.
    [branch] if (state.b > 0.02) {
        const float from = min(abs(uv.x - sweep.y), 0.95 * sweep.x), along = uv.y - sqrt(sweep.x * sweep.x - from * from);
        const float line_ = (wetNoise(float2(uv.x * 7.0, along * 230.0)) - 0.5) * (1.0 - smoothstep(0.02, 0.30, sea));
        slope.y += 0.05 * line_ * state.b * saturate(1.0 - cover);
        cover = max(cover, 0.5 * state.b * saturate(0.3 + 1.4 * line_));
        blur = 0.008 * state.b;
    }
    // A sea on the glass bends all of the view and runs off in folds. A blade takes it away.
    [branch] if (sea > 0.004) {
        const float high = min(sea, 1.5);
        const float3 folds = wetSheet(uv, sweep.zw);
        [branch] if (view.y > 0.0) {
            // The strongest bend travels with the actual lip. Thickness in mm across two 5 mm cells.
            const float2 dx_ = float2(1.0, 0.0), dy_ = float2(0.0, 1.0);
            const float2 lip = float2(wetCell(of + dx_).a - wetCell(of - dx_).a,
                                      wetCell(of + dy_).a - wetCell(of - dy_).a) * (0.1 * more.x);
            slope += lip * min(1.0, 0.15 / max(length(lip), 1e-4)) + folds.yz * (1.7e-3 * high);
            cover = max(cover, smoothstep(0.0, 0.12, high * (0.6 + 0.4 * folds.x)));
            blur += 0.002 * saturate(high);
        } else {
            slope += folds.yz * (1.9e-3 * high);
            cover = max(cover, smoothstep(0.0, 0.25, high * folds.x));
            blur += 0.02 * saturate(high);
        }
    }
    const float a = saturate(cover) * view.w;
    if (a < 0.004) return 0.0;

    const float3 ray = normalize(at - quenchFrame.cameraPos.xyz);
    const bool within = dot(ray, out_) > 0.0; // seen from the cabin
    // From outside at a shallow angle the near folds hide the far ones, as on the hull (foldsSeen in BoatWater.hlsli).
    // Without that the glass broke up into black and white lines.
    if (!within) slope *= lerp(0.08, 1.0, smoothstep(0.10, 0.60, -dot(ray, out_)));
    const float3 normal = normalize(out_ - slope.x * across - slope.y * up);
    float3 through;
    bool turned = false;
    if (within) {
        const float3 wet = refract(ray, -out_, 0.7519);
        through = refract(wet, -normal, 1.33);
        if (dot(through, through) < 0.5) through = reflect(wet, -normal), turned = true;
    } else {
        const float3 wet = refract(ray, dot(ray, normal) < 0.0 ? normal : out_, 0.7519);
        through = refract(wet, out_, 1.33);
        if (dot(through, through) < 0.5) through = reflect(wet, out_), turned = true;
    }
    float2 to = here;
    float lost = 0.0;
    bool found = false;
    // The blade and its arm are so close behind the glass that a drop hardly moves them.
    if (within && z > 0.0 && quenchFrame.cameraFwd.w / z < away + 0.07) found = turned;
    [branch] if (within && !turned) {
        [loop] for (int n = 0; n < 3 && !found; ++n) {
            const float3 p = at + through * (0.010 + 0.016 * float(n));
            const float2 tries = wetScreen(mul(quenchFrame.viewProjStable, float4(p, 1.0)));
            const float there = wetDepth.SampleLevel(wetPoint, saturate(tries), 0.0);
            const float deep = there > 0.0 ? quenchFrame.cameraFwd.w / there : 1e6;
            if (deep > away - 0.012 && deep < quenchViewDepth(p) + 0.012) to = tries, found = true;
        }
    }
    // Seen from outside, the cabin begins an arm's length behind the glass. The bay from the wheel is far away, the seats are
    // not: taken as far, each drop showed splinters of a place metres beside it.
    [branch] if (!within && !turned && z > 0.0) {
        float deep = quenchFrame.cameraFwd.w / z;
        [loop] for (int k = 0; k < 3; ++k) {
            const float3 p = at + through * (max(deep - away, 0.0) / max(dot(through, quenchFrame.cameraFwd.xyz), 0.25));
            const float2 tries = wetScreen(mul(quenchFrame.viewProjStable, float4(p, 1.0)));
            if (any(abs(tries - 0.5) >= 0.5)) break;
            const float there = wetDepth.SampleLevel(wetPoint, tries, 0.0);
            const float next = there > 0.0 ? quenchFrame.cameraFwd.w / there : 1e3;
            if (next < away - 0.004) break; // the roof or a blade ahead of the pane
            to = tries, found = true;
            deep = next;
        }
    }
    // Everything else is far away. What the frame of the pane hides, or the edge of the picture, is not behind the glass:
    // the view next to it stands for that.
    [branch] if (!found) {
        const float4 clip = mul(quenchFrame.viewProjStable, float4(through, 0.0));
        const float2 aim = clip.w > 0.05 ? wetScreen(clip) : here;
        lost = clip.w > 0.05 ? 0.0 : 1.0;
        const float height = dot(at - quenchFrame.cameraPos.xyz, out_);
        [loop] for (int i = 0; i < 4; ++i) {
            const float2 tries = lerp(aim, here, 0.25 * float(i));
            const float3 look = normalize(lerp(through, ray, 0.25 * float(i)));
            const float there = wetDepth.SampleLevel(wetPoint, saturate(tries), 0.0);
            const float deep = there > 0.0 ? quenchFrame.cameraFwd.w / there : 1e6;
            bool good = all(abs(tries - 0.5) < 0.5);
            if (within) {
                const float3 p = look * (height / max(dot(look, out_), 1e-3)) - (at - quenchFrame.cameraPos.xyz);
                good = good && deep > away + 0.10 && wetOnPane(uv + float2(dot(p, across), dot(p, up)));
            }
            if (good) {
                to = tries;
                break;
            }
            lost = 0.25 * float(i + 1);
        }
    }
    // A pixel takes in as much of the view as the water bends within it.
    const float bends = saturate(length(slope) * 3.0) * min(0.16 * pixel / 0.002, 0.30) + blur;
    const float3 sun = quenchFrame.sunColor.rgb * (quenchFrame.sunDir.w * (1.0 - quenchFrame.overcast.w) / QUENCH_PI);
    const float3 white = quenchFrame.sunColor.rgb * (quenchFrame.sunDir.w / QUENCH_PI) + quenchFrame.skyAmbient.rgb;
    // What stands right behind the glass stays sharp: over a few millimetres the bend spreads it by less than a pixel.
    const float spread = found && within ? 0.0 : bends * view.z;
    float3 lit = min(wetBehind.SampleLevel(wetBehindSmooth, saturate(to), log2(max(spread, 1.0)) - 1.0).rgb, 6.0 * white);
    lit = lerp(lit, max(wetAround(through), 0.6 * lit), 0.25 * lost);
    if (turned) lit *= 0.88;
    else lit += sun * (7.0 * pow(saturate(dot(through, quenchFrame.sunDir.xyz)), 700.0));
    return float4(lit, 1.0) * a;
}

// Drops are often smaller than a pixel and bend the view by many of them, so each pixel looks four times.
float4 pane_fs(PaneVaryings v) : SV_Target0 {
    const float2 dx = ddx(v.uv), dy = ddy(v.uv);
    const float pixel = max(length(dx), length(dy));
    const float2 of = (v.uv - room.xy) / 0.005;
    const float smear = wetCell(of).b;
    if (more.x <= 0.004 && smear <= 0.02 &&
        wetHeight.SampleLevel(wetSmooth, v.uv * place.xy + place.zw, max(log2(pixel / more.w), 0.0) + 1.5).y < 0.002)
        discard;
    const float3 across = normalize(v.across), up = normalize(v.up), out_ = normalize(v.out_);
    float4 sum = 0.0;
    [unroll] for (uint i = 0u; i < 4u; ++i) {
        const float2 off = float2(i == 0u ? -0.125 : i == 1u ? 0.375 : i == 2u ? 0.125 : -0.375, i == 0u ? -0.375 : i == 1u ? -0.125 : i == 2u ? 0.375 : 0.125);
        const float2 by = off.x * dx + off.y * dy;
        sum += wetLook(v.uv + by, v.at + by.x * across + by.y * up, across, up, out_, 0.5 * pixel);
    }
    return 0.25 * sum;
}
#endif
