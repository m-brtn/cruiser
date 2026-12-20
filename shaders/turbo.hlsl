// Expose the scenery along rays from the chase camera. The hull and the
// vanishing point stay in the clear region. HUD is composited afterwards.
#include "quench/Bindings.hlsli"
#include "quench/Fullscreen.hlsli"

#if defined(QUENCH_ENTRY_turbo_fs)
cbuffer Exposure : QUENCH_UNIFORM(0) { float4 zoom; }
Texture2D<float4> scene : QUENCH_TEXTURE(0);
SamplerState linearClamp : QUENCH_SAMPLER(0);

float4 turbo_fs(FullscreenOut vin) : SV_Target0 {
    float2 ray = vin.uv - float2(.5, .52);
    float edge = smoothstep(.275, .59, length(ray));
    float4 center = scene.SampleLevel(linearClamp, vin.uv, 0);
    if (edge < .001) return center;
    float2 stepUV = ray * (edge * zoom.x / 8.0);
    float3 sum = center.rgb;
    [unroll] for (int i = 1; i <= 8; ++i)
        sum += scene.SampleLevel(linearClamp, vin.uv - i * stepUV, 0).rgb;
    return float4(sum / 9.0, center.a);
}
#endif
