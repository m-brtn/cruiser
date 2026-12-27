// The streams of aerated water behind nozzles and propellers. Each is one volume around a bent centreline, marched
// in local radii: src/sections/WashPlume.h fits the centreline, the age of the water along it and its air from the
// outlet's recorded path. Two draws share it.
// For a lens in the water a stream is a transparent surface (surface_vs, surface_fs) that brings the water between
// itself and the lens along. For a lens in the air all streams are marched together before the sea is drawn (dry_vs,
// dry_fs) and leave a colour and a depth: the sea then bends and absorbs what lies under it, and its waves bare or
// cover the rest.
//
// The wet instance: model = the chord's frame from the outlet to the far end (x, y: across, scaled by the tube's
// bound; z: the chord), color = PlumeStream::bend, custom = outlet radius, opening, closing length, march steps.
// Its material: params[0] = clock, params[1] = air, params[2] = swirl, rotor's angle, tip vortices, more.x,
// params[3] = the water's surface at the lens (height, slopes along x and z) and level.w, baseColor = the water's
// absorption and level.x, emissive = its scattering, surface.xy = level.yz.
#include "quench/Surface.hlsli"

struct PlumeStream { // WashPlume::Stream
    float4 origin;   // the outlet, length of the chord
    float4 along;    // unit chord, outlet radius
    float4 right;    // unit, opening
    float4 bend;     // the centreline off the chord: t (1 - t) (A + B t), right A, up A, right B, up B
    float4 clock;    // the pattern's phase, the water's age along the chord (a cubic without a constant)
    float4 air;      // entrained air at four knots
    float4 level;    // height of the water's surface at the knots
    float4 look;     // closing length, swirl, tip vortices, the rotor's angle
    float4 more;     // m over which the pattern stops sliding against the water (0: it does not), m that the water
                     // flies before it strikes the surface, the least cells on a local radius: those of a pattern drawn
                     // out along the stream, how much lower than thick its foam stands over the water
    float4 band;     // x: how much finer the pattern is across, y: how much its breadth swells and shrinks along the
                     // way, z: share spread into a surface sheet behind a dry transom, w: how far under that sheet
                     // the screw turns (m)
};

struct PlumeVaryings {
    float4 position : SV_Position;
    float3 world : TEXCOORD0;
    nointerpolation float4 origin : TEXCOORD1;
    nointerpolation float4 along : TEXCOORD2;
    nointerpolation float4 right : TEXCOORD3;
    nointerpolation float4 bend : TEXCOORD4;
    nointerpolation float4 shape : TEXCOORD5; // closing length, steps, slab (0: tube), radius of the slabs
};

// WashPlume's constants of the same names.
static const float kSkin = 1.3;
static const float kRate = 11.0;
static const float kCell = 0.85;
static const float kReach = 1.2; // of the mean radius: where a ray starts to look for billows
static const float kSlab = 1.1;  // of the local radius: how deep the first slab is for a lens inside a stream
static const float kRise = 7.0;  // of the screw's depth under its sheet: the way on which the stream comes up

float plumeRadius(float x, float r0, float opening, float limit) {
    x = max(x, 0.0);
    return r0 + opening * x / (1.0 + x / limit);
}

float2 plumeBend(float t, float4 bend) { return t * (1.0 - t) * (bend.xy + bend.zw * t); }

#if defined(QUENCH_ENTRY_surface_vs)
StructuredBuffer<InstanceData> quenchInstances : QUENCH_STORAGE(0);
cbuffer QuenchDrawBlock : QUENCH_UNIFORM(1) {
    DrawUniforms quenchDraw;
};

// Vertex color.x: 0: a point of the tube (across in tube radii, along the chord), 1, 2: a corner of a view-aligned
// slab for a lens inside the tube, each tested against the depth at its own start, 9: a patch of the ribbon with
// the pattern's motion, for the engine's velocity pass only.
PlumeVaryings surface_vs(QuenchVertexIn v, uint instance : SV_InstanceID) {
    const InstanceData inst = quenchInstances[uint(quenchDraw.info.x) + instance];
    PlumeVaryings o = (PlumeVaryings)0;
    o.position = float4(0.0, 0.0, -1.0, 1.0);
    const float part = v.color.x;
    if (part > 8.5) return o;

    const float3 origin = mul(inst.model, float4(0.0, 0.0, 0.0, 1.0)).xyz;
    const float3 chord = mul(inst.model, float4(0.0, 0.0, 1.0, 0.0)).xyz;
    const float len = length(chord);
    const float3 along = chord / len;
    const float3 right = normalize(mul(inst.model, float4(1.0, 0.0, 0.0, 0.0)).xyz);
    const float3 up = cross(along, right);
    const float r0 = inst.custom.x, opening = inst.custom.y, limit = inst.custom.z;

    // Is the lens inside the tube, or about to be cut by the near plane?
    const float3 eye = quenchFrame.cameraPos.xyz - origin;
    const float2 across = float2(dot(eye, right), dot(eye, up));
    const float near = 1.8 * quenchFrame.cameraFwd.w;
    const float ex = dot(eye, along), et = saturate(ex / len);
    const float here = plumeRadius(ex, r0, opening, limit);
    const bool inside = ex > -near && ex < len + near &&
                        length(across - plumeBend(et, inst.color)) < 1.05 * kSkin * here + near;

    o.origin = float4(origin, len);
    o.along = float4(along, r0);
    o.right = float4(right, opening);
    o.bend = inst.color;
    o.shape = float4(limit, inst.custom.w, part, here);
    if (part > 0.5) {
        const float z = part < 1.5 ? 1.02 * quenchFrame.cameraFwd.w : kSlab * here;
        const float3 ray = mul(quenchFrame.invViewProj, float4(v.position.xy / 0.7, 0.0, 1.0)).xyz;
        o.world = quenchFrame.cameraPos.xyz + ray * (z / dot(ray, quenchFrame.cameraFwd.xyz));
        if (inside) o.position = mul(quenchFrame.viewProj, float4(o.world, 1.0));
        return o;
    }
    const float t = v.position.z;
    const float x = t * len;
    const float2 slope = ((1.0 - 2.0 * t) * inst.color.xy + (2.0 - 3.0 * t) * t * inst.color.zw) / len;
    // The sides circumscribe the round section, which leans with the centreline.
    const float r = plumeRadius(x, r0, opening, limit) * kSkin * 1.036 * sqrt(1.0 + dot(slope, slope));
    const float2 c = plumeBend(t, inst.color) + v.position.xy * r;
    o.world = origin + along * x + right * c.x + up * c.y;
    if (!inside) o.position = mul(quenchFrame.viewProj, float4(o.world, 1.0));
    return o;
}
#endif

#if defined(QUENCH_ENTRY_dry_vs)
// The whole view; PlumePass cuts it to the streams.
float4 dry_vs(uint id : SV_VertexID) : SV_Position {
    return float4(id == 1 ? 3.0 : -1.0, id == 2 ? 3.0 : -1.0, 0.5, 1.0);
}
#endif

#if defined(QUENCH_STAGE_FRAGMENT)

// Two fields of a tiling 64^3 volume, its slices side by side in a texture that repeats (WashPlume::noise): x:
// billows, y: smooth noise.
float2 plumeNoise(float3 p) {
    const float z = 64.0 * frac(p.z), slice = floor(z);
    const float2 uv = float2(slice / 64.0 + (64.0 * frac(p.x) + 1.0) / 4224.0, p.y);
    const float4 s = quenchTexture0.SampleLevel(quenchSampler0, uv, 0.0);
    return lerp(s.xy, s.zw, z - slice);
}

// Where one octave of the pattern goes over into the next (f: 0..1) both show, elsewhere one. x: share of the coarser
// one, y: makes up for the contrast that the mix loses.
float2 plumeMix(float f) {
    f = smoothstep(0.3, 0.7, f);
    return float2(f, rsqrt(1.0 - 2.0 * f * (1.0 - f)));
}

float2 plumeGrain(float3 near, float3 far, float2 share) {
    float2 g = 0.0;
    [branch] if (share.x < 1.0) g = (1.0 - share.x) * (plumeNoise(near) - 0.5);
    [branch] if (share.x > 0.0) g += share.x * (plumeNoise(far) - 0.5);
    return g * share.y;
}

struct Plume {
    PlumeStream s;
    float3 up, zenith;             // zenith: up, in the stream's frame
    float widen, lnScale, lnRest;  // of the integral of 1 / radius
    float perLength, perMouth, perLimit, perSettle; // 1 / chord, outlet radius, closing length, settling length
    float froth; // 0..1: how well a pixel resolves the finest billows
};

Plume plumeOf(PlumeStream s) {
    Plume P;
    P.s = s;
    P.up = cross(s.along.xyz, s.right.xyz);
    P.zenith = float3(s.along.y, s.right.y, P.up.y);
    P.s.level -= s.origin.y;
    P.perLength = 1.0 / s.origin.w;
    P.perMouth = 1.0 / s.along.w;
    P.perLimit = 1.0 / s.look.x;
    P.perSettle = 1.0 / max(s.more.x, 1e-3);
    P.widen = s.right.w + s.along.w * P.perLimit;
    P.lnRest = P.perLimit / P.widen;
    P.lnScale = (1.0 - s.along.w * P.lnRest) / P.widen;
    P.froth = 0.0;
    return P;
}

float plumeFroth(Plume P, float far) {
    return saturate((P.s.along.w * quenchFrame.screen.y / max(far, 0.05) - 9.0) / 20.0);
}

// x: 1: in the air, y: how far what has struck the surface has sunk into it.
float2 plumeFlight(Plume P, float x, float R) {
    const float far = P.s.more.y;
    return far > 0.0 ? float2(1.0 - smoothstep(0.6, 1.4, x / far), smoothstep(0.0, 7.0 * R, x - 0.8 * far))
                     : float2(0.0, 1.0);
}

// The centreline off the chord x metres on, t of its length. It comes up from the screw to the sheet at the surface
// (WashPlume::root).
float2 plumeCentre(Plume P, float x, float t, out float2 slope) {
    const float run = max(kRise * abs(P.s.band.w), 1e-3), f = saturate(x / run);
    slope = ((1.0 - 2.0 * t) * P.s.bend.xy + (2.0 - 3.0 * t) * t * P.s.bend.zw) * P.perLength +
            P.zenith.yz * (P.s.band.w * 6.0 * f * (1.0 - f) / run);
    return plumeBend(t, P.s.bend) - P.zenith.yz * (P.s.band.w * (1.0 - f * f * (3.0 - 2.0 * f)));
}

float4 plumeKnots(float t) { return max(0.0, 1.0 - abs(3.0 * sqrt(t) - float4(0.0, 1.0, 2.0, 3.0))); }

// The part of a ray inside the stream (m along the ray): against the cone that fits the stream at the nearest point
// of its chord, then against the one at the entry. False: the ray passes by.
bool plumeSpan(Plume P, float3 e, float3 d, bool dry, float near, float far, out float2 span) {
    const float len = P.s.origin.w, r0 = P.s.along.w, opening = P.s.right.w, limit = P.s.look.x;
    span = 0.0;
    float s = max(-dot(e.yz, d.yz) / max(dot(d.yz, d.yz), 1e-5), near);
    if (abs(d.x) > 1e-3) s = max((clamp(e.x + d.x * s, 0.0, len) - e.x) / d.x, near);
    float2 hit = 0.0;
    for (int i = 0; i < 2; ++i) {
        const float x = e.x + d.x * s, on = clamp(x, 0.0, len), t = on / len, closing = 1.0 + on / limit;
        float2 slope;
        const float2 centre = plumeCentre(P, on, t, slope);
        const float2 q = e.yz + d.yz * s - centre - slope * (x - on), lateral = d.yz - slope * d.x;
        const float widen = kReach * opening / (closing * closing);
        const float r = kReach * (r0 + opening * on / closing) + widen * (x - on), grow = widen * d.x;
        const float a = dot(lateral, lateral) - grow * grow, b = dot(q, lateral) - r * grow, c = dot(q, q) - r * r;
        const float inner = b * b - a * c;
        if (inner <= 0.0) return false;
        const float root = sqrt(inner);
        if (a > 1e-4) hit = s + float2(-b - root, -b + root) / a;
        // Looking along the stream, within the angle it opens at.
        else if (d.x > 0.0) hit = float2(s + (-b - root) / min(a, -1e-4), far);
        else hit = float2(near, s + (-b + root) / min(a, -1e-4));
        s = clamp(hit.x, near, far);
    }
    span = float2(max(hit.x, near), min(hit.y, far));
    if (abs(d.x) > 1e-4) {
        const float2 ends = (float2(-0.4 * r0, len) - e.x) / d.x;
        span = float2(max(span.x, min(ends.x, ends.y)), min(span.y, max(ends.x, ends.y)));
    }
    const float fall = dot(d, P.zenith);
    // The top of the foam bounds only the part in the sea. Upstream of the
    // strike the full jet can stand clear of the water, right up to the lip.
    const float first = e.x + min(d.x * span.x, d.x * span.y);
    if (dry && fall < -0.02 && (P.s.more.y <= 0.0 || first > P.s.more.y)) {
        const float t = saturate((e.x + d.x * span.x) / len);
        const float R = plumeRadius(t * len, r0, opening, limit);
        const float top =
            dot(plumeKnots(t), P.s.level) + 1.2 * R / (1.0 + (P.s.more.w - 1.0) * plumeFlight(P, t * len, R).y);
        span.x = max(span.x, (top - dot(e, P.zenith)) / fall);
    }
    return span.y > span.x;
}

// A place in a stream.
struct PlumeSpot {
    float3 near;  // in the pattern (tiles of the noise), without the lag of the outer water
    float3 far;   // the same in the next coarser layer
    float3 look;  // across from the centreline in local radii, height over the water's surface (m)
    float4 body;  // entrained air, softness, mean reach, how far the billows push it
    float radius; // m
    float fold;   // how far the outer water's pattern trails, per local radius squared
    float2 share; // plumeMix
    float flat;   // how much lower than thick it is over the water
    float fibre;  // 1: the cells are drawn out along the stream. The same all along it: it scales their phase.
    // How the place changes with its position:
    float2 scale; // tiles per local radius along and across the stream
    float2 turn;  // cosine and sine of the angle by which a rotor has twisted the pattern
    float2 slope, lean; // of the centreline, and of the lines of equal look
};
static const float3 kCoarser = float3(0.5, 0.63, 0.63); // cells of a layer against the finer one's

// A stream runs aslant through the tiles of the noise, so the next tile shows another part of it and the pattern does
// not repeat along the stream. The shares are whole over the period of its phase (WashPlume::kPeriod).
static const float2 kAslant = float2(0.25, 0.5);
static const float3 kOneOn = float3(1.0, kAslant); // a tile along the stream
float3 plumeAslant(float3 at) { return float3(at.x - dot(kAslant, at.yz), at.yz + kAslant * at.x); }
// The way back for a gradient.
float3 plumeUpright(float3 g) { return float3(g.x + dot(kAslant, g.yz), g.yz - kAslant * g.x); }

// The pattern leaves the outlet slower than the water, at a rate that the eye can follow, and falls in with the water
// on its way. x: how far it is behind, in local radii along the stream, y: how much it still loses per local radius.
float2 plumeLag(Plume P, float x, float R) {
    const float left = exp(-x * P.perSettle), on = P.s.more.x * (1.0 - left);
    return float2(P.lnScale * log(1.0 + P.widen * P.perMouth * on) + on * P.lnRest,
                  left * R / (P.s.along.w + P.s.right.w * on / (1.0 + on * P.perLimit))) *
           (P.s.more.x > 0.0 ? 1.0 : 0.0);
}

float plumeSlow(Plume P, float x) { // s per m along the stream
    return max(P.s.clock.y + x * (2.0 * P.s.clock.z + 3.0 * P.s.clock.w * x), 1e-3);
}

PlumeSpot plumeAt(Plume P, float3 p) {
    PlumeSpot o;
    const float r0 = P.s.along.w, t = saturate(p.x * P.perLength);
    const float2 q = p.yz - plumeCentre(P, max(p.x, 0.0), t, o.slope);
    const float4 knots = plumeKnots(t);
    const float air = dot(knots, P.s.air);
    const float x = max(p.x + dot(q, o.slope), 0.0);
    const float closing = 1.0 / (1.0 + x * P.perLimit), R = r0 + P.s.right.w * x * closing;
    const float2 across = q / R;
    o.radius = R;
    o.look = float3(across, dot(p, P.zenith) - dot(knots, P.s.level));
    o.lean = o.slope + across * (P.s.right.w * closing * closing);

    // The pattern is carried by the water, and neighbouring cells merge into larger ones as the stream grows: how many
    // cells of the outlet's pattern lie on a local radius tells the octave n. Where the water is so fast that a round
    // cell would be gone within a frame or two, the cells are fibres along the stream instead. For a lens in the water
    // the pattern slides near the outlet, at a rate that the eye can follow.
    const float2 lag = plumeLag(P, x, R);
    const float round = lag.y + kRate * R * plumeSlow(P, x);
    // Through the water, shear still stretches the first few eddies downstream.
    const float shear = 1.0 - smoothstep(0.0, 20.0, x * P.perMouth);
    const float stretch = P.s.more.z > 0.0 ? P.s.more.z + 0.75 * shear : 7.8 * shear;
    const float cells = sqrt(round * round + stretch * stretch);
    const float n = floor(log2(cells)), one = exp2(-n), drawn = round / cells;
    const float grown = cells * one; // 1..2
    const float phase = P.s.clock.x - (kRate * x * (P.s.clock.y + x * (P.s.clock.z + x * P.s.clock.w)) + lag.x) / kCell;
    o.turn = float2(1.0, 0.0);
    [branch] if (P.s.look.y != 0.0) sincos(P.s.look.y * lag.x, o.turn.y, o.turn.x);
    // Decorrelate the octaves, and let them slide past each other: the billows roll as they travel. The slide is a
    // whole number of tiles per wrap of the pattern's phase.
    const float base = 0.25 * one, m = n + 1.0;
    const float roll = P.s.clock.x * (2.0 / 512.0) * (4.0 * frac(0.5 * n) - 1.0);
    o.scale = 0.25 / kCell * float2(grown * drawn, lerp(1.0, 1.0 / kCoarser.y, grown - 1.0) * P.s.band.x);
    const float2 spun = o.scale.y * float2(across.x * o.turn.x - across.y * o.turn.y,
                                           across.x * o.turn.y + across.y * o.turn.x);
    const float2 flies = plumeFlight(P, x, R);
    const float3 at = float3(phase * base, spun);
    o.near = plumeAslant(at) + float3(0.317 * n, 0.731 * n + roll, 0.539 * n + 0.113 * n * n);
    o.far = plumeAslant(at * kCoarser) + float3(0.317 * m, 0.731 * m - roll, 0.539 * m + 0.113 * m * m);
    o.fold = -0.35 * 0.25 * grown * drawn * (1.0 - flies.x);
    o.share = plumeMix(grown - 1.0);
    o.fibre = P.s.more.z > 0.0 ? 1.0 : 0.0;

    // Billows push the edge out and in. A thinning stream breaks into separate clouds, and its head is round. Behind a
    // rotor it grows out of the disc from the hub, at speed as a cone. A nozzle hides where it begins.
    const float solid = saturate(air * 1.4), head = saturate(5.0 * t - 4.0);
    // A lens below the sea first sees a jet where it hits. Entrained air builds over
    // the first few radii there, so the cross section at the strike has no flat cap.
    const float entry = P.s.more.z == 0.0 ? 1.0 - smoothstep(0.0, 2.8, p.x * P.perMouth) : 0.0;
    const float begun = max(p.x, 0.0) * P.perMouth;
    const float unborn = P.s.look.y != 0.0 || P.s.band.z > 0.0
                             ? lerp(saturate(0.7 - begun), saturate(0.8 - 0.36 * begun), P.s.band.z) : entry;
    o.body = float4(air, lerp(0.55, 0.28, solid) + 0.10 * saturate(x * P.perMouth / 12.0),
                    lerp(0.30, 0.80, solid) - 1.1 * head * head - 0.7 * unborn * unborn,
                    lerp(0.35, 1.0, saturate(x * P.perMouth / 3.0)));
    // It sinks back into the sea as it runs out.
    o.flat = (P.s.more.w - 1.0) * flies.y + 9.0 * flies.y * smoothstep(0.30, 0.95, t);
    // At the lip the whole bore carries water. Let the edge erode and the
    // noise deform its outline only after the stream has left the nozzle.
    const float worn = saturate(x * P.perMouth / 16.0);
    const float loose = smoothstep(0.0, 3.5, x * P.perMouth);
    const float3 jet = float3(0.10 + 0.24 * worn, lerp(0.92, 0.72, worn), lerp(0.12, 1.1, worn));
    o.body = lerp(o.body, float4(air, lerp(float3(0.025, 1.0, 0.0), jet, loose)), flies.x);
    o.body.x *= 1.0 - entry;
    // It comes in puffs of a metre or two. They show how fast it goes.
    [branch] if (P.s.band.y > 0.0) {
        const float puff = plumeNoise(float3(0.25 * phase, 0.37, 0.71)).y;
        o.body.z += P.s.band.y * (smoothstep(0.15, 0.75, puff) - 0.6) * saturate(x * P.perMouth / 4.0) *
                    lerp(1.0, loose, flies.x);
    }
    return o;
}

// How a spot changes per metre along v.
struct PlumeWay {
    float3 near, far, look;
};

PlumeWay plumeAlong(Plume P, PlumeSpot h, float3 v) {
    PlumeWay o;
    const float2 across = (v.yz - h.lean * v.x) / h.radius;
    const float3 at = float3(-h.scale.x * (v.x + dot(h.slope, v.yz)) / h.radius,
                             h.scale.y * float2(across.x * h.turn.x - across.y * h.turn.y,
                                                across.x * h.turn.y + across.y * h.turn.x));
    o.near = plumeAslant(at);
    o.far = plumeAslant(at * kCoarser);
    o.look = float3(across, dot(v, P.zenith));
    return o;
}

// A spot some way on, no more than about a radius.
PlumeSpot plumeMove(PlumeSpot h, PlumeWay way, float by) {
    h.near += way.near * by;
    h.far += way.far * by;
    h.look += way.look * by;
    return h;
}

// Foam that stands over the water lies lower than the stream is thick: seen from the centreline a point there is as
// much farther out.
float plumeOver(PlumeSpot h) { return h.flat * max(h.look.z, 0.0) / h.radius; }

// The highest billows are flatter, so that all of them stay within kReach. x: how far they push, y: its slope.
float2 plumeSwell(float push) {
    const float flat = 1.0 / (1.0 + 0.9 * max(push, 0.0));
    return float2(push * flat, flat * flat);
}

// The finest billows, on the others.
float3 plumeFine(float3 at) { return 3.1 * at + float3(0.0, 0.37, 0.61); }

// Seen from the air, the bubbles between blur a deep stream. 1: at the surface, `over`: height over it.
float plumeClear(float over) { return exp(-0.9 * max(-over, 0.0)); }

// x: at least one: full density, below zero: clear water, y: grain of the billows, -0.5..0.5.
float2 plumeField(Plume P, PlumeSpot h, bool dry) {
    float2 across = h.look.xy;
    if (dry) across += P.zenith.yz * plumeOver(h);
    const float rho2 = dot(across, across), lag = h.fold * rho2;
    const float2 mixed = plumeGrain(h.near + lag * kOneOn, h.far + 0.5 * lag * kOneOn, h.share);
    const float edge = h.body.y * (dry ? 3.4 - 2.4 * plumeClear(h.look.z) : 1.0);
    const float coarse = 1.0 - 0.22 * P.froth;
    float field = h.body.z + plumeSwell(coarse * h.body.w * (0.35 * mixed.y + mixed.x)).x - sqrt(rho2);
    [branch] if (P.froth > 0.0 && abs(field) < 0.3)
        field += 0.46 * P.froth * h.body.w *
                 plumeGrain(plumeFine(h.near + lag * kOneOn), plumeFine(h.far + 0.5 * lag * kOneOn), h.share).x;
    field /= edge;
    if (!dry) field = min(field, -h.look.z / (0.12 * h.radius));
    return float2(field, mixed.x);
}

// The slope of the billows, per tile of the noise.
float3 plumeRise(float3 at) {
    const float e = 0.024;
    return (float3(plumeNoise(at + float3(e, 0.0, 0.0)).x, plumeNoise(at + float3(0.0, e, 0.0)).x,
                   plumeNoise(at + float3(0.0, 0.0, e)).x) - plumeNoise(at).x) / e;
}

// Where the edge of the stream faces, out of it, in the stream's frame: the mean stream's slope and the billows'.
float3 plumeNormal(Plume P, PlumeSpot h, bool dry) {
    float2 across = h.look.xy;
    float over = 0.0;
    if (dry) {
        over = h.look.z > 0.0 ? h.flat : 0.0;
        across += P.zenith.yz * plumeOver(h);
    }
    const float2 out_ = across / max(length(across), 0.05);
    float3 slope = float3(0.0, out_) + P.zenith * (over * max(dot(out_, P.zenith.yz), 0.0));
    const float lag = h.fold * dot(across, across), f = h.share.x;
    float3 g = 0.0;
    [branch] if (f < 1.0) g += (1.0 - f) * plumeUpright(plumeRise(h.near + lag * kOneOn));
    [branch] if (f > 0.0) g += f * kCoarser * plumeUpright(plumeRise(h.far + 0.5 * lag * kOneOn));
    // From tiles of the noise to local radii.
    g *= float3(-h.scale.x, h.scale.yy);
    g.yz = float2(g.y * h.turn.x + g.z * h.turn.y, g.z * h.turn.x - g.y * h.turn.y);
    // This is asked at the surface, so the billows push as far as it lies.
    const float push = length(across) - h.body.z, flat = 1.0 - 0.9 * clamp(push, 0.0, 0.5);
    return normalize(slope - h.body.w * flat * flat * g);
}

float plumeRamp(float g) { return g <= 0.0 ? 0.0 : (g < 1.0 ? 0.5 * g * g : g - 0.5); }

struct PlumeSum {
    float through;
    float far, air; // weighted by what each part covers
    float lead;     // the most that one cloud covers
    int stream;     // the stream it belongs to
    float froth;    // Plume::froth
    float4 edge;    // where the ray enters it: outside and inside (m along the ray), the field at both
};

static const float kRest = 0.05; // what is left behind less than this share is not looked for

// Estimated optical depth of one local radius. Bubbles spread as the stream entrains water.
// The sheet at the surface carries fewer bubbles than the round core.
float plumeOpticalDepth(Plume P, float radius, bool dry) {
    const float dilution = P.s.along.w / radius;
    return dry ? lerp(1.55, 0.52 + 0.96 * dilution, P.s.band.z) : 0.42 * sqrt(dilution);
}

PlumeSum plumeNothing() {
    PlumeSum sum;
    sum.through = 1.0;
    sum.far = sum.air = sum.lead = 0.0;
    sum.stream = 0;
    sum.froth = 0.0;
    sum.edge = 0.0;
    return sum;
}

// Between two looks the field is taken as linear, so few steps make smooth clouds. A segment has three looks around one
// spot.
void plumeMarch(Plume P, float3 e, float3 d, float2 span, int segments, float dither, bool dry, int stream,
                inout PlumeSum sum) {
    dither = dry ? 0.5 : 0.38 + 0.24 * dither;
    const float R = plumeRadius(e.x + d.x * span.x, P.s.along.w, P.s.right.w, P.s.look.x);
    // In local radii.
    const float reach = clamp((span.y - span.x) / (0.8 * float(3 * segments) * R), 0.10, 0.5);
    float s = span.x, last = span.x, before = -1.0, stride = reach * R, entered = sum.through;
    float4 edge = float4(span.x, span.x, -1.0, 0.0);
    for (int k = 0; k < segments && s < span.y && sum.through > kRest; ++k) {
        stride = min(stride, (span.y - s) / 3.0);
        const float mid = s + 1.5 * stride;
        const PlumeSpot spot = plumeAt(P, e + d * mid);
        const PlumeWay way = plumeAlong(P, spot, d);
        const float milk = plumeOpticalDepth(P, spot.radius, dry) * spot.body.x / spot.radius;
        for (int i = 0; i < 3 && sum.through > kRest; ++i) {
            const float at = s + (float(i) + dither) * stride;
            const PlumeSpot h = plumeMove(spot, way, at - mid);
            const float2 g = plumeField(P, h, dry);
            const float rise = g.x - before, step = at - last;
            [branch] if (max(g.x, before) > 0.0) {
                if (before < 0.0) {
                    entered = sum.through;
                    edge = float4(last, at, before, g.x);
                }
                const float part = abs(rise) > 1e-3 ? (plumeRamp(g.x) - plumeRamp(before)) / rise : saturate(g.x);
                float sigma = milk * (0.30 + 1.35 * saturate(g.y + 0.5));
                if (dry && h.look.z > 0.0) sigma *= sqrt(P.s.more.w);
                const float w = sum.through * (1.0 - exp(-sigma * part * step));
                // Where in this step most of it is: after the crossing on the way in.
                const float enter = before < 0.0 ? before / min(-rise, -1e-4) : 0.0;
                sum.far += w * (last + step * lerp(enter, 1.0, 0.4));
                sum.air += w * spot.body.x;
                sum.through -= w;
                [branch] if (g.x > 1.0) {
                    // Deep inside. Where the way out through the mean stream covers the rest anyway, leave it at that.
                    const float A = dot(way.look.xy, way.look.xy), B = dot(h.look.xy, way.look.xy);
                    const float C = max(spot.body.z * spot.body.z - dot(h.look.xy, h.look.xy), 0.0);
                    const float out_ = min((sqrt(B * B + A * C) - B) / max(A, 1e-3), span.y - at);
                    if (sum.through * exp(-0.9 * milk * out_) < kRest) {
                        sum.far += sum.through * (at + 0.7 / milk);
                        sum.air += sum.through * spot.body.x;
                        sum.through = 0.0;
                    }
                }
                if (entered - sum.through > sum.lead) {
                    sum.lead = entered - sum.through;
                    sum.stream = stream;
                    sum.froth = P.froth;
                    sum.edge = edge;
                }
            }
            before = g.x;
            last = at;
        }
        s += 3.0 * stride;
        // Longer steps through clear water and behind what already covers.
        stride = spot.radius * reach * clamp(1.0 - 0.8 * before, 1.0, 1.8) * (1.8 - 0.8 * sum.through);
    }
}

float plumeDither(float2 pixel) {
    return ign(pixel + 5.588238 * fmod(quenchFrame.options.y, 64.0) * quenchFrame.options.z);
}

// The light under the surface as the water's own shader has it (water.hlsl, waterVeil).
struct PlumeLight {
    float3 sun, sky;   // on a level surface
    float3 around;     // the sun beside whatever shades this place
    float3 extinction;
    float3 body;       // what the water itself scatters back, a share of the light
    float3 bent;       // toward the sun, bent at the surface
    float slant;       // the sun's way per metre of depth
};

PlumeLight plumeLight(float3 world) {
    PlumeLight o;
    const float3 L = quenchFrame.sunDir.xyz;
    const float bentY = sqrt(max(1.0 - (1.0 - L.y * L.y) / 1.777, 0.05));
    o.bent = normalize(float3(L.x / 1.333, bentY, L.z / 1.333));
    o.slant = 1.0 / bentY;
    float shown = quenchFrame.sunDir.w;
    [branch] if (quenchFrame.cloudShadow.w > 0.0)
        shown *= quenchCloudShadow(quenchCloudShadowMap, quenchCloudShadowSampler, world);
    o.around = quenchFrame.sunColor.rgb * (shown / QUENCH_PI);
    [branch] if (shown > 0.0 && quenchFrame.shadowParams.x > 0.0)
        // Under a hull the water carries light in from the sides.
        shown *= lerp(0.4, 1.0, shadowFactor(quenchShadowMap, quenchShadowSampler, world, float3(0.0, 1.0, 0.0), 0));
    o.sun = quenchFrame.sunColor.rgb * (shown / QUENCH_PI);
    o.sky = quenchFrame.skyAmbient.rgb;
    o.extinction = quenchMaterial.baseColor.rgb + quenchMaterial.emissive.rgb;
    o.body = 0.33 * quenchMaterial.emissive.rgb / max(o.extinction, 1e-6);
    return o;
}

// The lamps that reach this pixel's tile, through the water between, and the way to them. White water a hand's breadth
// from a lamp would outshine all else: what is brighter than the picture holds is compressed.
float3 plumeLamps(float2 pixel, float3 world, float3 extinction, float surface, out float3 way) {
    float3 sum = 0.0;
    way = 0.0;
    const int lights = int(quenchLights.count.x);
    [branch] if (lights > 0) {
        const uint3 tile = quenchLightTile(pixel);
        for (int k = 0; k < lights; ++k) {
            if (!quenchLightInTile(tile, k)) continue;
            const LocalLight light = quenchLights.lights[k];
            const int type = int(light.color.w);
            if (type != 1 && type != 2) continue;
            const float3 to = light.positionRange.xyz - world;
            const float d2 = max(dot(to, to), 0.01), far = sqrt(d2);
            const float r = d2 / max(light.positionRange.w * light.positionRange.w, 1e-6);
            const float window = saturate(1.0 - r * r);
            float arrives = window * window / d2;
            if (type == 2) {
                const float t = saturate((dot(-to / far, light.direction.xyz) - light.direction.w) * light.cone.x);
                arrives *= t * t;
            }
            const float wet = far * saturate((surface - world.y) / max(to.y, 0.01));
            const float3 shines = light.color.rgb * (arrives * 0.6 / QUENCH_PI) * exp(-extinction * min(wet, far));
            sum += shines;
            way += to * (dot(shines, 1.0) / far);
        }
    }
    way /= max(length(way), 1e-6);
    return sum / (1.0 + 0.8 * quenchFrame.options.x * max(sum.r, max(sum.g, sum.b)));
}

struct PlumeSeen {
    float3 colour;
    float covered;
    float within; // what the stream covers with the holes in its foam
    float far;  // m along the ray
    float over; // m over the water's surface
    float bare; // 1: out of the water
    float lies; // 1: it does not fly, it lies on the water
    float fine; // 0..1: how well a pixel resolves the lace of its foam
    float spent; // 1: the surface has closed over the stream
};

// Light what was met once: a dense cloud at its surface, a thin one where most of it is seen.
PlumeSeen plumeShade(Plume P, PlumeSum sum, float2 pixel, float3 lens, float3 view, bool dry, out PlumeLight light) {
    PlumeSeen o;
    o.covered = saturate((1.0 - sum.through) / (1.0 - kRest));
    const float share = 1.0 / (1.0 - sum.through);
    const float3x3 frame = float3x3(P.s.along.xyz, P.s.right.xyz, P.up);
    const float3 e = mul(frame, lens - P.s.origin.xyz), d = mul(frame, view);
    o.far = sum.far * share;
    const float firm = sum.edge.y > sum.edge.x ? smoothstep(0.35, 0.8, sum.lead) : 0.0;
    const float at = firm > 0.0 ? lerp(sum.edge.x, sum.edge.y, sum.edge.z / (sum.edge.z - sum.edge.w)) : o.far;
    PlumeSpot here = plumeAt(P, e + d * at);
    [branch] if (firm > 0.0) {
        // One more look closes in on the surface, which the few steps only bracket.
        const float g = plumeField(P, here, dry).x;
        const float surface = g > 0.0 ? lerp(sum.edge.x, at, sum.edge.z / min(sum.edge.z - g, -1e-4))
                                      : lerp(at, sum.edge.y, g / min(g - sum.edge.w, -1e-4));
        o.far = lerp(o.far, min(surface, o.far), firm);
        here = plumeMove(here, plumeAlong(P, here, d), o.far - at);
    }
    const float3 p = e + d * o.far, world = lens + view * o.far;
    const float R = here.radius, over = here.look.z, rho2 = dot(here.look.xy, here.look.xy);
    light = plumeLight(world);
    o.over = over;
    o.lies = dry ? plumeFlight(P, p.x, R).y : 0.0;
    // The level is known at four knots only. Between them a chop lays foam bare that seems to lie deeper.
    o.bare = dry ? smoothstep(-0.3 - 0.6 * o.lies, 0.02 - 0.27 * o.lies, over) : 0.0;
    // At speed the surface closes over each parcel well before its bubbles
    // disappear. A longer track must not keep the white core above the crest.
    const float age = p.x * (P.s.clock.y + p.x * (P.s.clock.z + p.x * P.s.clock.w));
    o.spent = dry ? max(smoothstep(0.25, 0.60, p.x * P.perLength),
                        P.s.band.z * smoothstep(0.12, 0.38, age)) : 0.0;
    const float clear = dry ? plumeClear(over) : 1.0;

    const float3 L = quenchFrame.sunDir.xyz;
    const float3 sun = mul(frame, normalize(lerp(light.bent, L, o.bare)));
    const float3 key = normalize(sun * 0.75 + P.zenith * 0.25);
    const PlumeSpot beyond = plumeMove(here, plumeAlong(P, here, key), 0.22 * R);
    const float crowd = 0.42 * saturate(plumeField(P, beyond, dry).x);
    // Fine corrugations bend the light before the free surface starts to
    // break up. They must not move the jet away from the circular lip.
    PlumeSpot skin = here;
    if (P.s.more.y > 0.0) skin.body.w = max(skin.body.w, 0.13);
    const float3 facing = plumeNormal(P, skin, dry);
    // Fine grain on the billows, where a pixel resolves it: how high it stands, and how it slopes toward the light.
    const float pixels = R * quenchFrame.screen.y / max(o.far, 0.05), fine = saturate((pixels - 14.0) / 26.0);
    float height = 0.5, slope = 0.0, web = 0.5;
    [branch] if (fine > 0.0) {
        const float3 a = plumeFine(here.near + here.fold * rho2 * kOneOn);
        const float3 b = plumeFine(here.far + 0.5 * here.fold * rho2 * kOneOn);
        const float stands = plumeGrain(a, b, here.share).x;
        height = web = 0.5 + stands;
        slope = fine * (stands - plumeGrain(a + beyond.near - here.near, b + beyond.far - here.far, here.share).x);
        const float finer = saturate((pixels - 45.0) / 60.0);
        [branch] if (dry && finer > 0.0)
            web = lerp(web, 0.5 + plumeGrain(a * 2.7 + 0.19, b * 2.7 + 0.19, here.share).x, 0.55 * finer);
    }
    const float grain = (height - 0.5) * fine * clear;

    // The rest of the way out through the mean stream, or up to the surface that cuts it off.
    const float sigma = plumeOpticalDepth(P, R, dry) * sum.air * share;
    const float outer = 0.8 - rho2, top = dry ? max(-over / R, 0.0) : 4.0;
    const float lb = dot(here.look.xy, sun.yz), la = max(dot(sun.yz, sun.yz), 0.05);
    const float zb = dot(here.look.xy, P.zenith.yz), za = max(dot(P.zenith.yz, P.zenith.yz), 0.05);
    const float outSun = min(max((-lb + sqrt(max(lb * lb + la * outer, 0.0))) / la - 0.4, 0.0), top);
    const float outSky = min(max((-zb + sqrt(max(zb * zb + za * outer, 0.0))) / za - 0.4, 0.0), top);
    const float tSun = sigma * (crowd + 0.5 * outSun), tSky = sigma * (0.8 * crowd + 0.4 * outSky);
    // The seams between billows see less of the sky than their crowns.
    const float2 squashed = here.look.xy + (dry ? P.zenith.yz * plumeOver(here) : 0.0);
    const float crown = smoothstep(0.0, 1.0, 0.62 + 1.7 * (length(squashed) - here.body.z) + 0.8 * grain);
    const float solid = saturate(1.6 * here.body.x), body = solid * firm;
    // What lies on the sea lies in white foam, which lights its seams and undersides too.
    const float rests = o.lies * o.bare;
    const float open = lerp(1.0, lerp(0.74, lerp(dry ? lerp(0.58, 0.84, rests) : 0.60, 1.05, crown), clear), solid);
    const float relief = clamp(1.0 + (dry ? 1.5 : 2.2) * slope * solid * clear, 0.45, 1.5);
    // Foam passes light on, so its shaded sides are not black.
    const float toSun = lerp(1.0, (dry ? lerp(0.40, 0.58, rests) : 0.22) + (dry ? lerp(0.76, 0.52, rests) : 0.96) *
                                      saturate((dot(facing, sun) + 0.25) / 1.25), body);
    const float toSky = lerp(1.0, (dry ? lerp(0.68, 0.88, rests) : 0.76) + (dry ? lerp(0.36, 0.14, rests) : 0.28) *
                                      dot(facing, P.zenith), body);
    // Bubbles take nothing from the light: what has been scattered often comes out on the far side too.
    const float often = dry ? 0.38 * exp(-0.14 * tSun) * toSun : 0.52 / (1.0 + 0.25 * tSun) * lerp(1.0, toSun, 0.4);
    const float litSun = ((dry ? 0.62 : 0.55) * exp(-tSun) * toSun + often) * lerp(1.0, open, 0.8) * relief;
    const float many = dry ? 0.5 : 0.62; // scattered so often that it comes from all sides
    const float litSky = ((1.0 - many) * exp(-0.8 * tSky) + many * exp(-0.11 * tSky)) * open * toSky;

    const float deep = dry ? 0.0 : max(-over, 0.0); // the sea takes its share of the light in the dry draw
    const float high = saturate(L.y);
    const float3 sunAt = light.sun * exp(-light.extinction * (light.slant * deep));
    const float3 skyAt = light.sky * exp(-light.extinction * deep);
    const float lit = dry ? 0.84 * (0.25 + 0.75 * high) : high * (1.0 + 0.3 * phaseHG(dot(view, light.bent), 0.55));
    // From the sides and below comes the glow of the water itself. Light that has been through more of the stream
    // has been through more water too.
    o.colour = sunAt * (lit * litSun) + skyAt * (0.95 * litSky) +
               1.8 * light.body * (light.around * exp(-light.extinction * (light.slant * deep)) * high + skyAt) *
                   (1.0 - 0.6 * litSky);
    float3 lamp;
    const float3 lamps = plumeLamps(pixel, world, light.extinction, world.y - over, lamp);
    // From one side, and little of it gets through to the other.
    o.colour += lamps * (open * open * (1.0 + 1.2 * grain) *
                         lerp(0.8, 0.10 + 0.95 * saturate((dot(facing, mul(frame, lamp)) + 0.2) / 1.2), body));
    o.colour *= lerp(dry ? float3(0.60, 0.87, 0.92) : float3(0.74, 0.92, 0.95), float3(0.98, 0.995, 1.0),
                     saturate(0.8 * (litSun + litSky)));
    // Bubbles all around even out what lies in the foam.
    o.colour = lerp(o.colour, (sunAt * high + skyAt) * float3(0.86, 0.90, 0.90) + lamps, 0.35 * rests * body);

    // Fine tears at the edges. Foam on the water that is thin, old or gets no new air is a web around bubbles.
    const float torn = o.covered + grain * 2.4 * o.covered * (1.0 - o.covered);
    const float left = lerp(0.5, 1.0, saturate(2.6 * here.body.x - 0.5 - 0.035 * p.x * P.perMouth));
    // Where a pixel does not resolve it, or looks along its fibres, it is one tone.
    const float holes = 1.3 * clear;
    o.fine = fine * (1.0 - 0.65 * here.fibre * smoothstep(0.55, 0.9, abs(d.x)));
    const float laced = lerp(smoothstep(0.3, 0.7, torn * left),
                             smoothstep(0.3, 0.7, torn * left * (1.0 + 2.0 * holes) - holes * (web + 0.5)), o.fine);
    o.within = saturate(torn);
    o.covered = saturate(lerp(torn, laced, o.bare * 0.62)) * lerp(0.45, 1.0, clear);

    // At impact the clear core survives for a few radii inside the torn white fringe.
    const float fall = P.s.more.y + 3.0 * P.s.along.w;
    [branch] if (P.s.more.y > 0.0 && p.x < fall) {
        // Glassy at the nozzle, white where the air has torn it.
        const float3 axis = normalize(float3(1.0, here.slope));
        const float3 rippleAt = float3(0.125 * P.s.clock.x - 0.16 * p.x * P.perMouth, 0.93 * here.look.xy);
        const float2 ripple = (plumeNoise(plumeAslant(rippleAt)) - 0.5) * saturate(pixels / 13.0);
        const float3 crossSlope = float3(facing.x - dot(facing.yz, here.lean), facing.yz);
        const float3 side = cross(axis, crossSlope);
        float3 normal = normalize(crossSlope + 0.27 * ripple.x * axis + 0.59 * ripple.y * side);
        if (dot(normal, d) > 0.0) normal = -normal;
        const float3 N = mul(normal, frame), mirrored = reflect(view, N);
        const float fresnel = 0.02 + 0.98 * pow(1.0 - saturate(-dot(view, N)), 5.0);
        const float3 mirror = quenchSkyReflection(quenchSkyCube, quenchSkyCubeSampler, mirrored, 0.12);
        // Approximate the clear part as a cylinder. Refract at both sides so
        // each ripple sees a different strip of the sky or the sea beyond it.
        const float3 inside = refract(d, normal, 0.75);
        const float3 across = inside - axis * dot(inside, axis);
        const float3 exit = normal - across * (2.0 * dot(normal, across) / max(dot(across, across), 1e-4));
        const float3 beyondJet = refract(inside, -exit, 1.333);
        const float3 sea = (light.sun + light.sky) * (light.body * 0.78 + 0.026) + light.sky * 0.06;
        const float3 outside = dot(beyondJet, beyondJet) > 0.0 ? mul(beyondJet, frame) : float3(0, -1, 0);
        const float3 sky = quenchSkyReflection(quenchSkyCube, quenchSkyCubeSampler, outside, 0.26);
        const float3 through = lerp(sea, sky, 0.63 * smoothstep(-0.34, 0.50, outside.y));
        const float3 glint = light.sun * (6.0 * pow(saturate(dot(mirrored, L)), 60.0));
        const float run = saturate(p.x / fall);
        const float tornRim = saturate(0.76 * rho2 + 1.6 * (web - 0.45));
        const float white = smoothstep(0.08, 1.0, run + 2.9 * run * (1.0 - run) * (tornRim - 0.45));
        o.colour = lerp(lerp(through, mirror, fresnel) + glint, o.colour, white);
        o.covered *= lerp(0.60 + 0.40 * fresnel, 1.0, white);
    }
    return o;
}

// Vortices that trail from the blade tips and the hub, white with the air they draw. x, y: what those on the near and
// on the far side cover, z, w: m along the ray to them.
float4 plumeTrails(Plume P, float3 e, float3 d, float near) {
    float4 o = 0.0;
    const float r0 = P.s.along.w, a = 1.1 * r0, reach = 9.0 * r0, turn = 3.0 * r0, tau = 2.0 * QUENCH_PI;
    const float2 lean = P.s.bend.xy / P.s.origin.w, q = e.yz - e.x * lean, m = d.yz - d.x * lean;
    const float A = max(dot(m, m), 1e-5), B = dot(q, m), inner = B * B - A * (dot(q, q) - a * a);
    const float pixel = 1.2 * quenchFrame.screen.w;
    // A ray that just misses them still sees their width.
    const float miss = sqrt(max(dot(q, q) - B * B / A, 0.0)) - a;
    [branch] if (miss < 0.3 * r0) {
        const float root = sqrt(max(inner, 0.0));
        for (int k = 0; k < 2; ++k) {
            const float s = (-B + (k ? root : -root)) / A, x = e.x + d.x * s;
            if (s < near || x < 0.0 || x > reach) continue;
            const float2 at = q + m * s;
            const float2 stir = plumeNoise(float3(x / (5.0 * r0) - P.s.clock.x / 32.0, at / (5.0 * r0))) - 0.5;
            const float blade = 3.0 / tau * (atan2(at.y, at.x) - sign(P.s.look.y) * x * tau / turn - P.s.look.w);
            // From the nearest spiral, across it.
            const float off = abs(frac(blade + 0.5 + stir.y * (0.08 + 1.2 * x / reach)) - 0.5) * 0.92 * r0;
            const float thick = r0 * (0.010 + 0.018 * x / reach) * (0.9 + stir.x), wide = max(thick, pixel * s);
            // Only part of a tip vortex holds enough air to catch the light.
            const float whole = smoothstep(-0.15, 0.21, stir.x + 0.11 - 0.29 * x / reach);
            const float aside = max(miss, 0.0);
            o[k] = 0.51 * whole * thick / wide * exp(-(off * off + aside * aside) / (wide * wide)) *
                   smoothstep(reach, 0.3 * reach, x) * P.s.look.z;
            o[k + 2] = s;
        }
    }
    return o;
}

// How far this point of the lens is over the water, from the surface at the lens (m).
float plumeLens(float3 view) {
    const float near = quenchFrame.cameraFwd.w / dot(view, quenchFrame.cameraFwd.xyz);
    const float3 level = quenchMaterial.params[3].xyz;
    return quenchFrame.cameraPos.y + view.y * near - level.x - near * dot(view.xz, level.yz);
}

#if !defined(QUENCH_ENTRY_dry_fs)
// What the water between the lens and a point scatters in.
float3 plumeVeil(PlumeLight light, float3 view, float under, float far) {
    const float3 extinction = light.extinction;
    const float sunRate = max(1.0 - light.slant * view.y, 0.08), skyRate = max(1.0 - view.y, 0.08);
    const float3 sunIn = light.sun * (saturate(quenchFrame.sunDir.y) *
                                      (1.0 + 2.5 * pow(saturate(dot(view, light.bent)), 6.0)));
    return 1.8 * light.body *
           (sunIn * exp(-extinction * light.slant * under) * (1.0 - exp(-extinction * sunRate * far)) / sunRate +
            light.sky * exp(-extinction * under) * (1.0 - exp(-extinction * skyRate * far)) / skyRate);
}

// Metal goes on after a discard, so what need not be drawn is branched around instead.
float4 plumeWet(PlumeVaryings v) {
    const float3 lens = quenchFrame.cameraPos.xyz, view = quenchViewRay(v.position.xy * quenchFrame.screen.zw);
    const float under = -plumeLens(view);
    PlumeStream s;
    s.origin = v.origin;
    s.along = v.along;
    s.right = v.right;
    s.bend = v.bend;
    s.clock = quenchMaterial.params[0];
    s.air = quenchMaterial.params[1];
    s.level = float4(quenchMaterial.baseColor.w, quenchMaterial.surface.xy, quenchMaterial.params[3].w);
    s.look = float4(v.shape.x, quenchMaterial.params[2].xzy);
    s.more = float4(quenchMaterial.params[2].w, 0.0, 0.0, 1.0);
    s.band = float4(1.0, 0.0, 0.0, 0.0);
    const Plume P = plumeOf(s);
    const float3x3 frame = float3x3(s.along.xyz, s.right.xyz, P.up);
    const float3 e = mul(frame, lens - s.origin.xyz), d = mul(frame, view);
    const float near = distance(v.world, lens);
    // The first slab ends where the second begins.
    const bool first = v.shape.z > 0.5 && v.shape.z < 1.5;
    const float far = first ? kSlab * v.shape.w / dot(view, quenchFrame.cameraFwd.xyz) : 1e3;
    float4 seen = 0.0;
    float2 span;
    [branch] if (under > 0.0 && plumeSpan(P, e, d, false, near, far, span)) {
        PlumeSum sum = plumeNothing();
        plumeMarch(P, e, d, span, first ? 1 : int(v.shape.y), plumeDither(v.position.xy), false, 0, sum);
        float4 trails = 0.0;
        [branch] if (s.look.z > 0.01 && v.shape.z < 0.5) trails = plumeTrails(P, e, d, near);
        const bool cloud = sum.through < 0.996;
        [branch] if (cloud || max(trails.x, trails.y) > 0.004) {
            PlumeLight light;
            [branch] if (cloud) {
                const PlumeSeen shaded = plumeShade(P, sum, v.position.xy, lens, view, false, light);
                seen = float4(shaded.colour * exp(-light.extinction * shaded.far) +
                                  plumeVeil(light, view, under, shaded.far),
                              1.0) * shaded.covered;
            } else {
                light = plumeLight(lens + view * max(trails.z, trails.w));
            }
            [branch] if (max(trails.x, trails.y) > 0.0) {
                const float deep = max(under - view.y * trails.z, 0.0);
                const float3 white = 0.95 * (light.sun * saturate(quenchFrame.sunDir.y) *
                                                 exp(-light.extinction * light.slant * deep) +
                                             light.sky * exp(-light.extinction * deep));
                seen += (1.0 - seen.a) * trails.y *
                        float4(white * exp(-light.extinction * trails.w) + plumeVeil(light, view, under, trails.w),
                               1.0);
                seen = lerp(seen,
                            float4(white * exp(-light.extinction * trails.z) + plumeVeil(light, view, under, trails.z),
                                   1.0),
                            trails.x);
            }
        }
    }
    return float4(seen.rgb / max(seen.a, 1e-4), seen.a);
}
#endif

#if defined(QUENCH_ENTRY_surface_fs)
float4 surface_fs(PlumeVaryings v) : SV_Target0 { return plumeWet(v); }
#elif defined(QUENCH_ENTRY_surface_basic_fs)
float4 surface_basic_fs(PlumeVaryings v) : SV_Target0 { return plumeWet(v); }
#elif defined(QUENCH_ENTRY_surface_local_shadows_fs)
float4 surface_local_shadows_fs(PlumeVaryings v) : SV_Target0 { return plumeWet(v); }
#elif defined(QUENCH_ENTRY_dry_fs)

#define PLUME_STREAMS 6
cbuffer PlumeStreamBlock : QUENCH_UNIFORM(3) { // PlumePass::Streams
    PlumeStream plumeStreams[PLUME_STREAMS];
    float4 plumeCount; // x: streams, y: segments of the march, z: height of the sea bed under them
};

struct PlumeDry {
    float4 colour : SV_Target0; // premultiplied
    float depth : SV_Depth;
};

PlumeDry plumeDry(float2 pixel, float3 lens, float3 view, PlumeSum sum) {
    PlumeLight light;
    Plume P = plumeOf(plumeStreams[sum.stream]);
    P.froth = sum.froth;
    PlumeSeen seen = plumeShade(P, sum, pixel, lens, view, true, light);
    // Let the last filaments die into the dispersed bubbles already in the wake map.
    // Keep the full optical path to the bed through the opening gaps.
    const float tail = P.s.band.z * smoothstep(0.32, 0.92, seen.spent);
    const float left = lerp(1.0, 0.80 * smoothstep(0.025, 0.61, seen.covered), tail);
    seen.covered *= left;
    seen.within *= left;

    // Sink thin strands under the wave before evaluating the path to the
    // bed. Looking along a submerged strand, its gaps show water again.
    const float afloat = smoothstep(0.34, 0.89, seen.covered) * (1.0 - seen.spent);
    const float sink = (1.0 - afloat) * seen.lies * max(seen.over + 0.22, 0.0);
    const float along = min(sink / max(-view.y, 0.1), 2.0);
    seen.far += along;
    seen.over += along * view.y;

    // The sea bends and absorbs what this draw leaves at the stream's depth. What shows through the stream's thin
    // parts lies deeper: give it the water that is missing between.
    const float rest = max(lens.y + view.y * seen.far - plumeCount.z, 0.0) * (1.0 / max(-view.y, 0.15) + light.slant);
    const float3 kept = exp(-light.extinction * rest);
    // One share for the bed's three colours: the least, and sand of the usual colour for the rest of the others.
    const float3 falls = light.sun * saturate(quenchFrame.sunDir.y) + light.sky;
    const float share = min(kept.r, min(kept.g, kept.b));
    float3 depths = falls * (light.body * (1.0 - kept) + float3(0.42, 0.38, 0.30) * (kept - share));
    // In the gaps between strands a little scattered light comes from the finer bubbles.
    // Let their contribution die with the stream, including where the eye looks along it.
    depths = lerp(depths, falls * float3(0.33, 0.59, 0.63), 0.38 * seen.bare * seen.within);
    // A lens low over the water looks past the lumps through their holes, not down into the stream.
    const float past = smoothstep(0.5, 1.2, seen.over / max(-view.y, 0.01));
    depths = lerp(depths, seen.colour, past);
    const float clear = 1.0 - seen.covered;
    PlumeDry o;
    const bool open = seen.within < 0.01 || seen.covered < max(0.03, 0.35 * max(past, seen.spent * (1.0 - tail)));
    o.colour = open ? 0.0 : float4(seen.colour * seen.covered + depths * clear, 1.0 - clear * share);
    // As much mist and haze before it as before the water beside it (which fogs itself where this lies under it).
    const float4 fog = fogAt(lens + view * seen.far, lens);
    o.colour.rgb = lerp(o.colour.rgb, fog.rgb * o.colour.a, fog.a);
    o.depth = quenchFrame.cameraFwd.w / (seen.far * dot(view, quenchFrame.cameraFwd.xyz));
    return o;
}

PlumeDry dry_fs(float4 position : SV_Position) {
    const float3 lens = quenchFrame.cameraPos.xyz, view = quenchViewRay(position.xy * quenchFrame.screen.zw);
    const bool over = plumeLens(view) >= 0.0;
    const int count = over ? int(plumeCount.x) : 0;
    float2 spans[PLUME_STREAMS];
    int i;
    for (i = 0; i < count; ++i) {
        const Plume P = plumeOf(plumeStreams[i]);
        const float3x3 frame = float3x3(P.s.along.xyz, P.s.right.xyz, P.up);
        float2 span;
        const bool met = plumeSpan(P, mul(frame, lens - P.s.origin.xyz), mul(frame, view), true,
                                   quenchFrame.cameraFwd.w, 400.0, span);
        spans[i] = met ? span : float2(1e4, 0.0);
    }
    const float dither = plumeDither(position.xy);
    PlumeSum sum = plumeNothing();
    for (i = 0; i < count && sum.through > kRest; ++i) {
        // Front to back.
        int next = 0;
        for (int k = 1; k < count; ++k)
            if (spans[k].x < spans[next].x) next = k;
        if (spans[next].x > 9e3) break;
        Plume P = plumeOf(plumeStreams[next]);
        P.froth = plumeFroth(P, spans[next].x);
        const float3x3 frame = float3x3(P.s.along.xyz, P.s.right.xyz, P.up);
        plumeMarch(P, mul(frame, lens - P.s.origin.xyz), mul(frame, view), spans[next], int(plumeCount.y), dither, true,
                   next, sum);
        spans[next].x = 1e4;
    }
    PlumeDry o;
    o.colour = 0.0;
    o.depth = 0.0;
    [branch] if (sum.through < 0.99) o = plumeDry(position.xy, lens, view, sum);
    if (o.colour.a <= 0.0) discard;
    return o;
}
#endif
#endif
