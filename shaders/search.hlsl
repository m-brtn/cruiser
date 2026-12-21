// Single scattering from the moving rescue light. Clip the *view ray*
// to the actual scene depth and the finite cone before integrating.
#include "quench/Bindings.hlsli"
#include "quench/Fullscreen.hlsli"

#if defined(QUENCH_ENTRY_search_fs)
#include "quench/Frame.hlsli"
cbuffer Search : QUENCH_UNIFORM(1) {
    float4 lamp;   // world position, tangent of the outer half angle
    float4 axis;   // unit direction, axial range in metres
    float4 power;  // linear tint times gain, sea level
}
Texture2D<float> depthTex : QUENCH_TEXTURE(0);
SamplerState pointClamp : QUENCH_SAMPLER(0);

float4 search_fs(FullscreenOut vin) : SV_Target0 {
    const float3 eye = quenchFrame.cameraPos.xyz;
    const float3 ray = quenchViewRay(vin.uv);
    const float3 origin = eye-lamp.xyz;
    const float h = dot(origin,axis.xyz), d = dot(ray,axis.xyz);
    const float3 lateral = origin-h*axis.xyz, slope = ray-d*axis.xyz;
    // The squared distance to the axis minus the squared cone radius
    // is a*t*t + 2*b*t + c. Only the positive axial half can scatter.
    const float k = lamp.w*lamp.w;
    const float a = dot(slope,slope)-k*d*d;
    const float b = dot(slope,lateral)-k*d*h;
    const float c = dot(lateral,lateral)-k*h*h;
    const float det = b*b-a*c;
    if (det <= 0.0) return 0;
    const float inv = 1.0 / (abs(d)<1e-6 ? 1e-6 : d);
    float start = max(0.0, min((.45-h)*inv,(axis.w-h)*inv));
    float end = max((.45-h)*inv,(axis.w-h)*inv);
    const float root = sqrt(det);
    // Stable roots even when the ray grazes a generator of the cone.
    const float q = -(b+(b<0.0 ? -root : root));
    const float outer = q/(abs(a)<1e-7 ? (a<0.0 ? -1e-7 : 1e-7) : a);
    const float inner = c/q;
    if (a>0.0 || d>0.0) start = max(start, b<0.0 ? inner : outer);
    if (a>0.0 || d<0.0) end   = min(end,   b<0.0 ? outer : inner);
    if (end<=start) return 0;
    const float z = depthTex.SampleLevel(pointClamp,vin.uv,0);
    const float depth = quenchFrame.cameraFwd.w / max(1e-7,z*dot(quenchFrame.cameraFwd.xyz,ray));
    end = min(end,depth);
    if (end<=start) return 0;

    // Integrate in quadratically spaced intervals near the source. Keep
    // a soft penumbra even when looking directly down the optical axis.
    float sum = 0.0;
    [unroll] for (int i=0; i<8; ++i) {
        const float u = (float(i)+.5)/8.0;
        const float t = d > 0.0 ? lerp(start,end,u*u) : lerp(end,start,u*u);
        const float x = h+t*d;
        const float3 r = lateral+t*slope;
        const float radial = saturate(1.0-dot(r,r)/max(.001,k*x*x));
        const float air = smoothstep(0.0,.48,eye.y+ray.y*t-power.w);
        const float fade = smoothstep(.45,2.4,x)*(1.0-smoothstep(.55,1.0,x/axis.w));
        sum += u*air*fade*radial*radial*exp2(-.022*(x+t))/(38.0+x*x);
    }
    return float4(power.rgb*(sum*(end-start)*.25),0.0);
}
#endif
