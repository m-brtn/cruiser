#ifndef CRUISER_BAY_SKY_HLSLI
#define CRUISER_BAY_SKY_HLSLI
// The sky's light on the land around the great bay past the reach of the traced light (RenderSettings::indirectRange,
// some tens of metres). Rays see the whole bright sky. The two colours of the ambient light stand for much less of it:
// a valley in the shade turned dark and yellow fifty metres from the eye. Include after quench/Surface.hlsli.

// The share of it that the crowns around leave. A surface sets it before its light is added up.
static float bayShelter = 1.0;

float3 bayOpenSky(float3 N) {
    const float3 sky = quenchSkyReflection(quenchSkyCube, quenchSkyCubeSampler, normalize(N + float3(0.0, 0.45, 0.0)), 1.0);
    // What the slopes across send back.
    return lerp(quenchFrame.groundAmbient.rgb, sky, saturate(0.5 + 0.62 * N.y));
}

float4 bayEnvironment(QuenchSurfaceInput i, QuenchSurface s, float3 R, float roughness, float3 sunlight,
                      inout float3 ambient) {
    const float traced = (uint(quenchFrame.options.w) & 32u) != 0u
                             ? saturate(5.0 - 5.0 * quenchFrame.rayLighting.z * length(i.world - quenchFrame.cameraPos.xyz))
                             : 0.0;
    ambient = lerp(bayOpenSky(s.normal) * bayShelter, ambient, traced);
    return float4(0.0, 0.0, 0.0, 0.0);
}
#endif
