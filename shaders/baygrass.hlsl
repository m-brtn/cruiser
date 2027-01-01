// Hill grass and the floor of the woods around the eye on the island of the great bay (sections/BayGrass.cpp): patches
// of the catalogue's blades and leaves, each turning in the wind about the ground below it. They sink into the ground
// at the end of their reach, where its pattern in the same colours takes over (bay.hlsl).
// InstanceDesc::custom: x the height of the blades (m), y their stiffness, z their flutter (m), w the reach (m),
// negative in the shade of a closed wood.

#define QUENCH_SURFACE_BACKLIGHT 0.42
#if !QUENCH_SURFACE_HIT
#define QUENCH_SURFACE_ENVIRONMENT bayEnvironment
#endif
#include "quench/Surface.hlsli"
#if !QUENCH_SURFACE_HIT
#include "quench/Wind.hlsli"

void bladeSway(inout QuenchVertexIn v, InstanceData instance) {
    const float3 root = float3(v.position.x, 0.0, v.position.z);
    const float away = length(mul(instance.model, float4(root, 1.0)).xyz - quenchFrame.cameraPos.xyz);
    const float reach = abs(instance.custom.w);
    v.position.y *= 1.0 - smoothstep(0.66 * reach, reach, away);
    quenchWindSwayAbout(v.position, v.normal, instance, root, instance.custom.x, instance.custom.y, instance.custom.z);
}
#endif

#if defined(QUENCH_STAGE_FRAGMENT)
#if !QUENCH_SURFACE_HIT
#include "BayLamps.hlsli"
#include "BaySky.hlsli"
#endif
QuenchSurface blades(QuenchSurfaceInput i) {
#if !QUENCH_SURFACE_HIT
    if (i.custom.w < 0.0) bayShelter = 0.30;
#endif
    // Both faces of a blade take the light of the sward they stand in.
    i.normal.y = abs(i.normal.y);
    QuenchSurface s = quenchStandardSurface(i);
    s.backlightTint = float3(1.30, 1.12, 0.66);
    // Each blade hides a part of the sky from the others. Their waxy sides mirror too little of it to turn a shaded
    // hill grey.
    s.occlusion *= 0.86;
    s.roughness = max(s.roughness, 0.92);
#if !QUENCH_SURFACE_HIT && !defined(QUENCH_ENTRY_surface_gbuffer_fs)
    [branch] if (bayDark())
        s.emissive = s.albedo * s.occlusion *
                     bayLamplight(quenchTexture3.SampleLevel(quenchSampler3, (i.world.xz - quenchMaterial.params[1].xy) * quenchMaterial.params[1].z, 0.0).z);
#endif
    return s;
}
#endif

#define QUENCH_SOLID_SURFACE 1
#define QUENCH_SURFACE_VERTEX bladeSway
#define QUENCH_SURFACE blades
#include "SolidEntries.hlsli"
