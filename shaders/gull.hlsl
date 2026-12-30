// Saltwind's adult has a grey mantle with lighter underparts and black
// outer primaries. Vary only the grey feathers, keeping the vane pattern,
// white tips and joint weights of every authored level.
#define QUENCH_SOLID_SURFACE 1
#include "quench/Surface.hlsli"

#if defined(QUENCH_STAGE_FRAGMENT)
QuenchSurface plumage(QuenchSurfaceInput i) {
    QuenchSurface s = quenchStandardSurface(i);
    // Linear green on the mantle is about .12, near .01 on black tips
    // and above .6 on white feathers. Use the same mask on both wings.
    const float grey = smoothstep(.032, .077, i.color.g) * (1. - smoothstep(.22, .53, i.color.g));
    s.albedo *= lerp(1., i.custom.x, grey);
    return s;
}
#endif

#define QUENCH_SURFACE plumage
#include "SolidEntries.hlsli"
