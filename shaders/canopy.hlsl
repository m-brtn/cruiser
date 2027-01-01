// Catalog trees in Free cruise and Strategy have solid leaves or authored
// cutouts. Compile without the petal, blade and branch atlas paths. Keep
// the same trunk and crown motion for lighting and shadow maps.
#define QUENCH_SURFACE_BACKLIGHT quenchMaterial.params[0].x
#if !QUENCH_SURFACE_HIT
#define QUENCH_SURFACE_SUN_FILTER canopySun
#define QUENCH_SURFACE_TRACED_SUN canopyRays
#define QUENCH_SURFACE_ENVIRONMENT canopyEnvironment
#endif
#include "quench/Surface.hlsli"
// A ray's hit (quench_add_ray_hits) takes the leaves' light from here, not their motion.
#if !QUENCH_SURFACE_HIT
#include "quench/Wind.hlsli"
#include "TreeSway.hlsli"

// The foot of a tree in the great bay lies on its slope and the trunk over it stands upright. The instance shears the
// whole foot with the slope. Its vertices say how much of that they keep: 2 + the share in color.a, 1 + what a metre of
// height takes from it in tangent.w beside the sign (sections/BayStands.cpp).
void canopyFoot(inout QuenchVertexIn v, InstanceData instance) {
    const float rise = max(instance.model[1][1], 1e-3), less = v.color.a - 3.0;
    const float2 slope = float2(instance.model[1][0], instance.model[1][2]) / rise;
    const float lift = dot(slope, v.position.xz);
    const float stretch = max(0.25, 1.0 - lift * (abs(v.tangent.w) - 1.0));
    v.position.y += less * lift;
    v.normal = normalize(float3(v.normal.x, 0.0, v.normal.z) + v.normal.y / stretch * float3(-less * slope.x, 1.0, -less * slope.y));
    v.tangent.y = stretch * v.tangent.y + less * dot(slope, v.tangent.xz);
    v.color.a = 1.0;
}

void canopyWind(inout QuenchVertexIn v, InstanceData instance) {
    [branch] if (v.color.a > 1.5) canopyFoot(v, instance);
    if (quenchFrame.windSpeed.x <= 0.0 || instance.custom.w == -0.125) return;
    // The woodland fringe reuses a buried broadleaf crown as low scrub.
    // Its stiffness is not a pre-filtered stem angle.
    [branch] if (instance.custom.w == 0.0) {
        quenchWindSwayAbout(v.position, v.normal, instance, float3(0,0,0),
                            instance.custom.x, instance.custom.y, instance.custom.z);
        return;
    }
    const bool filtered = instance.custom.w > -1.9;
    [branch] if (filtered && (instance.custom.y < 0.0 ||
                              (instance.custom.y == 0.0 && instance.custom.z == 0.0))) return;
    treeSway(v, instance, filtered);
}
#endif

#if defined(QUENCH_STAGE_FRAGMENT)
#include "IslandShade.hlsli"
#if !QUENCH_SURFACE_HIT
#include "BayLamps.hlsli"
#include "BaySky.hlsli"
// The shadow maps end a few hundred metres away and rays toward the sun after a kilometre. The mountains of the great
// bay go on shading their valleys (params[1]: the survey's west, north and 1 / side, texture 3: BayGround.hlsli).
float canopySun(QuenchSurfaceInput i, float visibility) {
    [branch] if (quenchMaterial.params[1].z > 0.0)
        visibility *= quenchTexture3.SampleLevel(
            quenchSampler3, (i.world.xz - quenchMaterial.params[1].xy) * quenchMaterial.params[1].z, 0.0).w;
    return visibility;
}
float3 canopyRays(QuenchSurfaceInput i, float3 visibility) { return visibility * canopySun(i, 1.0); }

// The woods of the great bay stand on slopes that are seen whole from afar (params[2].w, sections/BayStands.cpp).
float4 canopyEnvironment(QuenchSurfaceInput i, QuenchSurface s, float3 R, float roughness, float3 sunlight,
                         inout float3 ambient) {
    [branch] if (quenchMaterial.params[2].w > 0.5) return bayEnvironment(i, s, R, roughness, sunlight, ambient);
    return float4(0.0, 0.0, 0.0, 0.0);
}
#endif
#if !defined(QUENCH_SOLID_SURFACE) && !QUENCH_SURFACE_HIT
void canopyCut(inout QuenchSurfaceInput i) {
    cayCoverage(i, i.custom.w == -0.125);
    treeCoverage(i, quenchMaterial.params[3].x);
}
#define QUENCH_SURFACE_CUT(i) canopyCut(i)
#endif
#if !defined(QUENCH_SOLID_SURFACE) && !QUENCH_SURFACE_HIT
// A card of leaves far away covers a pixel or two. The level of its map that fits them is too small to hold a leaf:
// whole cards passed the cutoff or failed it, and a wood 700 m away was bare stems. The cut-out stays on a level that
// still shows the leaves, and temporal anti-aliasing averages what its pixels hit.
float canopyLeaf(float2 uv, float alpha) {
    const float2 dx = ddx(uv), dy = ddy(uv);
    const float footprint = sqrt(max(dot(dx, dx), dot(dy, dy))) * 96.0; // of texels in a map 96 wide
    [branch] if (footprint > 1.0)
        alpha = quenchTexture0.SampleGrad(quenchSampler0, uv, dx / footprint, dy / footprint).a;
    return alpha;
}
#endif
QuenchSurface canopy(QuenchSurfaceInput i) {
#if defined(QUENCH_SOLID_SURFACE)
    i.color.a = 1.0;
#elif !QUENCH_SURFACE_HIT
    canopyCut(i);
#endif
#if !QUENCH_SURFACE_HIT
    // Bark in the great bay: how much of the sky the wood around leaves it (sections/BayStands.cpp).
    if (quenchMaterial.params[2].w > 1.5) bayShelter = saturate(1.375 + i.custom.w);
#endif
    // Saltwind crowns bake the light that reaches a leaf through the others. The largest channel of
    // the vertex colour is that share, the ratio of the other two an individual shade of green.
    const float kind = quenchMaterial.params[3].z;
    float shelter = 1.0;
    if (kind > 0.5) {
        shelter = max(i.color.r, max(i.color.g, i.color.b));
        i.color.rgb /= max(shelter, 1e-3);
        const float fresh = saturate((i.color.r / max(i.color.g, 1e-3) - 0.70) / 0.28);
        i.color.rgb *= lerp(0.80, 1.24, fresh);
    }
#if defined(QUENCH_ENTRY_surface_gbuffer_fs)
    // The prepass asks where a leaf is and which way it faces. Its maps of relief and gloss are not worth a lookup
    // in every hidden layer of a crown.
    QuenchSurface s = (QuenchSurface)0;
    float4 leaf = quenchTexture0.Sample(quenchSampler0, i.uv);
#if !defined(QUENCH_SOLID_SURFACE)
    leaf.a = canopyLeaf(i.uv, leaf.a);
#endif
    leaf *= quenchMaterial.baseColor * i.color;
    s.albedo = leaf.rgb;
    s.opacity = leaf.a;
    s.normal = i.normal;
    s.roughness = 0.8;
    s.occlusion = 1.0;
#else
    QuenchSurface s = quenchStandardSurface(i);
#if !defined(QUENCH_SOLID_SURFACE) && !QUENCH_SURFACE_HIT
    s.opacity = canopyLeaf(i.uv, s.opacity);
#endif
#endif
    if (kind > 0.5) {
        // Sprays carry the normals of their lobe on both faces. Fronds keep the flip of a real blade.
        if (kind < 1.5) {
            if (!i.front) s.normal = -s.normal;
            s.normal = normalize(s.normal + i.view * max(0.0, 0.2 - dot(s.normal, i.view)));
        }
        // Chlorophyll passes about as much green as it sends back and hardly any blue. A leaflet of a palm is thin,
        // the leathery leaves of sea grape and mangrove let less through.
        s.backlightTint = kind < 1.5 ? float3(1.55, 1.70, 0.60) : float3(1.95, 2.15, 0.70);
        shelter = quenchBakedShade(shelter, i.world);
        s.occlusion *= shelter;
#if QUENCH_SURFACE_HIT
        // Leaves hand the daylight on from one to the next, a hit has one step of that: under the closed woods of the
        // great bay the floor was black. Rays that rise into a crown meet what comes down through it, some per cent of
        // the light above, green.
        s.emissive = quenchMaterial.params[2].w * smoothstep(-0.05, 0.45, -i.view.y) * float3(0.085, 0.104, 0.056) *
                     (quenchFrame.sunColor.rgb * (max(quenchFrame.sunDir.y, 0.0) / QUENCH_PI) + quenchFrame.skyAmbient.rgb);
#endif
        // A card stands for leaves that all turn differently. Their waxy highlights add up to a broad, faint one.
        s.roughness = max(s.roughness, kind < 1.5 ? 0.80 : 0.58);
        // Direct light is lost on the way in as well, beyond what the shadow map resolves.
        s.albedo *= lerp(0.55, 1.0, smoothstep(0.05, 0.45, shelter));
    }
#if !QUENCH_SURFACE_HIT && !defined(QUENCH_ENTRY_surface_gbuffer_fs)
    [branch] if (quenchMaterial.params[1].z > 0.0 && bayDark())
        s.emissive += s.albedo * s.occlusion *
                      bayLamplight(quenchTexture3.SampleLevel(quenchSampler3, (i.world.xz - quenchMaterial.params[1].xy) * quenchMaterial.params[1].z, 0.0).z);
#endif
    return s;
}
#endif

#define QUENCH_SURFACE canopy
#define QUENCH_SURFACE_VERTEX canopyWind
#include "quench/SurfaceEntries.hlsli"
