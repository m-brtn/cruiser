// Fittings on the two occupied helms. The images cover the cabin in
// boat space. Day is the response to a unit sky, night to the displays
// and headliner. The rest of the vessel uses its regular sky reflection.
#define QUENCH_SURFACE_NO_RAIN
#define QUENCH_SURFACE_NO_SNOW
#define QUENCH_SOLID_SURFACE 1
#if !QUENCH_SURFACE_HIT
#define QUENCH_SURFACE_ENVIRONMENT cabinEnvironment
#endif
#include "quench/Surface.hlsli"

#if defined(QUENCH_STAGE_FRAGMENT)
#if !QUENCH_SURFACE_HIT
#include "CabinReflection.hlsli"
#include "SurfaceRelief.hlsli"
float4 cabinEnvironment(QuenchSurfaceInput i, QuenchSurface s, float3 R, float roughness,
                        float3 sunlight, inout float3 ambient) {
    const float4 state = quenchMaterial.params[3];
    [branch] if (state.w < .5) return 0.;
    const float4 a = quenchMaterial.params[0], b = quenchMaterial.params[1], c = quenchMaterial.params[2];
    const float3x3 axes = float3x3(a.xyz,b.xyz,c.xyz);
    const float3 p = mul(axes,i.world-float3(a.w,b.w,c.w));
    return cabinReflection(s, R, roughness, sunlight, ambient, axes, p, state.x, state.y, state.z > .5, state.w-1.);
}
#endif

QuenchSurface cabinFinish(QuenchSurfaceInput i) {
    QuenchSurface s = (QuenchSurface)0;
    s.normal = i.normal;
    s.anisotropyDirection = i.tangent.xyz;
    s.roughness = quenchMaterial.surface.x;
    s.metallic = quenchMaterial.surface.y;
    s.albedo = i.color.rgb;
    s.opacity = 1.;
    s.occlusion = 1.;
    [branch] if (quenchMaterial.params[3].z > .5) {
        const float2 at = float2(4096,2048)*i.uv;
        if (all(at < 24.)) {
            s.roughness = .33;
            s.albedo = float3(.68,.654,.593);
            s.emissive = i.custom.w*float3(2.85,2.13,1.56);
            return s;
        }
        const bool chair = at.y < 1536.;
        float3 tex = chair ? float3(.43,.39,.29) : float3(.037,.038,.041);
        [branch] if (quenchHasTexture(0)) tex = quenchTexture0.Sample(quenchSampler0,i.uv).rgb;
        s.albedo = tex*i.color.rgb;
        s.roughness = chair ? .446 : .485;
#if !QUENCH_SURFACE_HIT
        // Piping, perforations and stitching span the UV chart. The smaller
        // embossing tile repeats every 400 mm and breaks up the reflected sky.
        s = relief(s,i.world,.00053*tex.g);
        [branch] if (quenchHasTexture(2)) {
            float3 grain = quenchTexture2.Sample(quenchSampler2,i.uv*float2(5.,2.5)).rgb;
            float3 bump = quenchNormalFromMap(i,grain);
            s.normal = normalize(s.normal+(bump-i.normal)*.64);
            s.roughness = clamp(s.roughness+.14*(grain.y-.5)+.08*(.42-tex.g),.29,.58);
        }
#endif
    }
    return s;
}
#endif
#define QUENCH_SURFACE cabinFinish
#include "quench/SurfaceEntries.hlsli"
