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
    const float2 width = float2(.14, .3) + roughness;
    const float2 spread = max(width, .65 * fwidth(p.x));
    float2 strip = (1 - smoothstep(float2(.035, .14), spread, d)) * width / spread;
    float panels = dot(strip, float2(1.2, .5)) + .11 * exp2(-.64 * d.y * d.y);
    panels *= smoothstep(.08, .5, R.y) * (1 - smoothstep(3, 5, abs(p.y + 1)));
    // The polish is drawn after TAA. Filter the thin reflection over a pixel
    // on the rounded shoulder or it breaks into dots as the camera moves.
    const float band = dot(R, float3(.51, .85, -.13)) - .33;
    const float footprint = max(.018, .8 * fwidth(band));
    float fill = .32 * exp2(-20 * abs(band)) + 1.65 * (1 - smoothstep(0, footprint, abs(band))) * .018 / footprint;
    const float ceiling = .025 + .18 * smoothstep(-.25, .85, R.y);
    return ceiling + panels + fill;
}

float2 screen(float3 world) {
    float4 clip = mul(quenchFrame.viewProjStable, float4(world, 1));
    return .5 + float2(.5, -.5) * clip.xy / max(.001, clip.w);
}

float sceneDepth(float2 uv) {
    return quenchFrame.cameraFwd.w / max(1e-7, depth.SampleLevel(pointClamp, uv, 0));
}

// A ray leaves a parallel slab in the incident direction, displaced by the
// distance it travelled inside. Project that offset at the depth of the pool.
// Limit the projection to the near pool so it stays continuous at the horizon.
float3 throughGlass(float2 here, float3 entry, float3 ray, float3 travel, float depthBehind) {
    const float3 exitPoint = entry + travel;
    const float farSide = quenchViewDepth(exitPoint);
    const float gap = max(0, depthBehind - farSide);
    const float run = gap / (1 + gap * .5);
    const float3 hit = exitPoint + ray * (run / max(.1, dot(ray, quenchFrame.cameraFwd.xyz)));
    const float2 at = screen(hit);
    const float2 border = min(at, 1 - at);
    const float inFrame = smoothstep(0, .035, min(border.x, border.y));
    const float atDepth = sceneDepth(at);
    const float eyeHeight = quenchFrame.cameraPos.y;
    const float sampleHeight = eyeHeight + (hit.y - eyeHeight) * atDepth / max(.01, quenchViewDepth(hit));
    // Outside the wave envelope the sample can be the dark studio wall.
    const float water = 1 - smoothstep(.10, .20, abs(sampleHeight));
    const float clear = smoothstep(0, .06, min(depthBehind, atDepth) - quenchViewDepth(entry));
    // Blend samples, never coordinates. Compressing the entire offset into
    // the last few pixels of a shot folds the water back on itself.
    const float3 straight = pool.SampleLevel(linearClamp, here, 0).rgb;
    const float3 bent = pool.SampleLevel(linearClamp, at, 0).rgb;
    return lerp(straight, bent, inFrame * water * clear);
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
    float2 entryUV = uv;
    [branch] if (front.a < .5 && coverage >= .5) {
        float2 hit = lerp(uv, deepest, (.5 - front.a) / (coverage - front.a));
        float4 side = artwork.SampleGrad(detail, saturate(hit), dx, dy);
        hit = lerp(uv, hit, saturate((.5 - front.a) / max(.001, side.a - front.a)));
        entryUV = hit;
        edge = (artwork.SampleGrad(detail, saturate(hit), dx, dy).rg * 255 - 128) / 127;
    }
    const float silhouette = saturate(.5 + (coverage - .5) / max(fwidth(coverage), .0001));
    const float2 here = screen(i.world);
    // A visible return starts behind the print plane. Test coverage against
    // the actual entry point so a passing crest hides the side as well.
    const float entryDepth = length((entryUV - uv) * extent) / max(length(view.xy), .001);
    const float3 entry = i.world + ray * (entryDepth * mark.z);
    const float behind = sceneDepth(here);
    const float gap = behind - quenchViewDepth(entry);
    if (silhouette <= 0 || gap <= 0) discard;

    // Keep the side and bevel normals local to the polished shoulder. In
    // particular, a grazing reflection must not black out the entire face.
    const float bevel = 1 - smoothstep(-.02, .54, distance);
    const float3 n = normalize(float3(edge * bevel, 1.001 - bevel));
    const float3 inside = refract(-view, float3(0, 0, 1), 1 / 1.5);
    const float path = max(0, mark.w - entryDepth * view.z) / -inside.z;
    const float3 travel = mul(axes, inside) * (path * mark.z);
    const float3 transmitted = throughGlass(here, entry, ray, travel, behind);

    const float2 exitUV = entryUV + path * float2(inside.x, -inside.y) / extent;
    const float4 rear = artwork.SampleGrad(detail, exitUV, dx, dy);
    const float rim = 1 - smoothstep(-.09, .18, (rear.a - .5) * 3.2);
    const float fresnel = .077 + .923 * pow(1 - saturate(dot(n, view)), 5);
    const float3 reflected = reflect(ray, mul(axes, n));
    const float light = studioReflection(entry, reflected, front.b * .43);
    const float reflection = lerp(fresnel, 1, rim * .48);
    const float3 colour = lerp(transmitted, light.xxx, reflection);
    const float opacity = silhouette * smoothstep(0, .012, gap);
    return float4(colour * opacity, opacity);
}
#endif
