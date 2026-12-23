// Directional aperture response of a boat at the design waterline.
// Instruments keep their own chart and faceplate in textures 0 and 1.
#include "CabinLight.hlsli"

float2 cabinUv(float3 p, float3 r, float sport) {
    // Intersect a box at the side glazing, the two bulkheads and the
    // headliner. Only the view from near the wheel uses the projection.
    float3 lo = lerp(float3(-3.1,-.53,-1.05),float3(-2.05,-.76,-.81),sport);
    float3 hi = lerp(float3( 2.9,1.21, 7.9),float3( .63,.77, 3.92),sport);
    float3 edge = lerp(lo,hi,step(0.0,r));
    float3 t = (edge-p) / (max(abs(r),1e-5)*lerp(-1.,1.,step(0.0,r)));
    float d = min(t.x,min(t.y,t.z));
    float3 v = normalize(p+r*max(.18,d));
    float u = atan2(v.x,-v.z);
    return float2(.5+u*(.5/QUENCH_PI),.5-asin(clamp(v.y,-1.,1.))/QUENCH_PI);
}

float4 cabinReflection(QuenchSurface s, float3 R, float roughness, float3 sunlight,
                       inout float3 ambient, float3x3 axes, float3 p,
                       float sport, float dimmer, bool seat, float shut) {
    // The vacant boat at the anchorage shares this material.
    if (any(abs(cabinFraction(p,sport)-.5)>.72)) return 0.;
    const float3 n = mul(axes,s.normal);
    const float3 r = mul(axes,R);
    const float3 sun = mul(axes,quenchFrame.sunDir.xyz);
    const float3 bias = lerp(float3(.071,.077,.089),float3(.042,.057,.044),sport);
    Transfer field = roomTransfer(cabinFraction(p+n*bias,sport));
    [branch] if (shut > 0.) ambient *= shadeUnderRoof(field,p+n*bias,n,shut);
    ambient = cabinIrradiance(field,n,sun,sunlight,ambient);

    // Reproject the aperture image from the survey camera. Broad lobes see
    // progressively more of the window and lose the sharp mullion detail.
    const float3 eye = lerp(float3(.1,6.135,-2.86),float3(.762,1.648,-.06),sport);
    const float2 uv = cabinUv(p-eye,r,sport);
    const float level = max(0.,log2(max(.01,76.*roughness*roughness)));
#ifdef BRIDGE_APERTURES
    float3 aperture = quenchTexture2.SampleLevel(quenchSampler2,uv,level).rgb;
#else
    float3 aperture = quenchTexture1.SampleLevel(quenchSampler1,uv,level).rgb;
#endif
    [branch] if (shut > 0.) aperture *= roofInMirror(p,r,roughness,shut);
    const float openness = cubeLobe(r,field.pos,field.neg);
#ifdef BRIDGE_APERTURES
    const float3 low = float3(.075,.052,.033)*openness;
#else
    const float3 low = seat ? float3(.075,.052,.033)*openness :
                 quenchTexture0.SampleLevel(quenchSampler0,uv,level).rgb;
#endif
    const float3 sky = quenchFrame.skyAmbient.rgb;
    const float3 sunSide = sunlight * (quenchFrame.sunDir.w/QUENCH_PI);
    const float highlight = pow(saturate(dot(r,sun)),lerp(32.,5.,roughness));
    const float3 exterior = sky*3.25 + sunSide*(.16+.38*saturate(quenchFrame.sunDir.y)+.8*highlight);
    const float3 reflected = aperture*exterior + low*(dimmer*.94);
    const float3 sill = lerp(float3(.81,.59,.42),float3(.78,.97,1.),smoothstep(-.4,.15,r.y));
    return float4(reflected + sill*exterior*(.46*openness),lerp(.83,.96,s.metallic));
}
