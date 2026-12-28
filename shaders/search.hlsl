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
    float4 air;    // halvings per metre of the light's way, softness at the lamp in square metres,
                   // how far the haze throws the light forward (Henyey and Greenstein's g, 0: every way alike)
    float4 mouth;  // metres from the cone's point where the light sets in and where all of it is there, softness for an
                   // eye beside the beam
}
Texture2D<float> depthTex : QUENCH_TEXTURE(0);
SamplerState pointClamp : QUENCH_SAMPLER(0);

// The light that the haze between `start` and `end` (m) sends along the ray.
float beamAir(float3 eye, float3 ray, float h, float d, float3 lateral, float3 slope, float k, float start, float end) {
    if (end <= start) return 0.0;
    // From beside, the beam is brightest at the lamp. The soft start is for an eye that looks along it.
    const float soft = lerp(air.y, mouth.z, smoothstep(.06, .5, 1.0-max(d,0.0)*max(d,0.0)));
    // Integrate in quadratically spaced intervals near the source. Keep
    // a soft penumbra even when looking directly down the optical axis.
    // Eight of them left an arc where the ray leaves the cone.
    float sum = 0.0;
    [unroll] for (int i=0; i<16; ++i) {
        const float u = (float(i)+.5)/16.0;
        const float t = d > 0.0 ? lerp(start,end,u*u) : lerp(end,start,u*u);
        const float x = h+t*d;
        const float3 r = lateral+t*slope;
        const float radial = saturate(1.0-dot(r,r)/max(.001,k*x*x));
        const float dry = smoothstep(0.0,.48,eye.y+ray.y*t-power.w);
        const float fade = smoothstep(mouth.x,mouth.y,x)*(1.0-smoothstep(.55,1.0,x/axis.w));
        sum += u*dry*fade*radial*radial*exp2(-air.x*(x+t))/(soft+x*x);
    }
    return sum*(end-start)*.125;
}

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
    float start = max(0.0, min((mouth.x-h)*inv,(axis.w-h)*inv));
    float end = max((mouth.x-h)*inv,(axis.w-h)*inv);
    const float root = sqrt(det);
    // Stable roots even when the ray grazes a generator of the cone.
    const float q = -(b+(b<0.0 ? -root : root));
    const float outer = q/(abs(a)<1e-7 ? (a<0.0 ? -1e-7 : 1e-7) : a);
    const float inner = c/q;
    if (a>0.0 || d>0.0) start = max(start, b<0.0 ? inner : outer);
    if (a>0.0 || d<0.0) end   = min(end,   b<0.0 ? outer : inner);
    if (end<=start) return 0;
    // The depth may be smaller than the picture (below 100 % render scale). Where the four texels around differ, blend the
    // light before the near one and the far one, or a thin rail keeps dark steps along its edge.
    float2 size;
    depthTex.GetDimensions(size.x,size.y);
    const float2 at = vin.uv*size-.5, f = frac(at);
    const float2 corner = (floor(at)+.5)/size, texel = 1.0/size;
    const float4 z = float4(depthTex.SampleLevel(pointClamp,corner,0),
                            depthTex.SampleLevel(pointClamp,corner+float2(texel.x,0.0),0),
                            depthTex.SampleLevel(pointClamp,corner+float2(0.0,texel.y),0),
                            depthTex.SampleLevel(pointClamp,corner+texel,0));
    const float4 w = float4((1.0-f.x)*(1.0-f.y),f.x*(1.0-f.y),(1.0-f.x)*f.y,f.x*f.y);
    const float facing = dot(quenchFrame.cameraFwd.xyz,ray);
    const float4 depth = min(quenchFrame.cameraFwd.w / max(1e-7,z*facing),end);
    const float near = min(min(depth.x,depth.y),min(depth.z,depth.w));
    const float far = max(max(depth.x,depth.y),max(depth.z,depth.w));
    float light = beamAir(eye,ray,h,d,lateral,slope,k,start,far);
    [branch] if (far-near > .02*far)
        light = lerp(beamAir(eye,ray,h,d,lateral,slope,k,start,near),light,dot(w,step(.5*(near+far),depth)));
    // In this model haze sends less of the light back to an eye behind the lamp than to one beside the beam. From the wheel one
    // looks along the whole beam, which would be a white bar otherwise. Seen against the light it gains three times at most.
    const float g = air.z;
    light *= min(3.0, pow((1.0+g*g)/(1.0+g*g+2.0*g*d), 1.5));
    return float4(power.rgb*light,0.0);
}
#endif
