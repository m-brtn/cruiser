// Light, haze and noise for what is marched in the water: the drives' streams (plume.hlsl) and sand off the bed
// (silt.hlsl). Fragment stage. The material holds the water's absorption in baseColor.rgb, its scattering in
// emissive.rgb and the surface at the lens in params[3].xyz (height, slopes along x and z). Its texture 0 is
// WashPlume::noise.
#if !defined(CRUISER_SEA_LIGHT)
#define CRUISER_SEA_LIGHT

// Two fields of a tiling 64^3 volume, its slices side by side in a texture that repeats (WashPlume::noise): x:
// billows, y: smooth noise.
float2 plumeNoise(float3 p) {
    const float z = 64.0 * frac(p.z), slice = floor(z);
    const float2 uv = float2(slice / 64.0 + (64.0 * frac(p.x) + 1.0) / 4224.0, p.y);
    const float4 s = quenchTexture0.SampleLevel(quenchSampler0, uv, 0.0);
    return lerp(s.xy, s.zw, z - slice);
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

// How far this point of the lens is over the water, from the surface at the lens (m).
float plumeLens(float3 view) {
    const float near = quenchFrame.cameraFwd.w / dot(view, quenchFrame.cameraFwd.xyz);
    const float3 level = quenchMaterial.params[3].xyz;
    return quenchFrame.cameraPos.y + view.y * near - level.x - near * dot(view.xz, level.yz);
}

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

#endif
