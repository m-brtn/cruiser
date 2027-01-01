// The steady lamps of the port: what tools/assets/port_night.py has worked out for every face, read at night by all finishes
// of the port but those that are lights themselves. src/sections/PortNight.h describes the field and its atlas.
//
// params[0].z: from lux to the light of the scene, 0 without a field. Less than nothing: it is texture 1 in place of texture 3,
//              which a finish gives to the light that the waves throw back.
// params[0].w: metres from the eye in which the small lamps burn as lights of their own
// params[2]:   the corner of the field in the plan (m), and its tiles along X and Z

static const float portAtlas = 2040., portCorners = 17.;

struct PortLamps {
    float3 plus, minus; // lx on faces that look along the axes of the plan and against them
    float warm, small;  // from cool LED to sodium, and the part of the small lamps that burn as lights of their own near the eye
};

// Near a face, in the frame of the plan.
PortLamps portLamps(Texture2D<float4> field, SamplerState fieldSampler, float3 place) {
    PortLamps l = (PortLamps)0;
    const float2 cell = place.xz - quenchMaterial.params[2].xy, tile = floor(cell / 16.), tiles = quenchMaterial.params[2].zw;
    [branch] if (any(tile < 0.) || any(tile >= tiles)) return l;
    const float t = (place.y - .2) / 1.3;
    const float k = clamp(min(min(t, 3. + t / 2.), min(6. + t / 4., 9. + t / 8.)), 0., 12.999);
    const int number = int((floor(k) * tiles.y + tile.y) * tiles.x + tile.x);
    const float4 entry = round(field.Load(int3(number % int(portAtlas), number / int(portAtlas), 0)) * 255.);
    const float2 places = entry.xz + 256. * entry.yw;
    [branch] if (places.x + places.y < 1.) return l;
    uint wide, high;
    field.GetDimensions(wide, high);
    const float rows = ceil(14. * tiles.x * tiles.y / portAtlas);
    const float2 inside = cell - 16. * tile + .5, texel = 1. / float2(wide, high);
    const float2 row = floor(places / 60.);
    const float2 low = (float2((places.x - 60. * row.x) * 2., row.x) * portCorners + float2(0., rows) + inside) * texel;
    const float2 up = (float2((places.y - 60. * row.y) * 2., row.y) * portCorners + float2(0., rows) + inside) * texel;
    const float2 beside = float2(portCorners * texel.x, 0.);
    const float4 a = lerp(field.SampleLevel(fieldSampler, low, 0.), field.SampleLevel(fieldSampler, up, 0.), frac(k));
    const float4 b = lerp(field.SampleLevel(fieldSampler, low + beside, 0.), field.SampleLevel(fieldSampler, up + beside, 0.), frac(k));
    l.plus = 400. * a.rgb * a.rgb * a.rgb;
    l.minus = 400. * b.rgb * b.rgb * b.rgb;
    l.warm = a.w;
    l.small = b.w;
    return l;
}

// From the world to the axes of the plan.
float3 portTurned(float3 way) { return float3(dot(way, portAxis()), way.y, dot(way, portAcross())); }

void portNight(inout QuenchSurface s, QuenchSurfaceInput i) {
    const float side = quenchMaterial.params[0].z, gain = abs(side) * bayDusk();
    [branch] if (i.custom.x < .5 || gain < 1e-4) return;
    const float2 plan = portPlan(i.world);
    const float3 place = float3(plan.x, i.world.y, plan.y) + .3 * portTurned(i.normal);
    PortLamps l;
    [branch] if (side > 0.) l = portLamps(quenchTexture3, quenchSampler3, place);
    else l = portLamps(quenchTexture1, quenchSampler1, place);
    // A small lamp comes in as the field gives way, over the same metres (Site::light).
    const float reach = quenchMaterial.params[0].w;
    const float kept = 1. - l.small * (1. - smoothstep(.5 * reach, reach + .01, distance(i.world, quenchFrame.cameraPos.xyz)));
    l.plus *= kept;
    l.minus *= kept;
    const float3 flux = l.plus - l.minus, n = portTurned(s.normal);
    // For a single lamp the first term alone is exact. The second is what comes from both sides at once.
    const float lux = max(0., dot(flux, n)) + dot(n * n, min(l.plus, l.minus));
    // Rough metal without a diffuse part still shows the light around it.
    float3 light = s.albedo * lux * lerp(1., s.roughness, s.metallic);
    const float strength = length(flux);
    [branch] if (strength > .05 && s.roughness < .8) {
        // One way stands for all lamps. The less they agree, the wider is the highlight.
        const float3 to = flux / strength, v = portTurned(i.view), h = normalize(to + v);
        const float a = saturate(max(s.roughness * s.roughness, .05) + .5 * (1. - strength / max(length(l.plus + l.minus), 1e-3)));
        const float nh = saturate(dot(n, h)), nl = saturate(dot(n, to)), nv = max(dot(n, v), 1e-3), d = nh * nh * (a * a - 1.) + 1.;
        const float3 f0 = lerp(.04, s.albedo, s.metallic);
        const float3 glint = (a * a / (d * d)) * (f0 + (1. - f0) * pow(1. - saturate(dot(v, h)), 5.)) * .5 / max(lerp(2. * nl * nv, nl + nv, a), 1e-3);
        // Many streaks side by side on a wet yard are no sheet of white: the wider a highlight, the less it may shine. What is smoother
        // than .3 mirrors the masts themselves (LightDesc::highlightRange), and only the small lamps have no such image.
        light += strength * nl * glint / (1. + glint * a / .15) * lerp(saturate((s.roughness - .22) * 12.5), 1., l.small);
    }
    // What stands within a metre is finer than the field. The frame's own occlusion gives it its foot on the ground.
    float open = s.occlusion;
    [branch] if ((uint(quenchFrame.options.w) & 2u) != 0u)
        open *= quenchRayMask.SampleLevel(quenchRayMaskSampler, i.pixel * quenchFrame.screen.zw, 0.).a;
    s.emissive += light * lerp(float3(.827, 1.031, 1.199), float3(1.792, .842, .233), l.warm) * (gain * open / 3.14159265);
}
