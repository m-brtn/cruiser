// The catalog supplies blade colour and half angular width at each radius.
// UV is the unit circle relative to the blade's swept centreline.
#define QUENCH_SURFACE_NO_RAIN
#define QUENCH_SURFACE_NO_SNOW
#include "quench/Surface.hlsli"

#if defined(QUENCH_STAGE_FRAGMENT)
QuenchSurface cayProp(QuenchSurfaceInput i) {
    QuenchSurface s = quenchStandardSurface(i);
    float axis = dot(normalize(2.0 * i.uv - 1.0), i.custom.xy);
    // Opposing blades repeat every pi. A Gaussian shutter attenuates
    // harmonic n by exp(-2*n*n*sigma*sigma), preserving mean coverage.
    float c2 = 2.0 * axis * axis - 1.0;
    float c4 = 2.0 * c2 * c2 - 1.0;
    float c6 = 2.0 * c2 * c4 - c2;
    float w = i.custom.z;
    float w4 = w*w*w*w;
    float lobes = w*c2 + w4*c4 + w4*w4*w*c6;
    // Lift low coverages in HDR, especially at idle where TAA softens the arcs.
    float coverage = (2.0 / 3.14159265) * i.color.a * (1.0 + 2.0*i.custom.w*lobes);
    s.opacity = 1.0 - exp2(-max(0.0, coverage) * (3.0 + 1.5*i.custom.w));
    s.albedo = i.color.rgb;
    s.roughness = 0.42;
    return s;
}
#endif
#define QUENCH_SURFACE cayProp
#include "quench/SurfaceEntries.hlsli"
