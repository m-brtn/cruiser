// Hill grass around the eye on the island of the great bay (sections/BayGrass.cpp): patches of the catalogue's blades,
// each turning in the wind about the ground below it. They sink into the ground at the end of their reach, where its
// pattern in the same colours takes over (bay.hlsl).
// InstanceDesc::custom: x the height of the blades (m), y their stiffness, z their flutter (m), w the reach (m).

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
    v.position.y *= 1.0 - smoothstep(0.66 * instance.custom.w, instance.custom.w, away);
    quenchWindSwayAbout(v.position, v.normal, instance, root, instance.custom.x, instance.custom.y, instance.custom.z);
}
#endif

#if defined(QUENCH_STAGE_FRAGMENT)
#if !QUENCH_SURFACE_HIT
#include "BaySky.hlsli"
#endif
QuenchSurface blades(QuenchSurfaceInput i) {
    // Both faces of a blade take the light of the sward they stand in.
    i.normal.y = abs(i.normal.y);
    QuenchSurface s = quenchStandardSurface(i);
    s.backlightTint = float3(1.30, 1.12, 0.66);
    // Each blade hides a part of the sky from the others. Their waxy sides mirror too little of it to turn a shaded
    // hill grey.
    s.occlusion *= 0.86;
    s.roughness = max(s.roughness, 0.92);
    return s;
}
#endif

#define QUENCH_SOLID_SURFACE 1
#define QUENCH_SURFACE_VERTEX bladeSway
#define QUENCH_SURFACE blades
#include "quench/SurfaceEntries.hlsli"
