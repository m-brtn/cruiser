#ifndef CRUISER_CUBE_LOBE
#define CRUISER_CUBE_LOBE
// Light from six directions, for a surface that faces d.
float cubeLobe(float3 d, float3 pos, float3 neg) { return dot(d * d, lerp(neg, pos, step(0., d))); }
#endif
