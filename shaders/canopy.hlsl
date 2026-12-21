// Catalog trees in Free cruise and Strategy have solid leaves or authored
// cutouts. Compile without the petal, blade and branch atlas paths. Keep
// the same trunk and crown motion for lighting and shadow maps.
#define QUENCH_SURFACE_BACKLIGHT quenchMaterial.params[0].x
#include "quench/Surface.hlsli"
#include "quench/Wind.hlsli"
#include "TreeSway.hlsli"

void canopyWind(inout QuenchVertexIn v, InstanceData instance) {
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

#if defined(QUENCH_STAGE_FRAGMENT)
#include "IslandShade.hlsli"
QuenchSurface canopy(QuenchSurfaceInput i) {
#if defined(QUENCH_SOLID_SURFACE)
    i.color.a = 1.0;
#elif !QUENCH_SURFACE_HIT
    cayCoverage(i, i.custom.w == -0.125);
    treeCoverage(i, quenchMaterial.params[3].x);
#endif
    QuenchSurface s = quenchStandardSurface(i);
#if !QUENCH_SURFACE_HIT && !defined(QUENCH_SOLID_SURFACE)
    // The branch atlases average 22-26% coverage in a coarse mip.
    // Compensate only as a whole spray of leaves shrinks into a pixel.
    // The shadow and colour passes each use their own texel footprint.
    if (quenchMaterial.params[3].y > 0.5) {
        const float span = length(fwidth(i.uv));
        s.opacity = saturate(s.opacity * (1.0 + 1.03*smoothstep(0.003,0.038,span)));
    }
#endif
    return s;
}
#endif

#define QUENCH_SURFACE canopy
#define QUENCH_SURFACE_VERTEX canopyWind
#include "quench/SurfaceEntries.hlsli"
