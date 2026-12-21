// Thin woven fabric. The backlight term uses the same visibility, sun
// direction, cloud shadows and local lights as the reflective side.
#define QUENCH_SOLID_SURFACE 1
#define QUENCH_SURFACE_BACKLIGHT 0.255
#include "quench/Surface.hlsli"

#if defined(QUENCH_STAGE_FRAGMENT)
QuenchSurface sailcloth(QuenchSurfaceInput i) {
    QuenchSurface s = quenchStandardSurface(i);
    // The alpha of the normal swatch describes overlapping plies. Neither
    // this mask nor the transmitted light makes the panel transparent.
    float veil = quenchTexture2.Sample(quenchSampler2, i.uv).a;
    s.backlightTint = float3(1.0, .982, .936) * veil;
    return s;
}
#endif

#define QUENCH_SURFACE sailcloth
#include "quench/SurfaceEntries.hlsli"
