// What rays see of the ground and of the painted boats (sand.hlsl, shore.hlsl, cay.hlsl): the light that their colours
// send on, without the grain. The meshes of the ground carry shade and growth in their UVs and its textures are blades
// and gravel. Read as maps of roughness and relief they gave the beach mirrors and terraces.
#include "quench/Surface.hlsli"

#if defined(QUENCH_STAGE_FRAGMENT)
#include "BayGround.hlsli"
#include "BayLamps.hlsli"
// The big island's ground by its maps alone: what a few metres of it look like.
QuenchSurface bayHit(QuenchSurfaceInput i) {
    QuenchSurface s = (QuenchSurface)0;
    const float2 uv = bayUV(i.world.xz);
    const float4 soil = quenchTexture1.SampleLevel(quenchSampler1, uv, 0.0);
    const float4 growth = quenchTexture2.SampleLevel(quenchSampler2, uv, 0.0);
    s.albedo = bayGrass(smoothstep(0.22, 0.80, soil.z), 0.5);
    s.albedo = lerp(s.albedo, float3(0.052, 0.058, 0.024), 0.62 * growth.y);
    s.albedo = lerp(s.albedo, bayRock(0.5), smoothstep(0.40, 0.60, soil.x));
    s.albedo = lerp(s.albedo, baySand(0.45), smoothstep(0.38, 0.56, soil.y));
    // Rays do not meet the pictures of the far woods. Where a wood stands they see its leaves, also over the sand behind a
    // beach.
    s.albedo = lerp(s.albedo, bayLeaves(0.42) * 0.8, smoothstep(0.05, 0.6, growth.x));
    s.emissive = s.albedo * bayLamplight(growth.z);
    s.opacity = 1.0;
    s.normal = i.normal;
    s.roughness = quenchMaterial.surface.x;
    s.occlusion = 1.0;
    s.anisotropyDirection = i.tangent.xyz;
    s.backlightTint = float3(1.0, 1.0, 1.0);
    return s;
}

QuenchSurface coastHit(QuenchSurfaceInput i) {
    if (quenchMaterial.params[3].w == 7.0) return bayHit(i);
    const float4 finish = quenchMaterial.params[1];
    const float kind = quenchMaterial.params[2].z; // 0 the home island, 1 a key, 2 and 3 plain rock and far keys
    const bool atlas = finish.x == -2.0 && finish.z > 0.5;
    const bool fleet = finish.x == -6.0;
    if (!atlas && !fleet && (finish.x != 0.0 || finish.y > 0.5 || kind > 1.5)) return quenchStandardSurface(i);

    QuenchSurface s = (QuenchSurface)0;
    s.albedo = i.color.rgb * quenchMaterial.baseColor.rgb;
    s.opacity = 1.0;
    s.normal = i.normal;
    s.roughness = quenchMaterial.surface.x;
    s.occlusion = 1.0;
    s.anisotropyDirection = i.tangent.xyz;
    s.backlightTint = float3(1.0, 1.0, 1.0);
    if (fleet) return s;
    const float4 map = quenchTexture0.SampleLevel(quenchSampler0, atlas ? float2(abs(i.uv.x), i.uv.y) : i.uv, 0.0);
    s.albedo *= map.rgb;
    if (atlas) {
        s.metallic = quenchMaterial.surface.y;
        return s;
    }

    // The means over a metre of the sand, the litter under the trees and the turf of sand.hlsl.
    const float h = i.world.y - quenchMaterial.params[0].w;
    const float3 turf = float3(0.130, 0.135, 0.048);
    if (kind > 0.5) {
        const float shade = i.uv.x * smoothstep(0.27, 0.83, h);
        const float earth = smoothstep(0.14, 0.57, i.uv.y + 0.18 * shade) * smoothstep(0.18, 0.70, h);
        const float grown = smoothstep(0.25, 0.57, i.uv.y - (quenchMaterial.params[2].w == 1.0 ? 0.0 : 0.34) * i.uv.x) * smoothstep(0.20, 0.75, h);
        s.albedo = lerp(s.albedo, float3(0.55, 0.455, 0.30), smoothstep(0.56, 1.07, h));
        s.albedo = lerp(s.albedo, float3(0.170, 0.111, 0.060), earth);
        s.albedo = lerp(s.albedo, turf, grown);
    } else {
        const float grown = smoothstep(0.18, 0.70, 0.36 * i.color.a * quenchMaterial.baseColor.a * map.a +
                                                       0.64 * smoothstep(0.81, 1.81, h)) * smoothstep(0.61, 1.16, h);
        s.albedo = lerp(s.albedo, turf * i.color.rgb, grown);
    }
    return s;
}
#endif

#define QUENCH_SURFACE coastHit
