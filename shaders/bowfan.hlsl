// The water that a hull under way turns aside at her shoulders: src/sections/BowFan.h.
//
// The mesh, its way through the air and the place of the drops are those of the engine's bow wave (BowSpray.cpp,
// bow_spray.hlsl), which keeps the sheet closed up to its crest. On a heavy boat that goes into a wave it then stood
// 1.5 m high beside her as one smooth white dome with her shadow cut into it. Here the water comes off the hull in one
// piece, a hand's breadth of it still glassy, and falls apart on its way up into tongues, clots and drops.
// custom.xyzw = travel in sheet lengths, coverage, side seed, the length of the water's flight at full speed (m).
#define QUENCH_SURFACE_NO_RAIN
#define QUENCH_SURFACE_NO_SNOW
#define QUENCH_SURFACE_BACKLIGHT 0.55
#define QUENCH_SURFACE_SUN_FILTER fanSun
#include "quench/Surface.hlsli"

static const float kSweep = 0.80; // kSpraySweep in BowSpray.cpp

// As in bow_spray.hlsl: the arc of the flight (sprayArc in BowSpray.cpp, the drops start on it) with its crests.
float2 parcel(float2 uv, float4 data) { return float2(uv.x - data.x, uv.y + data.z); }
float crest(float2 p) {
    const float swell = valueNoise(p * float2(2.4, 4.7));
    return 0.64 * swell + 0.36 * valueNoise(p * float2(6.7, 13.4) + swell);
}
float envelope(float v) { return smoothstep(0.0, 0.20, v) * (1.0 - smoothstep(0.58, 1.0, v)); }
float3 lifted(float2 uv, float4 custom) {
    const float2 p = parcel(uv, custom);
    const float pulse = crest(p) - 0.5;
    const float rim = valueNoise(p * float2(6.0, 28.0)) - 0.5;
    const float spread = uv.x * (0.34 * pulse + 0.10 * rim);
    const float height = 3.73 * uv.x * (1.0 - uv.x) - 0.07 - 0.56 * uv.x * uv.x;
    const float raised = envelope(uv.y) * (0.84 + pulse * 0.90 + rim * 0.14);
    return float3(0.52 * uv.y + (1.94 - 0.72 * uv.y) * uv.x + spread, min(0.0, height) + max(0.0, height) * raised,
                  3.65 * uv.y + (2.6 + 0.75 * uv.y) * uv.x + kSweep * uv.x - 0.52 * spread);
}
void liftFan(inout QuenchVertexIn v, InstanceData instance) {
    v.position = lifted(v.uv, instance.custom);
    // Its size along the flight and along the hull (m), how high the place flies (1: the middle of a crest), and how
    // squarely it is seen (0: from its edge).
    const float2 step = 0.5 / float2(40.0, 64.0);
    const float3 u = lifted(v.uv + float2(step.x, 0.0), instance.custom) - lifted(v.uv - float2(step.x, 0.0), instance.custom);
    const float3 w = lifted(v.uv + float2(0.0, step.y), instance.custom) - lifted(v.uv - float2(0.0, step.y), instance.custom);
    const float3 across = mul(instance.normalMatrix, float4(cross(u, w), 0.0)).xyz;
    const float3 toEye = quenchFrame.cameraPos.xyz - mul(instance.model, float4(v.position, 1.0)).xyz;
    const float3x3 axes = (float3x3)instance.model;
    v.color = float4(instance.custom.w, 3.65 * length(float3(axes[0][2], axes[1][2], axes[2][2])),
                     1.28 * v.position.y, dot(across, toEye) / max(length(across) * length(toEye), 1e-6));
}

#if defined(QUENCH_STAGE_FRAGMENT)
// Light goes round in froth. The shadow of the boat, which lies along this water most of the day, cut it in two with a
// hard edge, so little of it is left.
float fanSun(QuenchSurfaceInput i, float visibility) { return lerp(0.80, 0.92, visibility); }

float2 fanHash(float2 p) {
    const float3 q = frac(float3(p.x, p.y, p.x) * float3(0.1031, 0.1030, 0.0973));
    const float3 r = q + dot(q, q.yzx + 33.33);
    return frac((r.xx + r.yz) * r.zy);
}
// Discs scattered `often` to a metre, drawn out along the flight: 1 in one of them. Too small to be seen they become
// the `share` that they hide.
float fanDrops(float2 p, float often, float share, float footprint) {
    const float unseen = smoothstep(0.25 / often, 0.60 / often, footprint);
    [branch] if (unseen >= 1.0 || share <= 0.002) return share;
    const float2 at = p * often * float2(0.55, 1.0), cell = floor(at), f = at - cell;
    float nearest = 64.0;
    [unroll] for (int j = -1; j <= 1; ++j) {
        [unroll] for (int k = -1; k <= 1; ++k) {
            const float2 o = float2(k, j), h = fanHash(cell + o), d = o + h - f;
            const float size = 0.20 + 0.45 * frac(h.x * 13.7 + h.y * 5.3);
            nearest = min(nearest, length(d) / size);
        }
    }
    const float size = 1.55 * sqrt(-log(max(1.0 - share, 0.02)));
    return lerp(saturate(0.5 + 0.35 * (size - nearest) / max(footprint * often, 0.03)), share, unseen);
}

QuenchSurface bowFan(QuenchSurfaceInput i) {
    QuenchSurface s = quenchStandardSurface(i);
    if (dot(s.normal, i.view) < 0.0) s.normal = -s.normal; // a mirrored sheet has its winding reversed
    const float2 laid = i.uv * i.color.xy;
    const float footprint = max(length(ddx(laid)), length(ddy(laid)));
    // A place that flies with the water (m), bent a little, or its pattern would stand in rows.
    const float2 flown = float2(laid.x - i.custom.x * i.color.x, laid.y + i.custom.z);
    const float2 bend = float2(valueNoise(flown * 1.3 + 3.0), valueNoise(flown * 1.3 + 47.0)) - 0.5;
    const float2 q = flown + 0.46 * bend;

    // Tongues along the flight, clots in them, and the ragged edge of both.
    const float tongues = valueNoise(q * float2(0.55, 2.6) + 11.0);
    const float clots = valueNoise(q * float2(1.7, 4.1) + 29.0);
    const float torn = valueNoise(q * float2(5.2, 11.0) + 5.0);
    const float fine = valueNoise(q * float2(13.0, 27.0) + 71.0);
    const float seen = 1.0 - smoothstep(0.03, 0.10, footprint);
    const float body = 0.40 * tongues + 0.30 * clots + 0.20 * torn + 0.10 * lerp(0.5, fine, seen);

    const float v = i.uv.y + 0.14 * (clots - 0.5);
    const float ends = smoothstep(0.0, 0.16, v) * (1.0 - smoothstep(0.55, 0.95, v));
    // How far it has fallen apart: along its way, and sooner where it flies high.
    const float apart = smoothstep(0.02, 0.62, i.uv.x + 0.16 * (tongues - 0.5)) + 0.30 * smoothstep(0.55, 1.15, i.color.z);
    const float cut = lerp(0.22, 0.66, saturate(apart)) + 0.40 * (1.0 - i.custom.y * ends);
    const float whole = smoothstep(cut - 0.05, cut + 0.15, body);
    // Shreds have come off them, with fine drops round both. Seen as discs of one size the drops made a dotted pattern.
    const float near = smoothstep(cut - 0.26, cut + 0.06, body) * i.custom.y * ends;
    const float shreds = near * smoothstep(0.50, 0.72, lerp(0.5, 0.45 * torn + 0.55 * fine, seen) + 0.20 * (near - 0.5));
    const float edge = abs(i.color.w);
    s.opacity = 1.0 - (1.0 - 0.92 * whole) * (1.0 - 0.75 * shreds) *
                          (1.0 - fanDrops(q + 31.0, 47.0, 0.24 * near * near, footprint));
    s.opacity *= smoothstep(0.04, 0.60, edge) * (1.0 - smoothstep(0.80, 1.0, i.uv.x)) * quenchClearance(i, 0.22);

    // Lumps with lit tops in place of the sheet's own even curve.
    const float3 along = normalize(i.tangent.xyz), beside = -i.tangent.w * cross(i.normal, along);
    const float2 lumps = float2(valueNoise(q * 3.3 + 83.0), valueNoise(q * 3.3 + 131.0)) - 0.5 +
                         0.6 * (float2(torn, valueNoise(q * 8.7 + 17.0)) - 0.5);
    s.normal = normalize(0.55 * s.normal + float3(0.0, 0.45, 0.0) + 1.1 * (along * lumps.x + beside * lumps.y));
    // Glassy for a hand's breadth at the hull.
    const float white = smoothstep(0.02, 0.13, i.uv.x + 0.10 * (tongues - 0.5));
    s.albedo = lerp(float3(0.30, 0.55, 0.56), float3(0.92, 0.95, 0.96), white) *
               (0.70 + 0.26 * smoothstep(0.30, 0.75, body));
    s.backlightTint = (float3)1.0;
    // The sky lights it as it lights the foam on the sea (water.hlsl), so that the one runs into the other.
    s.occlusion = 0.0;
    s.emissive = s.albedo * quenchFrame.skyAmbient.rgb;
    s.roughness = 0.80;
    return s;
}
#endif
#define QUENCH_SURFACE bowFan
#define QUENCH_SURFACE_VERTEX liftFan
#include "quench/SurfaceEntries.hlsli"
