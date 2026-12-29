// Saltwind's Mistral sheet is drawn on a 2048-square chart and stored
// at 4096 x 2048. Rotate in chart space, before normalizing for sampling.
#define QUENCH_SOLID_SURFACE 1
#define QUENCH_SURFACE_LOCAL
#include "WaveLight.hlsli"
#include "quench/Surface.hlsli"

#if defined(QUENCH_STAGE_FRAGMENT)
#include "BoatWater.hlsli"

float2 dialRotate(float2 p, float2 cs) {
    return float2(cs.x*p.x-cs.y*p.y, cs.y*p.x+cs.x*p.y);
}

QuenchSurface bulkhead(QuenchSurfaceInput i) {
    QuenchSurface s = quenchStandardSurface(i);
#if !QUENCH_SURFACE_HIT
    [branch] if (quenchMaterial.coat.w > 0.5) seaLit = waveReach(i.local,i.localNormal,quenchMaterial.params[2],quenchFrame.sunDir.xyz);
#endif
    const float2 chart = i.uv*2048.0;
    const bool compass = chart.x < 1024.0;
    const float2 centre = float2(compass ? 195.0 : 1853.0,1423.0);
    const float2 p = chart-centre;
    const float r = length(p);
    // The paint is shared with the transom, hull lettering and motor.
    // Derivatives must be evaluated before branching on the glass rim.
    const float2 dx = ddx(i.uv), dy = ddy(i.uv);
    [branch] if (r > 151.0) {
        boatWater(s,i,WATER_BEADS,quenchMaterial.params[2],i.custom.yz);
        return s;
    }
    const float4 rotation = quenchMaterial.params[0];
    const float2 mask = float2(1830,1858);
    const float3 vermilion = float3(.97,.138,.034);
    if (compass) {
        // The card turns under the fixed index above the companionway.
        const float2 card = centre+dialRotate(p,rotation.xy);
        s.albedo = quenchTexture0.SampleGrad(quenchSampler0,card/2048.0,
            dialRotate(dx,rotation.xy),dialRotate(dy,rotation.xy)).rgb;
        const float indexMark = quenchTexture0.SampleGrad(quenchSampler0,(mask+p)/2048.0,dx,dy).g;
        s.albedo = lerp(s.albedo,vermilion,indexMark);
    } else {
        const int speed = int(quenchMaterial.params[1].x);
        if (speed >= 0) {
            const bool tens = p.x < -8.0;
            const int digit = tens ? speed/10 : speed%10;
            const float2 offset = float2(p.x+(tens ? 18.0 : -2.0),p.y-45.0);
            if (abs(offset.x) < 10.0 && abs(offset.y) < 14.0) {
                const float2 glyph = float2(1644+40*digit,1640)+2.0*offset;
                const float ink = quenchTexture0.SampleGrad(quenchSampler0,glyph/2048.0,2.0*dx,2.0*dy).r;
                s.albedo = lerp(s.albedo,float3(.004,.016,.024),ink);
            }
            const float2 hand = mask+dialRotate(p,rotation.zw);
            const float needle = quenchTexture0.SampleGrad(quenchSampler0,hand/2048.0,
                dialRotate(dx,rotation.zw),dialRotate(dy,rotation.zw)).r;
            s.albedo = lerp(s.albedo,vermilion,needle);
        }
    }
    // Recessed glass over the printed rim. A low dial light keeps the
    // markings legible at night without illuminating the external lettering.
    const float lens = 1.0-smoothstep(137.0,148.0,r);
    s.roughness = lerp(s.roughness,.091,lens);
    s.metallic *= 1.0-lens;
    s.emissive = s.albedo*quenchMaterial.params[1].y*lens;
    return s;
}
#endif

#define QUENCH_SURFACE bulkhead
#include "SolidEntries.hlsli"
