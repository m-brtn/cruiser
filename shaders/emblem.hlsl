// The studio sign uses Saltwind's print surface. Keep the emblem in
// its texture, including the edge normal, roughness and signed distance.
#include "quench/Bindings.hlsli"
#include "quench/Frame.hlsli"

cbuffer Glass : QUENCH_UNIFORM(1) {
    float4x4 pose; // rigid frame at the centre of the print
    float4 mark;   // studio lights xz, metres per artwork unit, relief thickness in units
};

struct SailVertex {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    float3 world : TEXCOORD1;
};

static const float2 extent = float2(48, 31);

#if defined(QUENCH_ENTRY_sails_vs)
SailVertex sails_vs(float3 local : TEXCOORD0) {
    SailVertex o;
    // The exported yard-flag has its origin at the foot of the print.
    o.uv = float2(.5 + local.x / 3.6, 1 - local.y / 2.1);
    float2 xy = (o.uv - .5) * float2(1, -1) * extent * mark.z;
    o.world = mul(pose, float4(xy, 0, 1)).xyz;
    o.position = mul(quenchFrame.viewProjStable, float4(o.world, 1));
    return o;
}
#endif

#if defined(QUENCH_ENTRY_sails_fs)
Texture2D<float4> artwork : QUENCH_TEXTURE(0);
SamplerState detail : QUENCH_SAMPLER(0);
Texture2D<float4> pool : QUENCH_TEXTURE(1);
SamplerState linearClamp : QUENCH_SAMPLER(1);
Texture2D<float> depth : QUENCH_TEXTURE(2);
SamplerState pointClamp : QUENCH_SAMPLER(2);

// Two long softboxes over the pool.
float studioReflection(float3 world, float3 R, float roughness) {
    // The sign and its overhead strips face the other end of the studio.
    R.xz = -R.xz;
    float2 p = mark.xy - world.xz + R.xz * (4.2 - world.y) / max(.06, R.y);
    p.x += .3 * p.y;
    float2 d = abs(float2(p.x + 1.65, p.x - 2.45));
    float2 strip = 1 - smoothstep(float2(.035, .14), float2(.14, .3) + roughness, d);
    float panels = dot(strip, float2(1.2, .5)) + .11 * exp2(-.64 * d.y * d.y);
    panels *= smoothstep(.08, .5, R.y) * (1 - smoothstep(3, 5, abs(p.y + 1)));
    // Narrow white highlights follow the polished shoulder even at grazing angles.
    float band = abs(dot(R, float3(.51, .85, -.13)) - .33);
    float fill = .32 * exp2(-20 * band) + 1.65 * (1 - smoothstep(.002,.016,band));
    const float ceiling = .025 + .18 * smoothstep(-.25, .85, R.y);
    const float reflected = ceiling + panels + fill;
    return reflected;
}

float2 screen(float3 world) {
    float4 clip = mul(quenchFrame.viewProjStable, float4(world, 1));
    return .5 + float2(.5, -.5) * clip.xy / max(.001, clip.w);
}

float sceneDepth(float2 uv) {
    return quenchFrame.cameraFwd.w / max(1e-7, depth.SampleLevel(pointClamp, uv, 0));
}

// A shallow crown on each polished face, in the axes of the Saltwind print.
// This gives the two faces a slightly different normal even away from the rim.
// The rear is flat. Heights and slopes are optical estimates in artwork units.
float3 crown(float2 uv) {
    const float2 xy = (uv - .5) * float2(1, -1) * extent;
    const float2 across = normalize(float2(25, -21));
    const float u = dot(xy, across);
    float2 offset, slope;
    if (u < 2.5) {
        offset = xy - float2(-5, 0);
        slope = .021 * dot(offset, across) * across + .0016 * offset;
    } else {
        offset = xy - float2(10.5, -3.5);
        slope = offset * float2(.0075, .0045);
    }
    return float3(slope, max(0, .54 - .5 * dot(slope, offset)));
}

// Intersect the actual path with the pool, including rays that reach the water
// before leaving the glass. The waves are small compared to the studio.
float3 poolHit(float3 entry, float3 back, float3 outgoing, float height) {
    float fraction = saturate((entry.y - height) / max(.001, entry.y - back.y));
    float beyond = clamp((back.y - height) / max(.001, -outgoing.y), 0, 16);
    return lerp(entry, back, fraction) + outgoing * beyond;
}

float2 tracePool(float2 here, float3 entry, float3 back, float3 outgoing) {
    if (dot(outgoing, quenchFrame.cameraFwd.xyz) <= .05) return here;
    // The sample at the mean waterline gives the wave height along the displaced
    // sightline. The original, unrefracted depth only decides foreground coverage.
    const float3 hit = poolHit(entry, back, outgoing, 0);
    const float3 eye = quenchFrame.cameraPos.xyz;
    const float scale = sceneDepth(screen(hit)) / max(.01, quenchViewDepth(hit));
    const float height = clamp(eye.y + (hit.y - eye.y) * scale, -.09, .09);
    const float2 at = screen(poolHit(entry, back, outgoing, height));
    const float2 border = min(at, 1 - at);
    return lerp(here, at, smoothstep(0, .025, min(border.x, border.y)));
}

float4 sails_fs(SailVertex i) : SV_Target0 {
    const float2 uv = i.uv;
    const float3 ray = normalize(i.world - quenchFrame.cameraPos.xyz);
    const float3x3 axes = (float3x3)pose;
    const float4 front = artwork.Sample(detail, uv);
    const float distance = (front.a - .5) * 3.2;
    // Cast through the relief along the view ray. Its return is narrower
    // than the gap between the two sails for the whole camera move.
    const float3 view = mul(-ray, axes);
    const float2 back = uv + mark.w * float2(-view.x, view.y) / (max(view.z, .35) * extent);
    const float4 last = artwork.Sample(detail, saturate(back));
    float coverage = max(front.a, last.a);
    float2 deepest = back;
    // At a rounded corner the deepest sample can be between the faces.
    // Bisect at the tangent so a close pass never shows a stack of thin slices.
    const float2 dx = ddx(uv), dy = ddy(uv);
    const float2 slope = float2(dot(front.rg * 255 - 128, view.xy), dot(last.rg * 255 - 128, view.xy));
    [branch] if (slope.x > 0 && slope.y < 0 && front.a < .55) {
        float2 lo = uv, hi = back;
        [unroll] for (int step = 0; step < 6; ++step) {
            const float2 mid = (lo + hi) * .5;
            const float4 sample = artwork.SampleGrad(detail, saturate(mid), dx, dy);
            if (sample.a > coverage) {
                coverage = sample.a;
                deepest = mid;
            }
            if (dot(sample.rg * 255 - 128, view.xy) > 0) lo = mid;
            else hi = mid;
        }
    }
    // The side takes its normal where the ray enters the glass, even when
    // the same ray leaves through the adjacent edge before reaching the back.
    float2 edge = (front.rg * 255 - 128) / 127;
    [branch] if (front.a < .5 && coverage >= .5) {
        float2 hit = lerp(uv, deepest, (.5 - front.a) / (coverage - front.a));
        float4 side = artwork.SampleGrad(detail, saturate(hit), dx, dy);
        hit = lerp(uv, hit, saturate((.5 - front.a) / max(.001, side.a - front.a)));
        edge = (artwork.SampleGrad(detail, saturate(hit), dx, dy).rg * 255 - 128) / 127;
    }
    const float silhouette = saturate(.5 + (coverage - .5) / max(fwidth(coverage), .0001));
    const float2 here = screen(i.world);
    const float frontDepth = quenchViewDepth(i.world);
    const float behind = sceneDepth(here);
    if (silhouette <= 0 || behind < frontDepth - .002) discard;

    // Even through parallel faces the ray travels sideways inside the glass.
    // The rounded shoulders also change the direction in which it emerges.
    const float bevel = 1 - smoothstep(-.02, .54, distance);
    const float3 face = crown(uv);
    const float3 n = normalize(float3(lerp(face.xy, edge, bevel), 1.001 - bevel));
    const float ior = 1.5;
    const float3 inside = refract(-view, n, 1 / ior);
    const float path = (mark.w + face.z * (1 - bevel)) / max(.28, -inside.z);
    const float2 exitUV = uv + path * float2(inside.x, -inside.y) / extent;
    const float4 rear = artwork.SampleGrad(detail, exitUV, dx, dy);
    const float rim = 1 - smoothstep(.01, .16, (rear.a - .5) * 3.2);
    const float2 rearEdge = (rear.rg * 255 - 128) / 127;
    const float3 rearNormal = normalize(float3(rearEdge * rim, rim - 1.001));
    const float3 through = refract(inside, -rearNormal, ior);
    const float3 exitPoint = i.world + mul(axes, inside) * (path * mark.z);
    const float2 sampleUV = tracePool(here, i.world, exitPoint, mul(axes, through));
    const float3 transmitted = pool.SampleLevel(linearClamp, sampleUV, 0).rgb;

    // A ray beyond the critical angle sees the studio in the glass instead of the pool.
    const float internal = 1 - smoothstep(.745, .79, dot(inside, rearNormal));
    const float fresnel = .077 + .923 * pow(1 - saturate(dot(n, view)), 5);
    const float3 reflected = reflect(ray, mul(axes, n));
    const float light = studioReflection(i.world, reflected, front.b * .43);
    const float3 colour = lerp(transmitted, light.xxx, lerp(fresnel, 1, internal));
    return float4(colour * silhouette, silhouette);
}
#endif
