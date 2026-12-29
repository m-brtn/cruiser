// The studio sign uses Saltwind's print surface. Keep the emblem in
// its texture, including the edge normal, roughness and signed distance.
#define QUENCH_SURFACE_LOCAL
#define QUENCH_SURFACE_ENVIRONMENT studioReflection
#include "quench/Surface.hlsli"

#if defined(QUENCH_STAGE_FRAGMENT)
// Two long softboxes over the pool. Let Quench apply Fresnel and the screen reflection.
float4 studioReflection(QuenchSurfaceInput i, QuenchSurface s, float3 R, float roughness,
                        float3 sun, inout float3 ambient) {
    // The sign and its overhead strips face the other end of the studio.
    R.xz = -R.xz;
    float2 p = i.custom.xy - i.world.xz + R.xz * (4.2 - i.world.y) / max(.06, R.y);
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
    return float4(reflected.xxx, 1);
}

QuenchSurface sails(QuenchSurfaceInput i) {
    // The exported yard-flag has its origin at the foot of the print.
    const float2 uv = float2(.5 + i.local.x / 3.6, 1 - i.local.y / 2.1);
    const float4 front = quenchTexture0.Sample(quenchSampler0, uv);
    const float distance = (front.a - .5) * 3.2;
    // Cast through the relief along the view ray. Its return is narrower
    // than the gap between the two sails for the whole camera move.
    const float3 view = mul(i.axes, i.view);
    const float2 back = uv + 1.15 * float2(-view.x, view.y) / (max(view.z, .35) * float2(48, 31));
    const float4 last = quenchTexture0.Sample(quenchSampler0, saturate(back));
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
            const float4 sample = quenchTexture0.SampleGrad(quenchSampler0, saturate(mid), dx, dy);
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
        float4 side = quenchTexture0.SampleGrad(quenchSampler0, saturate(hit), dx, dy);
        hit = lerp(uv, hit, saturate((.5 - front.a) / max(.001, side.a - front.a)));
        edge = (quenchTexture0.SampleGrad(quenchSampler0, saturate(hit), dx, dy).rg * 255 - 128) / 127;
    }
    const float bevel = 1 - smoothstep(-.02, .54, distance);
    const float3 n = normalize(float3(edge * bevel, 1 - bevel));
    // Trace the back bevel within the relief. The transparent pass draws
    // over the moving pool, whose depth hides the submerged part of the print.
    const float3 inside = refract(-view, n, 1 / 1.5);
    const float path = 1.15 / max(.28, -inside.z);
    const float2 exitUV = uv + path * float2(inside.x, -inside.y) / float2(48, 31);
    const float4 rear = quenchTexture0.Sample(quenchSampler0, saturate(exitUV));
    const float rim = 1 - smoothstep(.01, .16, abs((rear.a - .5) * 3.2));
    // At the rear bevel the refracted ray can meet the glass-air boundary
    // beyond its critical angle. Soften the transition around cos(41.8°).
    const float2 rearEdge = (rear.rg * 255 - 128) / 127;
    const float3 rearNormal = normalize(float3(rearEdge * rim, rim - 1.001));
    const float rimReflection = rim * (1 - smoothstep(.70, .79, abs(dot(inside, rearNormal))));
    // Only the silhouette clips the clear coat. Quench keeps its reflection
    // over the transmitted water even where the glass body is nearly clear.
    const float silhouette = saturate(.5 + (coverage - .5) / max(fwidth(coverage), .0001));
    QuenchSurface s = (QuenchSurface)0;
    s.normal = mul(n, i.axes);
    s.opacity = silhouette * lerp(.055, .24, max(bevel, rimReflection));
    s.roughness = front.b * .43;
    s.coat = silhouette;
    s.coatRoughness = .07;
    s.coatReflectance = lerp(.077, .46, rimReflection);
    s.occlusion = 1;
    s.anisotropyDirection = i.axes[0];
    return s;
}
#endif

#define QUENCH_SURFACE sails
#include "quench/SurfaceEntries.hlsli"
