// The drops of the water that comes over the bow: src/sections/BowWater.h. One draw a puff, six vertices a drop. Where a
// drop is follows from its number alone: it left the stem at one moment of the puff's 25 ms, with a speed and a size of
// its own. The air slows it to the wind, a small one sooner than a large one.
// Drawn onto the smoothed picture and hidden by the scene's depth.
#include "quench/Bindings.hlsli"
#include "quench/Frame.hlsli"
#include "quench/Fog.hlsli"

struct BowVaryings {
    float4 position : SV_Position;
    noperspective float2 at : TEXCOORD0;      // pixels from the drop's middle: along its way, across it
    nointerpolation float4 shape : TEXCOORD1; // pixels: half its streak, its radius, its soft edge; its cover
    nointerpolation float4 where : TEXCOORD2; // xyz: world, w: view depth (m)
    nointerpolation float4 along : TEXCOORD3; // the way on the screen (y up), 1 / the size of the picture
    nointerpolation float4 kind : TEXCOORD4;  // 1: fine mist, 0: a drop; what makes its outline its own; what it throws on
                                              // of the sun, a white surface being 1; how milky the water still is there
};

#if defined(QUENCH_ENTRY_bow_vs)
cbuffer Bow : QUENCH_UNIFORM(1) {
    float4 toHull[3]; // rows: world to the frame of her waterline
    float4 way;       // m/s, of the hull, w: 1 for a puff of tens of litres
    float4 eye;       // m/s, of the lens, w: s of its way that a drop is drawn out along
    float4 wind;      // m/s, w: height of the picture in pixels
    float4 hull;      // half her beam, her stem ahead of the middle, the height of her bow, half the width of the house (0: none)
    float4 house;     // the foot of the glass (y, z), how far its top stands behind it, its top (y)
    float4 view;      // size of the picture in pixels, the end of the house (z), s that a puff stands for
    float4 root;      // on her middle line at the water, w: age (s)
    float4 ahead;     // unit, level, w: m/s of the fastest water
    float4 carry;     // m/s, of the hull at that moment, w: seed
    float4 place;     // 1 to starboard, 1 at the stem to 0 amidships, m of her length that this puff left from,
                      // how much larger the drops are, where one has to stand for several
    float4 entry;     // optional fine entry: stem at the waterline, lean, half beam there and flare
    float4 fullness;  // change of the section with height and distance along the hull
    float4 nose;      // curvature of the run and rounding at the stem
    float4 bridge;    // open bridge: half width, foot (y, z) and top of the deflector
    float4 curve;     // deflector rake, sweep, back of console and quadratic flare of the bow
    float4 gate;      // half the width of an opening in the glass, from its foot up
};

uint3 bowMix(uint3 v) { // pcg3d, Jarzynski and Olano 2020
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
float3 bowRandom(uint a, uint b) { return float3(bowMix(uint3(a, uint(carry.w), b)) & 0xffffffu) / 16777216.0; }

float3 toBoat(float3 world) {
    const float4 p = float4(world, 1.0);
    return float3(dot(toHull[0], p), dot(toHull[1], p), dot(toHull[2], p));
}

// Her stem leans forward and her sides flare out: at the water she is shorter and narrower than at the deck. Fitted to
// slices of the models of Squall 33 and Bowrider.
float bowLean(float y) {
    const float under = 1.0 - saturate(y / hull.z);
    return 0.75 * hull.z * under * under;
}
float bowFlare(float y) { return lerp(0.72, 1.0, saturate(2.0 * y / hull.z)); }
// Pilot's forefoot is fine and her stem is nearly straight. Fit the
// breadth to horizontal sections of the four Saltwind shells. Keep the
// tangent level amidships. The last part below the waterline is estimated.
float fineStem(float y) { return min(hull.y, entry.x + y * entry.y); }
float fineBreadth(float z, float y) {
    const float h = clamp(y, 0.0, 1.5);
    const float run = max(fineStem(y), 0.1);
    const float t = saturate(1.0 + z / run);
    const float v = 1.0 - t;
    const float shape = (fullness.x + fullness.y * h) + curve.w * h * h * v +
                        t * ((fullness.z + fullness.w * h) + t * (nose.x + nose.y * h));
    const float beam = min(hull.x, max(0.0, entry.z + entry.w * h + 2.1 * min(0.0, y)));
    // The horizontal section rounds off over the first 40 mm. Blend
    // the return into the flare over a longer run nearer the deck.
    const float dz = t * run;
    const float blend = saturate(1.0 - dz / max(0.01, 1.4 * h - 0.5));
    const float tip = nose.z * max(0.0, h - nose.w) * sqrt(saturate(dz / 0.04)) * blend * blend;
    return beam * t * (2.0 - t + v * v * shape) + tip;
}
// Half her width at a station and a height, from the stem aft. The water starts outside it.
float bowWidth(float z, float y) {
    if (entry.x > 0.0) return fineBreadth(z, y);
    const float s = saturate((z + hull.y - bowLean(y)) / (0.75 * hull.y));
    return hull.x * bowFlare(y) * sqrt(max(s * (2.0 - s), 0.0));
}

// Is this place in the frame of the hull taken by her or sheltered by her glass? spare: m that count as hers outside her side.
bool bowTaken(float3 p, float spare) {
    if (abs(p.z) < hull.y && p.y < hull.z && p.y > -0.6 && abs(p.x) < bowWidth(p.z, p.y) + spare) return true;
    if (hull.w <= 0.0) return false;
    const float up = (p.y - house.x) / max(house.w - house.x, 0.05);
    // What flies through an open gate spreads a little behind it.
    if (gate.x > 0.0 && up > 0.0 && abs(p.x) < gate.x + 0.25 * max(p.z - house.y, 0.0)) return false;
    return up < 1.0 && p.y > 0.0 && abs(p.x) < hull.w && p.z > house.y + house.z * max(up, 0.0) && p.z < view.z;
}

// A fast drop can cross the whole upper console between two samples.
// Intersect the segment with the swept screen. A drop that passes over
// the rail can fall behind it, as the bridge has no roof.
bool bridgeHit(float3 a, float3 b) {
    if (min(a.y, b.y) > bridge.w || max(a.y, b.y) < house.w ||
        min(a.z, b.z) > curve.z || max(a.z, b.z) < bridge.z) return false;
    const float2 x = clamp(float2(a.x, b.x) / max(bridge.x, 0.001), -1.0, 1.0);
    const float2 up = saturate((float2(a.y, b.y) - bridge.y) / max(bridge.w - bridge.y, 0.001));
    const float2 d = float2(a.z, b.z) - (bridge.z + curve.x * up + curve.y * x * x);
    if (d.y < 0.0) return false;
    const float3 hit = d.x < 0.0 ? lerp(a, b, -d.x / max(d.y - d.x, 0.00001)) : b;
    return abs(hit.x) <= bridge.x && hit.y >= house.w && hit.y <= bridge.w && hit.z <= curve.z;
}

BowVaryings bow_vs(uint vertex : SV_VertexID) {
    BowVaryings o;
    o.position = float4(2.0, 2.0, 2.0, 1.0); // nowhere
    o.at = 0.0;
    o.shape = 0.0;
    o.where = 0.0;
    o.along = float4(1.0, 0.0, 1.0, 1.0);
    o.kind = 0.0;
    const uint drop = vertex / 6u, corner = vertex % 6u;
    // Three of four fly in strands, the way a sheet of water tears: one behind the other, on one path.
    const uint strand = drop % 4u == 3u ? drop + 70000u : drop / 18u;
    const float3 a = bowRandom(strand, 1u), b = bowRandom(strand, 2u), c = bowRandom(drop, 3u), d = bowRandom(drop, 4u),
                 e = bowRandom(drop, 5u), f = bowRandom(strand, 6u);
    const float age = root.w - view.w * a.x + 0.012 * (c.x - 0.5);
    if (age <= 0.0) return o;

    // The stem throws it ahead and up, her side abeam and lower. Half of what the bow meets goes
    // up all along the curve of her bow, from one side round the stem to the other, and she runs into it.
    const float bow = place.y, side = place.x;
    const bool over = f.x < 0.52 * smoothstep(0.55, 1.0, bow);
    const float round = 2.0 * f.z - 1.0; // -1 to port, 0 at the stem
    const float turn = over ? 1.5708 - side * (1.05 * round + 0.7 * (b.x - 0.5) + 0.08 * (d.x - 0.5)) : lerp(lerp(-0.25, 0.45, b.x), lerp(-0.15, 1.80, b.x), bow) + 0.05 * (d.x - 0.5);
    const float climb = over ? lerp(0.80, 1.50, b.y) + 0.06 * (c.y - 0.5) : lerp(lerp(0.30, 1.02, b.y), lerp(0.55, 1.50, sqrt(b.y)), bow) + 0.05 * (c.y - 0.5);
    const float speed = ahead.w * sqrt(lerp(0.03, 1.35, lerp(b.z * b.z * b.z, b.z, bow))) * (1.0 + 0.5 * (c.z - 0.5)) * lerp(0.8, 1.0, bow);
    const float3 right = float3(-ahead.z, 0.0, ahead.x);
    const float3 level = right * (side * cos(turn)) + ahead.xyz * sin(turn);
    // A blunt bow pushes most of it along for a while, so it stands before her until she has run into it.
    const float taken = over ? lerp(0.70, 0.98, a.y) - 0.18 * round * round + 0.06 * (d.y - 0.5) : lerp(lerp(0.35, 0.75, a.y), lerp(0.55, 0.97, a.y), bow) + 0.05 * (d.y - 0.5);
    float3 start = root.xyz + (over ? 0.0 : ahead.xyz * (place.z * (a.z - 0.5))) + float3(0.05, 0.03, 0.05) * (d - 0.5);
    const float3 stem = toBoat(start + way.xyz * age);
    // It climbs along her flare first, to the deck at most, and pays for that with its speed. Abeam most of it leaves her
    // low down, so that the sheet hangs together with the sea.
    const float rise = clamp(hull.z + 0.04 - stem.y, 0.0, 0.6 * speed * speed / 19.62) *
                       (over ? a.x * 0.6 + d.z * 0.4 : d.z * d.z);
    const float high = stem.y + rise;
    if (entry.x > 0.0) {
        // Work in the three axes of the moving hull, including the heel.
        // Choose a point along the stem, then use the same breadth as the
        // contact test. The pusher pad projects 10 cm ahead of the shell.
        const float reach = fineStem(high);
        const float z = over ? -reach * sqrt(1.0 - 0.80 * abs(round)) : max(-reach, stem.z);
        const float x = (over ? sign(round) : side) * fineBreadth(z, high);
        const float pad = (hull.y + 0.10 + z) * smoothstep(1.30, 1.32, high) * (1.0 - smoothstep(0.23, 0.35, abs(x)));
        start += toHull[0].xyz * (x - stem.x) + toHull[1].xyz * rise + toHull[2].xyz * (z - pad - stem.z);
    } else if (over) {
        const float across = 0.85 * round, aft = bowLean(high) + 0.75 * hull.y * (1.0 - sqrt(1.0 - across * across));
        start += ahead.xyz * (stem.z + hull.y - aft + 0.03 * f.y) + right * (across * hull.x * bowFlare(high));
    } else
        start += right * (side * bowWidth(stem.z, high));
    if (entry.x <= 0.0) start.y += rise;
    const float left_ = sqrt(max(speed * speed - 19.62 * rise, 0.0));
    const float3 first = left_ * (level * (cos(climb) * (over ? 0.7 : 1.0)) + float3(0.0, sin(climb), 0.0)) + carry.xyz * taken;

    // From one millimetre to six, most of them small: the air tears a larger one apart. Clots that have not torn yet are up to
    // twice that. How fast one falls in still air gives its drag.
    const float heavy = way.w;
    // In the froth of a heavy blow no clear lump shows: larger ones looked like glass beads with a rim.
    const float clot = e.y > 0.965 ? smoothstep(0.7, 0.1, age) * e.z * (1.0 - 0.6 * heavy) : 0.0;
    const float size = 0.0011 + 0.0050 * pow(e.x, 8.0) + 0.0075 * clot * place.w;
    // One of twelve stands for the thousands that are too fine to see. The air stops them almost at once.
    const bool mist = drop % 12u == 5u;
    const float sinks = mist ? 1.6 : 9.5 * (1.0 - exp(-size / 0.0018)) + 0.3, drag = 9.81 / sinks;
    const float left = exp(-drag * age), gone = (1.0 - left) / drag;
    const float3 fall = float3(0.0, -sinks, 0.0);
    const float3 at = start + wind.xyz * age + (first - wind.xyz) * gone + fall * (age - gone);
    if (at.y < root.y - 1.5) return o; // long back in the sea, whose depth hides what is under it

    // On its way here: did it meet her deck or her glass?
    const float3x3 turned = float3x3(toHull[0].xyz, toHull[1].xyz, toHull[2].xyz);
    float3 previous = toBoat(start + way.xyz * age);
    [loop] for (int i = 1; i <= 10; ++i) {
        const float t = 0.03 + (age - 0.03) * float(i) / 10.0, g = (1.0 - exp(-drag * t)) / drag;
        const float3 p = start + wind.xyz * t + (first - wind.xyz) * g + fall * (t - g);
        // What has just left her side is still close to it. Later nothing may be, or it shows in her cabin.
        const float3 local = toBoat(p + way.xyz * (age - t));
        if (bowTaken(local, lerp(-0.05, 0.12, smoothstep(0.05, 0.15, t)))) return o;
        if (bridge.x > 0.0 && bridgeHit(previous, local)) return o;
        previous = local;
    }

    const float3 now = wind.xyz * (1.0 - left) + first * left + fall * (1.0 - left);
    const float4 head = mul(quenchFrame.viewProj, float4(at, 1.0));
    const float4 tail = mul(quenchFrame.viewProj, float4(at - (now - eye.xyz) * eye.w, 1.0));
    if (head.w < 0.12 || tail.w < 0.08) return o;
    const float2 half_ = 0.5 * view.xy;
    const float2 p = head.xy / head.w * half_, q = tail.xy / tail.w * half_;
    float2 along = p - q;
    const float streak = length(along);
    along = streak > 1e-3 ? along / streak : float2(1.0, 0.0);
    // Pixels of a metre at that distance. Water that has just left the bow still hangs together, so it looks larger.
    const float scale = half_.y * length(float3(quenchFrame.viewProj[1].xyz)) / head.w;
    // Far ahead on a large boat a single drop is finer than a pixel. One stands for several there.
    const float several = lerp(1.0, 1.15, smoothstep(3.0, 9.0, head.w));
    const float radius = mist ? min((0.05 + 0.10 * e.x) * (1.0 + 3.0 * age) * scale, 120.0) : 0.5 * size * (1.0 + 1.1 * smoothstep(0.22, 0.02, age)) * scale * several;
    // An eye that looks out over the sea sees what is near it out of focus.
    const float soft = mist ? 0.0 : 0.5 * 0.0022 * scale + 0.30;
    // The shown radius covers half a pixel at least. What it is short of that, or is spread over, it is fainter.
    const float shown = max(radius, 0.60), wide = shown + soft;
    const float spread = sqrt(min(radius / shown, 1.0)) * (radius + 0.25) / (radius + 0.25 + 0.6 * soft);
    // A streak: the drop is at each place of its way for a part of the time only.
    const float dwells = (2.0 * radius + 1.2) / (2.0 * radius + 1.2 + streak);
    const float cover = saturate(1.8 * spread) * pow(dwells, 0.5) * smoothstep(0.12, 0.45, head.w) * smoothstep(0.0, 0.05, age) *
                        lerp(1.0, 0.85 * smoothstep(1.0, 0.25, age), smoothstep(4.0, 9.0, head.w)); // no lone dots late and far off
    // Fast water flies alone and has no mist around it.
    // From some way off the fine water is all that holds the drops together.
    const float faint = lerp(0.08, 0.17, smoothstep(0.30, 0.06, age)) * lerp(1.0, 2.2, smoothstep(4.0, 10.0, head.w)) * smoothstep(1.0, 0.25, b.z) * smoothstep(0.35, 1.3, head.w) * smoothstep(0.0, 0.04, age) * smoothstep(1.3, 0.3, age) * (1.0 + 2.0 * heavy);
    if ((mist ? faint : cover) < 0.01) return o;
    const float2 unit = float2(corner == 1u || corner == 2u || corner == 4u ? 1.0 : -1.0,
                               corner == 2u || corner == 4u || corner == 5u ? 1.0 : -1.0);
    const float room = mist ? wide : 1.35 * wide + 1.0; // for what bulges
    const float2 out_ = unit * float2(0.5 * streak + room, room);
    const float2 middle = 0.5 * (p + q);
    const float2 pixel = middle + out_.x * along + out_.y * float2(-along.y, along.x);
    o.position = float4(pixel / half_ * head.w, 0.5 * head.w, head.w);
    o.at = out_;
    o.shape = float4(0.5 * streak, shown, soft, mist ? faint : cover);
    // A ball of water bends the sun ahead, by 83 degrees at most. So it glows between the eye and the sun, up to four times as
    // bright as a white surface, and shows a glint elsewhere. Fitted to the paths of rays through it. It trembles as it flies,
    // so that few glints are strong.
    const float facing = dot(normalize(at - quenchFrame.cameraPos.xyz), quenchFrame.sunDir.xyz);
    const float glint = 0.35 + 2.6 * pow(frac(c.x * 7.13 + d.y), 5.0);
    const float glow = (3.85 * exp(-8.5 * (1.0 - facing)) + 0.05) * glint;
    // Where the water has just torn off the bow it is full of air: a froth of the finest drops, white as a breaking crest, in
    // some strands more than in others. It clears as it parts. A drop that one can make out is clear from the start: painted
    // white, they flew over the bow of Jet 190 like flakes of paint.
    const float torn = frac(5.7 * f.y + 3.1 * a.y), young = smoothstep(0.22 + 0.55 * heavy, 0.03 + 0.12 * heavy, age);
    const float milky = mist ? lerp(0.20, 0.75, young)
                             : 0.01 + lerp(0.30, 0.90, torn) * young * smoothstep(0.0036 + 0.0015 * heavy, 0.0014 + 0.0006 * heavy, size) * smoothstep(0.8, 2.0, head.w);
    o.kind = float4(mist ? 1.0 : 0.0, 6.2832 * d.x, glow, milky);
    o.where = float4(at, head.w);
    o.along = float4(along, 1.0 / view.xy);
    return o;
}
#endif

#if defined(QUENCH_ENTRY_bow_fs)
Texture2D<float> bowDepth : QUENCH_TEXTURE(0);
SamplerState bowPoint : QUENCH_SAMPLER(0);
Texture2D<float4> bowBehind : QUENCH_TEXTURE(1); // the picture without the drops, half its size, with all its levels
SamplerState bowLinear : QUENCH_SAMPLER(1);

// What stands around a drop: the sky over the horizon, the sea under it.
float3 bowAround(float3 dir) {
    const float3 sky = lerp(quenchFrame.skyHorizon.rgb, quenchFrame.skyZenith.rgb, sqrt(saturate(dir.y)));
    const float3 sea = quenchFrame.skyAmbient.rgb * float3(0.035, 0.085, 0.105);
    return lerp(sea, sky, smoothstep(-0.12, 0.10, dir.y));
}

float4 bow_fs(BowVaryings v) : SV_Target0 {
    // The scene in front of it. Its depth may be smaller than the picture.
    const float z = bowDepth.SampleLevel(bowPoint, v.position.xy * v.along.zw, 0.0);
    const float scene = z > 0.0 ? quenchFrame.cameraFwd.w / z : 1e9;
    const float seen = saturate((scene - v.where.w) / 0.03 + 1.0);
    const float2 off = float2(v.at.x * v.shape.y / (v.shape.x + v.shape.y), v.at.y);
    // The two ends of a streak are lit for a shorter time than its middle.
    const float ran = saturate(abs(v.at.x) / (v.shape.x + v.shape.y + 0.5));
    const float whole = lerp(1.0, 1.0 - ran * ran, saturate(v.shape.x / (v.shape.y + 0.5)));
    // Torn water is not round: a drop that covers some pixels bulges here and there.
    const float round_ = atan2(off.y, off.x), big = (1.0 - v.kind.x) * smoothstep(1.2, 3.0, v.shape.y);
    const float bulge = 1.0 + big * (0.20 * sin(2.0 * round_ + v.kind.y) + 0.13 * sin(3.0 * round_ + 2.3 * v.kind.y));
    const float r = length(off) / bulge, edge = v.shape.y + 0.5 * v.shape.z;
    float cloud = saturate(1.0 - r * r / (v.shape.y * v.shape.y));
    if (v.kind.x > 0.5) { // torn, so that no round edge shows
        const float2 q = off / v.shape.y * 2.4 + v.kind.y * float2(7.3, 3.1);
        cloud *= saturate(0.55 + 0.45 * (sin(q.x + 1.7 * sin(1.3 * q.y)) + sin(1.9 * q.y + 1.4 * sin(1.7 * q.x))));
    }
    const float body = v.kind.x > 0.5 ? cloud * cloud : 1.0 - smoothstep(edge - 0.5 * v.shape.z - 0.5, edge + 0.5 * v.shape.z + 0.5, r);
    const float a = body * v.shape.w * seen * whole;
    if (a < 0.004) discard;

    const float3 view = normalize(v.where.xyz - quenchFrame.cameraPos.xyz), L = quenchFrame.sunDir.xyz;
    const float3 sun = quenchFrame.sunColor.rgb * (quenchFrame.sunDir.w * (1.0 - quenchFrame.overcast.w) / QUENCH_PI);
    // What many drops one behind the other make of the light: the white of the foam on the waves. Clouds take the glints away,
    // but white water still has the light that comes through them (estimated beside that foam).
    const float3 daylight = quenchFrame.sunColor.rgb * (quenchFrame.sunDir.w * lerp(0.8, 0.45, quenchFrame.overcast.w) / QUENCH_PI);
    const float3 white = float3(0.92, 0.95, 0.96) * (daylight + quenchFrame.skyAmbient.rgb);
    // Water is clear: a drop shows what is behind it, upside down. A small one shows the mean of what is within a few
    // degrees of it, one that covers some pixels a picture, darker or lighter at the rim, where it bends the view furthest.
    const float lens = (1.0 - v.kind.x) * smoothstep(1.2, 4.0, v.shape.y) * (1.0 - smoothstep(0.7, 2.5, v.shape.z / v.shape.y));
    const float focal = 0.5 / v.along.w * length(quenchFrame.viewProj[1].xyz); // pixels
    const float2 middle = v.position.xy * v.along.zw;
    const float3 cap = 4.0 * white; // the sun itself is not in the picture's levels
    const float3 mean = min(bowBehind.SampleLevel(bowLinear, middle, log2(0.10 * focal) - 1.0).rgb, cap);
    float3 lit = 0.93 * mean + 0.07 * bowAround(reflect(view, float3(0.0, 1.0, 0.0))) + sun * v.kind.z;
    [branch] if (lens > 0.0) {
        const float2 n2 = off / max(v.shape.y, 0.5);
        float2 n = n2.x * v.along.xy + n2.y * float2(-v.along.y, v.along.x);
        const float b = min(length(n), 0.995);
        n = b > 1e-3 ? n / length(n) : float2(0.0, 1.0);
        const float3 fwd = quenchFrame.cameraFwd.xyz, right = normalize(cross(fwd, float3(0.0, 1.0, 0.0))),
                     up = cross(right, fwd), aside = n.x * right + n.y * up;
        const float bend = 2.0 * (asin(b) - asin(0.75 * b)); // Snell, in and out
        const float3 through = normalize(view * cos(bend) - aside * sin(bend));
        const float2 to = middle + float2(-n.x, n.y) * (tan(min(bend, 1.2)) * focal * v.along.zw);
        const float2 beyond = max(abs(to - 0.5) - 0.5, 0.0);
        const float level = log2(max(focal * (0.5 + 1.2 * b * b) / v.shape.y, 1.0)) - 1.0;
        const float3 seenThrough = lerp(min(bowBehind.SampleLevel(bowLinear, saturate(to), level).rgb, cap), bowAround(through),
                                        saturate(5.0 * max(beyond.x, beyond.y)));
        const float3 normal = normalize(-view * sqrt(1.0 - b * b) + aside * b);
        const float3 back = reflect(view, normal);
        const float fresnel = 0.02 + 0.98 * pow(1.0 - sqrt(1.0 - b * b), 5.0);
        const float spark = pow(saturate(dot(back, L)), 260.0) * 26.0 + pow(saturate(dot(through, L)), 60.0) * 9.0;
        lit = lerp(lit, lerp(seenThrough, bowAround(back), fresnel) + sun * spark, lens);
    }
    lit = lerp(lit, white, v.kind.w);
    const float4 fog = fogAt(v.where.xyz, quenchFrame.cameraPos.xyz);
    return float4(lerp(lit, fog.rgb, fog.a), 1.0) * a;
}
#endif
